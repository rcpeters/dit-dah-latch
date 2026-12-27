import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.const import CONF_ID

CODEOWNERS = ["@ditdah-latch"]
DEPENDENCIES = ["esp32"]

CONF_BUTTON_PIN = "button_pin"
CONF_LOCK_PIN = "lock_pin"
CONF_BUZZER_PIN = "buzzer_pin"
CONF_LED_PIN = "led_pin"
CONF_DEFAULT_UNLOCK_SECONDS = "default_unlock_seconds"

morse_lock_ns = cg.esphome_ns.namespace("morse_lock")
MorseLockComponent = morse_lock_ns.class_("MorseLockComponent", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(MorseLockComponent),
        cv.Optional(CONF_BUTTON_PIN, default="GPIO0"): pins.internal_gpio_input_pin_schema,
        cv.Optional(CONF_LOCK_PIN, default="GPIO1"): pins.internal_gpio_output_pin_schema,
        cv.Optional(CONF_BUZZER_PIN, default="GPIO2"): pins.internal_gpio_output_pin_schema,
        cv.Optional(CONF_LED_PIN, default="GPIO21"): pins.internal_gpio_output_pin_schema,
        cv.Optional(CONF_DEFAULT_UNLOCK_SECONDS, default=4): cv.int_range(min=2, max=10),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_variable(config[CONF_ID])
    await cg.register_component(var, config)

    btn = await cg.gpio_pin_expression(config[CONF_BUTTON_PIN])
    lock = await cg.gpio_pin_expression(config[CONF_LOCK_PIN])
    buzzer = await cg.gpio_pin_expression(config[CONF_BUZZER_PIN])
    led = await cg.gpio_pin_expression(config[CONF_LED_PIN])

    cg.add(var.set_button_pin(btn))
    cg.add(var.set_lock_pin(lock))
    cg.add(var.set_buzzer_pin(buzzer))
    cg.add(var.set_led_pin(led))
    cg.add(var.set_default_unlock_seconds(config[CONF_DEFAULT_UNLOCK_SECONDS]))
    cg.add_build_flag("-std=gnu++17")
    cg.add_build_flag("-I../../../../core/morse_core/include")
