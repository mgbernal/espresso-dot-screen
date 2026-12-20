#pragma once
// When each packet reached the board, and how steadily. Without ESPHome dependencies so it can be tested on a PC.
// The Bluetooth task notes the arrival; the main loop, which may be busy drawing, asks for it when it gets there.
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace timemore {

class Llegadas {
 public:
  // Bluetooth task
  void llega(const uint8_t *data, size_t len, uint32_t ms) {
    const uint32_t e = this->escribe_.load(std::memory_order_relaxed);
    if (e - this->lee_.load(std::memory_order_acquire) >= N)
      return;  // the loop is badly behind: that packet will be dated when handled
    this->cola_[e % N] = {ms, marca_(data, len)};
    this->escribe_.store(e + 1, std::memory_order_release);
  }
  // Main loop. Packets come in order, but ESPHome may have dropped some: skip until the one that matches.
  uint32_t de(const uint8_t *data, size_t len, uint32_t ahora) {
    const uint32_t m = marca_(data, len), e = this->escribe_.load(std::memory_order_acquire);
    uint32_t l = this->lee_.load(std::memory_order_relaxed);
    for (uint32_t i = l; i != e; i++) {
      if (this->cola_[i % N].marca != m || ahora - this->cola_[i % N].ms > 2000)
        continue;
      const uint32_t ms = this->cola_[i % N].ms;
      this->lee_.store(i + 1, std::memory_order_release);
      return ms;
    }
    return ahora;
  }

 protected:
  static constexpr uint32_t N = 32;
  struct Una {
    uint32_t ms, marca;
  };
  static uint32_t marca_(const uint8_t *data, size_t len) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; i++)
      h = (h ^ data[i]) * 16777619u;
    return h;
  }
  Una cola_[N]{};
  std::atomic<uint32_t> escribe_{0}, lee_{0};
};

// Rhythm of the weights: gaps between arrivals and time spent waiting for the main loop.
struct Ritmo {
  uint32_t n = 0, desde = 0, ult = 0, hueco_max = 0, espera_max = 0, espera_sum = 0;
  void peso(uint32_t llegada, uint32_t ahora) {
    if (this->n == 0)
      this->desde = llegada;
    else if (llegada - this->ult > this->hueco_max)
      this->hueco_max = llegada - this->ult;
    const uint32_t espera = ahora - llegada;
    if (espera > this->espera_max)
      this->espera_max = espera;
    this->espera_sum += espera;
    this->ult = llegada;
    this->n++;
  }
  float media() const { return this->n > 1 ? float(this->ult - this->desde) / float(this->n - 1) : 0; }
  float espera() const { return this->n ? float(this->espera_sum) / float(this->n) : 0; }
};

}  // namespace timemore
