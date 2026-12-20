#include "sonido.h"
#include <algorithm>
#include <cmath>

namespace espresso {
namespace {
constexpr float PI2 = 6.28318530718f;
constexpr float PI1 = 3.14159265359f;
constexpr float PAD_S = 0.02f;      // silencio inicial y final
constexpr float PICO = 0.45f;       // pico con ganancia 1 (fracción del fondo de escala)
constexpr float CORTE_HZ = 3000.0f; // paso bajo (dos polos)
constexpr float DO5 = 523.25f, MI5 = 659.25f, SOL5 = 783.99f, LA5 = 880.0f;
constexpr float DO6 = 1046.5f, MI6 = 1318.5f, SOL6 = 1568.0f;

struct Def {
  float f0, f1;  // f1 != f0: barrido lineal
  float inicio, dur;
  bool campana;  // parciales 1 / 2,76 / 5,4 (suaves) en vez de seno + 2.º armonico (timbre de marimba)
};

void notas(Evento e, std::vector<Def>& n) {
  auto m = [&](float f, float t, float d) { n.push_back({f, f, t, d, false}); };
  switch (e) {
    case Evento::EnSuPunto: m(DO6, 0, 0.45f); break;
    case Evento::Molido: m(SOL5, 0, 0.4f); m(DO6, 0.13f, 0.45f); break;
    case Evento::PrimeraGota: n.push_back({560, 1250, 0, 0.18f, false}); break;
    case Evento::Pip3: m(MI5, 0, 0.25f); break;
    case Evento::Pip2: m(SOL5, 0, 0.25f); break;
    case Evento::Pip1: m(LA5, 0, 0.25f); break;
    case Evento::Stop:
      n.push_back({DO6, DO6, 0, 1.5f, true});
      n.push_back({MI6, MI6, 0.08f, 1.42f, true});
      n.push_back({SOL6, SOL6, 0.16f, 1.34f, true});
      break;
    case Evento::Diana: {
      const float fs[4] = {DO5, MI5, SOL5, DO6};
      for (int i = 0; i < 4; i++) m(fs[i], 0.09f * i, 0.3f);
      break;
    }
    case Evento::Fuera: m(SOL5, 0, 0.25f); m(MI5, 0.18f, 0.3f); break;
    case Evento::Objetivo: m(SOL5, 0, 0.18f); m(SOL5, 0.16f, 0.3f); break;  // dos toques suaves: ya está
    case Evento::Aviso: m(MI5, 0, 0.25f); m(DO5, 0.18f, 0.3f); break;
  }
}
}  // namespace

void Sintetizador::iniciar(Evento e, uint32_t fs) {
  notas_.clear();
  fs_ = fs;
  len_ = hecho_ = 0;
  y_ = y2_ = pico_ = 0;
  activo_ = false;
  if (fs == 0) return;
  std::vector<Def> ds;
  notas(e, ds);
  float total = 0;
  for (auto& d : ds) total = std::max(total, d.inicio + d.dur);
  // Silencio de PAD_S al principio y al final: el amplificador no hace «clic» al arrancar ni al parar
  pad_ = (size_t) std::lround(PAD_S * fs);
  len_ = (size_t) std::lround(total * fs) + 2 * pad_;
  // La mezcla se reutiliza entre eventos (no se reserva ~100 KB por evento)
  mez_.assign(len_, 0.0f);
  for (auto& d : ds) {
    Nota n{d.f0, d.f1, d.inicio, d.dur, d.campana, pad_ + (size_t) std::lround(d.inicio * fs), (size_t) std::lround(d.dur * fs),
           d.dur / 5.0f, 0, 0, 0};
    notas_.push_back(n);
  }
  activo_ = true;
}

bool Sintetizador::avanzar(size_t max_muestras) {
  if (!activo_) return true;
  const float ataque = 0.008f, cierre = 0.02f;
  const size_t resto_n = len_ - hecho_, paso = std::max<size_t>(max_muestras, 1);
  const size_t a = hecho_, b = paso >= resto_n ? len_ : hecho_ + paso;
  if (a >= b) return true;
  const uint32_t fs = fs_;
  for (auto& n : notas_) {
    // muestras de la nota dentro de [a, b): k = i - i0, en orden (la fase se acumula)
    const size_t ini = std::max(a, n.i0), fin = std::min(b, n.i0 + n.cnt);
    for (size_t i = ini; i < fin; i++) {
      const size_t k = i - n.i0;
      float t = (float) k / fs;
      float env = std::exp(-t / n.tau);
      if (t < ataque) env *= 0.5f * (1.0f - std::cos(PI1 * t / ataque));  // coseno alzado: sin clic
      float resto = n.dur - t;
      if (resto < cierre) env *= 0.5f * (1.0f - std::cos(PI1 * std::max(resto, 0.0f) / cierre));
      float f = n.f0 + (n.f1 - n.f0) * (t / n.dur);
      n.fase += PI2 * f / fs;
      float v;
      if (n.campana) {
        n.fase2 += PI2 * f * 2.76f / fs;
        n.fase3 += PI2 * f * 5.4f / fs;
        v = std::sin(n.fase) + 0.12f * std::sin(n.fase2) + 0.05f * std::sin(n.fase3);
      } else {
        v = std::sin(n.fase) + 0.08f * std::sin(2 * n.fase);
      }
      mez_[i] += env * v;
    }
  }
  // Paso bajo suave de dos polos (estado guardado entre trozos) y pico
  const float lp = 1.0f - std::exp(-PI2 * CORTE_HZ / fs);
  for (size_t i = a; i < b; i++) {
    y_ += lp * (mez_[i] - y_);
    y2_ += lp * (y_ - y2_);
    mez_[i] = y2_;
    pico_ = std::max(pico_, std::fabs(y2_));
  }
  hecho_ = b;
  return hecho_ >= len_;
}

void Sintetizador::volcar(float volumen, std::vector<int16_t>& pcm) const {
  pcm.clear();
  if (!terminado() || volumen <= 0) return;
  if (volumen > 1) volumen = 1;
  const float g = pico_ > 0 ? PICO * volumen / pico_ : 0;
  pcm.resize(len_);
  for (size_t i = 0; i < len_; i++) pcm[i] = (int16_t) std::lround(std::clamp(mez_[i] * g, -0.5f, 0.5f) * 32767.0f);
}

void sintetizar(Evento e, float volumen, uint32_t fs, std::vector<int16_t>& pcm) {
  pcm.clear();
  if (volumen <= 0 || fs == 0) return;
  static Sintetizador s;  // el firmware tiene un solo hilo de sonido
  s.iniciar(e, fs);
  s.avanzar(~(size_t) 0);
  s.volcar(volumen, pcm);
}
}  // namespace espresso
