#ifndef LINK_H
#define LINK_H

/* Device side of the entity link protocol, see doc/link-protocol.md.
 * Portable C with no hardware or GUI dependencies: the application feeds in
 * received bytes and provides callbacks for the entities and for sending. */

#include "cobs.h"
#include <stdbool.h>
#include <stdint.h>

#define LINK_PROTOCOL_VERSION 1

/* Largest payload, command byte excluded, sent or accepted by this device.
 * The protocol allows up to 1024. */
#ifndef LINK_MAX_PAYLOAD
#define LINK_MAX_PAYLOAD 256
#endif

#define LINK_MAX_ENTITIES 255

/* Entity types and flags, as sent in DESCRIBE replies. */
enum link_type {
	LINK_TYPE_INT = 0,
	LINK_TYPE_BOOL = 1,
	LINK_TYPE_ENUM = 2,
	LINK_TYPE_ACTION = 3,
};

#define LINK_FLAG_WRITABLE 0x01
#define LINK_FLAG_PERSISTENT 0x02

/* Error codes. 0x0-0xF are shared with the serial bootloader protocol. */
enum link_error {
	LINK_ERR_PROTOCOL = 0x0c,
	LINK_ERR_CHECKSUM = 0x0d,
	LINK_ERR_UNKNOWN = 0x0e,
	LINK_ERR_NO_ENTITY = 0x10,
	LINK_ERR_READ_ONLY = 0x11,
	LINK_ERR_LENGTH = 0x12,
};

struct link_entity {
	const char *id;
	const char *unit;           /* "" if none */
	enum link_type type;
	uint8_t flags;
	uint8_t decimals;
	int32_t min;
	int32_t max;
	int32_t step;
	const char *const *options; /* For LINK_TYPE_ENUM */
	uint8_t option_count;
};

struct link_ops {
	unsigned entity_count;
	/* Firmware version, reported by INFO. */
	const char *version;
	/* Fill in the descriptor of an entity. */
	void (*describe)(unsigned index, struct link_entity *e);
	int32_t (*get)(unsigned index);
	/* Write a writable entity and return the value now in use. */
	int32_t (*set)(unsigned index, int32_t value);
	/* Send a complete frame. */
	void (*send)(const uint8_t *frame, unsigned len);
	/* Reset, into the bootloader if requested, once the reply (if any) has
	 * been sent. */
	void (*reset)(bool bootloader);
};

struct link {
	const struct link_ops *ops;
	uint32_t schema_hash;
	struct cobs_unstuff cobs;
	bool in_frame;
	bool seen_valid;
	uint32_t request_count;
	int poll_toggle;
	unsigned poll_len;
	uint32_t dirty[(LINK_MAX_ENTITIES + 31) / 32];
	/* Command, payload and CRC. */
	uint8_t rx[1 + LINK_MAX_PAYLOAD + 2];
	uint8_t reply[1 + LINK_MAX_PAYLOAD + 2];
	uint8_t poll_reply[LINK_MAX_PAYLOAD];
	/* Preamble, COBS overhead and delimiter. */
	uint8_t tx[1 + 1 + LINK_MAX_PAYLOAD + 3 + (LINK_MAX_PAYLOAD + 3) / 254 + 1 + 1];
};

void link_init(struct link *l, const struct link_ops *ops);

/* Process received bytes. Replies are sent through ops->send(). */
void link_receive(struct link *l, const uint8_t *data, unsigned len);

/* Mark an entity as changed, to be reported by the next poll. */
void link_mark_changed(struct link *l, unsigned index);

/* Number of valid requests received so far, to detect link loss. */
uint32_t link_request_count(const struct link *l);

#endif /* LINK_H */
