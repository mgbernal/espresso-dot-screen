#include "pagina.h"

#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/core/time.h"
#include "zz_pagina_html.h"  // generado por __init__.py: web/cafe.html comprimido (PAGINA_GZ)

namespace esphome::espresso_app {

static const char *const TAG = "pagina";

using ::espresso::Foto;
using ::espresso::Tiro;

// Se responde con la API de httpd y no con request->send(): así no sale "Access-Control-Allow-Origin: *", y otra web
// abierta en el móvil no puede leer las recetas.
static void cabecera(httpd_req_t *r, const char *tipo) {
  httpd_resp_set_type(r, tipo);
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
}
static bool trozo(httpd_req_t *r, const std::string &s) { return httpd_resp_send_chunk(r, s.data(), s.size()) == ESP_OK; }
static void fin(httpd_req_t *r) { httpd_resp_send_chunk(r, nullptr, 0); }

static void responde(httpd_req_t *r, int codigo, const char *error, uint32_t id = 0) {
  const char *estado = HTTPD_200;
  switch (codigo) {
    case 200: break;
    case 400: estado = HTTPD_400; break;
    case 404: estado = HTTPD_404; break;
    case 409: estado = "409 Conflict"; break;
    default: estado = "503 Service Unavailable"; break;
  }
  httpd_resp_set_status(r, estado);
  cabecera(r, "application/json");
  const std::string s = error != nullptr ? std::string("{\"error\":\"") + error + "\"}"
                                         : "{\"ok\":true,\"id\":" + std::to_string(id) + "}";
  httpd_resp_send(r, s.data(), s.size());
}

// Lo que sigue a "/cafe" en la dirección, sin la consulta; -1 si no es nuestra
static int ruta(const char *uri) {
  if (strncmp(uri, "/cafe", 5) != 0)
    return -1;
  static const char *const RUTAS[] = {"", "/", "/datos", "/tiros", "/tiros.csv", "/orden"};
  const size_t n = strcspn(uri + 5, "?");
  for (int i = 0; i < 6; i++)
    if (strlen(RUTAS[i]) == n && strncmp(uri + 5, RUTAS[i], n) == 0)
      return i;
  return uri[5] == '/' ? 6 : -1;
}

bool Pagina::canHandle(AsyncWebServerRequest *request) const {
  httpd_req_t *r = *request;
  return ruta(r->uri) >= 0;
}

void Pagina::handleRequest(AsyncWebServerRequest *request) {
  httpd_req_t *r = *request;
  const int i = ruta(r->uri);
  const http_method metodo = request->method();
  if (metodo == HTTP_POST && i == 5) {
    this->orden_(request);
  } else if (metodo != HTTP_GET || i > 4) {
    responde(r, 404, "No existe");  // también OPTIONS: otra web no consigue permiso para mandar X-Espresso
  } else if (i <= 1) {
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
    httpd_resp_set_hdr(r, "Cache-Control", "no-cache");
    httpd_resp_send(r, reinterpret_cast<const char *>(PAGINA_GZ), sizeof(PAGINA_GZ));
  } else if (i == 2) {
    this->datos_(r);
  } else if (i == 3) {
    this->tiros_(request);
  } else {
    this->csv_(r);
  }
}

// En los envíos, el mutex se suelta antes de escribir en la red: un móvil lento no frena al loop.

void Pagina::datos_(httpd_req_t *r) {
  auto foto = std::make_unique<Foto>();
  {
    LockGuard g(this->m_);
    *foto = this->foto_;
  }
  cabecera(r, "application/json");
  bool bien = trozo(r, ::espresso::json_cabecera(*foto));
  for (int i = 0; i < foto->n && bien; i++) {
    std::string s = i ? "," : "";
    {
      LockGuard g(this->m_);
      s += ::espresso::json_cafe(foto->cafes[i], this->q_, *foto);
    }
    bien = trozo(r, s);
  }
  if (bien && trozo(r, "]}"))
    fin(r);
}

void Pagina::tiros_(AsyncWebServerRequest *request) {
  static constexpr int POR_PAGINA = 30;
  httpd_req_t *r = *request;
  const int cafe = atoi(request->arg("cafe").c_str());
  uint32_t antes = strtoul(request->arg("antes").c_str(), nullptr, 10);
  if (cafe < 1 || cafe > 255) {
    responde(r, 400, "Dato no válido");
    return;
  }
  cabecera(r, "application/json");
  bool bien = trozo(r, "{\"tiros\":["), mas = false;
  for (int i = 0; i <= POR_PAGINA && bien; i++) {
    Tiro t;
    int n;
    {
      LockGuard g(this->m_);
      n = this->q_.pagina(cafe, antes, &t, 1);
    }
    if (n == 0)
      break;
    if (i == POR_PAGINA) {
      mas = true;
      break;
    }
    bien = trozo(r, (i ? "," : "") + ::espresso::json_tiro(t));
    antes = t.num;
  }
  if (bien && trozo(r, mas ? "],\"mas\":true}" : "],\"mas\":false}"))
    fin(r);
}

void Pagina::csv_(httpd_req_t *r) {
  cabecera(r, "text/csv; charset=utf-8");
  httpd_resp_set_hdr(r, "Content-Disposition", "attachment; filename=\"cafes.csv\"");
  bool bien = trozo(r, ::espresso::csv_cabecera());
  uint32_t num = 0;
  while (bien) {
    Tiro t;
    ::espresso::Cata c;
    {
      LockGuard g(this->m_);
      const Tiro *s = this->q_.siguiente_a(num);
      if (s == nullptr)
        break;
      t = *s;
      c = this->q_.cata(t.cafe_id);
    }
    num = t.num;
    char fecha[24] = "";
    if (t.cuando) {
      const ESPTime f = ESPTime::from_epoch_local(t.cuando);
      snprintf(fecha, sizeof(fecha), "%04u-%02u-%02u %02u:%02u", (unsigned) f.year, (unsigned) f.month,
               (unsigned) f.day_of_month, (unsigned) f.hour, (unsigned) f.minute);
    }
    bien = trozo(r, ::espresso::csv_tiro(t, fecha, c));
  }
  if (bien)
    fin(r);
}

void Pagina::orden_(AsyncWebServerRequest *request) {
  httpd_req_t *r = *request;
  if (!request->hasHeader("X-Espresso")) {  // otra web no puede ponerla sin permiso (OPTIONS) del servidor
    responde(r, 400, "Falta X-Espresso");
    return;
  }
  static const char *const CAMPOS[] = {"que",  "cafe",    "nombre", "tueste", "dia",    "dosis", "ratio", "dmin",  "temp",
                                       "dial", "sabores", "acidez", "dulzor", "cuerpo", "nota",  "tiro",  "sabor", "fav"};
  // El servidor atiende las peticiones de una en una: el buzón está libre
  this->pedida_.campos.clear();
  for (const char *c : CAMPOS)
    if (request->hasArg(c))
      this->pedida_.campos.emplace_back(c, request->arg(c));
  this->estado_ = PEDIDA;
  const uint32_t t0 = millis();
  while (this->estado_ != HECHA) {
    if (millis() - t0 >= ESPERA_MS) {
      uint8_t e = PEDIDA;
      if (this->estado_.compare_exchange_strong(e, LIBRE)) {  // aún sin empezar: se retira y no se aplicará
        responde(r, 503, "La placa está ocupada: vuelve a intentarlo");
        return;
      }
    }
    vTaskDelay(1);
  }
  const ::espresso::Respuesta res = this->respuesta_;
  this->estado_ = LIBRE;
  responde(r, res.codigo, res.error, res.id);
}

// ---- Desde el loop ----

void Pagina::poner_aprendido(const ::espresso::Aprendido *a, int n) {
  LockGuard g(this->m_);
  for (int i = 0; i < ::espresso::Cafes::MAX; i++)
    this->foto_.aprendido[i] = i < n ? a[i] : ::espresso::Aprendido{};
}

void Pagina::fotografia_(const ::espresso::Cafes &cafes, const ::espresso::Flujo &flujo, int32_t hoy) {
  LockGuard g(this->m_);
  this->foto_.n = cafes.size();
  for (int i = 0; i < cafes.size(); i++)
    this->foto_.cafes[i] = cafes.at(i);
  this->foto_.en_uso = cafes.en_uso();
  this->foto_.hoy = hoy;
  this->foto_.puede = flujo.puede_gestionar();
  this->cambios_ = flujo.cambios();
}

bool Pagina::atender(::espresso::Cafes &cafes, ::espresso::Flujo &flujo, int32_t hoy) {
  if (flujo.cambios() != this->cambios_ || flujo.puede_gestionar() != this->foto_.puede || hoy != this->foto_.hoy)
    this->fotografia_(cafes, flujo, hoy);
  uint8_t e = PEDIDA;
  if (!this->estado_.compare_exchange_strong(e, TOMADA))
    return false;
  {
    LockGuard g(this->m_);
    this->respuesta_ = ::espresso::aplicar(this->pedida_, cafes, flujo, this->q_);
  }
  ESP_LOGD(TAG, "Orden del móvil: %d", this->respuesta_.codigo);
  this->fotografia_(cafes, flujo, hoy);  // antes de contestar: lo siguiente que pida el móvil ya lo trae
  this->estado_ = HECHA;
  return true;
}

}  // namespace esphome::espresso_app
