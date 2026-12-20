#include "altavoz.h"

#include <algorithm>
#include <cmath>

#include "espresso.h"

namespace esphome::espresso_app {

using ::espresso::Evento;

static constexpr int EV_STOP = static_cast<int>(Evento::Stop);

void Altavoz::empezar_render_(uint8_t evento) {
  this->sint_.iniciar(static_cast<Evento>(evento), FS);
  this->render_ = evento;
}

// Un trozo más de la síntesis en curso; al terminar, STOP se guarda y un evento corto empieza a sonar.
void Altavoz::avanzar_render_(bool sonar) {
  if (this->render_ < 0 || !this->sint_.avanzar(TROZO_MUESTRAS))
    return;
  const bool es_stop = this->render_ == EV_STOP;
  this->render_ = -1;
  if (es_stop) {
    this->sint_.volcar(1.0f, this->stop_);
    this->stop_listo_ = !this->stop_.empty();
  } else {
    this->sint_.volcar(1.0f, this->pcm_);
    if (sonar)
      this->arrancar_(&this->pcm_, false);
  }
}

void Altavoz::arrancar_(const std::vector<int16_t> *pcm, bool es_stop) {
  if (pcm->empty())
    return;
  this->src_ = pcm;
  this->pos_ = 0;
  this->sonando_stop_ = es_stop;
  this->fin_ms_ = millis() + static_cast<uint32_t>(pcm->size() * 1000ULL / FS) + 40;
}

// Volumen 0..10 -> registro del ES8311 (set_volume lo reparte linealmente en 0..255; 0xBF = 0 dB, 0,5 dB por paso).
// Nivel 10 = +4 dB (0xC7), 2,5 dB menos por nivel; la señal ya va a 0,45 del fondo de escala, así que no recorta.
void Altavoz::poner_volumen_(uint8_t nivel) {
  if (nivel == this->nivel_vol_ || nivel == 0)
    return;
  this->nivel_vol_ = nivel;
  const int reg = 199 - 5 * (10 - nivel);
  this->spk_->set_volume(static_cast<float>(reg) / 255.0f);
}

void Altavoz::actualizar(Espresso &e) {
  if (this->spk_ == nullptr)
    return;

  Evento ev;
  while (e.sacar_evento(ev)) {
    if (ev == Evento::Stop) {
      this->pend_stop_ = true;
    } else {
      this->pend_otro_ = true;  // el nuevo sustituye al pendiente
      this->otro_ = static_cast<uint8_t>(ev);
    }
  }

  if (this->src_ != nullptr && this->pos_ >= this->src_->size() * sizeof(int16_t)) {  // terminó
    this->src_ = nullptr;
    this->sonando_stop_ = false;
  }
  // STOP no espera a que acabe el corto que ya está en el buffer del speaker: se vacía (parada y arranque).
  if (this->pend_stop_ && !this->sonando_stop_ && this->fin_ms_ != 0 && static_cast<int32_t>(millis() - this->fin_ms_) < 0) {
    this->fin_ms_ = 0;
    if (!this->spk_->is_stopped())
      this->spk_->stop();
  }
  // Un evento nuevo abandona el corto que suena o se está sintetizando; STOP no se abandona nunca.
  if ((this->pend_stop_ || this->pend_otro_) && !this->sonando_stop_) {
    this->src_ = nullptr;
    if (this->render_ >= 0 && this->render_ != EV_STOP)
      this->render_ = -1;
  }

  const uint8_t nivel = e.volumen_nivel();
  const bool sonar = nivel > 0;
  if (sonar)
    this->poner_volumen_(nivel);
  this->avanzar_render_(sonar);

  if (this->src_ == nullptr && this->render_ < 0) {
    if (this->pend_stop_) {
      if (this->stop_listo_) {
        this->pend_stop_ = false;
        if (sonar)
          this->arrancar_(&this->stop_, true);
      } else {
        this->empezar_render_(static_cast<uint8_t>(EV_STOP));  // aún no estaba precargado
      }
    } else if (this->pend_otro_) {
      this->pend_otro_ = false;
      if (sonar)
        this->empezar_render_(this->otro_);
    } else if (!this->stop_listo_) {
      this->empezar_render_(static_cast<uint8_t>(EV_STOP));  // precarga de STOP, repartida en varias vueltas
    }
  }
  this->enviar_();
}

void Altavoz::enviar_() {
  const size_t total = this->src_ == nullptr ? 0 : this->src_->size() * sizeof(int16_t);
  if (this->src_ == nullptr || this->pos_ >= total)
    return;
  if (this->spk_->is_stopped())
    this->spk_->start();
  if (!this->spk_->is_running())
    return;  // arrancando: se reintenta en el siguiente loop
  // Todo lo que falta de una vez: play() toma lo que cabe (buffer de 2 s) y el resto va en el siguiente loop.
  const uint8_t *datos = reinterpret_cast<const uint8_t *>(this->src_->data());
  this->pos_ += this->spk_->play(datos + this->pos_, total - this->pos_, 0);
}

}  // namespace esphome::espresso_app
