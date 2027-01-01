/* Host simulator of a link device, for testing gateway implementations
 * (tools/link.py, the ESPHome component) without hardware. It runs the real
 * device library from src/link on a pseudo-terminal with a few fake
 * entities, and prints the terminal's path.
 *
 *   cc -I../src/link -o link_sim link_sim.c ../src/link/{link,cobs,crc16_modbus}.c
 *   ./link_sim [--drop N]   (drop every Nth reply, to test retries)
 */

#define _DEFAULT_SOURCE
#define _XOPEN_SOURCE 600
#include "link.h"
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static const char *const state_options[] = { "A", "B", "C" };
static const char *const mode_options[] = { "Off", "Normal", "Boost" };

static const struct link_entity entities[] = {
	{ .id = "temperature", .unit = "°C", .type = LINK_TYPE_INT, .decimals = 1,
	  .min = -1000, .max = 2000, .step = 1 },
	{ .id = "state", .unit = "", .type = LINK_TYPE_ENUM, .min = 0, .max = 2,
	  .step = 1, .options = state_options, .option_count = 3 },
	{ .id = "charge_enable", .unit = "", .type = LINK_TYPE_BOOL,
	  .flags = LINK_FLAG_WRITABLE | LINK_FLAG_PERSISTENT, .min = 0, .max = 1,
	  .step = 1 },
	{ .id = "current_limit", .unit = "A", .type = LINK_TYPE_INT,
	  .flags = LINK_FLAG_WRITABLE, .decimals = 1, .min = 60, .max = 250,
	  .step = 1 },
	{ .id = "clear_error", .unit = "", .type = LINK_TYPE_ACTION,
	  .flags = LINK_FLAG_WRITABLE },
	{ .id = "mode", .unit = "", .type = LINK_TYPE_ENUM,
	  .flags = LINK_FLAG_WRITABLE, .min = 0, .max = 2, .step = 1,
	  .options = mode_options, .option_count = 3 },
};
#define COUNT (sizeof(entities) / sizeof(entities[0]))

static int32_t values[COUNT] = { 215, 0, 0, 60, 0, 1 };
static int fd;
static unsigned drop_every;
static unsigned replies;
static struct link dev;

static void describe(unsigned index, struct link_entity *e)
{
	*e = entities[index];
}

static int32_t get(unsigned index)
{
	return values[index];
}

static int32_t set(unsigned index, int32_t value)
{
	const struct link_entity *e = &entities[index];
	if (e->type == LINK_TYPE_ACTION) {
		printf("action %s\n", e->id);
		return 0;
	}
	if (value < e->min) {
		value = e->min;
	}
	if (value > e->max) {
		value = e->max;
	}
	if (value != values[index]) {
		values[index] = value;
		link_mark_changed(&dev, index);
	}
	printf("set %s = %d\n", e->id, value);
	return value;
}

static void send_frame(const uint8_t *frame, unsigned len)
{
	if (drop_every && ++replies % drop_every == 0) {
		printf("(dropped a reply)\n");
		return;
	}
	if (write(fd, frame, len) != (ssize_t)len) {
		perror("write");
	}
}

static void reset(bool bootloader)
{
	printf("reset%s requested\n", bootloader ? " to bootloader" : "");
}

static const struct link_ops ops = {
	.entity_count = COUNT,
	.version = "link_sim",
	.describe = describe,
	.get = get,
	.set = set,
	.send = send_frame,
	.reset = reset,
};

int main(int argc, char **argv)
{
	if (argc == 3 && strcmp(argv[1], "--drop") == 0) {
		drop_every = atoi(argv[2]);
	}

	fd = posix_openpt(O_RDWR | O_NOCTTY);
	if (fd < 0 || grantpt(fd) < 0 || unlockpt(fd) < 0) {
		perror("pty");
		return 1;
	}
	struct termios t;
	tcgetattr(fd, &t);
	cfmakeraw(&t);
	tcsetattr(fd, TCSANOW, &t);
	printf("%s\n", ptsname(fd));
	fflush(stdout);

	link_init(&dev, &ops);

	time_t last = time(NULL);
	for (;;) {
		struct pollfd p = { .fd = fd, .events = POLLIN };
		if (poll(&p, 1, 100) > 0) {
			uint8_t buf[256];
			ssize_t n = read(fd, buf, sizeof(buf));
			if (n > 0) {
				link_receive(&dev, buf, n);
			}
		}
		/* A changing measurement and a cycling state. */
		if (time(NULL) != last) {
			last = time(NULL);
			values[0] += (last % 2) ? 3 : -2;
			link_mark_changed(&dev, 0);
			if (last % 5 == 0) {
				values[1] = (values[1] + 1) % 3;
				link_mark_changed(&dev, 1);
			}
		}
		fflush(stdout);
	}
}
