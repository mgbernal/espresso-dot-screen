// Bus I2S en dúplex para el ES8311 de la Waveshare ESP32-P4-WIFI6-Touch-LCD-4B: altavoz y micrófono a la vez.
//
// El i2s_audio de ESPHome no deja usar el speaker y el microphone a la vez en el mismo bus (cada uno toma un
// cerrojo del bus mientras funciona), y el altavoz de este firmware no suelta nunca el bus para evitar el «pop».
// Aquí se abre un solo puerto I2S con los dos canales (tx y rx) que comparten MCLK, BCLK y LRCK, y se dejan
// encendidos para siempre:
//   - una tarea saca lo que haya en el buffer del altavoz y lo escribe en tx (sin datos, el DMA manda ceros);
//   - otra lee el micro sin parar, se lo pasa al Oído (resumen por segundo) y, si alguien lo pidió, al Microphone
//     de ESPHome (voice_assistant, micro_wake_word...).
// Formato fijo: 16 bits, mono, sample_rate del YAML (16 kHz), MCLK = 256 x fs como espera el ES8311.
#pragma once

#ifdef USE_ESP32

#include <atomic>
#include <memory>

#include <driver/i2s_std.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "esphome/components/microphone/microphone.h"
#include "esphome/components/ring_buffer/ring_buffer.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/speaker/speaker.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"

#include "oido.h"

namespace esphome::duplex_i2s {

class DuplexI2S;

class DuplexSpeaker : public speaker::Speaker, public Parented<DuplexI2S> {
 public:
  using speaker::Speaker::play;
  size_t play(const uint8_t *data, size_t length) override { return this->play(data, length, 0); }
  size_t play(const uint8_t *data, size_t length, TickType_t ticks_to_wait) override;
  void start() override;
  void stop() override;    // corta en seco: vacía lo pendiente
  void finish() override;  // deja sonar lo pendiente
  bool has_buffered_data() const override;
};

class DuplexMicrophone : public microphone::Microphone, public Parented<DuplexI2S> {
 public:
  void start() override { this->state_ = microphone::STATE_RUNNING; }
  void stop() override { this->state_ = microphone::STATE_STOPPED; }
  // Desde la tarea de lectura
  void entregar(const std::vector<uint8_t> &datos) { this->data_callbacks_.call(datos); }
};

class DuplexI2S : public Component {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_pines(int mclk, int bclk, int lrclk, int dout, int din) {
    this->mclk_ = mclk;
    this->bclk_ = bclk;
    this->lrclk_ = lrclk;
    this->dout_ = dout;
    this->din_ = din;
  }
  void set_sample_rate(uint32_t fs) { this->fs_ = fs; }
  void set_micro_derecho(bool d) { this->micro_derecho_ = d; }
  void set_buffer_ms(uint32_t ms) { this->buffer_ms_ = ms; }
  void set_microfono(DuplexMicrophone *m) { this->mic_ = m; }
  void set_sensor_nivel(sensor::Sensor *s) { this->s_nivel_ = s; }
  void set_sensor_tono(sensor::Sensor *s) { this->s_tono_ = s; }
  void set_sensor_recorte(sensor::Sensor *s) { this->s_recorte_ = s; }
  void set_sensor_banda(int i, sensor::Sensor *s) { this->s_banda_[i] = s; }

  // Último resumen del Oído (copia hecha con cerrojo: se puede llamar desde el loop)
  oido::Oido::Resumen ultimo_resumen();

  // Para DuplexSpeaker
  size_t escribir(const uint8_t *data, size_t len, TickType_t ticks);
  void vaciar();
  size_t pendiente() const;

 protected:
  static void tarea_altavoz_(void *arg);
  static void tarea_micro_(void *arg);

  int mclk_{-1}, bclk_{-1}, lrclk_{-1}, dout_{-1}, din_{-1};
  uint32_t fs_{16000};
  uint32_t buffer_ms_{2000};
  bool micro_derecho_{false};
  i2s_chan_handle_t tx_{nullptr}, rx_{nullptr};
  std::unique_ptr<ring_buffer::RingBuffer> rb_;
  DuplexMicrophone *mic_{nullptr};

  std::unique_ptr<oido::Oido> oido_;  // grande (~9 KB): en memoria dinámica, no en la pila
  SemaphoreHandle_t cerrojo_{nullptr};
  oido::Oido::Resumen resumen_;
  uint32_t publicado_{0};

  sensor::Sensor *s_nivel_{nullptr}, *s_tono_{nullptr}, *s_recorte_{nullptr};
  sensor::Sensor *s_banda_[oido::Oido::BANDAS]{};
};

}  // namespace esphome::duplex_i2s

#endif  // USE_ESP32
