# ESPHome gateway

`components/entity_link` is an ESPHome external component for the gateway
side of the entity link protocol (`doc/link-protocol.md`). It mirrors the
entities of a device on a UART as ESPHome entities, and so in Home
Assistant. `accelev.yaml` is a complete configuration for this charger.

## Configuration

```yaml
external_components:
  - source: github://OWNER/accelev@master
    components: [entity_link]

uart:
  id: link_uart
  tx_pin: GPIO17
  rx_pin: GPIO16
  baud_rate: 115200

entity_link:
  uart_id: link_uart
  poll_interval: 50ms    # default
  reply_timeout: 250ms   # default
  status:                # optional binary sensor: link up
    name: Link

number:
  - platform: entity_link
    key: current_limit   # entity id on the device
    name: Current limit
    min_value: 6
    max_value: 25
    step: 0.1
```

Each entity takes `key`, the device's entity id, plus the usual options of
its platform:

| Platform | Device entity type | Notes |
|---|---|---|
| `sensor` | int, bool, enum | Value scaled by the device's decimals |
| `binary_sensor` | bool, int | On when not 0 |
| `text_sensor` | int, bool, enum | Enum option name, or the value with its unit |
| `number` | writable int | `min_value`, `max_value` and `step` are required; the device clamps writes to its own range anyway |
| `switch` | writable bool | |
| `select` | writable enum | `options` are matched to the device's options by name |
| `button` | action | |

Writes are not optimistic: the state is published when the device confirms
the value in use. Mismatched keys and types are logged at startup. While
the link is down, sensors and numbers show unknown and the status sensor
is off.

## Testing without hardware

`tools/link_sim.c` runs the device library on a pseudo-terminal. ESPHome's
`host` platform can run the component against it, with `uart: port:` set to
the terminal's path. (ESPHome 2026.12 only accepts two-component paths such
as `/dev/ttyUSB0` there; a symlink to the terminal works around that.)
