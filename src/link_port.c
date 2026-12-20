#include "link_port.h"
#include "data.h"
#include "j1772.h"
#include "link/link.h"
#include "usart.h"
#include <stdbool.h>

/* The link counts as lost after this long without a valid request, once it
 * has been up since boot. */
#define LINK_TIMEOUT_MS 10000

/* Longest wait for a charge to stop before a requested reset. */
#define RESET_STOP_TIMEOUT_MS 6000

#define RX_BUF_SIZE 256 /* Power of two */

/* USART2 is driven at register level from its interrupt: received bytes go
 * into a ring buffer, and a reply is sent from a buffer. CubeMX has
 * configured the port (115200 8N1) and its pins. */
static volatile uint8_t rx_buf[RX_BUF_SIZE];
static volatile uint16_t rx_head; /* Written by the interrupt */
static volatile uint16_t rx_tail;

static uint8_t tx_buf[sizeof(((struct link *)0)->tx)];
static volatile uint16_t tx_len;
static volatile uint16_t tx_pos;

static struct link link;

static bool reset_pending;
static bool reset_to_bootloader;
static uint32_t reset_time;

void USART2_IRQHandler(void)
{
	USART_TypeDef *u = USART2;
	uint32_t sr = u->SR;

	if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
		/* Reading DR also clears an overrun. */
		uint8_t d = u->DR;
		uint16_t next = (rx_head + 1) & (RX_BUF_SIZE - 1);
		if (next != rx_tail) {
			rx_buf[rx_head] = d;
			rx_head = next;
		}
		/* On overflow the byte is dropped; the frame fails its CRC. */
	}

	if ((u->CR1 & USART_CR1_TXEIE) && (sr & USART_SR_TXE)) {
		if (tx_pos < tx_len) {
			u->DR = tx_buf[tx_pos++];
		} else {
			u->CR1 &= ~USART_CR1_TXEIE;
		}
	}
}

static bool tx_busy(void)
{
	return (USART2->CR1 & USART_CR1_TXEIE) || !(USART2->SR & USART_SR_TC);
}

static void send(const uint8_t *frame, unsigned len)
{
	/* Requests come one at a time, so the previous reply has normally gone
	 * out. If not, drop this one: the gateway will retry. */
	if ((USART2->CR1 & USART_CR1_TXEIE) || len > sizeof(tx_buf)) {
		return;
	}
	for (unsigned i = 0; i < len; i++) {
		tx_buf[i] = frame[i];
	}
	tx_pos = 0;
	tx_len = len;
	USART2->CR1 |= USART_CR1_TXEIE;
}

static void describe(unsigned index, struct link_entity *le)
{
	const struct data_entity *e = data_entity(index);
	static const enum link_type types[] = {
		[DATA_TYPE_INT] = LINK_TYPE_INT,
		[DATA_TYPE_BOOL] = LINK_TYPE_BOOL,
		[DATA_TYPE_ENUM] = LINK_TYPE_ENUM,
		[DATA_TYPE_ACTION] = LINK_TYPE_ACTION,
	};

	le->id = e->id;
	le->unit = e->unit ? e->unit : "";
	le->type = types[e->type];
	le->flags = (e->flags & DATA_FLAG_WRITABLE ? LINK_FLAG_WRITABLE : 0) |
	            (e->flags & DATA_FLAG_PERSISTENT ? LINK_FLAG_PERSISTENT : 0);
	le->decimals = e->decimals;
	le->min = e->min;
	le->max = e->max;
	le->step = e->step;
	le->options = e->options;
	le->option_count = e->option_count;
}

static int32_t get(unsigned index)
{
	return data_get(index);
}

static int32_t set(unsigned index, int32_t value)
{
	data_write(index, value);
	return data_get(index);
}

static void reset(bool bootloader)
{
	/* Stop a charge the normal way before resetting, so that the relay
	 * does not break the load current. The charge enable setting itself
	 * is unchanged, and applies again after the reset. */
	j1772_set_charge_enabled(false);
	reset_pending = true;
	reset_to_bootloader = bootloader;
	reset_time = HAL_GetTick();
}

static const struct link_ops ops = {
	.entity_count = DATA_COUNT,
	.version = "accelev " __DATE__,
	.describe = describe,
	.get = get,
	.set = set,
	.send = send,
	.reset = reset,
};

static void changed_cb(lv_observer_t *observer, lv_subject_t *subject)
{
	(void)subject;
	link_mark_changed(&link, (unsigned)(uintptr_t)lv_observer_get_user_data(observer));
}

void link_port_init(void)
{
	link_init(&link, &ops);

	for (unsigned i = 0; i < DATA_COUNT; i++) {
		lv_subject_t *s = data_subject(i);
		if (s) {
			lv_subject_add_observer(s, changed_cb, (void *)(uintptr_t)i);
		}
	}

	USART2->CR1 |= USART_CR1_RXNEIE;
	HAL_NVIC_SetPriority(USART2_IRQn, 5, 0);
	HAL_NVIC_EnableIRQ(USART2_IRQn);
}

static void update_link_state(void)
{
	static uint32_t last_count;
	static uint32_t last_request_time;
	static bool was_up;
	uint32_t now = HAL_GetTick();
	uint32_t count = link_request_count(&link);

	if (count != last_count) {
		last_count = count;
		last_request_time = now;
		was_up = true;
	}
	data_set_link_lost(was_up && now - last_request_time > LINK_TIMEOUT_MS);
}

static void handle_reset(void)
{
	if (!reset_pending) {
		return;
	}
	bool stopped = !j1772_relay_closed() ||
	               HAL_GetTick() - reset_time > RESET_STOP_TIMEOUT_MS;
	if (!stopped || tx_busy()) {
		return;
	}
	/* There is no bootloader yet: a bootloader request is a plain reset
	 * until there is. reset_to_bootloader is where its entry flag would be
	 * set. */
	(void)reset_to_bootloader;
	NVIC_SystemReset();
}

void link_port_poll(void)
{
	uint8_t buf[32];
	unsigned n;

	do {
		n = 0;
		while (rx_tail != rx_head && n < sizeof(buf)) {
			buf[n++] = rx_buf[rx_tail];
			rx_tail = (rx_tail + 1) & (RX_BUF_SIZE - 1);
		}
		if (n > 0) {
			link_receive(&link, buf, n);
		}
	} while (n == sizeof(buf));

	update_link_state();
	handle_reset();
}
