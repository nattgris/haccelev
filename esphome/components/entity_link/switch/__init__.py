from esphome.components import switch

from .. import ENTITY_SCHEMA, entity_link_ns, register_entity

DEPENDENCIES = ["entity_link"]

EntityLinkSwitch = entity_link_ns.class_("EntityLinkSwitch", switch.Switch)

CONFIG_SCHEMA = switch.switch_schema(EntityLinkSwitch).extend(ENTITY_SCHEMA)


async def to_code(config):
    var = await switch.new_switch(config)
    await register_entity(var, config)
