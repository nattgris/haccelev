from esphome.components import text_sensor

from .. import ENTITY_SCHEMA, entity_link_ns, register_entity

DEPENDENCIES = ["entity_link"]

EntityLinkTextSensor = entity_link_ns.class_(
    "EntityLinkTextSensor", text_sensor.TextSensor
)

CONFIG_SCHEMA = text_sensor.text_sensor_schema(EntityLinkTextSensor).extend(
    ENTITY_SCHEMA
)


async def to_code(config):
    var = await text_sensor.new_text_sensor(config)
    await register_entity(var, config)
