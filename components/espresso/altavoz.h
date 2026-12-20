// Reproduce por el altavoz los eventos que saca Espresso::sacar_evento(), sin bloquear el loop.
// Cada evento se sintetiza (core/sonido, clase Sintetizador) por trozos de TROZO_MUESTRAS por vuelta del loop, con
// ganancia unidad (pico 0,45, con 20 ms de silencio en los extremos). El volumen NO toca las muestras: se aplica con
// speaker->set_volume() (registro de volumen del ES8311). Cada vuelta se escribe en el speaker todo lo que falta
// (play(..., ticks_to_wait = 0) toma lo que cabe en su buffer de 2 s, sin huecos entre trozos). STOP (el más largo, 1,5 s) se sintetiza una sola vez al arrancar,
// repartido en varias vueltas, y se guarda: cuando suena STOP no hay nada que calcular.
// Si llega un evento nuevo mientras suena otro, el viejo se abandona (queda el último), salvo STOP:
// STOP nunca se descarta ni lo interrumpe otro evento.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "esphome/components/speaker/speaker.h"
#include "zz_core_sonido.h"

namespace esphome::espresso_app {

class Espresso;

class Altavoz {
 public:
  static constexpr uint32_t FS = 16000;  // = sample_rate del speaker en paquetes/audio.yaml (mono, 16 bits)
  static constexpr size_t TROZO_MUESTRAS = 1000;  // síntesis máxima por vuelta (unos 6 ms): el loop no se para

  void set_speaker(speaker::Speaker *s) { this->spk_ = s; }
  void actualizar(Espresso &e);  // llamar desde loop()

 protected:
  void empezar_render_(uint8_t evento);
  void avanzar_render_(bool sonar);
  void arrancar_(const std::vector<int16_t> *pcm, bool es_stop);
  void poner_volumen_(uint8_t nivel);
  void enviar_();

  speaker::Speaker *spk_{nullptr};
  ::espresso::Sintetizador sint_;
  std::vector<int16_t> stop_;  // PCM de STOP con ganancia unidad (listo cuando stop_listo_)
  std::vector<int16_t> pcm_;   // PCM del último evento corto, ganancia unidad
  bool stop_listo_{false};
  int render_{-1};             // evento que se está sintetizando, -1 ninguno
  const std::vector<int16_t> *src_{nullptr};  // lo que suena ahora
  size_t pos_{0};              // bytes ya entregados al speaker (siempre contados como bytes: play() puede aceptar medio)
  uint32_t fin_ms_{0};         // cuándo acaba de sonar el último corto escrito
  int nivel_vol_{-1};          // último nivel 0..10 aplicado al speaker
  bool sonando_stop_{false};
  bool pend_stop_{false}, pend_otro_{false};
  uint8_t otro_{0};            // último evento no-STOP pendiente
};

}  // namespace esphome::espresso_app
