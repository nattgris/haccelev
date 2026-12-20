# Entity link protocol

A serial protocol that lets a gateway mirror the entities of a device: the
measurements, states and settings that the device would otherwise only show
on its own display. In this project the device is the charger's STM32 and
the gateway is an ESP32 running ESPHome, which exposes the entities to Home
Assistant. The protocol is meant to be reusable in other projects.

The device owns every entity and is the only place where values are
checked and applied. The gateway mirrors them: it reads changes, and
requests writes, which the device confirms with the value actually in use.
That keeps the gateway, the device's own display and the values in use in
sync whichever side made a change.

The frame format and request/reply envelope are those of the Unjo serial
bootloader protocol (`ser_boot`, Apache 2.0). A bootloader using that
protocol can share the same link, and `ser_boot` can be used on it.

Implementations:

- Device: `src/link/` (portable C, no hardware dependencies).
- Gateway: `tools/link.py` (Python, bench tool and reference), and the
  ESPHome component in `esphome/components/entity_link/`.
- `tools/link_sim.c` runs the device library on a pseudo-terminal, for
  testing gateways without hardware.

## Physical layer

UART, 8 data bits, no parity, 1 stop bit. The baud rate is chosen per
device; this charger uses 115200 baud on USART2 (the WiFi module port).

## Frames

```
0x55 | COBS(payload | CRC) | 0x00
```

- **Preamble:** `0x55`, sent before every frame. A receiver skips one
  `0x55` at the start of a frame. Senders must always send it, because a
  receiver cannot tell a missing preamble from a COBS code byte of `0x55`.
  (`ser_boot` calls this protocol version 1; the preamble lets a device
  use automatic baud rate detection.)
- **COBS:** consistent overhead byte stuffing, so that `0x00` only appears
  as the frame delimiter. Receivers also accept COBS/R, where the last code
  byte may double as the last data byte.
- **CRC:** CRC-16/MODBUS (polynomial 0xA001 reflected, initial value
  0xFFFF), over the payload, appended low byte first. A frame is valid if
  the CRC computed over the whole decoded frame, CRC included, is 0.
- **Payload:** a command byte followed by up to 1024 bytes of data. A
  device may accept less; it reports its limit in the INFO reply.

All multi-byte integers are little-endian. Strings are a length byte
followed by that many bytes of UTF-8, without a terminator.

## Requests and replies

The gateway is the master. It sends one request and waits for the reply
before sending the next.

- **Command byte:** 0x00-0x3F.
- **Reply:** the command byte with bit 7 set (`cmd | 0x80`), followed by
  the reply data.
- **Error:** `cmd | 0xC0`, followed by an error code byte.
- **Undecodable request:** a frame that is too short gets error
  `0xFF 0x0C`, and one with a bad CRC gets `0xFF 0x0D`. The gateway resends
  the request on `0x0D`.
- **Startup:** a device sends no error replies until it has received a
  valid frame, since the line may carry noise or another protocol at
  startup.

### Error codes

| Code | Meaning |
|------|---------|
| 0x00-0x0F | As in the bootloader protocol (DFU status codes). The ones used here: |
| 0x0C | Protocol violation: unknown or unexpected command |
| 0x0D | Checksum mismatch: resend |
| 0x0E | Unknown error, for example a reply that does not fit the payload limit |
| 0x10 | No such entity |
| 0x11 | Entity is read-only |
| 0x12 | Bad request length |

### Timing

- A device should reply within 100 ms. A device that renders a display
  from the same loop may occasionally take longer.
- The gateway waits 250 ms for a reply, then resends the request, up to 3
  times. All requests are safe to resend.

## Commands

### Shared with the bootloader protocol

| Cmd | Name | Application behaviour |
|-----|------|-----------------------|
| 0x00 | IDENTIFY | Never answered by the application, so that a bootloader tool cannot mistake it for the bootloader. With the data `"BOOT"`, the device stops what it is doing safely and resets into its bootloader. `ser_boot -w` keeps sending IDENTIFY until the bootloader answers |
| 0x01, 0x02 | DNLOAD0/1 | Reserved, bootloader only |
| 0x03 | RESET | Replies with no data, then resets once it is safe to |
| 0x04, 0x05 | UPLOAD0/1 | Reserved, bootloader only |

### INFO (0x10)

Request: no data.

Reply:

| Size | Field |
|------|-------|
| 1 | Protocol version, 1 |
| 2 | Largest payload the device accepts and sends, command byte excluded |
| 1 | Number of entities |
| 4 | Schema hash: changes whenever any entity descriptor changes |
| rest | Firmware version, text |

### DESCRIBE (0x11)

Request: entity index (1 byte).

Reply: the index, then the descriptor:

| Size | Field |
|------|-------|
| 1 | Type: 0 int, 1 bool, 2 enum, 3 action |
| 1 | Flags: bit 0 writable, bit 1 persistent (survives a power cycle) |
| 1 | Decimals |
| 4 | Minimum (signed) |
| 4 | Maximum (signed) |
| 4 | Step (signed) |
| str | Id, for example `current_limit` |
| str | Unit, for example `A`; empty if none |
| 1 | Number of options (enum only, else 0) |
| str... | Option names, in value order |

Every value is a signed 32-bit integer:

- **int:** the quantity times 10^decimals. With 1 decimal and unit `A`,
  the value 163 means 16.3 A.
- **bool:** 0 or 1.
- **enum:** the index of an option.
- **action:** has no value (reads as 0). Writing any value triggers it.

### POLL0 (0x12) and POLL1 (0x13)

Request: no data.

Reply: one `(index u8, value i32)` pair for every entity that has changed
since the previous poll. If they don't all fit, the rest come with the next
poll.

The gateway alternates POLL0 and POLL1. A poll with the other command than
the previous one acknowledges the previous reply, and gets the changes
since then. A poll with the same command as the previous one means that its
reply was lost: the device sends the same reply again. No change is lost.

After a device starts, every entity counts as changed.

### GET_ALL (0x14)

Request: index of the first entity (1 byte).

Reply: that index, then the value (i32) of each entity from there on, as
many as fit. The gateway requests again from the first missing index until
it has all of them.

### SET (0x15)

Request: entity index (u8), value (i32).

Reply: the index and the value now in use. The device checks and clamps the
value to the entity's range, so the reply may differ from the request. A
write that changes nothing is fine. Errors: no such entity, read-only.

A resent SET writes the same value again, which is harmless. For an action
it triggers the action again, so actions must be safe to repeat (like
clearing an error).

## Gateway behaviour

1. Send INFO until the device answers. Read the descriptors with DESCRIBE
   if there are none yet, or if the schema hash has changed.
2. Read all values with GET_ALL.
3. Poll every 50 ms, applying the reported changes. Read all values again
   every 30 s, in case of a bug.
4. On a write from the user, send SET and apply the value from the reply.
5. If a request is still unanswered after 3 resends, the link is down:
   mark the entities unavailable, and go back to step 1, retrying INFO once
   a second.

## Device behaviour

- Count the link as up while valid requests arrive. A device that depends
  on the gateway, as this charger does for load balancing, falls back to
  safe values when no valid request has arrived for a while (10 s here).
- Apply a SET exactly as a change made on the device's own display.

## This charger

The entities are defined in `src/data.c`. `tools/link.py PORT list` shows
them with their current values.
