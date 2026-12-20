#include "cuaderno.h"

#include <cmath>
#include <cstring>

namespace espresso {

const char* const SABORES[N_SABORES] = {"Floral",  "Cítrico",   "Fruta roja",   "Fruta madura", "Miel",
                                        "Caramelo", "Chocolate", "Frutos secos", "Especias",     "Tostado"};

// Bytes de la letra UTF-8 que empieza en s, o 0 si no es válida
static int letra(const uint8_t* s) {
  const uint8_t a = s[0];
  if (a < 0x80) return a < 0x20 || a == 0x7F ? 0 : 1;
  const int n = a >= 0xC2 && a < 0xE0 ? 2 : (a >= 0xE0 && a < 0xF0 ? 3 : (a >= 0xF0 && a < 0xF5 ? 4 : 0));
  for (int i = 1; i < n; i++)
    if ((s[i] & 0xC0) != 0x80) return 0;  // también para en el fin de cadena
  if ((a == 0xE0 && s[1] < 0xA0) || (a == 0xED && s[1] > 0x9F) || (a == 0xF0 && s[1] < 0x90) || (a == 0xF4 && s[1] > 0x8F))
    return 0;
  return n;
}

bool actualizar_tiro(Tiro& t, uint32_t version) {
  if (version == 1) {
    t.dial *= 10;  // iba en décimas
    t.marcas |= SIN_VUELTA;
  }
  return version == 1 || version == VERSION_TIRO;
}

void copia_utf8(char* dst, size_t cap, const char* src) {
  if (cap == 0) return;
  const uint8_t* s = reinterpret_cast<const uint8_t*>(src ? src : "");
  size_t o = 0;
  while (*s) {
    const int n = letra(s), ocupa = n ? n : 1;
    if (o + ocupa > cap - 1) break;
    if (n) std::memcpy(dst + o, s, n);
    else dst[o] = ' ';
    o += ocupa;
    s += ocupa;
  }
  dst[o] = 0;
}

Cuaderno::Cuaderno(Tiro* mem) : t_(mem) { std::memset(static_cast<void*>(t_), 0, sizeof(Tiro) * MAX); }

void Cuaderno::cargar_tiro(int hueco, const Tiro& t) {
  if (hueco < 0 || hueco >= MAX || t.num == 0) return;
  Tiro& d = t_[hueco];
  d = t;
  d.nombre[sizeof(d.nombre) - 1] = 0;
  d.nota[sizeof(d.nota) - 1] = 0;
  if (d.sabor > SaborTiro::Amargo) d.sabor = SaborTiro::SinMarcar;
  cargar_siguiente(d.num + 1);
}

void Cuaderno::cargar_siguiente(uint32_t num) {
  if (num > sig_) sig_ = num;
}

uint32_t Cuaderno::anadir(Tiro t) {
  int libre = -1, viejo = -1;
  for (int i = 0; i < MAX; i++) {
    if (t_[i].num == 0) {
      if (libre < 0) libre = i;
    } else if (!(t_[i].marcas & FAVORITO) && (viejo < 0 || t_[i].num < t_[viejo].num)) {
      viejo = i;
    }
  }
  const int h = libre >= 0 ? libre : viejo;  // siempre hay uno: los favoritos son como mucho MAX_FAV
  if (h < 0) return 0;
  t.num = sig_++;
  t_[h] = t;
  tiro_sucio_[h] = true;
  return t.num;
}

Tiro* Cuaderno::busca(uint32_t num) const {
  if (num == 0) return nullptr;
  for (int i = 0; i < MAX; i++)
    if (t_[i].num == num) return &t_[i];
  return nullptr;
}

const Tiro* Cuaderno::tiro(uint32_t num) const { return busca(num); }

const Tiro* Cuaderno::ultimo(uint8_t cafe_id) const {
  const Tiro* r = nullptr;
  for (int i = 0; i < MAX; i++)
    if (t_[i].num && (!cafe_id || t_[i].cafe_id == cafe_id) && (!r || t_[i].num > r->num)) r = &t_[i];
  return r;
}

const Tiro* Cuaderno::mejor(uint8_t cafe_id) const {
  const Tiro *fav = nullptr, *rico = nullptr;
  for (int i = 0; i < MAX; i++) {
    const Tiro& t = t_[i];
    if (!t.num || t.cafe_id != cafe_id || (t.marcas & (PRUEBA | RARO))) continue;
    if ((t.marcas & FAVORITO) && (!fav || t.num > fav->num)) fav = &t;
    if (t.sabor == SaborTiro::Rico && t.en_diana() && (!rico || t.num > rico->num)) rico = &t;
  }
  return fav ? fav : rico;
}

float Cuaderno::s_por_numero(uint8_t cafe_id) const {
  constexpr int USAR = 12, MIRAR = 30;             // los más recientes: el café envejece
  constexpr float CERCA = 5.f, ABANICO = 0.5f;     // números: más lejos es otra vuelta mal apuntada; más cerca, ruido
  constexpr float MOLIDO = 7.f;                    // décimas de g
  constexpr float S_MIN = 2.f, S_MAX = 25.f;       // s por número creíbles
  if (!cafe_id) return 0.f;
  float x[USAR], y[USAR], mx = 0, my = 0, lo = 0, hi = 0;
  const Tiro* ref = nullptr;
  int n = 0;
  uint32_t antes = 0;
  for (int k = 0; k < MIRAR && n < USAR; k++) {
    const Tiro* t = nullptr;
    for (int i = 0; i < MAX; i++)
      if (t_[i].num && t_[i].cafe_id == cafe_id && (!antes || t_[i].num < antes) && (!t || t_[i].num > t->num)) t = &t_[i];
    if (!t) break;
    antes = t->num;
    if ((t->marcas & (RARO | SIN_VUELTA)) || !t->seg || !t->taza || !t->molido) continue;
    // El agua pasó por un lado: ese tiempo no lo da la molienda (consejo.cpp: «Reparte mejor el café»)
    if (!t->en_diana() && t->sabor == (t->seg < t->d_min * 10 ? SaborTiro::Amargo : SaborTiro::Acido)) continue;
    if (!ref) ref = t;
    const float dial = t->dial / 100.f;
    if (std::fabs(dial - ref->dial / 100.f) > CERCA || std::fabs((float) t->molido - (float) ref->molido) > MOLIDO) continue;
    x[n] = dial;
    y[n] = t->seg / 10.f * ref->ratio_real() / t->ratio_real();  // más agua tarda más: todos al ratio del último
    lo = n ? std::fmin(lo, dial) : dial;
    hi = n ? std::fmax(hi, dial) : dial;
    mx += x[n];
    my += y[n++];
  }
  if (n < 2 || hi - lo < ABANICO - 0.001f) return 0.f;
  mx /= n;
  my /= n;
  float xy = 0, xx = 0;
  for (int i = 0; i < n; i++) {
    xy += (x[i] - mx) * (y[i] - my);
    xx += (x[i] - mx) * (x[i] - mx);
  }
  const float s = -xy / xx;  // dial más bajo = más fino = más lento
  return s >= S_MIN && s <= S_MAX ? s : 0.f;
}

int Cuaderno::cuenta(uint8_t cafe_id) const {
  int n = 0;
  for (int i = 0; i < MAX; i++) n += t_[i].num && t_[i].cafe_id == cafe_id;
  return n;
}

int Cuaderno::pagina(uint8_t cafe_id, uint32_t antes, Tiro* out, int n) const {
  int k = 0;
  for (; k < n; k++) {
    const Tiro* r = nullptr;
    for (int i = 0; i < MAX; i++) {
      const Tiro& t = t_[i];
      if (t.num && t.cafe_id == cafe_id && (antes == 0 || t.num < antes) && (!r || t.num > r->num)) r = &t;
    }
    if (!r) break;
    out[k] = *r;
    antes = r->num;
  }
  return k;
}

const Tiro* Cuaderno::siguiente_a(uint32_t num) const {
  const Tiro* r = nullptr;
  for (int i = 0; i < MAX; i++)
    if (t_[i].num > num && (!r || t_[i].num < r->num)) r = &t_[i];
  return r;
}

bool Cuaderno::puede_favorito() const {
  int n = 0;
  for (int i = 0; i < MAX; i++) n += t_[i].num && (t_[i].marcas & FAVORITO);
  return n < MAX_FAV;
}

bool Cuaderno::cambiar(uint32_t num, const Tiro& t) {
  Tiro* d = busca(num);
  if (!d) return false;
  const bool fav = t.marcas & FAVORITO;
  if (fav && !(d->marcas & FAVORITO) && !puede_favorito()) return false;
  d->marcas = (uint8_t) ((d->marcas & ~FAVORITO) | (fav ? FAVORITO : 0));
  d->sabor = t.sabor;
  if (d->dial != t.dial || !(t.marcas & SIN_VUELTA)) d->marcas &= (uint8_t) ~SIN_VUELTA;
  d->dial = t.dial;
  d->temp = t.temp;
  std::memcpy(d->nota, t.nota, sizeof d->nota);
  d->nota[sizeof(d->nota) - 1] = 0;
  tiro_sucio_[d - t_] = true;
  return true;
}

bool Cuaderno::borrar(uint32_t num) {
  Tiro* d = busca(num);
  if (!d) return false;
  *d = Tiro{};
  tiro_sucio_[d - t_] = true;
  return true;
}

// ---------------------------------------------------------------- cata

Cata Cuaderno::cata(uint8_t cafe_id) const {
  for (const auto& k : catas_)
    if (cafe_id && k.id == cafe_id) return k.c;
  return Cata{};
}

bool Cuaderno::hay_cata(uint8_t cafe_id) const {
  for (const auto& k : catas_)
    if (cafe_id && k.id == cafe_id) return true;
  return false;
}

void Cuaderno::cargar_cata(uint8_t cafe_id, const Cata& c) {
  const bool sucia = cata_sucia_[cafe_id];
  poner_cata(cafe_id, c);
  cata_sucia_[cafe_id] = sucia;
}

bool Cuaderno::poner_cata(uint8_t cafe_id, Cata c) {
  c.sabores &= (1u << N_SABORES) - 1;
  int n = 0;
  for (int i = 0; i < N_SABORES; i++) n += (c.sabores >> i) & 1;
  if (cafe_id == 0 || n > MAX_SABORES) return false;
  for (uint8_t* v : {&c.acidez, &c.dulzor, &c.cuerpo})
    if (*v > 5) *v = 5;
  c.nota[sizeof(c.nota) - 1] = 0;
  if (c.hasta == 0 || c.hasta > PUNTO_MAX || c.desde >= c.hasta) c.desde = c.hasta = 0;
  int h = -1;
  for (int i = 0; i < MAX_CATAS; i++) {
    if (catas_[i].id == cafe_id) { h = i; break; }
    if (catas_[i].id == 0 && h < 0) h = i;
  }
  if (h < 0) return false;
  catas_[h].id = cafe_id;
  catas_[h].c = c;
  cata_sucia_[cafe_id] = true;
  return true;
}

// ---------------------------------------------------------------- identificadores

bool Cuaderno::id_en_tiros(uint8_t id) const {
  for (int i = 0; i < MAX; i++)
    if (t_[i].num && t_[i].cafe_id == id) return true;
  return false;
}

bool Cuaderno::asignar_ids(Cafes& cafes) {
  bool usado[256] = {}, cambio = false;
  for (int i = 0; i < cafes.size(); i++) {
    uint8_t& id = cafes.at(i).id;
    if (usado[id]) id = 0;  // repetido
    if (id) usado[id] = true;
  }
  for (int i = 0; i < cafes.size(); i++) {
    uint8_t& id = cafes.at(i).id;
    if (id) continue;
    int k = ult_id_;
    for (int n = 0; n < 255; n++) {
      k = k % 255 + 1;
      if (!usado[k] && !id_en_tiros((uint8_t) k)) break;
    }
    id = ult_id_ = (uint8_t) k;
    usado[k] = cambio = true;
  }
  for (auto& k : catas_)
    if (k.id && !usado[k.id]) {
      cata_sucia_[k.id] = true;
      k = {};
    }
  return cambio;
}

// ---------------------------------------------------------------- pendiente de escribir

bool Cuaderno::sucio() const {
  for (bool b : tiro_sucio_)
    if (b) return true;
  for (bool b : cata_sucia_)
    if (b) return true;
  return false;
}

int Cuaderno::sacar_tiro_sucio() {
  for (int i = 0; i < MAX; i++)
    if (tiro_sucio_[i]) {
      tiro_sucio_[i] = false;
      return i;
    }
  return -1;
}

int Cuaderno::sacar_cata_sucia() {
  for (int i = 0; i < 256; i++)
    if (cata_sucia_[i]) {
      cata_sucia_[i] = false;
      return i;
    }
  return -1;
}

}  // namespace espresso
