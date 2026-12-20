"""Gateway for the entity link protocol (doc/link-protocol.md): mirrors the
entities of a device on a UART as ESPHome entities."""

import esphome.codegen as cg
from esphome.components import uart

# Imported under another name: the binary_sensor platform of this component
# would shadow it.
import esphome.components.binary_sensor as esphome_binary_sensor
import esphome.config_validation as cv
from esphome.const import (
    CONF_ID,
    CONF_STATUS,
    DEVICE_CLASS_CONNECTIVITY,
    ENTITY_CATEGORY_DIAGNOSTIC,
)

DEPENDENCIES = ["uart"]
AUTO_LOAD = ["binary_sensor"]
MULTI_CONF = True

CONF_ENTITY_LINK_ID = "entity_link_id"
CONF_KEY = "key"
CONF_POLL_INTERVAL = "poll_interval"
CONF_REPLY_TIMEOUT = "reply_timeout"

entity_link_ns = cg.esphome_ns.namespace("entity_link")
EntityLink = entity_link_ns.class_("EntityLink", cg.Component, uart.UARTDevice)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(EntityLink),
            cv.Optional(
                CONF_POLL_INTERVAL, default="50ms"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(
                CONF_REPLY_TIMEOUT, default="250ms"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_STATUS): esphome_binary_sensor.binary_sensor_schema(
                device_class=DEVICE_CLASS_CONNECTIVITY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(uart.UART_DEVICE_SCHEMA)
)

FINAL_VALIDATE_SCHEMA = uart.final_validate_device_schema(
    "entity_link",
    require_tx=True,
    require_rx=True,
    data_bits=8,
    parity="NONE",
    stop_bits=1,
)

# Common options of the entities mirroring a device entity.
ENTITY_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_ENTITY_LINK_ID): cv.use_id(EntityLink),
        cv.Required(CONF_KEY): cv.string_strict,
    }
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    cg.add(var.set_poll_interval(config[CONF_POLL_INTERVAL]))
    cg.add(var.set_reply_timeout(config[CONF_REPLY_TIMEOUT]))
    if CONF_STATUS in config:
        status = await esphome_binary_sensor.new_binary_sensor(config[CONF_STATUS])
        cg.add(var.set_status_sensor(status))


async def register_entity(var, config):
    hub = await cg.get_variable(config[CONF_ENTITY_LINK_ID])
    cg.add(var.set_key(config[CONF_KEY]))
    cg.add(hub.register_entity(var))
