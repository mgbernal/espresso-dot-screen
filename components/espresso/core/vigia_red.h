// Vigila que el Wi-Fi conteste de verdad: la placa puede creerse conectada y no recibir nada (pasó el 2026-12-12).
// Puro: quien lo usa pregunta al router (ping) y reconecta; aquí solo se decide cuándo.
#pragma once
#include <cstdint>

namespace espresso {

class VigiaRed {
 public:
  enum class Accion : uint8_t { Nada, Preguntar, Reconectar };
  static constexpr uint32_t CADA_MS = 60000, INSISTIR_MS = 10000, PERDIDA_MS = 60000, ENTRE_RECONEXIONES_MS = 300000;
  static constexpr int FALLOS = 3;

  // `red`: ESPHome se cree conectado. `libre`: no hay un café en marcha, se puede cortar el Wi-Fi.
  Accion mirar(uint32_t ms, bool red, bool libre) {
    if (!red) {  // ya se encarga ESPHome
      desde_ = ms;
      fallos_ = 0;
      esperando_ = false;
      return Accion::Nada;
    }
    if (esperando_) {
      if (ms - desde_ < PERDIDA_MS) return Accion::Nada;
      respuesta(false);
    }
    // Un router que nunca ha contestado a un ping no dice nada de la conexión
    if (contesta_ && fallos_ >= FALLOS && libre && (!hubo_ || ms - ult_ >= ENTRE_RECONEXIONES_MS)) {
      hubo_ = true;
      ult_ = desde_ = ms;
      fallos_ = 0;
      return Accion::Reconectar;
    }
    if (ms - desde_ < (fallos_ ? INSISTIR_MS : CADA_MS)) return Accion::Nada;
    desde_ = ms;
    esperando_ = true;
    return Accion::Preguntar;
  }
  void respuesta(bool ok) {
    esperando_ = false;
    if (ok) {
      contesta_ = true;
      fallos_ = 0;
    } else if (fallos_ < FALLOS) {
      fallos_++;
    }
  }

 private:
  uint32_t desde_ = 0, ult_ = 0;
  int fallos_ = 0;
  bool esperando_ = false, contesta_ = false, hubo_ = false;
};

}  // namespace espresso
