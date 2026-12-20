from esphome.components import button

from .. import ENTITY_SCHEMA, entity_link_ns, register_entity

DEPENDENCIES = ["entity_link"]

EntityLinkButton = entity_link_ns.class_("EntityLinkButton", button.Button)

CONFIG_SCHEMA = button.button_schema(EntityLinkButton).extend(ENTITY_SCHEMA)


async def to_code(config):
    var = await button.new_button(config)
    await register_entity(var, config)
