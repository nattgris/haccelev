from esphome.components import binary_sensor

from .. import ENTITY_SCHEMA, entity_link_ns, register_entity

DEPENDENCIES = ["entity_link"]

EntityLinkBinarySensor = entity_link_ns.class_(
    "EntityLinkBinarySensor", binary_sensor.BinarySensor
)

CONFIG_SCHEMA = binary_sensor.binary_sensor_schema(EntityLinkBinarySensor).extend(
    ENTITY_SCHEMA
)


async def to_code(config):
    var = await binary_sensor.new_binary_sensor(config)
    await register_entity(var, config)
