#include "link.h"
#include "crc16_modbus.h"
#include <string.h>

#define PREAMBLE 0x55

#define FLAG_REPLY 0x80
#define FLAG_ERROR 0x40

enum command {
	CMD_IDENTIFY = 0x00,
	CMD_RESET = 0x03,
	CMD_INFO = 0x10,
	CMD_DESCRIBE = 0x11,
	CMD_POLL0 = 0x12,
	CMD_POLL1 = 0x13,
	CMD_GET_ALL = 0x14,
	CMD_SET = 0x15,
};

/* Little-endian writer into the reply buffer that stops at the end. */
struct writer {
	uint8_t *p;
	uint8_t *end;
	bool overflow;
};

static void put_u8(struct writer *w, uint8_t v)
{
	if (w->p < w->end) {
		*w->p++ = v;
	} else {
		w->overflow = true;
	}
}

static void put_u16(struct writer *w, uint16_t v)
{
	put_u8(w, v);
	put_u8(w, v >> 8);
}

static void put_u32(struct writer *w, uint32_t v)
{
	put_u16(w, v);
	put_u16(w, v >> 16);
}

static void put_str(struct writer *w, const char *s)
{
	size_t len = s ? strlen(s) : 0;
	if (len > 255) {
		len = 255;
	}
	put_u8(w, len);
	for (size_t i = 0; i < len; i++) {
		put_u8(w, s[i]);
	}
}

