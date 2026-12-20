#include "duplex_i2s.h"

#ifdef USE_ESP32

#include <esp_heap_caps.h>

#include "esphome/core/log.h"

namespace esphome::duplex_i2s {

static const char *const TAG = "duplex_i2s";
static constexpr size_t TROZO_TX = 1024;  // bytes por escritura: 512 muestras, 32 ms
static constexpr size_t TROZO_RX = 512;   // bytes por lectura: 256 muestras, 16 ms

// --- Altavoz ---

size_t DuplexSpeaker::play(const uint8_t *data, size_t length, TickType_t ticks_to_wait) {
  if (this->state_ != speaker::STATE_RUNNING)
    this->start();
  return this->parent_->escribir(data, length, ticks_to_wait);
}

void DuplexSpeaker::start() { this->state_ = speaker::STATE_RUNNING; }

void DuplexSpeaker::stop() {
  this->parent_->vaciar();
  this->state_ = speaker::STATE_STOPPED;
}

void DuplexSpeaker::finish() { this->state_ = speaker::STATE_STOPPED; }

bool DuplexSpeaker::has_buffered_data() const { return this->parent_->pendiente() > 0; }

size_t DuplexI2S::escribir(const uint8_t *data, size_t len, TickType_t ticks) {
  if (!this->rb_)
    return 0;
  len &= ~size_t(1);  // solo muestras enteras: así el buffer siempre guarda un número par de bytes
  size_t libre = this->rb_->free() & ~size_t(1);
  if (len > libre && ticks == 0)
    len = libre;
  return this->rb_->write_without_replacement(data, len, ticks, true) & ~size_t(1);
}

void DuplexI2S::vaciar() {
  if (this->rb_)
    this->rb_->reset();
}

size_t DuplexI2S::pendiente() const { return this->rb_ ? this->rb_->available() : 0; }

// --- Bus ---

void DuplexI2S::setup() {
  this->cerrojo_ = xSemaphoreCreateMutex();
  this->oido_ = std::make_unique<oido::Oido>(static_cast<float>(this->fs_));
  this->rb_ = ring_buffer::RingBuffer::create(this->fs_ * 2 * this->buffer_ms_ / 1000);
  if (!this->rb_ || this->oido_ == nullptr || this->cerrojo_ == nullptr) {
    ESP_LOGE(TAG, "Sin memoria para el buffer de audio");
    this->mark_failed();
    return;
  }

  i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  chan.dma_desc_num = 4;
  chan.dma_frame_num = 256;
  chan.auto_clear = true;  // sin datos que escribir, el DMA manda silencio: el ES8311 nunca ve el bus parado
  esp_err_t err = i2s_new_channel(&chan, &this->tx_, &this->rx_);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "i2s_new_channel: %s", esp_err_to_name(err));
    this->mark_failed();
    return;
  }

  i2s_std_config_t cfg = {
      .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(this->fs_),
      .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
      .gpio_cfg =
          {
              .mclk = static_cast<gpio_num_t>(this->mclk_),
              .bclk = static_cast<gpio_num_t>(this->bclk_),
              .ws = static_cast<gpio_num_t>(this->lrclk_),
              .dout = static_cast<gpio_num_t>(this->dout_),
              .din = static_cast<gpio_num_t>(this->din_),
              .invert_flags = {.mclk_inv = false, .bclk_inv = false, .ws_inv = false},
          },
  };
  cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;

  cfg.slot_cfg.slot_mask = I2S_STD_SLOT_BOTH;  // la misma muestra en los dos lados, como `channel: mono`
  err = i2s_channel_init_std_mode(this->tx_, &cfg);
  if (err == ESP_OK) {
    cfg.slot_cfg.slot_mask = this->micro_derecho_ ? I2S_STD_SLOT_RIGHT : I2S_STD_SLOT_LEFT;
    err = i2s_channel_init_std_mode(this->rx_, &cfg);
  }
  if (err == ESP_OK)
    err = i2s_channel_enable(this->tx_);
  if (err == ESP_OK)
    err = i2s_channel_enable(this->rx_);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Configurando el I2S: %s", esp_err_to_name(err));
    this->mark_failed();
    return;
  }

  // Prioridades por encima del loop de ESPHome (1) para que no haya cortes al dibujar la pantalla
  if (xTaskCreate(tarea_altavoz_, "dplx_tx", 3072, this, 19, nullptr) != pdPASS ||
      xTaskCreate(tarea_micro_, "dplx_rx", 4096, this, 18, nullptr) != pdPASS) {
    ESP_LOGE(TAG, "No se pudieron crear las tareas de audio");
    this->mark_failed();
  }
}

