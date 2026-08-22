import esphome.codegen as cg
from esphome.components import text_sensor
from esphome.components.network import request_network_default_route_listener
import esphome.config_validation as cv
from esphome.const import ENTITY_CATEGORY_DIAGNOSTIC
from esphome.types import ConfigType

CONF_DEFAULT_INTERFACE = "default_interface"

DEPENDENCIES = ["network"]

network_info_ns = cg.esphome_ns.namespace("network_info")
DefaultInterfaceNetworkInfo = network_info_ns.class_(
    "DefaultInterfaceNetworkInfo", text_sensor.TextSensor, cg.Component
)

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.Optional(CONF_DEFAULT_INTERFACE): text_sensor.text_sensor_schema(
                DefaultInterfaceNetworkInfo,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
        }
    ),
    cv.only_on_esp32,
)


async def to_code(config: ConfigType) -> None:
    if conf := config.get(CONF_DEFAULT_INTERFACE):
        var = await text_sensor.new_text_sensor(conf)
        await cg.register_component(var, conf)
        request_network_default_route_listener()
