#include "medidor.h"

#include <esp_heap_caps.h>

#include "esphome/components/lvgl/lvgl_esphome.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::espresso_app {

static const char *const TAG = "dibujo";

void Medidor::iniciar() {
  lv_display_t *d = lv_display_get_default();
  // RENDER_START solo llega si hay algo que dibujar; REFR_READY, al terminar (con el envío al panel incluido).
  lv_display_add_event_cb(
      d,
      [](lv_event_t *e) {
        auto *m = static_cast<Medidor *>(lv_event_get_user_data(e));
        m->t0_ = micros();
        m->dibujando_ = true;
      },
      LV_EVENT_RENDER_START, this);
  lv_display_add_event_cb(
      d,
      [](lv_event_t *e) {
        auto *m = static_cast<Medidor *>(lv_event_get_user_data(e));
        if (!m->dibujando_)
          return;
        m->dibujando_ = false;
        const uint32_t us = micros() - m->t0_;
        m->suma_us_ += us;
        m->n_++;
        if (us > m->max_us_)
          m->max_us_ = us;
        if (us > 33000)
          m->lentos_++;
      },
      LV_EVENT_REFR_READY, this);
}

void Medidor::informar(uint32_t ms, ::espresso::Paso paso) {
  // Al cambiar de pantalla se informa de lo acumulado a nombre de la anterior
  const int antes = this->paso_;
  this->paso_ = (int) paso;
  if (ms - this->ult_ms_ < CADA_MS && antes == this->paso_)
    return;
  this->ult_ms_ = ms;
  if (this->n_ == 0)
    return;
  ESP_LOGI(TAG, "paso %d: %u cuadros, media %.1f ms, max %.1f ms, %u de mas de 33 ms; RAM interna libre %u, bloque %u",
           antes, (unsigned) this->n_, this->suma_us_ / 1000.0f / this->n_, this->max_us_ / 1000.0f,
           (unsigned) this->lentos_, (unsigned) heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           (unsigned) heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  this->n_ = this->suma_us_ = this->max_us_ = this->lentos_ = 0;
}

}  // namespace esphome::espresso_app
