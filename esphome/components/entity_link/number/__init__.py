from esphome.components import number
import esphome.config_validation as cv
from esphome.const import CONF_MAX_VALUE, CONF_MIN_VALUE, CONF_STEP

from .. import ENTITY_SCHEMA, entity_link_ns, register_entity

DEPENDENCIES = ["entity_link"]

EntityLinkNumber = entity_link_ns.class_("EntityLinkNumber", number.Number)

# The range shown in Home Assistant. The device clamps writes to its own
# range in any case.
CONFIG_SCHEMA = (
    number.number_schema(EntityLinkNumber)
    .extend(ENTITY_SCHEMA)
    .extend(
        {
            cv.Required(CONF_MIN_VALUE): cv.float_,
            cv.Required(CONF_MAX_VALUE): cv.float_,
            cv.Optional(CONF_STEP, default=1): cv.positive_float,
        }
    )
)


async def to_code(config):
    var = await number.new_number(
        config,
        min_value=config[CONF_MIN_VALUE],
        max_value=config[CONF_MAX_VALUE],
        step=config[CONF_STEP],
    )
    await register_entity(var, config)
