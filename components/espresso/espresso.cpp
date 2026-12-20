#include "espresso.h"

#include <esp_heap_caps.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <ping/ping_sock.h>

#include <cmath>
#include <cstddef>
#include <cstring>
#include <new>

#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "zz_ui_prep_util.h"
#ifdef USE_WIFI
#include "esphome/components/wifi/wifi_component.h"
#endif

namespace esphome::espresso_app {

static const char *const TAG = "espresso";

using ::espresso::Cafe;
using ::espresso::Evento;
using ::espresso::Tueste;

void Espresso::set_dot(timemore_dot::TimemoreDot *dot) {
  this->dot_ = dot;
  dot->set_listener(this);
}

void Espresso::set_fuente(int i, font::Font *f) {
  if (i >= 0 && i < N_FUENTES)
    this->ui_.contexto().fuentes[i] = f->get_lv_font();
}

void Espresso::set_panel(display::Display *panel) {
  this->ui_.contexto().enviar = [panel](int y1, int y2, const uint16_t *fila1) {
    panel->draw_pixels_at(0, y1, ::espresso::ui::ANCHO, y2 - y1 + 1, reinterpret_cast<const uint8_t *>(fila1),
                          display::COLOR_ORDER_RGB, display::COLOR_BITNESS_565, false, 0, 0, 0);
  };
}

float Espresso::volumen() const { return static_cast<float>(this->vol_) / NIVELES_VOL; }

void Espresso::set_volumen(uint8_t nivel) {
  this->vol_ = nivel > NIVELES_VOL ? NIVELES_VOL : nivel;
  this->ui_.contexto().volumen = this->vol_;
  this->guardar();
}

bool Espresso::sacar_evento(Evento &e) {
  if (this->cola_n_ == 0)
    return false;
  e = this->cola_[this->cola_i_];
  this->cola_i_ = (this->cola_i_ + 1) % COLA;
  this->cola_n_--;
  return true;
}

void Espresso::encolar_(Evento e) {
  if (this->cola_n_ == COLA) {  // llena: se descarta el más antiguo
    this->cola_i_ = (this->cola_i_ + 1) % COLA;
    this->cola_n_--;
  }
  this->cola_[(this->cola_i_ + this->cola_n_) % COLA] = e;
  this->cola_n_++;
}

// ---- Dot ----
void Espresso::on_weight(float grams, float flow, uint32_t ms) {
  (void) flow;
  this->flujo_.peso(grams, ms);
  this->ui_.peso(grams);
}
void Espresso::on_battery(int percent) { this->flujo_.bateria(percent); }
void Espresso::on_connection(bool connected) {
  (void) connected;  // la pérdida de báscula la decide Flujo con tick() al no llegar tramas
}

// ---- Hora ----
// Días desde 1970 de la fecha local (algoritmo de Howard Hinnant); -1 si no hay hora de red.
int32_t Espresso::dia_actual_() const {
  if (this->reloj_ == nullptr)
    return -1;
  auto t = this->reloj_->now();
  if (!t.is_valid())
    return -1;
  int y = t.year;
  const int m = t.month, d = t.day_of_month;
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const int yoe = y - era * 400;
  const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

// ---- Persistencia ----
uint32_t Espresso::crc_(const Guardado &g) {
  const uint8_t *p = reinterpret_cast<const uint8_t *>(&g) + offsetof(Guardado, n);
  const size_t n = sizeof(Guardado) - offsetof(Guardado, n);
  uint32_t h = 2166136261u;  // FNV-1a
  for (size_t i = 0; i < n; i++)
    h = (h ^ p[i]) * 16777619u;
  return h;
}

void Espresso::capturar_(Guardado &g) const {
  memset(&g, 0, sizeof(g));
  g.version = VERSION_PREFS;
  g.n = this->cafes_.size();
  g.en_uso = this->cafes_.en_uso();
  g.volumen = this->vol_;
  g.vol_v2 = 3;  // ver Guardado::vol_v2
  g.margen = this->flujo_.margen();
  g.tiros = this->flujo_.tiros();
  g.lavar_cada = this->flujo_.lavar_cada();
  for (int i = 0; i < g.n; i++) {
    const Cafe &c = this->cafes_.at(i);
    CafeG &o = g.cafes[i];
    strncpy(o.nombre, c.nombre, sizeof(o.nombre) - 1);
    o.tueste = static_cast<uint8_t>(c.tueste);
    o.d_min = c.d_min;
    o.temp = c.temp;
    o.id = c.id;
    o.dia_tueste = c.dia_tueste;
    o.dosis = c.dosis;
    o.ratio = c.ratio;
    o.dial = c.dial;
  }
  g.crc = crc_(g);
}

// Solo lo estructural invalida todo (otra versión, CRC roto, número de cafés imposible): un campo suelto fuera de rango
// (p. ej. un valor puesto desde la web con una versión anterior) se recorta en restaurar_() sin tirar los demás datos.
bool Espresso::valido_(const Guardado &g) {
  if (g.version != VERSION_PREFS || g.crc != crc_(g))
    return false;
  return g.n >= 1 && g.n <= ::espresso::Cafes::MAX;
}

bool Espresso::restaurar_(const Guardado &g) {
  if (!valido_(g))
    return false;
  Cafe v[::espresso::Cafes::MAX];
  for (int i = 0; i < g.n; i++) {
    const CafeG &c = g.cafes[i];
    v[i] = Cafe{};
    memcpy(v[i].nombre, c.nombre, sizeof(c.nombre));
    v[i].nombre[sizeof(v[i].nombre) - 1] = 0;
    v[i].tueste = static_cast<Tueste>(c.tueste);
    v[i].dia_tueste = c.dia_tueste;
    v[i].dosis = c.dosis;
    v[i].ratio = c.ratio;
    v[i].d_min = c.d_min;
    v[i].temp = c.temp;
    v[i].id = c.id;
    v[i].dial = c.dial;
    ::espresso::sanear(v[i]);  // cada campo fuera de rango se recorta por separado
  }
  if (!this->cafes_.cargar(v, g.n, g.en_uso < g.n ? g.en_uso : 0))
    return false;
  float margen = std::isfinite(g.margen) ? g.margen : 1.5f;
  if (g.vol_v2 < 2 && margen > 3.95f)  // tope alcanzado cuando aún se aprendía de tiros de prueba imposibles
    margen = 1.5f;
  if (g.vol_v2 < 3)  // el margen se guardaba en g: a segundos
    margen = ::espresso::antic_desde_gramos(margen);
  this->flujo_.cargar(margen, g.tiros, g.lavar_cada);
  if (g.vol_v2 == 0) {  // guardado antiguo: 0 mudo, 1 bajo, 2 alto -> 0 / 3 / 6
    static constexpr uint8_t ANTIGUO[3] = {0, 3, 6};
    this->vol_ = ANTIGUO[g.volumen > 2 ? 2 : g.volumen];
  } else {
    this->vol_ = g.volumen > NIVELES_VOL ? NIVELES_VOL : g.volumen;
  }
  return true;
}

void Espresso::guardar_ahora_(bool forzar) {
  const uint32_t ms = millis();
  if (!forzar && ms - this->ult_guardado_ < GUARDAR_CADA_MS)
    return;
  this->ult_guardado_ = ms;
  Guardado g;
  this->capturar_(g);
  if (memcmp(&g, &this->ultimo_, sizeof(g)) == 0)
    return;  // nada cambió
  if (this->pref_.save(&g)) {
    global_preferences->sync();
    this->ultimo_ = g;
    ESP_LOGD(TAG, "Preferencias guardadas (%d cafés)", (int) g.n);
  } else {
    ESP_LOGW(TAG, "No se pudieron guardar las preferencias");
  }
}

// ---- Ciclo de vida ----
void Espresso::setup() {
  this->pref_ = global_preferences->make_preference<Guardado>(0x45535052u);
  Guardado g;
  memset(&g, 0, sizeof(g));
  if (this->pref_.load(&g) && this->restaurar_(g)) {
    this->ultimo_ = g;
    ESP_LOGI(TAG, "Preferencias cargadas: %d cafés", (int) g.n);
  } else {
    ESP_LOGW(TAG, "Sin preferencias válidas: 3 cafés de ejemplo");  // Cafes ya arranca con los ejemplos
  }
  auto &ctx = this->ui_.contexto();
  ctx.flujo = &this->flujo_;
  ctx.cafes = &this->cafes_;
  ctx.volumen = this->vol_;
  this->datos_->pref_apagar = global_preferences->make_preference<uint32_t>(0x41504147u);
  uint32_t m = 0;
  if (this->datos_->pref_apagar.load(&m) && m <= 255 && ::espresso::Reposo::valido((uint8_t) m))
    ctx.apagar_min = (uint8_t) m;
  this->datos_->apagar_min = ctx.apagar_min;
  this->datos_->pref_vasito = global_preferences->make_preference<float>(0x56415349u);
  float vas = 0;
  if (this->datos_->pref_vasito.load(&vas))
    this->flujo_.cargar_vasito(vas);
  this->datos_->vasito = this->flujo_.vasito();
  ctx.url = std::string("http://") + App.get_name() + ".local/cafe";
  this->ult_guardado_ = millis();
  this->iniciar_cuaderno_();
}

// ---- Cuaderno de tiros ----
void Espresso::iniciar_cuaderno_() {
  using ::espresso::Cuaderno;
  using ::espresso::Tiro;
  void *tiros = heap_caps_malloc(sizeof(Tiro) * Cuaderno::MAX, MALLOC_CAP_SPIRAM);
  void *q = heap_caps_malloc(sizeof(Cuaderno), MALLOC_CAP_SPIRAM);
  if (tiros == nullptr || q == nullptr) {
    ESP_LOGE(TAG, "Sin memoria para el cuaderno: los tiros no se guardarán");
    heap_caps_free(tiros);
    heap_caps_free(q);
    return;
  }
  this->libreta_().cuaderno = new (q) Cuaderno(static_cast<Tiro *>(tiros));
  void *hs = heap_caps_malloc(sizeof(::espresso::Huellas), MALLOC_CAP_SPIRAM);
  void *ul = heap_caps_malloc(sizeof(::espresso::Huella), MALLOC_CAP_SPIRAM);
  if (hs != nullptr && ul != nullptr) {
    this->libreta_().huellas = new (hs) ::espresso::Huellas();
    this->libreta_().ultima = static_cast<::espresso::Huella *>(ul);
    memset(ul, 0, sizeof(::espresso::Huella));
  } else {
    ESP_LOGW(TAG, "Sin memoria para las curvas de referencia");
    heap_caps_free(hs);
    heap_caps_free(ul);
  }
  if (this->libreta_().almacen.abrir())
    this->libreta_().almacen.cargar(*this->libreta_().cuaderno, this->libreta_().huellas);
  if (const Tiro *u = this->libreta_().cuaderno->ultimo(0); u != nullptr && !(u->marcas & ::espresso::SIN_VUELTA))
    this->flujo_.cargar_ult_dial(u->dial / 100.f);
  if (const Tiro *u = this->libreta_().cuaderno->ultimo(0); u != nullptr && u->temp > 0)
    this->flujo_.cargar_ult_temp(u->temp);
  this->asignar_ids_();
  this->libreta_().pagina = new Pagina(*this->libreta_().cuaderno, this->libreta_().mutex);  // NOLINT: vive siempre
  web_server_base::global_web_server_base->add_handler(this->libreta_().pagina);
}

// Los cafés se crean y eliminan desde la pantalla, la web antigua y el móvil: aquí se les da identificador a todos.
void Espresso::asignar_ids_() {
  LockGuard g(this->libreta_().mutex);
  if (this->libreta_().cuaderno->asignar_ids(this->cafes_))
    this->guardar();
  else if (!this->libreta_().cuaderno->sucio())
    return;
  this->cambio_cuaderno_();  // identificador nuevo, o la cata de un café eliminado por borrar
}

bool Espresso::casa_cambio() {
  ::espresso::Casa c = ::espresso::casa(this->libreta_().cuaderno, this->cafes_.at(this->cafes_.en_uso()), this->libreta_().hoy,
                                        this->flujo_.tiros(), this->flujo_.lavar_cada(), this->libreta_().cambios);
  if (this->datos_->hay_casa && ::espresso::iguales(c, this->datos_->casa))
    return false;
  this->datos_->casa = std::move(c);
  return this->datos_->hay_casa = true;
}

// Punto único por el que pasa todo cambio del cuaderno. El contador avisa a Home Assistant de que hay algo que copiar.
void Espresso::cambio_cuaderno_(bool tiro) {
  this->libreta_().cambios++;
  if (this->libreta_().escribir && !tiro)
    return;  // el plazo no se alarga aunque sigan llegando cambios
  this->libreta_().escribir = true;
  this->libreta_().escribir_ms = millis() + Libreta::ESCRIBIR_TRAS_MS;  // la flash para la CPU: que no corte el sonido del final
}

void Espresso::aprende_molino_() {
  const ::espresso::Cuaderno &q = *this->libreta_().cuaderno;
  const auto *t = q.tiro(this->libreta_().ult_tiro);
  const float s = t != nullptr ? q.s_por_numero(t->cafe_id) : 0.f;
  this->flujo_.cargar_s_num(s);
  this->flujo_.cargar_previos(t != nullptr ? ::espresso::previos(q, *t) : ::espresso::Previos{});
  ESP_LOGI(TAG, "Molino: %.1f s por numero con este cafe (0 = aun no se sabe)", s);
}

// Cada segundo mira si ha cambiado algo de lo que depende (cuaderno, día, cafés y recetas) y solo entonces recalcula el
// mejor momento de cada café, la previsión del molino y el consejo del último tiro: recorrer el cuaderno cuesta algo y
// no debe coincidir con cada trama de un tiro. Solo el loop escribe en el cuaderno, así que se lee sin mutex.
void Espresso::aprende_cafes_() {
  if (this->libreta_().cuaderno == nullptr)
    return;
  uint32_t h = 2166136261u;  // FNV-1a de lo que cuenta
  auto mezcla = [&h](const void *p, size_t n) {
    for (size_t i = 0; i < n; i++)
      h = (h ^ static_cast<const uint8_t *>(p)[i]) * 16777619u;
  };
  mezcla(&this->libreta_().cambios, sizeof(uint32_t));
  mezcla(&this->libreta_().hoy, sizeof(int32_t));
  const int en_uso = this->cafes_.en_uso();
  mezcla(&en_uso, sizeof en_uso);
  for (int i = 0; i < this->cafes_.size(); i++) {
    const Cafe &c = this->cafes_.at(i);
    const float f[3] = {c.ratio, c.dial, c.dosis};
    const uint8_t b[4] = {c.id, c.d_min, c.temp, static_cast<uint8_t>(c.tueste)};
    mezcla(f, sizeof f);
    mezcla(b, sizeof b);
  }
  if (h == this->aprendido_h_)
    return;
  this->aprendido_h_ = h;

  const ::espresso::Cuaderno &q = *this->libreta_().cuaderno;
  ::espresso::Flujo::Puntos p;
  ::espresso::Aprendido a[::espresso::Cafes::MAX];
  for (int i = 0; i < this->cafes_.size() && i < ::espresso::Cafes::MAX; i++) {
    const Cafe &c = this->cafes_.at(i);
    p.id[p.n] = c.id;
    p.p[p.n++] = ::espresso::punto(c, q.cata(c.id));
    a[i] = ::espresso::aprendido(q, c, this->libreta_().hoy);
  }
  this->flujo_.cargar_puntos(p);
  ::espresso::Pista pi = ::espresso::pista(q, this->cafes_.at(en_uso), this->libreta_().hoy);
  this->flujo_.cargar_pista(pi);
  if (this->libreta_().pagina != nullptr)
    this->libreta_().pagina->poner_aprendido(a, p.n);
}

void Espresso::revisar_huellas_() {
  Libreta &l = this->libreta_();
  if (l.huellas == nullptr || l.cuaderno == nullptr)
    return;
  if (l.huellas->revisar(*l.cuaderno, this->cafes_, l.ultima)) {
    ESP_LOGI(TAG, "Curvas de referencia al día (último tiro: %u)", (unsigned) (l.ultima != nullptr ? l.ultima->num : 0));
    this->cambio_cuaderno_();
  }
}

void Espresso::poner_referencia_() {
  Libreta &l = this->libreta_();
  if (l.huellas == nullptr)
    return;
  const ::espresso::Paso p = this->flujo_.paso();
  if (p == ::espresso::Paso::Extraccion || p == ::espresso::Paso::Resultado)
    return;  // durante el tiro y su resultado se queda la de antes, aunque el tiro pase a ser el mejor
  const uint8_t id = this->cafes_.at(this->cafes_.en_uso()).id;
  if (id == l.ref_cafe && l.huellas->version() == l.huellas_v)
    return;
  l.ref_cafe = id;
  l.huellas_v = l.huellas->version();
  this->flujo_.referencia(l.huellas->de(id));
}

void Espresso::mover_cuaderno_(uint32_t ms) {
  if (this->libreta_().cuaderno == nullptr)
    return;
  ::espresso::Cuaderno &q = *this->libreta_().cuaderno;

  ::espresso::Tiro t;
  if (this->flujo_.sacar_tiro(t)) {
    this->asignar_ids_();  // por si el café se acaba de crear
    if (this->reloj_ != nullptr) {
      const auto ahora = this->reloj_->now();
      if (ahora.is_valid())
        t.cuando = static_cast<uint32_t>(ahora.timestamp);
    }
    {
      LockGuard g(this->libreta_().mutex);
      this->libreta_().ult_tiro = q.anadir(t);
    }
    ESP_LOGI(TAG, "Tiro %u guardado: %u.%u g en %u.%u s", (unsigned) this->libreta_().ult_tiro, t.taza / 10u, t.taza % 10u, t.seg / 10u,
             t.seg % 10u);
    this->cambio_cuaderno_(true);
    this->aprende_molino_();
    if (this->libreta_().ultima != nullptr)
      *this->libreta_().ultima = this->flujo_.huella_tiro(this->libreta_().ult_tiro);
    this->revisar_huellas_();
  }
  ::espresso::SaborTiro s;
  if (this->flujo_.sacar_sabor(s)) {
    if (const auto *u = q.tiro(this->libreta_().ult_tiro)) {
      t = *u;
      t.sabor = s;
      LockGuard g(this->libreta_().mutex);
      q.cambiar(t.num, t);
    }
    this->cambio_cuaderno_();
    this->aprende_molino_();
    this->revisar_huellas_();
  }
  if (this->flujo_.cambios() != this->libreta_().cambios_ids) {
    this->libreta_().cambios_ids = this->flujo_.cambios();
    this->asignar_ids_();
  }
  if (this->libreta_().pagina->atender(this->cafes_, this->flujo_, this->libreta_().hoy)) {
    this->guardar();
    this->cambio_cuaderno_();
    this->aprende_molino_();  // se pudo corregir o borrar un tiro
    this->revisar_huellas_();  // o marcarlo favorito, o eliminar un café
  }
  this->poner_referencia_();

  // Un registro por vuelta y nunca durante la extracción
  if (this->libreta_().escribir && static_cast<int32_t>(ms - this->libreta_().escribir_ms) >= 0 &&
      this->flujo_.paso() != ::espresso::Paso::Extraccion) {
    switch (this->libreta_().almacen.escribir_uno(q, this->libreta_().huellas)) {
      case Almacen::Paso::Nada: this->libreta_().escribir = false; break;
      case Almacen::Paso::Escrito: break;
      case Almacen::Paso::Fallo: this->libreta_().escribir_ms = ms + Libreta::REINTENTAR_MS; break;
    }
  }
}

void Espresso::dump_config() {
  ESP_LOGCONFIG(TAG, "Espresso: flujo, UI y preferencias (v%u)", (unsigned) VERSION_PREFS);
  const Red &r = this->datos_->red;
  if (r.reconexiones)
    ESP_LOGCONFIG(TAG, "  Wi-Fi reconectado %u veces porque el router no contestaba; la última, hace %u min",
                  (unsigned) r.reconexiones, (unsigned) ((millis() - r.ult_ms) / 60000));
}

// Copia el estado del Wi-Fi al contexto de la UI (pantallas Móvil y Cafés).
void Espresso::mirar_red_() {
#ifdef USE_WIFI
  auto *w = wifi::global_wifi_component;
  if (w == nullptr)
    return;
  using ::espresso::ui::Red;
  auto &ctx = this->ui_.contexto();
  const Red antes = ctx.red;
  ctx.red = w->is_connected() ? Red::Conectada : (w->has_sta() ? Red::Buscando : Red::SinRed);
  ctx.ap = w->is_ap_active();
  ctx.ap_nombre = App.get_name();
  if (ctx.red == Red::Conectada) {
    // Preguntar el nombre de la red va por RPC al C6 y bloquea hasta 5 s si la radio está cargada: solo al conectar
    if (antes != ctx.red) {
      char ssid[wifi::SSID_BUFFER_SIZE];
      ctx.red_nombre = w->wifi_ssid_to(ssid);
    }
    for (auto &ip : w->get_ip_addresses()) {
      if (!ip.is_set() || !ip.is_ip4())
        continue;
      char buf[network::IP_ADDRESS_BUFFER_SIZE];
      ctx.url = std::string("http://") + ip.str_to(buf) + "/cafe";
      break;
    }
    if (antes != ctx.red)
      ESP_LOGI(TAG, "Wi-Fi conectado: %s", ctx.url.c_str());
  }
#endif
}

// Tres pings al router en su propia tarea; el resultado queda en red.router. false si no se pudo lanzar.
bool Espresso::preguntar_router_() {
  esp_netif_ip_info_t ip;
  esp_netif_t *n = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  if (n == nullptr || esp_netif_get_ip_info(n, &ip) != ESP_OK || ip.gw.addr == 0)
    return false;
  esp_ping_config_t c = ESP_PING_DEFAULT_CONFIG();
  c.count = 3;
  c.timeout_ms = 2000;
  IP_ADDR4(&c.target_addr, esp_ip4_addr1(&ip.gw), esp_ip4_addr2(&ip.gw), esp_ip4_addr3(&ip.gw), esp_ip4_addr4(&ip.gw));
  esp_ping_callbacks_t cb = {};
  cb.cb_args = &this->datos_->red;
  cb.on_ping_end = [](esp_ping_handle_t h, void *arg) {
    uint32_t recibidos = 0;
    esp_ping_get_profile(h, ESP_PING_PROF_REPLY, &recibidos, sizeof(recibidos));
    static_cast<Red *>(arg)->router = recibidos ? Red::CONTESTA : Red::CALLA;
    esp_ping_delete_session(h);
  };
  esp_ping_handle_t h;
  if (esp_ping_new_session(&c, &cb, &h) != ESP_OK)
    return false;
  if (esp_ping_start(h) != ESP_OK) {
    esp_ping_delete_session(h);
    return false;
  }
  return true;
}

void Espresso::vigilar_red_(uint32_t ms) {
#ifdef USE_WIFI
  using Accion = ::espresso::VigiaRed::Accion;
  Red &r = this->datos_->red;
  auto *w = wifi::global_wifi_component;
  if (w == nullptr)
    return;
  const uint8_t x = r.router.exchange(Red::ESPERANDO);
  if (x != Red::ESPERANDO) {
    if (x == Red::CALLA)
      ESP_LOGW(TAG, "El router no contesta");
    r.vigia.respuesta(x == Red::CONTESTA);
  }
  const Accion a = r.vigia.mirar(ms, w->is_connected(), this->flujo_.puede_gestionar());
  if (a == Accion::Preguntar) {
    this->preguntar_router_();  // si no se pudo lanzar, cuenta como sin respuesta al cabo de un minuto
  } else if (a == Accion::Reconectar) {
    // Para saber la causa: si la radio contesta y aún ve al router, la avería está entre ellos; si no, en la radio
    wifi_ap_record_t ap = {};
    const esp_err_t e = esp_wifi_sta_get_ap_info(&ap);
    ESP_LOGW(TAG, "Wi-Fi conectado pero sin respuesta: se reconecta (radio: %s, %d dBm, canal %u)", esp_err_to_name(e),
             ap.rssi, ap.primary);
    r.reconexiones++;
    r.ult_ms = ms;
    w->disable();
    this->set_timeout("wifi", 2000, [w]() { w->enable(); });
  }
#endif
}

void Espresso::loop() {
  const uint32_t ms = millis();

  this->flujo_.tick(ms);
  if (ms - this->ult_hoy_ >= 1000 || this->ult_hoy_ == 0) {
    this->ult_hoy_ = ms ? ms : 1;
    this->libreta_().hoy = this->dia_actual_();
    this->flujo_.hoy(this->libreta_().hoy);
    this->aprende_cafes_();
    this->mirar_red_();
    this->vigilar_red_(ms);
  }
  if (this->flujo_.sacar_tara() && this->dot_ != nullptr)
    this->dot_->tare();

  // La UI se crea cuando LVGL ya tiene pantalla (lvgl se inicia antes, pero sin asumir el orden).
  if (!this->ui_lista_ && ms > 1500 && lv_display_get_default() != nullptr) {
    this->ui_.iniciar();
    this->ui_lista_ = true;
    this->medidor_.iniciar();
    ESP_LOGI(TAG, "UI creada");
  }
  if (this->ui_lista_) {
    this->ui_.cada_cuadro(ms);
    this->medidor_.informar(ms, this->flujo_.paso());
    auto &ctx = this->ui_.contexto();
    if (const float l = this->ui_.luz(); l != this->datos_->luz_puesta) {
      this->datos_->luz_puesta = l;
      if (this->datos_->luz != nullptr)
        this->datos_->luz->set_level(l);
    }
    if (::espresso::ui::Ui::Medida m; this->ui_.sacar_medida(m))
      ESP_LOGI(TAG, "Encendido: %u cuadros en %u ms, pausa max %u ms, componer max %.1f ms, enviar max %.1f ms, foto %u ms", (unsigned) m.cuadros,
               (unsigned) m.ms, (unsigned) m.pausa_ms, m.max_us / 1000.0f, m.enviar_us / 1000.0f, (unsigned) m.foto_ms);
    if (ctx.volumen != this->vol_) {  // el botón de volumen de la pantalla Dosis
      this->vol_ = ctx.volumen > NIVELES_VOL ? NIVELES_VOL : ctx.volumen;
      this->encolar_(Evento::EnSuPunto);
      this->guardar();
    }
    if (int &s = ::espresso::ui::sonido_pendiente(); s >= 0) {  // pantalla Sonidos: muestra pedida
      this->encolar_(static_cast<Evento>(s));
      s = -1;
    }
  }

  this->mover_cuaderno_(ms);

  while (this->flujo_.hay_evento())
    this->encolar_(this->flujo_.sacar_evento());
  this->altavoz_.actualizar(*this);

  if (this->guardar_pendiente_ || ms - this->ult_guardado_ >= GUARDAR_CADA_MS) {
    this->guardar_pendiente_ = false;
    if (const uint32_t m = this->ui_.contexto().apagar_min; m != this->datos_->apagar_min) {
      this->datos_->apagar_min = m;
      this->datos_->pref_apagar.save(&m);
      global_preferences->sync();
    }
    if (const float g = this->flujo_.vasito(); std::fabs(g - this->datos_->vasito) >= 0.5f) {
      this->datos_->vasito = g;
      this->datos_->pref_vasito.save(&g);
      global_preferences->sync();
      ESP_LOGI(TAG, "Vasito del molino: %.1f g", g);
    }
    this->guardar_ahora_(false);
  }
}

void Espresso::on_shutdown() {
  this->guardar_ahora_(true);
  if (this->libreta_().cuaderno != nullptr)
    while (this->libreta_().almacen.escribir_uno(*this->libreta_().cuaderno, this->libreta_().huellas) == Almacen::Paso::Escrito) {
    }
}

}  // namespace esphome::espresso_app
