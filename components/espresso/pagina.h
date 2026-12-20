// La página de recetas del móvil: GET /cafe, /cafe/datos, /cafe/tiros, /cafe/tiros.csv y POST /cafe/orden.
// handleRequest corre en la tarea del servidor web: solo lee (bajo el mutex) y deja las órdenes en un buzón de un
// hueco, que el loop recoge en atender(). Nunca toca Flujo, Cafes ni LVGL.
#pragma once
#include <atomic>

#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/helpers.h"

#include "zz_core_cuaderno_txt.h"
#include "zz_core_ordenes.h"

namespace esphome::espresso_app {

class Pagina : public AsyncWebHandler {
 public:
  Pagina(::espresso::Cuaderno &q, Mutex &m) : q_(q), m_(m) {}

  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;
  bool isRequestHandlerTrivial() const override { return false; }

  // Desde loop(): pone al día lo que la web enseña y aplica la orden que haya. true si se aplicó una.
  bool atender(::espresso::Cafes &cafes, ::espresso::Flujo &flujo, int32_t hoy);
  void poner_aprendido(const ::espresso::Aprendido *a, int n);  // desde loop(), cuando cambia (Espresso::aprende_cafes_)

 protected:
  enum Estado : uint8_t { LIBRE, PEDIDA, TOMADA, HECHA };
  static constexpr uint32_t ESPERA_MS = 1000;

  void datos_(httpd_req_t *r);
  void tiros_(AsyncWebServerRequest *request);
  void csv_(httpd_req_t *r);
  void orden_(AsyncWebServerRequest *request);
  void fotografia_(const ::espresso::Cafes &cafes, const ::espresso::Flujo &flujo, int32_t hoy);

  ::espresso::Cuaderno &q_;
  Mutex &m_;  // protege q_ y foto_: lo toma quien lee desde la web y quien escribe desde el loop
  ::espresso::Foto foto_;
  uint32_t cambios_{0xFFFFFFFF};

  std::atomic<uint8_t> estado_{LIBRE};
  ::espresso::Orden pedida_;         // la escribe la web antes de PEDIDA; la lee el loop en TOMADA
  ::espresso::Respuesta respuesta_;  // la escribe el loop antes de HECHA
};

}  // namespace esphome::espresso_app
