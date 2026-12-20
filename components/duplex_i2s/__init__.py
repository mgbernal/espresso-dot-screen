"""Bus I2S en dúplex (altavoz + micrófono a la vez) y «oído» que resume el sonido por segundo.

    duplex_i2s:
      id: bus_audio
      mclk_pin: GPIO13
      bclk_pin: GPIO12
      lrclk_pin: GPIO10
      dout_pin: GPIO9     # al altavoz
      din_pin: GPIO11     # del micro
      oido:
        nivel: {name: ...}
        tono: {name: ...}
        recorte: {name: ...}
        bandas: {b63: {name: ...}, ..., b8k: {name: ...}}
    speaker:
      - platform: duplex_i2s
        id: altavoz
        audio_dac: codec
    microphone:
      - platform: duplex_i2s
        id: micro
"""

from esphome import pins
import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import (
    CONF_ID,
    CONF_SAMPLE_RATE,
    STATE_CLASS_MEASUREMENT,
    UNIT_DECIBEL,
    UNIT_HERTZ,
)

DEPENDENCIES = ["esp32"]
AUTO_LOAD = ["sensor", "speaker", "microphone", "ring_buffer", "audio"]

ns = cg.esphome_ns.namespace("duplex_i2s")
DuplexI2S = ns.class_("DuplexI2S", cg.Component)

CONF_DUPLEX_I2S_ID = "duplex_i2s_id"
BANDAS = ["b63", "b125", "b250", "b500", "b1k", "b2k", "b4k", "b8k"]  # mismo orden que Oido::CENTROS

_DB = sensor.sensor_schema(
    unit_of_measurement="dBFS",
    accuracy_decimals=1,
    state_class=STATE_CLASS_MEASUREMENT,
    icon="mdi:waveform",
)

OIDO_SCHEMA = cv.Schema(
    {
        cv.Optional("nivel"): _DB,
        cv.Optional("tono"): sensor.sensor_schema(
            unit_of_measurement=UNIT_HERTZ,
            accuracy_decimals=0,
            state_class=STATE_CLASS_MEASUREMENT,
            icon="mdi:sine-wave",
        ),
        cv.Optional("recorte"): sensor.sensor_schema(
            accuracy_decimals=0,
            state_class=STATE_CLASS_MEASUREMENT,
            icon="mdi:alert-octagon-outline",
        ),
        cv.Optional("bandas"): cv.Schema({cv.Optional(b): _DB for b in BANDAS}),
    }
)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(DuplexI2S),
        cv.Required("mclk_pin"): pins.internal_gpio_output_pin_number,
        cv.Required("bclk_pin"): pins.internal_gpio_output_pin_number,
        cv.Required("lrclk_pin"): pins.internal_gpio_output_pin_number,
        cv.Required("dout_pin"): pins.internal_gpio_output_pin_number,
        cv.Required("din_pin"): pins.internal_gpio_input_pin_number,
        cv.Optional(CONF_SAMPLE_RATE, default=16000): cv.int_range(8000, 48000),
        cv.Optional("canal_micro", default="izquierdo"): cv.one_of("izquierdo", "derecho", lower=True),
        cv.Optional("buffer_altavoz", default="2s"): cv.All(
            cv.positive_time_period_milliseconds, cv.Range(min=cv.TimePeriod(milliseconds=100))
        ),
        cv.Optional("oido", default={}): OIDO_SCHEMA,
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(
        var.set_pines(
            config["mclk_pin"], config["bclk_pin"], config["lrclk_pin"], config["dout_pin"], config["din_pin"]
        )
    )
    cg.add(var.set_sample_rate(config[CONF_SAMPLE_RATE]))
    cg.add(var.set_micro_derecho(config["canal_micro"] == "derecho"))
    cg.add(var.set_buffer_ms(config["buffer_altavoz"].total_milliseconds))
    oido = config["oido"]
    for clave, setter in (("nivel", "set_sensor_nivel"), ("tono", "set_sensor_tono"), ("recorte", "set_sensor_recorte")):
        if clave in oido:
            s = await sensor.new_sensor(oido[clave])
            cg.add(getattr(var, setter)(s))
    for i, b in enumerate(BANDAS):
        if b in oido.get("bandas", {}):
            s = await sensor.new_sensor(oido["bandas"][b])
            cg.add(var.set_sensor_banda(i, s))
