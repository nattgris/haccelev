from esphome.components import select
import esphome.config_validation as cv
from esphome.const import CONF_OPTIONS

from .. import ENTITY_SCHEMA, entity_link_ns, register_entity

DEPENDENCIES = ["entity_link"]

EntityLinkSelect = entity_link_ns.class_("EntityLinkSelect", select.Select)

# Options are matched to the device's enum options by name.
CONFIG_SCHEMA = (
    select.select_schema(EntityLinkSelect)
    .extend(ENTITY_SCHEMA)
    .extend(
        {
            cv.Required(CONF_OPTIONS): cv.All(
                cv.ensure_list(cv.string_strict), cv.Length(min=1)
            ),
        }
    )
)


async def to_code(config):
    var = await select.new_select(config, options=config[CONF_OPTIONS])
    await register_entity(var, config)
