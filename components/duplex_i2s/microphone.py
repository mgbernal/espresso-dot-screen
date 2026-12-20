import esphome.codegen as cg
from esphome.components import audio, microphone
import esphome.config_validation as cv
from esphome.const import CONF_BITS_PER_SAMPLE, CONF_ID, CONF_NUM_CHANNELS, CONF_SAMPLE_RATE

from . import CONF_DUPLEX_I2S_ID, DuplexI2S, ns

DEPENDENCIES = ["duplex_i2s"]

DuplexMicrophone = ns.class_("DuplexMicrophone", microphone.Microphone, cg.Parented.template(DuplexI2S))


def _limites(config):
    config.setdefault(CONF_BITS_PER_SAMPLE, 16)
    config.setdefault(CONF_NUM_CHANNELS, 1)
    config.setdefault(CONF_SAMPLE_RATE, 16000)
    audio.set_stream_limits(
        min_bits_per_sample=16, max_bits_per_sample=16, min_channels=1, max_channels=1,
        min_sample_rate=config[CONF_SAMPLE_RATE], max_sample_rate=config[CONF_SAMPLE_RATE],
    )(config)  # fmt: skip
    return config


CONFIG_SCHEMA = cv.All(
    microphone.MICROPHONE_SCHEMA.extend(
        {
            cv.GenerateID(): cv.declare_id(DuplexMicrophone),
            cv.GenerateID(CONF_DUPLEX_I2S_ID): cv.use_id(DuplexI2S),
        }
    ),
    _limites,
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_parented(var, config[CONF_DUPLEX_I2S_ID])
    await microphone.register_microphone(var, config)
    parent = await cg.get_variable(config[CONF_DUPLEX_I2S_ID])
    cg.add(parent.set_microfono(var))
