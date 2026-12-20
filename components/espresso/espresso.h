// Componente ESPHome `espresso`: une la lógica (core/), la báscula Dot, las preferencias y la UI de LVGL.
//
// Sonido (para altavoz.cpp): el componente vuelca los eventos de Flujo en una cola propia de 32 huecos.
//   Evento e;
//   while (espresso->sacar_evento(e)) { /* sintetizar(e, espresso->volumen(), ...) y reproducir */ }
// Llamar desde el loop de ESPHome. `volumen()` devuelve nivel/10 (0 = mudo); `volumen_nivel()` el nivel 0..10.
// Al cambiar el volumen con el botón de la pantalla Dosis se encola Evento::EnSuPunto como muestra.
#pragma once
#include <atomic>
#include <cstdint>

#include "esphome/components/display/display.h"
#include "esphome/components/font/font.h"
#include "esphome/components/output/float_output.h"
#include "esphome/components/speaker/speaker.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/components/timemore_dot/timemore_dot.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"

#include "almacen.h"
#include "altavoz.h"
#include "medidor.h"
#include "fechas.h"
#include "pagina.h"
#include "zz_core_casa.h"
#include "zz_core_vigia_red.h"
#include "zz_core_flujo.h"  // generado por __init__.py: reenvía a core/flujo.h
#include "zz_ui_ui.h"        // y a ui/ui.h

namespace esphome::espresso_app {

class Espresso : public Component, public timemore_dot::DotListener {
 public:
  static constexpr uint32_t VERSION_PREFS = 1;
  static constexpr uint32_t GUARDAR_CADA_MS = 5000;
  static constexpr int N_FUENTES = ::espresso::ui::F_N;

  // --- ESPHome ---
  void setup() override;
  void loop() override;
  void on_shutdown() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::LATE; }  // después de lvgl

  // --- YAML ---
  void set_dot(timemore_dot::TimemoreDot *dot);
  void set_reloj(time::RealTimeClock *reloj) { this->reloj_ = reloj; }
  void set_fuente(int i, font::Font *f);
  void set_panel(display::Display *panel);
  void set_luz(output::FloatOutput *luz) { this->datos_->luz = luz; }
  void set_altavoz(speaker::Speaker *s) { this->altavoz_.set_speaker(s); }

  // --- API ---
  ::espresso::Flujo &flujo() { return this->flujo_; }
  ::espresso::Cafes &cafes() { return this->cafes_; }
  // Tiros guardados y cata; nullptr si no hubo memoria (entonces tampoco hay página /cafe). Solo desde el loop.
  ::espresso::Cuaderno *cuaderno() { return this->datos_->libreta.cuaderno; }
  // Resumen para Home Assistant. casa_cambio() lo recalcula: true la primera vez y cuando cambia algo.
  bool casa_cambio();
  const ::espresso::Casa &casa() const { return this->datos_->casa; }
  // Pide comprobar si hay algo que guardar (se escribe como mucho cada 5 s y solo si cambió).
  void guardar() { this->guardar_pendiente_ = true; }
  static constexpr uint8_t NIVELES_VOL = 10;  // volumen 0 (mudo) .. 10
  float volumen() const;                // nivel / 10
  uint8_t volumen_nivel() const { return this->vol_; }  // 0..10
  void set_volumen(uint8_t nivel);
  bool sacar_evento(::espresso::Evento &e);  // cola para el altavoz; false si está vacía

  // --- DotListener ---
  void on_weight(float grams, float flow, uint32_t ms) override;
  void on_battery(int percent) override;
  void on_connection(bool connected) override;

 protected:
  struct CafeG {
    char nombre[32];
    uint8_t tueste, d_min, temp, id;  // id: 0 en los guardados anteriores al cuaderno
    int32_t dia_tueste;
    float dosis, ratio, dial;
  };
  struct Guardado {
    uint32_t version, crc;  // crc de todo lo que sigue
    uint8_t n, en_uso, volumen, vol_v2;  // vol_v2 = 0 en guardados antiguos (volumen 0..2), 1 con volumen 0..10, 2 además con el
                                         // margen de STOP protegido de tiros raros, 3 con el margen en segundos (stop.h)
    float margen;                        // hasta vol_v2 = 2, g; desde 3, anticipación del STOP en s
    uint16_t tiros, lavar_cada;
    CafeG cafes[::espresso::Cafes::MAX];
  };
  static_assert(sizeof(Guardado) == 332, "si cambia el tamaño se pierden los cafés guardados");

