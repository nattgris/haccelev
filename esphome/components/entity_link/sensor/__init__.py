import esphome.codegen as cg
from esphome.components import sensor

from .. import ENTITY_SCHEMA, entity_link_ns, register_entity

DEPENDENCIES = ["entity_link"]

EntityLinkSensor = entity_link_ns.class_("EntityLinkSensor", sensor.Sensor)

CONFIG_SCHEMA = sensor.sensor_schema(EntityLinkSensor).extend(ENTITY_SCHEMA)


async def to_code(config):
    var = await sensor.new_sensor(config)
    await register_entity(var, config)
