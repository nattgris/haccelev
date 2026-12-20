#!/usr/bin/env python3
"""Gateway side of the entity link protocol (doc/link-protocol.md).

A bench tool and reference implementation: talks to a device over a serial
port, lists its entities, monitors changes and writes values.

    link.py /dev/ttyUSB0 info
    link.py /dev/ttyUSB0 list
    link.py /dev/ttyUSB0 monitor
    link.py /dev/ttyUSB0 set current_limit 16.5
    link.py /dev/ttyUSB0 set charge_enable on
    link.py /dev/ttyUSB0 press clear_error
    link.py /dev/ttyUSB0 boot

Requires pyserial.
"""

import argparse
import struct
import sys
import time

import serial

PREAMBLE = 0x55
FLAG_REPLY = 0x80
FLAG_ERROR = 0x40

CMD_IDENTIFY = 0x00
CMD_RESET = 0x03
CMD_INFO = 0x10
CMD_DESCRIBE = 0x11
CMD_POLL0 = 0x12
CMD_POLL1 = 0x13
CMD_GET_ALL = 0x14
CMD_SET = 0x15

TYPE_INT, TYPE_BOOL, TYPE_ENUM, TYPE_ACTION = range(4)
TYPE_NAMES = ["int", "bool", "enum", "action"]
FLAG_WRITABLE = 0x01
FLAG_PERSISTENT = 0x02

ERRORS = {
    0x0C: "protocol violation",
    0x0D: "checksum mismatch",
    0x0E: "unknown error",
    0x10: "no such entity",
    0x11: "read-only entity",
    0x12: "bad length",
}

REPLY_TIMEOUT = 0.25
RETRIES = 3