  void capturar_(Guardado &g) const;
  bool restaurar_(const Guardado &g);
  static bool valido_(const Guardado &g);
  static uint32_t crc_(const Guardado &g);
  void guardar_ahora_(bool forzar);
  void encolar_(::espresso::Evento e);
  int32_t dia_actual_() const;
  void mirar_red_();
  void vigilar_red_(uint32_t ms);
  bool preguntar_router_();
  void iniciar_cuaderno_();
  void asignar_ids_();
  void mover_cuaderno_(uint32_t ms);
  void cambio_cuaderno_(bool tiro = false);
  void aprende_cafes_();   // mejor momento de cada café y previsión del molino para el de en uso (aprende.h)
  uint32_t aprendido_h_{0};  // de lo que dependía la última vez
  void aprende_molino_();  // lo que dicen los tiros guardados sobre el molino, para el consejo
  void revisar_huellas_();  // la curva del último tiro, ¿es ahora la del mejor de su café?
  void poner_referencia_();  // la curva del mejor tiro del café en uso, al flujo (fuera del tiro y su resultado)

  Medidor medidor_;

  timemore_dot::TimemoreDot *dot_{nullptr};
  time::RealTimeClock *reloj_{nullptr};
  // Los objetos grandes van al heap: ESPHome reserva este componente en la RAM interna estática, y con ellos
  // dentro el P4 se quedaba sin RAM interna antes de crear las tareas (assert en vApplicationGetTimerTaskMemory).
  struct Libreta {
    static constexpr uint32_t ESCRIBIR_TRAS_MS = 3000, REINTENTAR_MS = 10000;
    ::espresso::Cuaderno *cuaderno{nullptr};  // en PSRAM
    ::espresso::Huellas *huellas{nullptr};    // en PSRAM: curva del mejor tiro de cada café
    ::espresso::Huella *ultima{nullptr};      // en PSRAM: la del último tiro (num = su número en el cuaderno)
    uint32_t huellas_v{0xFFFFFFFFu};          // versión de huellas ya pasada al flujo
    uint8_t ref_cafe{0};                      // café cuya curva tiene el flujo
    Pagina *pagina{nullptr};
    Mutex mutex;  // la tarea web lee el cuaderno
    Almacen almacen;
    uint32_t ult_tiro{0}, escribir_ms{0}, cambios_ids{0}, cambios{0};
    int32_t hoy{-1};
    bool escribir{false};
  };
  struct Red {
    enum : uint8_t { ESPERANDO, CONTESTA, CALLA };
    ::espresso::VigiaRed vigia;
    std::atomic<uint8_t> router{ESPERANDO};  // lo deja la tarea del ping; lo recoge loop()
    uint16_t reconexiones{0};
    uint32_t ult_ms{0};
  };
  struct Datos {
    Libreta libreta;
    Red red;
    ::espresso::Casa casa;
    bool hay_casa{false};
    ::espresso::Cafes cafes;
    ::espresso::Flujo flujo{cafes};
    Altavoz altavoz;
    output::FloatOutput *luz{nullptr};
    float luz_puesta{1.f};
    ESPPreferenceObject pref_apagar;  // aparte de Guardado: si cambiara de tamaño se perderían los cafés
    uint32_t apagar_min{0};           // lo último guardado
    ESPPreferenceObject pref_vasito;  // g del vasito del molino (float), aparte por lo mismo
    float vasito{0};                  // lo último guardado
    ::espresso::ui::Ui ui;  // contiene una Vista de ~5 KB
  };
  Datos *datos_{new Datos()};
  Libreta &libreta_() { return this->datos_->libreta; }
  ::espresso::Cafes &cafes_{datos_->cafes};
  ::espresso::Flujo &flujo_{datos_->flujo};
  Altavoz &altavoz_{datos_->altavoz};  // reproduce los eventos de la cola (altavoz.cpp)
  ::espresso::ui::Ui &ui_{datos_->ui};

  ESPPreferenceObject pref_;
  Guardado ultimo_{};  // lo último guardado (o cargado)
  uint32_t ult_guardado_{0}, ult_hoy_{0};
  bool guardar_pendiente_{false}, ui_lista_{false};
  uint8_t vol_{6};

  static constexpr int COLA = 32;
  ::espresso::Evento cola_[COLA];
  int cola_i_{0}, cola_n_{0};
};

}  // namespace esphome::espresso_app
