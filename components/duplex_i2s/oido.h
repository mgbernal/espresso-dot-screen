// Oído: resume el sonido del micrófono una vez por segundo, para aprender cómo suena cada cosa en la cocina.
// Puro C++ (sin ESPHome), así se prueba en el PC con tests/test_oido.cpp.
//
// Cada bloque de N = 512 muestras (32 ms a 16 kHz) se le quita la continua, se le aplica una ventana de Hann y se
// pasa por una FFT. Se acumula la potencia de BLOQUES_POR_RESUMEN bloques (~1 s) y entonces sale un Resumen:
//   - nivel: potencia media en dBFS (0 dB = onda cuadrada a fondo de escala; una senoidal a tope da -3 dB).
//   - tono: frecuencia del pico más fuerte entre 50 Hz y 6 kHz, afinada con interpolación parabólica.
//   - bandas: potencia por octavas centradas en 63, 125, 250, 500, 1k, 2k, 4k y 8 kHz, en dBFS. Juntas suman el nivel.
//   - recorte: cuántas muestras tocaron el fondo de escala (si sube, hay que bajar la ganancia del micro).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace oido {

class Oido {
 public:
  static constexpr int N = 512;
  static constexpr int BINS = N / 2 + 1;
  static constexpr int BANDAS = 8;
  static constexpr int BLOQUES_POR_RESUMEN = 31;  // 31 x 32 ms = 0,99 s
  static constexpr float CENTROS[BANDAS] = {63.f, 125.f, 250.f, 500.f, 1000.f, 2000.f, 4000.f, 8000.f};

  struct Resumen {
    float nivel{-120.f};
    float tono{0.f};
    float bandas[BANDAS]{};
    uint32_t recorte{0};
    uint32_t numero{0};  // cuenta de resúmenes: cambia cada vez que hay uno nuevo
  };

  explicit Oido(float fs = 16000.f) : fs_(fs) {
    for (int i = 0; i < N; i++) {
      this->ventana_[i] = 0.5f - 0.5f * std::cos(2.f * float(M_PI) * i / N);
      this->sw2_ += this->ventana_[i] * this->ventana_[i];
    }
    for (int i = 0; i < N / 2; i++) {
      this->cos_[i] = std::cos(2.f * float(M_PI) * i / N);
      this->sin_[i] = -std::sin(2.f * float(M_PI) * i / N);
    }
  }

  // Entrega muestras de 16 bits. Devuelve true cuando acaba de salir un Resumen nuevo (en resumen()).
  bool alimentar(const int16_t *m, size_t n) {
    bool nuevo = false;
    for (size_t i = 0; i < n; i++) {
      if (m[i] >= 32767 || m[i] <= -32767)
        this->recorte_++;
      this->bloque_[this->lleno_++] = m[i];
      if (this->lleno_ == N) {
        this->lleno_ = 0;
        this->procesar_bloque_();
        if (++this->bloques_ == BLOQUES_POR_RESUMEN) {
          this->sacar_resumen_();
          nuevo = true;
        }
      }
    }
    return nuevo;
  }

  const Resumen &resumen() const { return this->res_; }

 protected:
  void procesar_bloque_() {
    float media = 0;
    for (int i = 0; i < N; i++)
      media += this->bloque_[i];
    media /= N;
    for (int i = 0; i < N; i++) {
      this->re_[i] = (this->bloque_[i] - media) * this->ventana_[i];
      this->im_[i] = 0;
    }
    this->fft_();
    for (int k = 0; k < BINS; k++)
      this->acum_[k] += this->re_[k] * this->re_[k] + this->im_[k] * this->im_[k];
  }

  // Potencia (cuadrado medio) de los bins [a, b), con la corrección de la ventana (Parseval).
  float potencia_(int a, int b) const {
    double s = 0;
    for (int k = a; k < b && k < BINS; k++)
      s += (k == 0 || k == N / 2) ? this->acum_[k] : 2.0 * this->acum_[k];
    return float(s / (double(N) * this->sw2_ * BLOQUES_POR_RESUMEN));
  }

  static float db_(float potencia) {
    constexpr float REF = 32768.f * 32768.f;
    return potencia <= 0 ? -120.f : std::fmax(-120.f, 10.f * std::log10(potencia / REF));
  }

  int bin_(float f) const { return int(std::lround(f * N / this->fs_)); }

  void sacar_resumen_() {
    Resumen r;
    r.numero = this->res_.numero + 1;
    r.nivel = db_(this->potencia_(1, BINS));
    for (int b = 0; b < BANDAS; b++) {
      const float c = CENTROS[b];
      int a = this->bin_(c / std::sqrt(2.f)), z = this->bin_(c * std::sqrt(2.f));
      if (b == 0)
        a = 1;  // la primera banda recoge también lo de debajo (sin la continua)
      if (b == BANDAS - 1)
        z = BINS;
      r.bandas[b] = db_(this->potencia_(a, z));
    }
    // Pico entre 50 Hz y 6 kHz
    int kmax = -1;
    float pmax = 0;
    for (int k = std::max(2, this->bin_(50.f)); k <= this->bin_(6000.f) && k < BINS - 1; k++) {
      if (this->acum_[k] > pmax) {
        pmax = this->acum_[k];
        kmax = k;
      }
    }
    if (kmax > 0) {
      const float y0 = this->acum_[kmax - 1], y1 = this->acum_[kmax], y2 = this->acum_[kmax + 1];
      const float d = y0 - 2 * y1 + y2;
      const float delta = d != 0 ? 0.5f * (y0 - y2) / d : 0.f;
      r.tono = (kmax + delta) * this->fs_ / N;
    }
    r.recorte = this->recorte_;
    this->res_ = r;
    this->recorte_ = 0;
    this->bloques_ = 0;
    for (int k = 0; k < BINS; k++)
      this->acum_[k] = 0;
  }

  // FFT radix-2 en el sitio, de N puntos
  void fft_() {
    for (int i = 1, j = 0; i < N; i++) {
      int bit = N >> 1;
      for (; j & bit; bit >>= 1)
        j ^= bit;
      j ^= bit;
      if (i < j) {
        float t = this->re_[i];
        this->re_[i] = this->re_[j];
        this->re_[j] = t;
        t = this->im_[i];
        this->im_[i] = this->im_[j];
        this->im_[j] = t;
      }
    }
    for (int len = 2; len <= N; len <<= 1) {
      const int paso = N / len;
      for (int i = 0; i < N; i += len) {
        for (int k = 0; k < len / 2; k++) {
          const float wr = this->cos_[k * paso], wi = this->sin_[k * paso];
          const int p = i + k, q = i + k + len / 2;
          const float xr = this->re_[q] * wr - this->im_[q] * wi;
          const float xi = this->re_[q] * wi + this->im_[q] * wr;
          this->re_[q] = this->re_[p] - xr;
          this->im_[q] = this->im_[p] - xi;
          this->re_[p] += xr;
          this->im_[p] += xi;
        }
      }
    }
  }

  float fs_;
  float ventana_[N];
  float sw2_{0};
  float cos_[N / 2], sin_[N / 2];
  int16_t bloque_[N];
  int lleno_{0};
  int bloques_{0};
  float re_[N], im_[N];
  float acum_[BINS]{};
  uint32_t recorte_{0};
  Resumen res_;
};

}  // namespace oido
