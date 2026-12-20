// Cuándo se apaga la pantalla sola y qué la vuelve a encender. Sin ESPHome ni LVGL.
#pragma once
#include <cmath>
#include <cstdint>

namespace espresso {

class Reposo {
 public:
  enum class Accion : uint8_t { Nada, Apagar, Encender, EncenderYa };  // EncenderYa: sin animación, hay algo entre manos
  static constexpr uint8_t DE_FABRICA = 10;
  static constexpr uint8_t MIN_TRABAJANDO = 10;  // pesando, moliendo o con el tiro, nunca antes de estos minutos

  struct Entrada {
    uint32_t ms = 0;
    bool pulsado = false;     // hay un dedo en la pantalla
    bool trabajando = false;  // pesando, moliendo, en el tiro o calibrando
    float peso = 0;           // g, tal como los manda la báscula
    uint32_t cambio_n = 0;    // cambia con cada pantalla nueva
  };

  void minutos(uint8_t m) { min_ = m; }
  uint8_t minutos() const { return min_; }
  bool apagada() const { return apagada_; }
  void apagar() { apagada_ = true; }

  Accion mirar(const Entrada& e) {
    const bool toque = e.pulsado && !pulsado_;
    const bool mueve = std::fabs(e.peso - peso_) > 0.5f || e.cambio_n != cambio_n_;
    pulsado_ = e.pulsado;
    if (mueve) {
      peso_ = e.peso;
      cambio_n_ = e.cambio_n;
    }
    if (!hay_ || mueve || e.pulsado) uso_ms_ = e.ms;
    hay_ = true;
    if (apagada_) {
      if (!toque && !(mueve && e.trabajando)) return Accion::Nada;
      apagada_ = false;
      uso_ms_ = e.ms;
      return toque ? Accion::Encender : Accion::EncenderYa;
    }
    uint32_t m = min_;
    if (m == 0) return Accion::Nada;
    if (e.trabajando && m < MIN_TRABAJANDO) m = MIN_TRABAJANDO;
    if ((uint32_t) (e.ms - uso_ms_) < m * 60000u) return Accion::Nada;
    apagada_ = true;
    return Accion::Apagar;
  }

  // Valores del ajuste, en minutos; 0 = nunca
  static uint8_t otro(uint8_t m, int d) {
    int i = 0;
    while (i < N - 1 && orden(OPCIONES[i]) < orden(m)) i++;
    if (OPCIONES[i] == m) i += d;
    else if (d < 0) i--;
    return OPCIONES[i < 0 ? 0 : i >= N ? N - 1 : i];
  }
  static bool valido(uint8_t m) {
    for (uint8_t o : OPCIONES)
      if (o == m) return true;
    return false;
  }

 private:
  static constexpr int N = 7;
  static constexpr uint8_t OPCIONES[N] = {2, 5, 10, 20, 30, 60, 0};
  static int orden(uint8_t m) { return m == 0 ? 1000 : m; }

  uint8_t min_ = DE_FABRICA;
  bool apagada_ = false, pulsado_ = false, hay_ = false;
  float peso_ = 0;
  uint32_t uso_ms_ = 0, cambio_n_ = 0;
};

}  // namespace espresso
