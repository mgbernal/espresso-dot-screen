// Gestor de pantallas. Una `Pantalla` por `Paso`; el gestor crea la nueva cuando cambia `Vista::cambio_n`,
// anima la transición (entrada: la pantalla nueva sube 18 px en 0,28 s, sin opacidad; la vieja se borra al momento), pone la flecha ‹ y
// reconoce el deslizamiento a la derecha (> 90 px) como `flujo.volver()`.
// Todo se llama desde el loop de ESPHome; LVGL no es seguro desde otros hilos.
#pragma once
#include <lvgl.h>

#include <cstdint>

#include "piezas.h"
#include "../core/encendido.h"

namespace espresso::ui {

struct Pantalla {
  virtual ~Pantalla() {}
  // Construye los objetos hijos de `raiz` (720x720, transparente, sin scroll). Una vez por entrada en el paso.
  virtual void crear(lv_obj_t* raiz) = 0;
  // Pone los datos de `v`. Se llama a ~30 fps como mucho y solo si algo de `v` cambió (o mientras
  // `animando()` sea true o dure una transición). Usa texto()/color_texto()/mostrar() para no repintar de más.
  virtual void actualizar(const Flujo::Vista& v) = 0;
  // true si la pantalla se mueve sola con el tiempo (usa v.seg_en_paso): se actualiza a cada cuadro.
  virtual bool animando(const Flujo::Vista& v) { (void) v; return false; }
  // false si la pantalla usa el deslizamiento a la derecha para algo propio (p. ej. cerrar una fila abierta):
  // el gestor no lo tomará como «volver». Se consulta al empezar el toque.
  virtual bool permite_volver_deslizando() const { return true; }
};

class Ui {
 public:
  Contexto& contexto() { return ctx(); }
  void iniciar();                 // crea la flecha ‹ y la primera pantalla (LVGL ya debe estar listo)
  void peso(float g) { peso_ = g; }  // g tal como llegan de la báscula: cuentan como uso de la pantalla
  float luz() const { return luz_; }  // 0 (apagada) .. 1
  struct Medida { uint32_t cuadros = 0, ms = 0, max_us = 0, foto_ms = 0, pausa_ms = 0, enviar_us = 0; };
  bool sacar_medida(Medida& m);  // true una vez tras cada encendido animado
  void cada_cuadro(uint32_t ms);  // llamar en cada vuelta del loop; limita a ~30 fps y solo repinta si cambió algo

 private:
  static constexpr uint32_t VISTA_MS = 100;  // como mucho este tiempo sin pedir la Vista (seg_en_paso, esperas del botón manual)
  void cambiar_pantalla(uint32_t ms);
  bool animar(uint32_t ms);  // true mientras dure alguna transición
  void gestos();
  static uint32_t firma(const Flujo::Vista& v);
  // Apagado y encendido (ui_noche.cpp)
  enum class Noche : uint8_t { No, Apagando, Apagada, Encendiendo };
  void reposo(uint32_t ms);          // decide si toca apagar o encender
  void apagar(uint32_t ms);
  void encender(uint32_t ms, bool animado);
  void noche(uint32_t ms);           // avanza lo que esté en marcha
  void amanecer();                   // quita la tapa y deja la pantalla normal
  void hacer_foto(uint32_t ms);
  void soltar_dedo();                // lo que quede del toque en curso no pulsa nada
  static void pintar_tapa(lv_event_t* e);

  lv_obj_t *pantalla_lv_ = nullptr, *flecha_ = nullptr;
  Pantalla* actual_ = nullptr;
  lv_obj_t* raiz_ = nullptr;
  Paso paso_actual_ = Paso::Dosis;
  uint32_t cambio_n_ = 0, entrada_t0_ = 0, ult_cuadro_ = 0, firma_ = 0;
  bool listo_ = false, entrando_ = false, forzar_ = true;
  // gestos
  bool pulsado_ = false, veto_swipe_ = false;
  // Vista: solo se vuelve a pedir si Flujo::cambios() cambió, hay animación o pasaron VISTA_MS (el tiempo corre solo)
  uint32_t cambios_vista_ = 0, ult_vista_ = 0;
  bool anima_prev_ = false, animando_prev_ = false;
  lv_point_t p0_{}, p1_{};
  Noche noche_ = Noche::No;
  Reposo reposo_;
  Encendido* enc_ = nullptr;                             // en PSRAM, desde el primer apagado
  lv_draw_buf_t *lienzo_ = nullptr, *foto_ = nullptr;    // 1 MB cada una, ídem
  lv_obj_t* tapa_ = nullptr;                             // recoge los toques y, con la luz apagada, tapa la pantalla
  float luz_ = 1.f, peso_ = 0;
  uint32_t noche_t0_ = 0, foto_t_ = 0, foto_firma_ = 0, compuesto_ = 0;
  uint8_t toque_ = 0, toque_enc_ = 0;  // cuenta de toques, y el que encendió la pantalla
  bool hay_foto_ = false, hay_medida_ = false;
  Medida medida_;
  Flujo::Vista v_;  // ~5 KB: siempre aquí, nunca en la pila
};

// Copia de la fuente que guarda sus glifos ya descomprimidos (letras.cpp). Para las grandes.
const lv_font_t* con_memoria(const lv_font_t* original);

// ---- Fábricas de pantallas (el registro está en ui.cpp, función crear_pantalla) ----
Pantalla* nueva_dosis();
Pantalla* nueva_generica(Paso p);  // marcador: título y cifras principales de la Vista + botones mínimos

}  // namespace espresso::ui
