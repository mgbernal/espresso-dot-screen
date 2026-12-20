import esphome.codegen as cg
from esphome.components import audio, speaker
import esphome.config_validation as cv
from esphome.const import CONF_BITS_PER_SAMPLE, CONF_ID, CONF_NUM_CHANNELS, CONF_SAMPLE_RATE

from . import CONF_DUPLEX_I2S_ID, DuplexI2S, ns

DEPENDENCIES = ["duplex_i2s"]

DuplexSpeaker = ns.class_("DuplexSpeaker", speaker.Speaker, cg.Parented.template(DuplexI2S))


def _limites(config):
    # Formato fijo del bus: 16 bits, mono, 16 kHz (el sample_rate del duplex_i2s)
    config.setdefault(CONF_BITS_PER_SAMPLE, 16)
    config.setdefault(CONF_NUM_CHANNELS, 1)
    config.setdefault(CONF_SAMPLE_RATE, 16000)
    audio.set_stream_limits(
        min_bits_per_sample=16, max_bits_per_sample=16, min_channels=1, max_channels=1,
        min_sample_rate=config[CONF_SAMPLE_RATE], max_sample_rate=config[CONF_SAMPLE_RATE],
    )(config)  # fmt: skip
    return config


CONFIG_SCHEMA = cv.All(
    speaker.SPEAKER_SCHEMA.extend(
        {
            cv.GenerateID(): cv.declare_id(DuplexSpeaker),
            cv.GenerateID(CONF_DUPLEX_I2S_ID): cv.use_id(DuplexI2S),
        }
    ),
    _limites,
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_parented(var, config[CONF_DUPLEX_I2S_ID])
    await speaker.register_speaker(var, config)