static int32_t get_i32(const uint8_t *p)
{
	return (int32_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 |
	                 (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24);
}

static unsigned entity_count(const struct link *l)
{
	unsigned n = l->ops->entity_count;
	return n > LINK_MAX_ENTITIES ? LINK_MAX_ENTITIES : n;
}

/* Encode the descriptor of an entity, after its index. */
static void put_descriptor(struct writer *w, const struct link *l, unsigned index)
{
	struct link_entity e;
	memset(&e, 0, sizeof(e));
	l->ops->describe(index, &e);

	put_u8(w, e.type);
	put_u8(w, e.flags);
	put_u8(w, e.decimals);
	put_u32(w, e.min);
	put_u32(w, e.max);
	put_u32(w, e.step);
	put_str(w, e.id);
	put_str(w, e.unit);
	put_u8(w, e.type == LINK_TYPE_ENUM ? e.option_count : 0);
	if (e.type == LINK_TYPE_ENUM) {
		for (unsigned i = 0; i < e.option_count; i++) {
			put_str(w, e.options[i]);
		}
	}
}

/* FNV-1a over all descriptors, so that the gateway notices a changed entity
 * table. */
static uint32_t compute_schema_hash(struct link *l)
{
	uint32_t hash = 2166136261u;

	for (unsigned i = 0; i < entity_count(l); i++) {
		struct writer w = { l->reply, l->reply + sizeof(l->reply), false };
		put_u8(&w, i);
		put_descriptor(&w, l, i);
		for (uint8_t *p = l->reply; p < w.p; p++) {
			hash = (hash ^ *p) * 16777619u;
		}
	}
	return hash;
}

void link_init(struct link *l, const struct link_ops *ops)
{
	memset(l, 0, sizeof(*l));
	l->ops = ops;
	l->poll_toggle = -1;
	cobs_unstuff_init(&l->cobs, l->rx, sizeof(l->rx));
	l->schema_hash = compute_schema_hash(l);
	/* Everything is new to the first poll. */
	for (unsigned i = 0; i < entity_count(l); i++) {
		link_mark_changed(l, i);
	}
}

void link_mark_changed(struct link *l, unsigned index)
{
	if (index < LINK_MAX_ENTITIES) {
		l->dirty[index / 32] |= 1u << (index % 32);
	}
}

static bool take_changed(struct link *l, unsigned index)
{
	uint32_t bit = 1u << (index % 32);
	bool changed = l->dirty[index / 32] & bit;
	l->dirty[index / 32] &= ~bit;
	return changed;
}

uint32_t link_request_count(const struct link *l)
{
	return l->request_count;
}

/* Frame and send reply[0..len) (command byte and payload). */
static void send_reply(struct link *l, unsigned len)
{
	uint16_t crc = crc16_modbus(l->reply, len);
	l->reply[len++] = crc & 0xff;
	l->reply[len++] = crc >> 8;

	l->tx[0] = PREAMBLE;
	int n = cobs_stuff(l->tx + 1, sizeof(l->tx) - 1, l->reply, len);
	l->ops->send(l->tx, 1 + n);
}

static void send_error(struct link *l, uint8_t cmd, uint8_t code)
{
	/* Stay silent until a valid frame has been seen: the line may carry
	 * garbage, or another protocol, at startup. */
	if (!l->seen_valid) {
		return;
	}
	l->reply[0] = cmd | FLAG_REPLY | FLAG_ERROR;
	l->reply[1] = code;
	send_reply(l, 2);
}

static void handle_info(struct link *l, struct writer *w)
{
	put_u8(w, LINK_PROTOCOL_VERSION);
	put_u16(w, LINK_MAX_PAYLOAD);
	put_u8(w, entity_count(l));
	put_u32(w, l->schema_hash);
	const char *v = l->ops->version ? l->ops->version : "";
	while (*v) {
		put_u8(w, *v++);
	}
}

static void handle_poll(struct link *l, struct writer *w, int toggle)
{
	/* A repeated toggle means the previous reply was lost: send it again.
	 * A new toggle acknowledges it. */
	if (toggle != l->poll_toggle) {
		struct writer pw = { l->poll_reply, l->poll_reply + sizeof(l->poll_reply), false };
		for (unsigned i = 0; i < entity_count(l); i++) {
			if (pw.end - pw.p < 5) {
				break; /* The rest stays marked for the next poll. */
			}
			if (take_changed(l, i)) {
				put_u8(&pw, i);
				put_u32(&pw, l->ops->get(i));
			}
		}
		l->poll_len = pw.p - l->poll_reply;
		l->poll_toggle = toggle;
	}
	for (unsigned i = 0; i < l->poll_len; i++) {
		put_u8(w, l->poll_reply[i]);
	}
}

static void handle_get_all(struct link *l, struct writer *w, unsigned start)
{
	put_u8(w, start);
	for (unsigned i = start; i < entity_count(l) && w->end - w->p >= 4; i++) {
		put_u32(w, l->ops->get(i));
	}
}

static void handle_frame(struct link *l, unsigned len)
{
	if (len < 3) {
		send_error(l, 0xff, LINK_ERR_PROTOCOL);
		return;
	}
	if (crc16_modbus(l->rx, len) != 0) {
		send_error(l, 0xff, LINK_ERR_CHECKSUM);
		return;
	}
	l->seen_valid = true;
	l->request_count++;

	uint8_t cmd = l->rx[0];
	const uint8_t *payload = l->rx + 1;
	unsigned plen = len - 3;
	struct writer w = { l->reply + 1, l->reply + 1 + LINK_MAX_PAYLOAD, false };
	struct link_entity e;

	l->reply[0] = cmd | FLAG_REPLY;

	switch (cmd) {
	case CMD_IDENTIFY:
		/* The application never answers IDENTIFY, so that a bootloader
		 * tool cannot mistake it for the bootloader. A request for the
		 * bootloader resets into it. */
		if (plen == 4 && memcmp(payload, "BOOT", 4) == 0) {
			l->ops->reset(true);
		}
		return;

	case CMD_RESET:
		send_reply(l, 1);
		l->ops->reset(false);
		return;

	case CMD_INFO:
		handle_info(l, &w);
		break;

	case CMD_DESCRIBE:
		if (plen != 1) {
			send_error(l, cmd, LINK_ERR_LENGTH);
			return;
		}
		if (payload[0] >= entity_count(l)) {
			send_error(l, cmd, LINK_ERR_NO_ENTITY);
			return;
		}
		put_u8(&w, payload[0]);
		put_descriptor(&w, l, payload[0]);
		break;

	case CMD_POLL0:
	case CMD_POLL1:
		if (plen != 0) {
			send_error(l, cmd, LINK_ERR_LENGTH);
			return;
		}
		handle_poll(l, &w, cmd - CMD_POLL0);
		break;

	case CMD_GET_ALL:
		if (plen != 1) {
			send_error(l, cmd, LINK_ERR_LENGTH);
			return;
		}
		handle_get_all(l, &w, payload[0]);
		break;

	case CMD_SET:
		if (plen != 5) {
			send_error(l, cmd, LINK_ERR_LENGTH);
			return;
		}
		if (payload[0] >= entity_count(l)) {
			send_error(l, cmd, LINK_ERR_NO_ENTITY);
			return;
		}
		memset(&e, 0, sizeof(e));
		l->ops->describe(payload[0], &e);
		if (!(e.flags & LINK_FLAG_WRITABLE)) {
			send_error(l, cmd, LINK_ERR_READ_ONLY);
			return;
		}
		put_u8(&w, payload[0]);
		put_u32(&w, l->ops->set(payload[0], get_i32(payload + 1)));
		break;

	default:
		send_error(l, cmd, LINK_ERR_PROTOCOL);
		return;
	}

	if (w.overflow) {
		/* A descriptor too large for LINK_MAX_PAYLOAD. */
		send_error(l, cmd, LINK_ERR_UNKNOWN);
		return;
	}
	send_reply(l, w.p - l->reply);
}

void link_receive(struct link *l, const uint8_t *data, unsigned len)
{
	while (len--) {
		uint8_t d = *data++;

		/* A frame starts with an optional preamble byte. */
		if (!l->in_frame && d == PREAMBLE) {
			l->in_frame = true;
			continue;
		}
		l->in_frame = d != 0x00;

		int n = cobs_unstuff(&l->cobs, d);
		if (d == 0x00 && n > 0) {
			if (n > (int)sizeof(l->rx)) {
				n = sizeof(l->rx);
			}
			handle_frame(l, n);
		}
	}
}
