// Animación de encendido: cae una gota de café donde está el dedo y la crema se abre en un anillo que descubre la
// pantalla. Pinta directamente en una imagen RGB565 del tamaño de la pantalla, y solo la franja que se mueve: a LVGL
// le queda copiar esas zonas. Sin ESPHome ni LVGL, para poder verla en el ordenador.
#pragma once
#include <cstdint>

namespace espresso {

class Encendido {  // ~66 KB: va a la PSRAM
 public:
  static constexpr int LADO = 720;
  static constexpr float GOTA_S = 0.34f;  // la caída
  static constexpr float FIN_S = 1.58f;
  static constexpr int TIRA = 52;  // filas por zona
  static constexpr int MAX_ZONAS = 2 * ((LADO + TIRA - 1) / TIRA) + 2;  // LVGL admite 32 antes de repintarlo todo
  struct Zona {
    int x1, y1, x2, y2;  // incluidos
  };

  Encendido();
  void empezar(int x, int y);
  // Pinta el instante `s` sobre `lienzo` (que empieza en negro y se conserva entre llamadas); `foto` es la pantalla que
  // se descubre. `paso` = píxeles por fila de las dos. Devuelve cuántas zonas han cambiado.
  int cuadro(float s, uint16_t* lienzo, const uint16_t* foto, int paso, Zona* zonas);
  static bool acabado(float s) { return s >= FIN_S; }

 private:
  static constexpr int RUIDO = 256;  // la textura se repite cada 256 px
  static constexpr int TONOS = 256;
  int gota(float k, uint16_t* lienzo, int paso, Zona* zonas);

  int px_ = 0, py_ = 0;
  float radio_ = 0, hueco_ = 0;  // radio_ = el necesario para salir de la pantalla; hueco_ = el del cuadro anterior
  Zona gota_{0, 0, -1, -1};      // dónde está pintada la gota
  uint16_t tono_[TONOS];         // del borde del hueco (oscuro) al borde de fuera (crema clara)
  uint8_t ruido_[RUIDO * RUIDO];
};

}  // namespace espresso