void DuplexI2S::tarea_altavoz_(void *arg) {
  auto *self = static_cast<DuplexI2S *>(arg);
  auto *buf = static_cast<uint8_t *>(heap_caps_malloc(TROZO_TX, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  for (;;) {
    size_t n = self->rb_->read(buf, TROZO_TX, pdMS_TO_TICKS(20));
    if (n == 0)
      continue;
    size_t escritos = 0;
    i2s_channel_write(self->tx_, buf, n, &escritos, portMAX_DELAY);
  }
}

void DuplexI2S::tarea_micro_(void *arg) {
  auto *self = static_cast<DuplexI2S *>(arg);
  std::vector<uint8_t> datos(TROZO_RX);
  for (;;) {
    size_t leidos = 0;
    if (i2s_channel_read(self->rx_, datos.data(), TROZO_RX, &leidos, pdMS_TO_TICKS(200)) != ESP_OK || leidos == 0)
      continue;
    if (self->oido_->alimentar(reinterpret_cast<const int16_t *>(datos.data()), leidos / 2)) {
      xSemaphoreTake(self->cerrojo_, portMAX_DELAY);
      self->resumen_ = self->oido_->resumen();
      xSemaphoreGive(self->cerrojo_);
    }
    if (self->mic_ != nullptr && self->mic_->is_running()) {
      datos.resize(leidos);
      self->mic_->entregar(datos);
      datos.resize(TROZO_RX);
    }
  }
}

oido::Oido::Resumen DuplexI2S::ultimo_resumen() {
  oido::Oido::Resumen r;
  if (this->cerrojo_ == nullptr)
    return r;
  xSemaphoreTake(this->cerrojo_, portMAX_DELAY);
  r = this->resumen_;
  xSemaphoreGive(this->cerrojo_);
  return r;
}

void DuplexI2S::loop() {
  const oido::Oido::Resumen r = this->ultimo_resumen();
  if (r.numero == this->publicado_)
    return;
  this->publicado_ = r.numero;
  if (this->s_nivel_ != nullptr)
    this->s_nivel_->publish_state(r.nivel);
  if (this->s_tono_ != nullptr)
    this->s_tono_->publish_state(r.tono);
  if (this->s_recorte_ != nullptr)
    this->s_recorte_->publish_state(r.recorte);
  for (int i = 0; i < oido::Oido::BANDAS; i++)
    if (this->s_banda_[i] != nullptr)
      this->s_banda_[i]->publish_state(r.bandas[i]);
}

void DuplexI2S::dump_config() {
  ESP_LOGCONFIG(TAG,
                "Duplex I2S:\n"
                "  MCLK %d  BCLK %d  LRCK %d  DOUT %d  DIN %d\n"
                "  %u Hz, 16 bits, mono; micro en el lado %s; buffer del altavoz %u ms",
                this->mclk_, this->bclk_, this->lrclk_, this->dout_, this->din_, (unsigned) this->fs_,
                this->micro_derecho_ ? "derecho" : "izquierdo", (unsigned) this->buffer_ms_);
}

}  // namespace esphome::duplex_i2s

#endif  // USE_ESP32