def crc16_modbus(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def cobs_encode(data):
    out = bytearray([0])
    code_pos = 0
    code = 1
    for b in data:
        if b == 0:
            out[code_pos] = code
            code_pos = len(out)
            out.append(0)
            code = 1
        else:
            out.append(b)
            code += 1
            if code == 0xFF:
                out[code_pos] = code
                code_pos = len(out)
                out.append(0)
                code = 1
    out[code_pos] = code
    return bytes(out)


def cobs_decode(data):
    out = bytearray()
    i = 0
    while i < len(data):
        code = data[i]
        if code == 0:
            raise ValueError("zero in COBS data")
        block = data[i + 1:i + code]
        out += block
        i += code
        if code < 0xFF and i < len(data):
            out.append(0)
        if len(block) < code - 1:
            # COBS/R: the code byte doubles as the last data byte.
            out.append(code)
    return bytes(out)


class LinkError(Exception):
    pass


class Timeout(LinkError):
    pass


class Entity:
    def __init__(self, index, payload):
        (self.type, self.flags, self.decimals, self.min, self.max,
         self.step) = struct.unpack_from("<BBBiii", payload)
        pos = 15
        self.id, pos = _get_str(payload, pos)
        self.unit, pos = _get_str(payload, pos)
        count = payload[pos]
        pos += 1
        self.options = []
        for _ in range(count):
            option, pos = _get_str(payload, pos)
            self.options.append(option)
        self.index = index

    @property
    def writable(self):
        return bool(self.flags & FLAG_WRITABLE)

    def format(self, raw):
        if raw is None:
            return "?"
        if self.type == TYPE_INT:
            if self.decimals:
                text = f"{raw / 10 ** self.decimals:.{self.decimals}f}"
            else:
                text = str(raw)
            return f"{text} {self.unit}".strip()
        if self.type == TYPE_BOOL:
            return "on" if raw else "off"
        if self.type == TYPE_ENUM:
            return self.options[raw] if 0 <= raw < len(self.options) else f"?{raw}"
        return ""

    def parse(self, text):
        if self.type == TYPE_INT:
            return round(float(text) * 10 ** self.decimals)
        if self.type == TYPE_BOOL:
            return 1 if text.lower() in ("1", "on", "true", "yes") else 0
        if self.type == TYPE_ENUM:
            if text in self.options:
                return self.options.index(text)
            return int(text)
        return 1


def _get_str(payload, pos):
    n = payload[pos]
    return payload[pos + 1:pos + 1 + n].decode(), pos + 1 + n


class Link:
    def __init__(self, port, baudrate=115200, verbose=False):
        self.ser = serial.Serial(port, baudrate, timeout=0.01)
        self.verbose = verbose
        self.poll_toggle = 0
        self.entities = []
        self.info = None

    def _send(self, payload):
        frame = payload + struct.pack("<H", crc16_modbus(payload))
        data = bytes([PREAMBLE]) + cobs_encode(frame) + b"\0"
        if self.verbose:
            print("tx", data.hex(" "), file=sys.stderr)
        self.ser.reset_input_buffer()
        self.ser.write(data)

    def _receive(self, timeout):
        deadline = time.monotonic() + timeout
        buf = bytearray()
        while time.monotonic() < deadline:
            chunk = self.ser.read(256)
            for b in chunk:
                if b == 0:
                    if buf:
                        if self.verbose:
                            print("rx", buf.hex(" "), file=sys.stderr)
                        return bytes(buf)
                elif not buf and b == PREAMBLE:
                    continue
                else:
                    buf.append(b)
        raise Timeout("no reply")

    def request(self, cmd, payload=b"", retries=RETRIES, timeout=REPLY_TIMEOUT):
        """Send a request and return the reply payload, retrying lost
        replies and checksum errors."""
        last = None
        for _ in range(retries + 1):
            self._send(bytes([cmd]) + payload)
            try:
                frame = cobs_decode(self._receive(timeout))
            except (Timeout, ValueError) as e:
                last = e
                continue
            if len(frame) < 3 or crc16_modbus(frame) != 0:
                last = LinkError("bad reply checksum")
                continue
            reply, data = frame[0], frame[1:-2]
            if reply & FLAG_ERROR:
                code = data[0] if data else 0
                if code == 0x0D:
                    last = LinkError("device reported checksum mismatch")
                    continue
                raise LinkError(f"error 0x{code:02x}: {ERRORS.get(code, 'unknown')}")
            if reply != cmd | FLAG_REPLY:
                last = LinkError(f"unexpected reply 0x{reply:02x}")
                continue
            return data
        raise last

    def get_info(self):
        data = self.request(CMD_INFO)
        version, max_payload, count, schema = struct.unpack_from("<BHBI", data)
        self.info = {
            "protocol": version,
            "max_payload": max_payload,
            "entities": count,
            "schema": schema,
            "firmware": data[8:].decode(errors="replace"),
        }
        return self.info

    def describe_all(self):
        if self.info is None:
            self.get_info()
        self.entities = []
        for i in range(self.info["entities"]):
            data = self.request(CMD_DESCRIBE, bytes([i]))
            self.entities.append(Entity(data[0], data[1:]))
        return self.entities

    def get_all(self):
        values = {}
        start = 0
        while start < len(self.entities):
            data = self.request(CMD_GET_ALL, bytes([start]))
            n = (len(data) - 1) // 4
            if n == 0:
                break
            for k, (v,) in enumerate(struct.iter_unpack("<i", data[1:1 + 4 * n])):
                values[data[0] + k] = v
            start = data[0] + n
        return values

    def poll(self):
        cmd = CMD_POLL1 if self.poll_toggle else CMD_POLL0
        data = self.request(cmd)
        self.poll_toggle ^= 1
        return {i: v for i, v in struct.iter_unpack("<Bi", data)}

    def set(self, index, value):
        data = self.request(CMD_SET, struct.pack("<Bi", index, value))
        return struct.unpack_from("<Bi", data)[1]

    def entity(self, key):
        for e in self.entities:
            if e.id == key:
                return e
        raise SystemExit(f"no entity '{key}'")

    def boot(self):
        self._send(bytes([CMD_IDENTIFY]) + b"BOOT")


def cmd_info(link, args):
    for k, v in link.get_info().items():
        print(f"{k:12} {v if k != 'schema' else hex(v)}")


def cmd_list(link, args):
    link.describe_all()
    values = link.get_all()
    for e in link.entities:
        flags = ("w" if e.writable else "-") + ("p" if e.flags & FLAG_PERSISTENT else "-")
        extra = ""
        if e.type == TYPE_INT:
            extra = f"[{e.format(e.min)} .. {e.format(e.max)}]"
        elif e.type == TYPE_ENUM:
            extra = "[" + ", ".join(e.options) + "]"
        value = "" if e.type == TYPE_ACTION else e.format(values.get(e.index))
        print(f"{e.index:3} {e.id:20} {TYPE_NAMES[e.type]:6} {flags} {value:20} {extra}")


def cmd_monitor(link, args):
    link.describe_all()
    values = link.get_all()
    for e in link.entities:
        if e.type != TYPE_ACTION:
            print(f"{e.id:20} {e.format(values.get(e.index))}")
    print("--- monitoring, Ctrl-C to stop")
    last_full = time.monotonic()
    down = False
    while True:
        try:
            changes = link.poll()
            if time.monotonic() - last_full > 30:
                changes.update(link.get_all())
                last_full = time.monotonic()
            if down:
                print("--- link restored")
                changes.update(link.get_all())
            down = False
        except LinkError as e:
            # The request has already been resent 3 times.
            if not down:
                print(f"--- link down ({e})")
            down = True
            time.sleep(1)
            continue
        stamp = time.strftime("%H:%M:%S")
        for i, v in sorted(changes.items()):
            if i < len(link.entities) and values.get(i) != v:
                values[i] = v
                e = link.entities[i]
                print(f"{stamp} {e.id:20} {e.format(v)}")
        time.sleep(0.05)


def cmd_set(link, args):
    link.describe_all()
    e = link.entity(args.id)
    result = link.set(e.index, e.parse(args.value))
    print(f"{e.id} = {e.format(result)}")


def cmd_press(link, args):
    link.describe_all()
    e = link.entity(args.id)
    link.set(e.index, 1)
    print(f"{e.id} pressed")


def cmd_boot(link, args):
    link.boot()
    print("bootloader requested (the application does not reply)")


def cmd_reset(link, args):
    link.request(CMD_RESET)
    print("reset requested")


def main():
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("port")
    p.add_argument("-b", "--baudrate", type=int, default=115200)
    p.add_argument("-v", "--verbose", action="store_true")
    sub = p.add_subparsers(dest="command", required=True)
    sub.add_parser("info").set_defaults(func=cmd_info)
    sub.add_parser("list").set_defaults(func=cmd_list)
    sub.add_parser("monitor").set_defaults(func=cmd_monitor)
    s = sub.add_parser("set")
    s.add_argument("id")
    s.add_argument("value")
    s.set_defaults(func=cmd_set)
    s = sub.add_parser("press")
    s.add_argument("id")
    s.set_defaults(func=cmd_press)
    sub.add_parser("boot").set_defaults(func=cmd_boot)
    sub.add_parser("reset").set_defaults(func=cmd_reset)
    args = p.parse_args()

    link = Link(args.port, args.baudrate, args.verbose)
    try:
        args.func(link, args)
    except KeyboardInterrupt:
        pass
    except LinkError as e:
        raise SystemExit(f"link error: {e}")


if __name__ == "__main__":
    main()
