#include "almacen.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "esphome/core/log.h"

namespace esphome::espresso_app {

static const char *const TAG = "cuaderno";
static const char *const ESPACIO = "cuaderno";

using ::espresso::Cata;
using ::espresso::Cuaderno;
using ::espresso::Tiro;

// Cambiar Tiro o Cata exige subir la versión: lo que no cuadre se ignora al cargar
static constexpr uint32_t VERSION_CATA = 1;
struct TiroG {
  uint32_t version;
  Tiro t;
};
struct CataG {
  uint32_t version;
  Cata c;
};
struct HuellaG {
  uint32_t version;
  ::espresso::Huella h;
};

bool Almacen::abrir() {
  const esp_err_t e = nvs_open(ESPACIO, NVS_READWRITE, &this->h_);
  if (e != ESP_OK) {
    ESP_LOGE(TAG, "No se puede abrir el cuaderno: %s", esp_err_to_name(e));
    this->h_ = 0;
  }
  return this->h_ != 0;
}

void Almacen::cargar(Cuaderno &q, ::espresso::Huellas *hs) {
  if (this->h_ == 0)
    return;
  int tiros = 0, malos = 0;
  nvs_iterator_t it = nullptr;
  for (esp_err_t e = nvs_entry_find_in_handle(this->h_, NVS_TYPE_BLOB, &it); e == ESP_OK; e = nvs_entry_next(&it)) {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);
    const int n = atoi(info.key + 1);
    bool bien = false;
    if (info.key[0] == 't') {
      TiroG g;
      size_t tam = sizeof(g);
      bien = nvs_get_blob(this->h_, info.key, &g, &tam) == ESP_OK && tam == sizeof(g) &&
             ::espresso::actualizar_tiro(g.t, g.version);
      if (bien) {
        q.cargar_tiro(n, g.t);
        tiros++;
      }
    } else if (info.key[0] == 'c') {
      CataG g;
      size_t tam = sizeof(g);
      bien = n > 0 && n < 256 && nvs_get_blob(this->h_, info.key, &g, &tam) == ESP_OK && tam == sizeof(g) &&
             g.version == VERSION_CATA;
      if (bien)
        q.cargar_cata(n, g.c);
    } else if (info.key[0] == 'h' && hs != nullptr) {
      HuellaG g;
      size_t tam = sizeof(g);
      bien = n >= 0 && n < ::espresso::Huellas::MAX && nvs_get_blob(this->h_, info.key, &g, &tam) == ESP_OK &&
             tam == sizeof(g) && g.version == ::espresso::VERSION_HUELLA;
      if (bien)
        hs->cargar(n, g.h);
    }
    malos += !bien;
  }
  nvs_release_iterator(it);
  if (nvs_get_u32(this->h_, "sig", &this->sig_) == ESP_OK)
    q.cargar_siguiente(this->sig_);
  if (nvs_get_u8(this->h_, "id", &this->id_) == ESP_OK)
    q.cargar_ult_id(this->id_);
  ESP_LOGI(TAG, "Cuaderno cargado: %d tiros", tiros);
  if (malos)
    ESP_LOGW(TAG, "%d registros no se reconocen y se ignoran", malos);
}

Almacen::Paso Almacen::escribir_uno(Cuaderno &q, ::espresso::Huellas *hs) {
  if (this->h_ == 0)
    return Paso::Nada;
  char clave[8];
  esp_err_t e;
  const int h = q.sacar_tiro_sucio();
  const int c = h < 0 ? q.sacar_cata_sucia() : -1;
  const int r = h < 0 && c < 0 && hs != nullptr ? hs->sacar_sucia() : -1;
  if (h >= 0) {
    snprintf(clave, sizeof(clave), "t%d", h);
    const Tiro &t = q.hueco(h);
    if (t.num) {
      TiroG g;
      memset(&g, 0, sizeof(g));
      g.version = ::espresso::VERSION_TIRO;
      g.t = t;
      e = nvs_set_blob(this->h_, clave, &g, sizeof(g));
    } else {
      e = nvs_erase_key(this->h_, clave);
    }
  } else if (c >= 0) {
    snprintf(clave, sizeof(clave), "c%d", c);
    if (q.hay_cata(c)) {
      CataG g;
      memset(&g, 0, sizeof(g));
      g.version = VERSION_CATA;
      g.c = q.cata(c);
      e = nvs_set_blob(this->h_, clave, &g, sizeof(g));
    } else {
      e = nvs_erase_key(this->h_, clave);
    }
  } else if (r >= 0) {
    snprintf(clave, sizeof(clave), "h%d", r);
    if (hs->hueco(r).num) {
      HuellaG g;
      memset(&g, 0, sizeof(g));
      g.version = ::espresso::VERSION_HUELLA;
      g.h = hs->hueco(r);
      e = nvs_set_blob(this->h_, clave, &g, sizeof(g));
    } else {
      e = nvs_erase_key(this->h_, clave);
    }
  } else if (q.siguiente() != this->sig_) {
    // Solo hace falta si se borra el último tiro: al cargar, el contador ya sigue al mayor número que haya
    strcpy(clave, "sig");
    e = nvs_set_u32(this->h_, clave, q.siguiente());
    if (e == ESP_OK)
      this->sig_ = q.siguiente();
  } else if (q.ult_id() != this->id_) {
    strcpy(clave, "id");
    e = nvs_set_u8(this->h_, clave, q.ult_id());
    if (e == ESP_OK)
      this->id_ = q.ult_id();
  } else {
    return Paso::Nada;
  }
  if (e == ESP_ERR_NVS_NOT_FOUND)
    e = ESP_OK;  // borrar lo que nunca se llegó a escribir
  if (e == ESP_OK)
    e = nvs_commit(this->h_);
  if (e == ESP_OK)
    return Paso::Escrito;
  ESP_LOGW(TAG, "No se pudo escribir %s: %s", clave, esp_err_to_name(e));
  if (h >= 0)
    q.marcar_tiro_sucio(h);
  else if (c >= 0)
    q.marcar_cata_sucia(c);
  else if (r >= 0)
    hs->marcar_sucia(r);
  else
    this->sig_ = this->id_ = 0;
  return Paso::Fallo;
}

}  // namespace esphome::espresso_app
