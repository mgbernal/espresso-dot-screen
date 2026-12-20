#include "flujo.h"

#include <new>
#include <cstring>

#include <algorithm>
#include <cmath>

namespace espresso {

namespace {
constexpr uint32_t COL_GRANO = 0xC8E06A, COL_BEBIDA = 0xFFB23E, COL_MOLIDO = 0x7CC7FF, COL_ERROR = 0xFF7A66,
                   COL_GRIS = 0xA9A9B3;
constexpr float TOL_ESTABLE = 0.6f;  // g de oscilación máxima para considerar el peso quieto

float lim(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
float r1(float x) { return std::round(x * 10.f) / 10.f; }
std::string n_dias(int n) { return std::to_string(n) + (n == 1 ? " día" : " días"); }
std::string diana_s(int a, int b) { return std::to_string(a) + "–" + std::to_string(b); }
}  // namespace

Flujo::Flujo(Cafes& cafes, Umbrales u) : cafes_(cafes), u_(u) {
  dosis_ = cafe().dosis;
  const Cafe& c = cafe();
  cal_ = Calibracion(c.d_min, c.d_max(), false);
}

// ---------------------------------------------------------------- utilidades

Cafe& Flujo::cafe_m() { return cafes_.at(cafes_.en_uso()); }

void Flujo::emite(Evento e) {
  if (cola_n_ == COLA) {  // llena: descarta el más antiguo
    cola_i_ = (cola_i_ + 1) % COLA;
    cola_n_--;
  }
  cola_[(cola_i_ + cola_n_) % COLA] = e;
  cola_n_++;
}

bool Flujo::hay_evento() const { return cola_n_ > 0; }

Evento Flujo::sacar_evento() {
  if (cola_n_ == 0) return Evento::Aviso;
  Evento e = cola_[cola_i_];
  cola_i_ = (cola_i_ + 1) % COLA;
  cola_n_--;
  return e;
}

bool Flujo::sacar_tara() {
  bool r = tara_req_;
  tara_req_ = false;
  return r;
}

void Flujo::pedir_tara() {
  tara_req_ = true;
  w_tara_ = w_;
  tara_ms_ = ahora_;
  fase_ = 1;
}

// La báscula se ha puesto a cero (tara hecha) o, pasados 2 s, se resta el peso a mano.
bool Flujo::tara_hecha() {
  if (!est_) return false;
  if (std::fabs(est_m_) < 2.f) {
    off_ = 0;
    return true;
  }
  if ((uint32_t)(ahora_ - tara_ms_) >= 2000u) {
    off_ = est_m_;
    return true;
  }
  return false;
}

void Flujo::entrar(Paso p) {
  paso_ = p;
  cambio_n_++;
  entrada_ms_ = ahora_;
  fase_ = 0;
  ref_ok_ = false;
  pico_ = 0;
  ultimo_pos_ = 0;
  fuera_ = false;
  bajo_ = false;
  punto_ = false;
  molido_ev_ = false;
  listo_ = false;
  espera_on_ = false;
  gota_n_ = 0;
  auto_ = false;
  porta_ev_ = false;
  if (p == Paso::Dosis) cal_activa_ = false;
  if (p == Paso::Grano || p == Paso::Taza || p == Paso::Bascula) off_ = 0;
  if (p == Paso::Grano || p == Paso::Molido || p == Paso::Taza) marca_espera(true);
  // Antes de extraer: si la Sage tiene que estar a otra temperatura que en el último tiro, que suene
  if (p == Paso::Taza && ult_temp_ > 0 && cafe().temp != ult_temp_) emite(Evento::Aviso);
}

void Flujo::marca_espera(bool on) {
  if (on && !espera_on_) {
    espera_on_ = true;
    espera_desde_ = ahora_;
  } else if (!on) {
    espera_on_ = false;
  }
}

float Flujo::dosis_actual() const { return dosis_cambiada_ ? dosis_ : cafes_.at(cafes_.en_uso()).dosis; }

// Peso quieto: todas las tramas de la última ventana dentro de TOL_ESTABLE.
bool Flujo::estable(float& media) const {
  const uint32_t win = (uint32_t)(u_.estable_s * 1000.f);
  float mn = 1e9f, mx = -1e9f, sum = 0;
  int n = 0;
  uint32_t viejo = ahora_;
  for (int i = 0; i < ven_n_; i++) {
    const uint32_t edad = ahora_ - ven_[i].ms;
    if (edad > win) continue;
    if (n == 0) viejo = ven_[i].ms;
    mn = std::min(mn, ven_[i].w);
    mx = std::max(mx, ven_[i].w);
    sum += ven_[i].w;
    n++;
  }
  if (n < 3 || (uint32_t)(ahora_ - viejo) + 1u < (uint32_t)(win * 9 / 10) || mx - mn > TOL_ESTABLE) return false;
  media = sum / (float) n;
  return true;
}

// Salto de peso estable > puesto_g sobre el último valor quieto = recipiente o taza puesto.
// La Dot en modo automático se pone a cero ella sola en cuanto nota un peso: entonces solo se ve pasar el salto.
bool Flujo::detecta_recipiente() {
  if (neto_ > pico_) pico_ = neto_;
  if (!est_) return false;
  if (!ref_ok_) {
    ref_ = est_m_;
    ref_ok_ = true;
    if (est_m_ - off_ < -u_.retirado_g) {  // vacía y en negativo, por la tara del recipiente anterior: a cero otra vez
      tara_req_ = true;
      return false;
    }
    // Ya había un recipiente quieto en la báscula al entrar: cuenta como puesto (se tara, sin pedir «Ya está puesto»).
    salto_ = est_m_ - off_;
    return est_m_ - off_ > u_.puesto_g;
  }
  if (std::fabs(est_m_) < 1.f) {
    // Venir de un peso negativo a cero no es poner nada: la báscula (o alguien) ha hecho la tara con ella vacía.
    if (pico_ - std::max(ref_, 0.f) > u_.puesto_g) {
      salto_ = pico_ - std::max(ref_, 0.f);
      return true;
    }
  } else if (est_m_ - ref_ > u_.puesto_g) {
    salto_ = est_m_ - ref_;
    return true;
  }
  ref_ = est_m_;  // deriva lenta, o recipiente retirado
  return false;
}

// Peso por debajo de retirado_g durante estable_s tras haber tenido peso.
bool Flujo::retirado() {
  if (neto_ < u_.retirado_g) {
    if (!bajo_) {
      bajo_ = true;
      bajo_ms_ = ahora_;
    }
  } else {
    bajo_ = false;
  }
  return bajo_ && (uint32_t)(ahora_ - bajo_ms_) >= (uint32_t)(u_.estable_s * 1000.f) && pico_ >= u_.retirado_g;
}

void Flujo::actualiza_perdida() {
  const bool con_bascula = paso_ == Paso::Grano || paso_ == Paso::Molido || paso_ == Paso::Taza || paso_ == Paso::Extraccion;
  uint32_t desde = ult_peso_ms_;
  if ((int32_t)(entrada_ms_ - ult_peso_ms_) > 0) desde = entrada_ms_;
  uint32_t sin = (uint32_t)(ahora_ - desde);
  if (sin_tramas_ms_ > sin) sin = sin_tramas_ms_;
  const bool p = con_bascula && sin >= (uint32_t)(u_.perdida_s * 1000.f);
  if (p && !perdida_aviso_) {
    emite(Evento::Aviso);
    perdida_aviso_ = true;
  }
  if (!p) perdida_aviso_ = false;
  if (p != perdida_) cambios_++;
  perdida_ = p;
  const uint32_t ult = (uint32_t)(ahora_ - ult_peso_ms_);
  const bool b = hay_peso_ && (ult > sin_tramas_ms_ ? ult : sin_tramas_ms_) < (uint32_t)(u_.perdida_s * 1000.f);
  if (b != bascula_) cambios_++;
  bascula_ = b;
}

// ---------------------------------------------------------------- entradas

void Flujo::peso(float g, uint32_t ms) {
  cambios_++;
  trama_ms_ = ms;
  if ((int32_t)(ms - ahora_) > 0) ahora_ = ms;  // la trama pudo llegar antes del último tick: el reloj no retrocede
  ult_peso_ms_ = ahora_;
  sin_tramas_ms_ = 0;
  hay_peso_ = true;
  w_ = g;
  if (ven_n_ == 16) {
    for (int i = 0; i < 15; i++) ven_[i] = ven_[i + 1];
    ven_n_ = 15;
  }
  ven_[ven_n_++] = {ms, g};
  est_ = estable(est_m_);
  const bool habia = bascula_;
  actualiza_perdida();
  neto_ = w_ - off_;
  if (!habia && paso_ == Paso::Dosis) ref_ok_ = false;  // la Dot vuelve: su cero puede ser otro
  switch (paso_) {
    case Paso::Dosis: p_dosis(); break;
    case Paso::Grano: p_grano(); break;
    case Paso::Molido: p_molido(); break;
    case Paso::Taza: p_taza(); break;
    case Paso::Extraccion: p_extraccion(); break;
    case Paso::Bascula: p_bascula(); break;
    default: break;
  }
}

void Flujo::sin_tramas(uint32_t ms) {
  cambios_++;
  sin_tramas_ms_ = ms;
  actualiza_perdida();
}

void Flujo::tick(uint32_t ms) {
  ahora_ = ms;
  actualiza_perdida();
  if (paso_ == Paso::Resultado && !hay_sabor_ && !porta_ev_ &&
      (uint32_t)(ahora_ - entrada_ms_) >= (uint32_t)(u_.porta_s * 1000.f)) {
    porta_ev_ = true;
    emite(Evento::Aviso);  // «Quita el portafiltro»
  }
}

void Flujo::bateria(int pct) {
  cambios_++;
  bateria_ = pct;
  const bool baja = pct >= 0 && pct <= 10;
  if (baja && !bat_aviso_) emite(Evento::Aviso);
  bat_aviso_ = baja;
}

void Flujo::hoy(int32_t dia) {
  if (dia != hoy_) cambios_++;
  hoy_ = dia;
}

void Flujo::cargar(float antic_s, uint16_t tiros, uint16_t lavar_cada) {
  cambios_++;
  margen_ = std::isfinite(antic_s) ? lim(r1(antic_s), ANTIC_MIN, ANTIC_MAX) : ANTIC_DEF;
  margen_tiro_ = margen_;
  tiros_ = tiros;
  set_lavar_cada(lavar_cada);
}

// ---------------------------------------------------------------- pasos de pesaje

// Inicio: poner el vasito del molino (un salto quieto de su peso) arranca «Pesar el grano» solo.
// La primera lectura quieta solo es la referencia: lo que ya estuviera encima al llegar aquí no cuenta.
void Flujo::p_dosis() {
  if (w_ > pico_) pico_ = w_;
  if (!est_) return;
  if (!ref_ok_) {
    ref_ = est_m_;
    pico_ = est_m_;
    ref_ok_ = true;
    return;
  }
  float salto = est_m_ - ref_;
  // La Dot en automático se pone a cero sola al notar el peso: solo se vio pasar el salto
  if (std::fabs(est_m_) < 1.f && std::fabs(ref_) >= 1.f) salto = std::max(salto, pico_ - std::max(ref_, 0.f));
  else if (std::fabs(est_m_) < 1.f && std::fabs(salto) < 1.f) salto = pico_ - ref_;
  if (vasito_ > 0 && bascula_ && std::fabs(salto - vasito_) <= u_.vasito_tol_g) {
    cambios_++;
    cal_activa_ = false;
    entrar(Paso::Grano);
    auto_ = true;
    salto_ = salto;
    pedir_tara();  // el vasito ya está puesto: a cero y a pesar el grano
    return;
  }
  ref_ = est_m_;  // otra cosa (taza, mano, deriva) o el vasito retirado: nueva referencia
  pico_ = est_m_;
}

void Flujo::p_grano() {
  if (fase_ == 0) {
    if (detecta_recipiente()) {
      if (salto_ > u_.puesto_g && salto_ <= u_.vasito_max_g) {
        vasito_ = salto_;  // así pesa el vasito del molino: la próxima vez basta con ponerlo
        cambios_++;
      }
      pedir_tara();
    }
    return;
  }
  if (fase_ == 1) {
    if (tara_hecha()) {
      fase_ = 2;
      recip_ = w_tara_ > u_.puesto_g ? w_tara_ : 0;
      pico_ = 0;
      bajo_ = false;
      marca_espera(false);
    }
    return;
  }
  if (neto_ > pico_) pico_ = neto_;
  // Arrancado solo y quitan el vasito sin haber echado grano: era una falsa alarma, vuelta al inicio
  if (auto_ && pico_ < u_.retirado_g && est_ && est_m_ - off_ < -u_.puesto_g) {
    cambios_++;
    entrar(Paso::Dosis);
    return;
  }
  const float dosis = dosis_actual();
  listo_ = false;
  if (est_) {
    const float nm = est_m_ - off_;
    if (nm > u_.retirado_g) ultimo_pos_ = nm;
    if (nm > u_.retirado_g && std::fabs(dosis - nm) <= 0.25f) {
      listo_ = true;
      if (!punto_) {
        punto_ = true;
        emite(Evento::EnSuPunto);
      }
    } else if (std::fabs(dosis - nm) > 0.6f) {
      punto_ = false;
    }
  }
}

void Flujo::fin_molino() {
  fase_ = 1;
  cambio_n_++;  // de «Al molino» a la pantalla del peso
  ult_dial_ = cafe().dial;
  dial_a_ciegas_ = false;
}

bool Flujo::vuelta_sin_peso() const { return fuera_ && pico_ > grano_ + u_.puesto_g && std::fabs(neto_) < u_.retirado_g; }

void Flujo::p_molido() {
  float nm = est_m_ - off_;
  if (fase_ == 0) {
    if (!fuera_) {  // aún está el grano en la báscula
      fuera_ = est_ && nm < u_.retirado_g;
      return;
    }
    if (neto_ > pico_) pico_ = neto_;
    if (est_ && nm > grano_ + 5.f) {  // imposible: el cero se perdió al moler y está pesando también el recipiente
      off_ += recip_ > 0 && nm - recip_ > u_.retirado_g ? recip_ : nm - grano_;
      nm = est_m_ - off_;
    }
    if (est_ && nm > u_.retirado_g) {
      fin_molino();
      pico_ = nm;
      molido_ = nm;
      ultimo_pos_ = nm;
      marca_espera(false);
    }
    return;
  }
  if (neto_ > pico_) pico_ = neto_;
  listo_ = false;
  if (est_ && nm > u_.retirado_g) {
    molido_ = nm;
    ultimo_pos_ = nm;
    listo_ = true;
    if (!molido_ev_) {
      molido_ev_ = true;
      emite(Evento::Molido);
    }
  }
  marca_espera(listo_);
  if (retirado()) {
    if (ultimo_pos_ > 0) molido_ = ultimo_pos_;
    entrar(Paso::Taza);
  }
}

void Flujo::p_taza() {
  if (fase_ == 0) {
    if (detecta_recipiente()) pedir_tara();
    return;
  }
  if (fase_ == 1) {
    if (tara_hecha()) {
      fase_ = 2;
      base_ = est_m_ - off_;
      gota_n_ = 0;
      marca_espera(false);
      marca_espera(true);  // la espera del botón "Ya está cayendo" cuenta desde que la taza está puesta
    }
    return;
  }
  const float d = (w_ - off_) - base_;
  if (d > u_.puesto_g) {  // tanto de golpe no es café: otra taza (la de antes no lo era); se tara cuando se quede quieta
    fase_ = 0;
    ref_ok_ = false;
    gota_n_ = 0;
    return;
  }
  if (d > u_.gota_g) {
    if (gota_n_ == 0) {
      gota_ms_ = trama_ms_;
      gota_w_ = d;
    }
    gota_n_++;
    if (gota_n_ >= 3 && d >= gota_w_) arranca_extraccion(gota_ms_);
  } else {
    gota_n_ = 0;
    // la báscula deriva despacio: la tara sigue al peso quieto
    if (est_ && std::fabs((est_m_ - off_) - base_) < u_.gota_g) base_ += 0.02f * ((est_m_ - off_) - base_);
  }
}

// ---------------------------------------------------------------- solo pesar

// fase_: 0 = pesando, 1 = esperando la tara, 2 = recién puesta a cero (hasta que cambie el peso)
void Flujo::tara() {
  if (paso_ != Paso::Bascula || !bascula_) return;
  cambios_++;
  pedir_tara();
}

void Flujo::p_bascula() {
  if (fase_ == 1) {
    const uint32_t espera = (uint32_t)(ahora_ - tara_ms_);
    if (est_ && std::fabs(est_m_) < 0.15f) off_ = 0;
    else if (est_ && espera >= 2000u) off_ = est_m_;  // la báscula no hizo caso: se resta a mano
    else if (espera >= 3000u) off_ = w_;              // ni se queda quieta
    else return;
    neto_ = w_ - off_;
    fase_ = 2;
  } else if (fase_ == 2 && std::fabs(neto_) > 0.15f) {
    fase_ = 0;
  }
}

// ---------------------------------------------------------------- extracción

void Flujo::referencia(const Huella* h) {
  if (h == nullptr) std::memset(&mejor_, 0, sizeof mejor_);
  else mejor_ = *h;
  cambios_++;
}

Huella Flujo::huella_tiro(uint32_t num) const {
  return hacer_huella(curva_, cur_n_, t_fin_, num, cafe_tiro_.id, cur_i_, CURVA_MAX);
}

void Flujo::llena_ref(Vista& v, uint8_t cafe_id) const {
  v.ref_n = 0;
  if (!mejor_.num || !cafe_id || mejor_.cafe_id != cafe_id) return;
  for (int i = 0; i < mejor_.n && i < Huella::N; i++) v.ref[i] = {i * Huella::PASO_S, mejor_.peso(i)};
  v.ref_n = mejor_.n;
}

void Flujo::curva_push(float t, float peso) {
  if (cur_n_ > 0 && (int32_t)(trama_ms_ - curva_ms_) < 70) return;  // 10 Hz, con lo que baile la radio
  curva_ms_ = trama_ms_;
  if (cur_n_ < CURVA_MAX) {
    curva_[(cur_i_ + cur_n_) % CURVA_MAX] = {t, peso};
    cur_n_++;
  } else {
    curva_[cur_i_] = {t, peso};
    cur_i_ = (cur_i_ + 1) % CURVA_MAX;
  }
}

bool Flujo::media_t(float a, float b, float& out) const {
  float s = 0;
  int n = 0;
  for (int k = 0; k < cur_n_; k++) {
    const Muestra& m = curva_[(cur_i_ + k) % CURVA_MAX];
    if (m.t >= a && m.t <= b) {
      s += m.peso;
      n++;
    }
  }
  if (!n) return false;
  out = s / (float) n;
  return true;
}

void Flujo::arranca_extraccion(uint32_t t0_ms) {
  entrar(Paso::Extraccion);
  t0_ms_ = t0_ms;
  objetivo_ = molido_ * cafe().ratio;
  margen_tiro_ = margen_;
  stop_ = false;
  pip_[0] = pip_[1] = pip_[2] = false;
  caudal_ = 0;
  caudal_stop_ = 0;
  t_chorro_ = -1;
  obj_ev_ = false;
  lento_on_ = false;
  resta_ = -1;
  fiable_ = 0;
  p_ext_ = 0;
  cuenta_ = -1;
  cuenta_t_ = 0;
  cuenta_n_ = 0;
  ambar_ = 0;
  caudal_vis_ = 0;
  eje_ = std::max(30.f, 5.f * std::ceil((float) (cafe().d_max() + 5) / 5.f));  // la diana, con sitio a su derecha
  acabado_ = false;
  curva_vacia();
  curva_ms_ = t0_ms;
  curva_push(0.f, 0.f);
  emite(Evento::PrimeraGota);
  p_extraccion();
}

// La previsión cruda salta con cada trama (y goteando da minutos): en pantalla la gráfica se estiraba y encogía, la
// cuenta subía y bajaba y el ámbar también. Aquí se suaviza solo lo que se enseña.
void Flujo::cuenta_atras(float t) {
  constexpr float VENTANA = 2.5f, TAU = 1.5f;  // s: de la que sale el caudal, y de lo que tarda en corregirse
  const float dt = lim(t - cuenta_t_, 0.f, 1.f);
  cuenta_t_ = t;
  float a = 0, b = 0;
  const float q = t >= VENTANA + 0.3f && media_t(t - 0.3f, t, a) && media_t(t - VENTANA - 0.3f, t - VENTANA, b)
                      ? std::max(0.f, (a - b) / VENTANA) : caudal_;
  caudal_vis_ += (q - caudal_vis_) * (1.f - std::exp(-dt / 0.5f));
  while (t > eje_ - 1.f) eje_ += 10.f;
  // Solo con chorro de verdad, y con algo ya en la taza
  if (t_chorro_ < 0 || t < t_chorro_ + 1.5f || p_ext_ < 0.2f * objetivo_ || q < 0.3f) {
    if (ambar_ <= 0.f) cuenta_ = -1;
    return;
  }
  const float s = segundos_hasta_stop(p_ext_, q, objetivo_, margen_g(margen_tiro_, q));
  if (s < 0) return;
  if (cuenta_ < 0) {
    cuenta_ = s;
    cuenta_n_ = (int) std::ceil(s);
  } else {
    cuenta_ = std::max(0.f, cuenta_ - dt);
    cuenta_ += (s - cuenta_) * (1.f - std::exp(-dt / TAU));
  }
  const int n = std::max(1, (int) std::ceil(cuenta_));
  if (n < cuenta_n_ || cuenta_ > (float) cuenta_n_ + 0.8f) cuenta_n_ = n;  // sube solo si de verdad va a tardar más
  ambar_ = std::max(ambar_, lim((3.f - cuenta_) / 3.f, 0.f, 0.95f));  // entero, solo con el STOP
}

void Flujo::p_extraccion() {
  if (acabado_) return;
  const float p = (w_ - off_) - base_;
  const float t = std::max(0.f, (float)(int32_t)(trama_ms_ - t0_ms_) / 1000.f);  // cuándo se pesó, no cuándo se atiende

  // puesto_g en medio segundo no es café, ni del imposible: es una taza puesta encima de lo que se tomó por taza.
  float antes = 0;
  if (t >= 0.6f) media_t(t - 0.6f, t - 0.3f, antes);
  if (t < 3.f && p - antes > u_.puesto_g) {
    entrar(Paso::Taza);
    return;
  }

  // Taza retirada: el peso cae mucho por debajo de lo ya servido
  if (p < fiable_ - 5.f || p < -5.f) {
    if (!bajo_) {
      bajo_ = true;
      bajo_ms_ = ahora_;
    }
  } else {
    bajo_ = false;
  }
  if (bajo_ && (uint32_t)(ahora_ - bajo_ms_) >= (uint32_t)(u_.estable_s * 1000.f)) {
    fin_tiro(fiable_, std::max(0.f, t - u_.estable_s), stop_);
    return;
  }

  if (p > fiable_) fiable_ = p;
  p_ext_ = p < 0 ? 0 : p;
  curva_push(t, p_ext_);

  // caudal reciente (g/s) con medias para aguantar el ruido
  float a = 0, b = 0;
  if (media_t(t - 0.3f, t, a)) {
    if (t >= 1.3f && media_t(t - 1.3f, t - 1.0f, b)) caudal_ = (a - b) / 1.0f;
    else if (t < 1.3f) caudal_ = a / std::max(t, 0.5f);
  }
  if (caudal_ < 0) caudal_ = 0;
  // fin del goteo del principio (preinfusión): el caudal ya es de chorro
  if (t_chorro_ < 0 && caudal_ >= u_.chorro_caudal) t_chorro_ = t;

  // chorro parado: tras el arranque, caudal bajo u_.fin_caudal -> cuenta para ofrecer "Terminar" a mano
  if (t >= u_.inerte_s && caudal_ < u_.fin_caudal) {
    if (!lento_on_) {
      lento_on_ = true;
      lento_ms_ = ahora_;
    }
  } else {
    lento_on_ = false;
  }

  if (!stop_) {
    // el margen en g crece con el caudal: lo que cae tras el aviso es caudal x anticipación
    const float margen = margen_g(margen_tiro_, caudal_);
    resta_ = segundos_hasta_stop(p_ext_, caudal_, objetivo_, margen);
    if (p_ext_ >= 0.4f * objetivo_) {
      if (p_ext_ >= objetivo_ - margen) {
        stop_ = true;
        stop_ms_ = ahora_;
        caudal_stop_ = caudal_;
        resta_ = 0;
        marca_espera(true);
        emite(Evento::Stop);
      } else if (resta_ > 0) {
        int n = (int) std::ceil(resta_);
        if (n < 1) n = 1;
        if (n <= 3 && !pip_[3 - n]) {
          for (int k = 0; k <= 3 - n; k++) pip_[k] = true;
          emite(n == 3 ? Evento::Pip3 : (n == 2 ? Evento::Pip2 : Evento::Pip1));
        }
      }
    }
    cuenta_atras(t);
  }
  if (stop_ && !obj_ev_ && objetivo_ >= u_.objetivo_min_g && p_ext_ >= objetivo_ - u_.objetivo_tol_g) {
    obj_ev_ = true;
    emite(Evento::Objetivo);
  }
  if (stop_ && t >= 2.6f) {
    // fin del chorro: menos de fin_caudal g/s durante fin_s
    float c = 0, d = 0;
    if (media_t(t - 0.5f, t, c) && media_t(t - u_.fin_s - 0.5f, t - u_.fin_s, d) && (c - d) < u_.fin_caudal * u_.fin_s)
      fin_tiro(c, std::max(0.f, t - u_.fin_s - 0.15f), true);  // 0,15: lo que tardan las medias en verlo parado
  }
}

void Flujo::fin_tiro(float final_g, float t_fin, bool aprender) {
  acabado_ = true;
  final_ = final_g;
  t_fin_ = t_fin < 0 ? 0 : t_fin;
  // con un objetivo ridículo (molido casi nulo) el margen aprendido no significa nada
  raro_ = std::fabs(final_ - objetivo_) > u_.raro_g || t_fin_ < u_.raro_s;
  if (aprender && !raro_ && objetivo_ >= u_.objetivo_min_g && caudal_stop_ > 0.f)
    margen_ = aprende_antic(margen_, final_, objetivo_, caudal_stop_);
  if (tiros_ < 65535) tiros_++;
  const Cafe& c = cafe();
  cafe_tiro_ = c;
  ult_temp_ = c.temp;
  idx_tiro_ = cafes_.en_uso();
  apunta_tiro();
  if (cal_activa_) {
    cal_.tiro(t_fin_, molido_);
    if (!cal_.nulo() && cal_.terminada()) {
      entrar(Paso::CalFin);
      emite(Evento::Diana);
    } else {
      entrar(Paso::CalGiro);
    }
  } else {
    hay_sabor_ = false;
    entrar(Paso::Resultado);
    emite(ritmo(t_fin_, c.d_min, c.d_max()) == Ritmo::Diana ? Evento::Diana : Evento::Fuera);
  }
}

static uint16_t decimas(float x) { return (uint16_t) lim(std::round(x * 10.f), 0.f, 65535.f); }

void Flujo::apunta_tiro() {
  const Cafe& c = cafe_tiro_;
  tiro_ = Tiro{};
  const int dias = dias_desde(hoy_, c.dia_tueste);
  tiro_.dias_tueste = (int16_t) lim((float) dias, -1.f, 32767.f);
  tiro_.dosis = decimas(dosis_actual());
  tiro_.molido = decimas(molido_);
  tiro_.taza = decimas(final_);
  tiro_.seg = decimas(t_fin_);
  tiro_.dial = (uint16_t) std::lround(c.dial * 100.f);
  tiro_.ratio = (uint8_t) decimas(c.ratio);
  tiro_.d_min = c.d_min;
  tiro_.temp = c.temp;
  tiro_.cafe_id = c.id;
  tiro_.marcas = (uint8_t) ((cal_activa_ ? PRUEBA : 0) | (raro_ ? RARO : 0));
  copia_utf8(tiro_.nombre, sizeof tiro_.nombre, c.nombre);
  tiro_pend_ = true;
  sabor_web_ = SaborTiro::SinMarcar;
}

bool Flujo::sacar_tiro(Tiro& out) {
  if (!tiro_pend_) return false;
  tiro_pend_ = false;
  out = tiro_;
  return true;
}

bool Flujo::sacar_sabor(SaborTiro& out) {
  if (sabor_web_ == SaborTiro::SinMarcar) return false;
  out = sabor_web_;
  sabor_web_ = SaborTiro::SinMarcar;
  return true;
}

// ---------------------------------------------------------------- acciones

void Flujo::empezar() {
  cambios_++;
  if (paso_ != Paso::Dosis || !bascula_) return;
  cal_activa_ = false;
  entrar(Paso::Grano);
}

void Flujo::iniciar_cal(bool alta) {
  const Cafe& c = cafe();
  cal_ = Calibracion(c.d_min, c.d_max(), alta);
  cal_activa_ = true;
  dial_a_ciegas_ = false;
  entrar(Paso::Grano);
}

void Flujo::mano() {
  cambios_++;
  switch (paso_) {
    case Paso::Grano:
      if (fase_ == 0) {
        pedir_tara();
      } else if (fase_ == 2) {
        grano_ = ultimo_pos_ > 0 ? ultimo_pos_ : std::max(0.f, neto_);
        entrar(Paso::Molido);
      }
      break;
    case Paso::Molido:
      if (fase_ == 0) {
        // sin café molido de verdad (< molido_min_g) no hay objetivo que calcular: se sigue esperando
        if (vuelta_sin_peso()) {  // se da por bueno lo que entró
          fin_molino();
          molido_ = grano_;
          entrar(Paso::Taza);
          break;
        }
        if (!fuera_ || neto_ < u_.molido_min_g) break;
        fin_molino();
        molido_ = std::max(0.f, neto_);
        ultimo_pos_ = molido_;
        pico_ = molido_;
        marca_espera(false);
      } else {
        entrar(Paso::Taza);
      }
      break;
    case Paso::Taza:
      if (fase_ == 0) {
        pedir_tara();
      } else if (fase_ == 2) {
        arranca_extraccion(ahora_);
      }
      break;
    case Paso::Extraccion:
      if (perdida_) {
        terminar();
      } else if (!acabado_) {
        const float t = (float)(uint32_t)(ahora_ - t0_ms_) / 1000.f;
        float c = 0;
        fin_tiro(media_t(t - 0.5f, t, c) ? c : fiable_, t, stop_);
      }
      break;
    default: break;
  }
}

void Flujo::volver() {
  cambios_++;
  switch (paso_) {
    case Paso::Grano: entrar(Paso::Dosis); break;
    case Paso::Molido: entrar(Paso::Grano); break;
    case Paso::Taza: entrar(Paso::Molido); break;
    case Paso::Extraccion: {
      const bool taza = !bajo_;  // la taza sigue en la báscula: se queda tarada y lista
      const float w = w_ - off_;
      entrar(Paso::Taza);
      if (taza) {
        fase_ = 2;
        base_ = w;
        marca_espera(true);
      }
      break;
    }
    case Paso::Resultado: entrar(Paso::Dosis); break;
    case Paso::Cafes: entrar(Paso::Dosis); break;
    case Paso::Sonidos: entrar(Paso::Dosis); break;
    case Paso::Bascula: entrar(Paso::Dosis); break;
    case Paso::EditarCafe: entrar(Paso::Cafes); break;
    case Paso::AltaTueste:
      abandona_alta();
      entrar(Paso::Cafes);
      break;
    case Paso::AltaSage: entrar(Paso::AltaTueste); break;
    case Paso::Movil: entrar(Paso::Cafes); break;
    case Paso::CalPurga: entrar(Paso::Dosis); break;
    case Paso::CalInicio: entrar(Paso::Dosis); break;
    case Paso::CalGiro: entrar(Paso::Dosis); break;
    case Paso::CalCero:
      if (cero_ > 0) {
        cero_--;
        entrada_ms_ = ahora_;
      } else {
        entrar(Paso::CalInicio);
      }
      break;
    default: break;
  }
}

void Flujo::siguiente() {
  cambios_++;
  switch (paso_) {
    case Paso::CalCero:
      if (cero_ < 2) {
        cero_++;
        entrada_ms_ = ahora_;
      } else {
        iniciar_cal(false);
        dial_a_ciegas_ = true;
      }
      break;
    case Paso::CalGiro:
      if (cal_.nulo()) {
        entrar(Paso::Grano);  // repetir tiro sin tocar el molino
      } else {
        cafe_m().dial = lim(cafe().dial - giro(cal_.ultimo_t(), cal_.d_min(), cal_.d_max()), DIAL_MIN, DIAL_MAX);
        ult_dial_ = cafe().dial;  // acaba de girarlo
        entrar(Paso::CalPurga);
      }
      break;
    case Paso::CalPurga: entrar(Paso::Grano); break;
    case Paso::CalFin:
      if (cal_.alta) cafes_.usar(std::min(edit_, cafes_.size() - 1));
      dosis_cambiada_ = false;
      entrar(Paso::Dosis);
      break;
    case Paso::AltaTueste: entrar(Paso::AltaSage); break;
    default: break;
  }
}

void Flujo::sabor(Sabor s) {
  cambios_++;
  if (paso_ != Paso::Resultado) return;
  sabor_ = s;
  hay_sabor_ = true;
  switch (s) {
    case Sabor::Acido: sabor_web_ = SaborTiro::Acido; break;
    case Sabor::Rico: sabor_web_ = SaborTiro::Rico; break;
    case Sabor::Amargo: sabor_web_ = SaborTiro::Amargo; break;
    case Sabor::Saltar: break;
  }
}

void Flujo::terminar() {
  cambios_++;
  if (paso_ == Paso::Resultado) {
    entrar(tiros_ >= lavar_cada_ ? Paso::Lavado : Paso::Dosis);
  } else if (paso_ == Paso::Extraccion && perdida_) {
    if (tiros_ < 65535) tiros_++;
    entrar(Paso::Dosis);
  }
}

Consejo Flujo::consejo_tiro() const {
  DatosTiro d;
  d.t = t_fin_;
  d.taza = final_;
  d.objetivo = objetivo_;
  d.molido = molido_;
  d.dosis = tiro_.dosis / 10.f;
  d.raro = std::fabs(final_ - objetivo_) > u_.raro_g;
  d.dias = tiro_.dias_tueste;
  d.s_num = s_num_;
  d.reposo = punto_de(cafe_tiro_).desde;
  con_previos(d, prev_, tiro_);
  return consejo(sabor_, d, cafe_tiro_);
}

Punto Flujo::punto_de(const Cafe& c) const {
  for (int i = 0; c.id && i < puntos_.n; i++)
    if (puntos_.id[i] == c.id) return puntos_.p[i];
  return punto_tueste(c.tueste);
}

void Flujo::cargar_puntos(const Puntos& p) {
  if (p == puntos_) return;
  puntos_ = p;
  cambios_++;
}

void Flujo::cargar_pista(const Pista& p) {
  if (p == pista_) return;
  pista_ = p;
  cambios_++;
}

void Flujo::corrige_tiro(const Tiro& t) {
  if (paso_ != Paso::Resultado || tiro_pend_ || t.cafe_id != tiro_.cafe_id || t.taza != tiro_.taza ||
      t.seg != tiro_.seg || t.molido != tiro_.molido)
    return;
  cambios_++;
  cafe_tiro_.dial = t.dial / 100.f;
  cafe_tiro_.temp = t.temp;
}

void Flujo::aplicar_consejo() {
  cambios_++;
  if (paso_ != Paso::Resultado || !hay_sabor_) return;
  const Consejo k = consejo_tiro();
  if (k.cambio == Consejo::Cambio::Nada) return;
  for (int i = 0; i < cafes_.size(); i++) {  // el café del tiro, si sigue ahí: desde el móvil se puede cambiar
    Cafe& c = cafes_.at(i);
    if (c.id != cafe_tiro_.id || (!c.id && i != idx_tiro_)) continue;
    switch (k.cambio) {
      case Consejo::Cambio::Dial: c.dial = k.valor; break;
      case Consejo::Cambio::Ratio: c.ratio = k.valor; break;
      case Consejo::Cambio::Temp: c.temp = (uint8_t) k.valor; break;
      case Consejo::Cambio::Diana: c.d_min = (uint8_t) k.valor; break;
      case Consejo::Cambio::Nada: break;
    }
    break;
  }
  terminar();
}

void Flujo::dial_uso(int cuartos) {
  cambios_++;
  if (paso_ != Paso::Molido || fase_ != 0) return;
  cafe_m().dial = lim(std::round(cafe().dial * 4.f + (float) cuartos) / 4.f, DIAL_MIN, DIAL_MAX);
}

void Flujo::dial_vuelta() {
  cambios_++;
  if (paso_ != Paso::Molido || fase_ != 0) return;
  const int v = (int) (cafe().dial / DIAL_VUELTA);
  cafe_m().dial += (float) ((v >= 4 ? 0 : v + 1) - v) * DIAL_VUELTA;
}

void Flujo::abrir(Paso p) {
  cambios_++;
  switch (p) {
    case Paso::Cafes:
      if (paso_ == Paso::Dosis) entrar(p);
      break;
    case Paso::Sonidos:
    case Paso::Bascula:
    case Paso::CalInicio:
      if (paso_ == Paso::Dosis) entrar(p);
      break;
    case Paso::Movil:
      if (paso_ == Paso::Cafes || paso_ == Paso::EditarCafe) entrar(p);
      break;
    default: break;
  }
}

void Flujo::dosis_delta(int pasos) {
  cambios_++;
  const float v = lim(r1((dosis_actual() + 0.5f * (float) pasos) * 2.f) / 2.f, DOSIS_MIN, DOSIS_MAX);
  dosis_ = v;
  dosis_cambiada_ = v != cafe().dosis;
}

void Flujo::guardar_dosis() {
  cambios_++;
  cafe_m().dosis = dosis_actual();
  dosis_cambiada_ = false;
}

void Flujo::ratio_set(float r) {
  cambios_++;
  cafe_m().ratio = lim(r1(r), RATIO_MIN, RATIO_MAX);
}

void Flujo::ratio_delta(int pasos) { ratio_set(cafe().ratio + 0.1f * (float) pasos); }

void Flujo::usar_cafe(int i) {
  cambios_++;
  cafes_.usar(i);
  dosis_cambiada_ = false;
}

bool Flujo::puede_gestionar() const {
  return paso_ == Paso::Dosis || paso_ == Paso::Cafes || paso_ == Paso::Movil || paso_ == Paso::Resultado ||
         paso_ == Paso::Bascula;
}

bool Flujo::poner_en_uso(int i) {
  if (!puede_gestionar() || i < 0 || i >= cafes_.size()) return false;
  usar_cafe(i);
  return true;
}

bool Flujo::eliminar_cafe(int i) {
  cambios_++;
  const int uso = cafes_.en_uso();
  if (!cafes_.eliminar(i)) return false;
  dosis_cambiada_ = false;
  const bool era_editado = i == edit_;
  if (i < edit_) edit_--;  // los índices posteriores se desplazan
  if (edit_ >= cafes_.size()) edit_ = cafes_.size() - 1;
  if (edit_ < 0) edit_ = 0;
  const bool editando = paso_ == Paso::EditarCafe || paso_ == Paso::AltaTueste || paso_ == Paso::AltaSage ||
                        ((paso_ == Paso::CalFin || cal_activa_) && cal_.alta);
  const bool en_tiro = paso_ == Paso::Grano || paso_ == Paso::Molido || paso_ == Paso::Taza || paso_ == Paso::Extraccion ||
                       paso_ == Paso::CalInicio || paso_ == Paso::CalCero || paso_ == Paso::CalGiro ||
                       paso_ == Paso::CalPurga || paso_ == Paso::CalFin;
  if ((era_editado && editando) || (i == uso && en_tiro)) {
    alta_pend_ = false;
    entrar(Paso::Dosis);
  }
  return true;
}

// La web cambió los cafés por su cuenta: lo que cuelga de ellos (dosis sin guardar, café editado) se pone al día.
void Flujo::cafe_modificado(int i) {
  cambios_++;
  if (i < 0 || i >= cafes_.size()) return;
  sanear(cafes_.at(i));
  if (i == cafes_.en_uso()) dosis_cambiada_ = false;
}

bool Flujo::anadir_cafe(const Cafe& c) {
  cambios_++;
  Cafe n = c;
  sanear(n);
  return cafes_.anadir(n);  // se añade al final: ningún índice existente se mueve
}

// Se sale del alta sin guardar: el café a medio hacer se quita.
void Flujo::abandona_alta() {
  if (!alta_pend_) return;
  alta_pend_ = false;
  if (edit_ >= 0 && edit_ < cafes_.size() && cafes_.eliminar(edit_)) {
    if (alta_n_ > 0) alta_n_--;
    dosis_cambiada_ = false;
  }
  if (edit_ >= cafes_.size()) edit_ = cafes_.size() - 1;
  if (edit_ < 0) edit_ = 0;
}

void Flujo::editar(int i) {
  cambios_++;
  if (paso_ != Paso::Cafes) return;
  edit_ = (int) lim((float) i, 0.f, (float) (cafes_.size() - 1));
  entrar(Paso::EditarCafe);
}

void Flujo::editar_listo() {
  cambios_++;
  if (paso_ == Paso::EditarCafe) entrar(Paso::Cafes);
}

void Flujo::editar_tueste(Tueste t) {
  cambios_++;
  cafes_.at(edit_).tueste = t;
}

void Flujo::ajusta(Campo c, int pasos) {
  cambios_++;
  Cafe& k = cafes_.at(edit_);
  const float n = (float) pasos;
  switch (c) {
    case Campo::Dosis: k.dosis = lim(r1(k.dosis + 0.5f * n), DOSIS_MIN, DOSIS_MAX); break;
    case Campo::Ratio: k.ratio = lim(r1(k.ratio + 0.1f * n), RATIO_MIN, RATIO_MAX); break;
    case Campo::Diana: k.d_min = (uint8_t) lim((float) k.d_min + n, (float) DMIN_MIN, (float) DMIN_MAX); break;
    case Campo::Temp: k.temp = (uint8_t) lim((float) k.temp + n, (float) TEMP_MIN, (float) TEMP_MAX); break;
    case Campo::Dial: fijar_dial(std::round(k.dial * 4.f + n) / 4.f); break;
    case Campo::Dias:
      if (hoy_ >= 0) {
        int d = dias_desde(hoy_, k.dia_tueste);
        if (d < 0) d = 0;
        k.dia_tueste = hoy_ - (int) lim((float) (d + pasos), 0.f, 120.f);
      }
      break;
  }
  if (&k == &cafe_m()) dosis_cambiada_ = false;
}

void Flujo::fijar_dial(float d) {
  cambios_++;
  cafes_.at(edit_).dial = lim(std::round(d * 100.f) / 100.f, DIAL_MIN, DIAL_MAX);
  if (paso_ == Paso::CalFin) ult_dial_ = cafes_.at(edit_).dial;  // se está leyendo en el molino
}

bool Flujo::cafe_nuevo() {
  cambios_++;
  if (paso_ != Paso::Cafes) return false;
  Cafe c = receta_partida(Tueste::Medio, cafe());
  std::string nom = "Café nuevo " + std::to_string(alta_n_ + 1);
  poner_nombre(c, nom.c_str());
  c.dia_tueste = hoy_ >= 0 ? hoy_ - 7 : -1;
  if (!cafes_.anadir(c)) return false;
  alta_n_++;
  alta_pend_ = true;  // hasta "Ajustar luego" o "Empezar los tiros" no está guardado
  edit_ = cafes_.size() - 1;
  entrar(Paso::AltaTueste);
  return true;
}

void Flujo::alta_tueste(Tueste t) {
  cambios_++;
  if (paso_ != Paso::AltaTueste) return;
  Cafe& c = cafes_.at(edit_);
  const Cafe p = receta_partida(t, c);
  c.tueste = t;
  c.ratio = p.ratio;
  c.d_min = p.d_min;
  c.temp = p.temp;
}

void Flujo::alta_luego() {
  cambios_++;
  if (paso_ != Paso::AltaSage) return;
  alta_pend_ = false;
  cafes_.usar(edit_);
  dosis_cambiada_ = false;
  entrar(Paso::Dosis);
}

void Flujo::alta_calibrar() {
  cambios_++;
  if (paso_ != Paso::AltaSage) return;
  alta_pend_ = false;
  cafes_.usar(edit_);
  dosis_cambiada_ = false;
  iniciar_cal(true);
}

void Flujo::cal_desde_cero() {
  cambios_++;
  if (paso_ != Paso::CalInicio) return;
  cero_ = 0;
  entrar(Paso::CalCero);
}

void Flujo::cal_afinar() {
  cambios_++;
  if (paso_ != Paso::CalInicio) return;
  iniciar_cal(false);
}

void Flujo::lavado_hecho() {
  cambios_++;
  if (paso_ != Paso::Lavado) return;
  tiros_ = 0;
  entrar(Paso::Dosis);
}

void Flujo::lavado_luego() {
  cambios_++;
  if (paso_ != Paso::Lavado) return;
  tiros_ = lavar_cada_ > 10 ? (uint16_t)(lavar_cada_ - 10) : 0;
  entrar(Paso::Dosis);
}

// ---------------------------------------------------------------- vista

void Flujo::llena_edit(Vista& v) const {
  const Cafe& k = cafes_.at(edit_);
  v.edit_idx = std::min(edit_, cafes_.size() - 1);
  v.edit_nombre = k.nombre;
  v.edit_tueste = k.tueste;
  v.edit_dosis_txt = fmt1(k.dosis);
  v.edit_ratio_txt = "1:" + fmt1(k.ratio);
  v.edit_diana_txt = diana_s(k.d_min, k.d_max());
  v.edit_temp = k.temp;
  v.edit_temp_txt = std::to_string(k.temp) + " °C";
  const int dias = dias_desde(hoy_, k.dia_tueste);
  v.edit_dias_txt = dias < 0 ? "–" : std::to_string(dias) + " d";
  v.edit_dial = k.dial;
  v.edit_dial_txt = fmt_eureka(k.dial);
  const Tueste ts[3] = {Tueste::Claro, Tueste::Medio, Tueste::Oscuro};
  for (int i = 0; i < 3; i++) {
    const Cafe p = receta_partida(ts[i], k);
    v.alta_recetas[i] = "1:" + fmt1(p.ratio) + " · " + diana_s(p.d_min, p.d_max()) + " s · " + std::to_string(p.temp) + " °C";
  }
  const int reposo = punto_de(k).desde;
  v.alta_pista = (dias >= 0 && dias < reposo) ? "Recién tostado: si puedes, deja reposar " + n_dias(reposo - dias)
                                         : "Espera a que la Sage esté estable antes del primer tiro";
}

void Flujo::llena_molino(Vista& v) const {
  const float d = cafe().dial, g = std::round((ult_dial_ - d) * 100.f) / 100.f;
  v.al_molino = true;
  v.dial = d;
  v.dial_ant = ult_dial_;
  v.dial_vuelta = (int) (d / DIAL_VUELTA);
  v.dial_num_txt = fmt_dial(d - (float) v.dial_vuelta * DIAL_VUELTA);
  if (dial_a_ciegas_) {
    v.dial_giro_txt = "¿En qué número está?";
    v.dial_nota = "Gira el dial hasta ese número";
  } else if (ult_dial_ < 0) {
    v.dial_giro_txt = "Compruébalo antes de moler";
    v.dial_nota = "Si no coincide, gíralo con el dedo";
  } else if (g == 0) {
    v.dial_giro_txt = "No lo toques";
    v.dial_nota = cal_activa_ && cal_.tiros() > 0 ? (cal_.nulo() ? "Igual que en el último tiro" : "Ya lo has girado")
                                                  : "Igual que en el último café";
  } else {
    v.dial_lado = g > 0 ? 1 : -1;
    v.dial_giro_txt = giro_txt(g);
    v.dial_nota = "Estaba en " + fmt_eureka(ult_dial_) +
                  (g > 2 ? " · de 2 en 2, moliendo" : (g > 0 ? " · más fino, moliendo" : " · más grueso"));
  }
}

Flujo::Vista Flujo::vista() const {
  Vista v;
  vista(v);
  return v;
}

// Rellena `v` en su sitio (Vista pesa unos 5 KB: no ponerla en la pila de la tarea del loop).
void Flujo::vista(Vista& v) const {
  v.~Vista();
  new (&v) Vista();
  const Cafe& cf = paso_ == Paso::Resultado ? cafe_tiro_ : cafe();
  v.paso = paso_;
  v.cambio_n = cambio_n_;
  v.seg_en_paso = (float)(uint32_t)(ahora_ - entrada_ms_) / 1000.f;
  v.bateria_baja = bateria_ >= 0 && bateria_ <= 10;
  v.bateria_pct = bateria_;
  v.diana_min = cf.d_min;
  v.diana_max = cf.d_max();
  v.diana_txt = diana_s(cf.d_min, cf.d_max()) + " s";

  switch (paso_) {
    case Paso::Grano:
    case Paso::Molido:
    case Paso::Taza:
    case Paso::Extraccion:
    case Paso::CalGiro:
    case Paso::CalPurga:
    case Paso::CalCero:
    case Paso::CalInicio:
    case Paso::CalFin:
    case Paso::Cafes:
    case Paso::EditarCafe:
    case Paso::AltaTueste:
    case Paso::AltaSage:
    case Paso::Movil:
    case Paso::Sonidos:
    case Paso::Bascula:
      v.hay_volver = !(paso_ == Paso::CalFin);
      break;
    default: break;
  }

  // pérdida de la báscula
  v.bascula = bascula_;
  v.perdida = perdida_;
  if (perdida_) {
    v.perdida_en_tiro = paso_ == Paso::Extraccion;
    if (v.perdida_en_tiro) {
      v.perdida_titulo = "Báscula sin conexión";
      v.perdida_l1 = "Corta a ojo, " + v.diana_txt;
      v.perdida_l2 = "Último peso fiable: " + fmt1(fiable_) + " g";
      v.perdida_boton = "Terminar";
    } else {
      v.perdida_titulo = "Buscando la Dot";
      v.perdida_l1 = "Comprueba que está encendida.";
      v.perdida_l2 = "Seguimos donde lo dejaste.";
    }
  }

  // botón manual
  bool mano_ext = false;  // Extracción: se puede terminar a mano antes del STOP (chorro parado o tiro eterno)
  if (paso_ == Paso::Extraccion && !acabado_) {
    const float t = (float)(uint32_t)(ahora_ - t0_ms_) / 1000.f;
    mano_ext = (lento_on_ && (uint32_t)(ahora_ - lento_ms_) >= (uint32_t)(u_.inerte_s * 1000.f)) ||
               t >= (float) cf.d_max() + u_.extra_s;
  }
  const bool molino = paso_ == Paso::Molido && fase_ == 0, pesado = paso_ == Paso::Grano && fase_ == 2 && ultimo_pos_ > 0;
  v.mano_visible = !perdida_ && (pesado || (espera_on_ && (uint32_t)(ahora_ - espera_desde_) >= (uint32_t)(u_.manual_s * 1000.f)) || mano_ext) &&
                   (!molino || vuelta_sin_peso() || (fuera_ && neto_ >= u_.molido_min_g));  // moliendo: nada que forzar
  switch (paso_) {
    case Paso::Extraccion: v.mano_txt = "Terminar"; break;
    case Paso::Taza: v.mano_txt = fase_ < 2 ? "Ya está puesta" : "Ya está cayendo"; break;
    case Paso::Grano:
    case Paso::Molido: v.mano_txt = fase_ < 2 && !(paso_ == Paso::Molido && fase_ == 1) ? "Ya está puesto" : "Siguiente"; break;
    default: break;
  }
  if (pesado) v.mano_txt = "Usar " + fmt1(ultimo_pos_) + " g";

  const std::string tiro_pref = (cal_activa_ && paso_ != Paso::CalFin) ? "Tiro " + std::to_string(cal_.tiros() + 1) + " · " : "";

  switch (paso_) {
    case Paso::Dosis: {
      v.cafe_nombre = cf.nombre;
      const int dias = dias_desde(hoy_, cf.dia_tueste);
      v.dias_tueste = dias;
      if (v.bateria_baja) {
        v.dot_txt = "Dot al " + std::to_string(bateria_) + " %";
        v.dot_color = COL_ERROR;
      } else if (pista_.cafe_id && pista_.cafe_id == cf.id && pista_.hoy.cambio == Consejo::Cambio::Dial) {
        v.dot_txt = pista_.hoy.txt;  // primer tiro del día: con los días el café ya no sale igual
        v.dot_color = COL_MOLIDO;
      } else {
        const Punto pt = punto_de(cf);
        const Momento m = momento(dias, pt);
        v.dot_txt = momento_txt(dias, pt);  // sin fecha de tueste: sin línea
        v.dot_color = m == Momento::Reposando ? COL_BEBIDA : (m == Momento::EnSuPunto ? COL_GRANO : COL_GRIS);
      }
      v.dosis = dosis_actual();
      v.ratio = cf.ratio;
      v.meta_g = v.dosis * v.ratio;
      v.pct_dosis = 100.f / (1.f + v.ratio);
      v.dosis_txt = fmt1(v.dosis);
      v.meta_txt = fmt0(v.meta_g);
      v.ratio_txt = espresso::ratio_txt(v.ratio);
      v.dosis_cambiada = dosis_cambiada_;
      v.guardar_txt = dosis_cambiada_ ? "Guardar" : fmt1(v.dosis) + " g";
      break;
    }
    case Paso::Grano:
    case Paso::Molido: {
      const bool molido = paso_ == Paso::Molido;
      float peso = neto_ < 0.1f ? 0.f : neto_;
      v.peso = peso;
      v.peso_txt = fmt1(peso);
      v.titulo = tiro_pref + (molido ? "Café molido" : "Café en grano");
      v.objetivo = molido ? grano_ : dosis_actual();
      v.objetivo_txt = molido ? "Entraron " + fmt1(grano_) + " g" : "Objetivo " + fmt1(v.objetivo) + " g";
      const float falta = v.objetivo - peso;
      v.sobra = !molido && falta < -0.25f;
      v.en_su_punto = listo_;
      v.recipiente_puesto = molido ? fase_ >= 1 : fase_ >= 2;
      v.ajuste_fino = !molido && fase_ >= 2 && std::fabs(falta) <= 1.f;
      v.aguja = lim(falta, -1.f, 1.f);
      v.nivel = v.objetivo > 0 ? lim(peso / v.objetivo, 0.f, 1.01f) : 0.f;
      v.color = v.sobra ? COL_ERROR : (molido ? COL_MOLIDO : COL_GRANO);
      v.pista = molido && listo_ ? "Retíralo para seguir" : "";
      if (molido && fase_ == 0) {
        v.titulo = tiro_pref + "Al molino";
        v.objetivo_txt = fmt1(grano_) + " g";
        llena_molino(v);
      }
      if (molido) {
        if (fase_ == 0) v.estado = "Vuelve a ponerlo con lo molido";
        else if (falta < 1.5f) v.estado = fmt1(std::max(0.f, falta)) + " g se quedan en el molino";
        else v.estado = "Pesando";
        if (cal_activa_ && cal_.hay_ref() && fase_ >= 1 && listo_ && std::fabs(molido_ - cal_.ref()) > 0.25f)
          v.estado = "Dosis distinta: no contará";
      } else {
        if (fase_ == 0) v.estado = "Pon el recipiente";
        else if (fase_ == 1) v.estado = "Recipiente detectado";
        else if (ultimo_pos_ > 0 && neto_ < u_.retirado_g) v.estado = "Había " + fmt1(ultimo_pos_) + " g";
        else if (v.sobra) v.estado = "Sobran " + fmt1(-falta) + " g";
        else if (std::fabs(falta) <= 0.25f) v.estado = "En su punto";
        else v.estado = "Faltan " + fmt1(falta) + " g";
      }
      break;
    }
    case Paso::Bascula:
      v.titulo = "Báscula";
      v.peso = neto_;
      v.peso_txt = bascula_ ? fmt1(neto_) : "\xE2\x80\x93";  // –
      v.estado = !bascula_ ? "Enciende la báscula"
               : fase_ == 1 ? "Poniendo a cero" : fase_ == 2 ? "A cero" : est_ ? "Peso quieto" : "Pesando";
      break;
    case Paso::Taza:
      v.taza_puesta = fase_ >= 1;
      v.taza_titulo = fase_ >= 1 ? "Lista, pulsa Manual" : "Pon la taza";
      v.taza_pista = fase_ >= 1 ? "Arranca ya, que el café no espere" : "Antes: reparte, prensa y purga el grupo";
      v.temp_txt = "Sage a " + std::to_string(cf.temp) + " °C";
      v.temp_cambia = ult_temp_ > 0 && cf.temp != ult_temp_;
      if (v.temp_cambia) v.temp_antes_txt = "Estaba a " + std::to_string(ult_temp_) + " °C: cámbiala";
      v.objetivo = molido_ * cf.ratio;
      v.peso = fase_ >= 2 ? std::max(0.f, (w_ - off_) - base_) : 0.f;
      v.peso_txt = fmt1(v.peso);
      break;
    case Paso::Extraccion: {
      v.titulo = tiro_pref + "Extracción";
      const float t = acabado_ ? t_fin_ : (float)(uint32_t)(ahora_ - t0_ms_) / 1000.f;
      v.t_s = t;
      v.t_txt = fmt0(t);
      v.peso = p_ext_;
      v.peso_txt = fmt1(p_ext_);
      v.objetivo = objetivo_;
      v.caudal = caudal_;
      v.goteando = t_chorro_ < 0;
      v.goteo_s = t_chorro_;
      v.caudal_txt = t < 3.f ? "Desde la primera gota" : (v.goteando ? "Goteando · " : "") + fmt1(caudal_vis_) + " g/s";
      v.ratio_vivo_txt = molido_ > 0.f && p_ext_ >= 0.5f ? "1:" + fmt1(p_ext_ / molido_) : "";
      v.meta_ratio_txt = fmt0(objetivo_) + " g · " + ratio_txt(cf.ratio);
      if (!v.ratio_vivo_txt.empty()) v.caudal_txt += " · " + v.ratio_vivo_txt;
      v.objetivo_ok = p_ext_ >= objetivo_ - u_.objetivo_tol_g;
      v.fin_txt = v.objetivo_ok ? "Objetivo alcanzado" : "Faltan " + fmt1(objetivo_ - p_ext_) + " g";
      llena_ref(v, cf.id);
      v.stop_en_s = stop_ ? 0.f : cuenta_;
      v.faltan_txt = v.stop_en_s >= 0 ? std::to_string(stop_ ? 0 : cuenta_n_) + " s" : "";
      v.stop_activo = stop_;
      v.stop_sube = stop_ ? 1.f : (perdida_ ? 0.f : ambar_);
      v.prevision_t = !stop_ && cuenta_ >= 0 ? t + cuenta_ : -1.f;
      v.eje_s = eje_;
      v.hay_volver = !stop_ && v.stop_sube < 0.9f;
      v.color = COL_BEBIDA;
      v.final_g = final_;
      break;
    }
    case Paso::Resultado: {
      v.titulo = "Resultado";
      const Ritmo r = ritmo(t_fin_, cf.d_min, cf.d_max());
      v.veredicto_ok = r == Ritmo::Diana;
      v.veredicto = r == Ritmo::Rapido ? "Rápido" : (r == Ritmo::Lento ? "Lento" : "En la diana");
      v.veredicto_color = v.veredicto_ok ? COL_GRANO : COL_ERROR;
      v.cifras[0] = {fmt1(molido_), "g de café"};
      v.cifras[1] = {fmt1(final_), "g en taza"};
      v.cifras[2] = {"1:" + fmt1(molido_ > 0 ? final_ / molido_ : 0.f), "ratio"};
      v.cifras[3] = {fmt0(t_fin_), "segundos"};
      v.pregunta_sabor = !hay_sabor_;
      v.portafiltro = !hay_sabor_;
      v.margen = margen_;
      v.margen_txt = raro_ ? "Tiro raro: el STOP no cambia"
                   : std::fabs(margen_ - margen_tiro_) >= 0.05f ? "STOP avisará " + fmt1(margen_) + " s antes" : "STOP ya está ajustado";
      v.goteo_s = t_chorro_;
      if (t_chorro_ >= 1.f) v.goteo_txt = "Goteo " + fmt0(t_chorro_) + " s";
      llena_ref(v, cafe_tiro_.id);
      v.consejo_txt = "¿Cómo sabe?";
      if (hay_sabor_) {
        const Consejo k = consejo_tiro();
        v.consejo_txt = k.txt;
        v.margen_txt = k.porque;
        v.consejo_cambia = k.cambio != Consejo::Cambio::Nada;
      }
      v.final_g = final_;
      v.t_fin = t_fin_;
      v.objetivo = objetivo_;
      v.t_s = t_fin_;
      break;
    }
    case Paso::Lavado:
      v.lavado_txt = "Llevas " + std::to_string(tiros_) + " tiros desde el último lavado.";
      break;
    case Paso::CalCero: {
      static const char* const tit[3] = {"Vacíalo de café", "Gira a la derecha", "3 números a la izquierda"};
      static const char* const pis[3] = {"Sin un solo grano dentro",
                                         "Despacio, hasta oír que las muelas se rozan.\nEntonces retrocede hasta que callen.",
                                         "Con el motor en marcha.\nEse es tu punto de partida."};
      const int c = std::min(std::max(cero_, 0), 2);
      v.cero = c;
      v.cal_paso = std::to_string(c + 1) + " de 3";
      v.giro_titulo = tit[c];
      v.giro_pista = pis[c];
      v.giro_boton = c < 2 ? "Siguiente" : "Primer tiro";
      v.giro_g = c == 1 ? 1.f : (c == 2 ? -1.f : 0.f);
      break;
    }
    case Paso::CalGiro: {
      const bool nula = cal_.nulo();
      const float g = nula ? 0.f : giro(cal_.ultimo_t(), cal_.d_min(), cal_.d_max());
      v.giro_nula = nula;
      v.giro_g = g;
      v.giro_titulo = nula ? "Este tiro no cuenta" : giro_txt(g);
      v.giro_pista = nula ? "Entraron " + fmt1(cal_.ultimo_molido()) + " g en vez de " + fmt1(cal_.ref()) + " g.\nRepite sin tocar el molino."
                          : std::string(g > 0 ? "Más fino" : "Más grueso") + ", con el molino en marcha";
      v.giro_boton = nula ? "Repetir tiro" : "Ya lo he girado";
      v.cal_paso = cal_.tiros() > 0 ? "Tiro " + std::to_string(cal_.tiros()) + ": " + fmt0(cal_.ultimo_t()) + " s" : "";
      v.cal_n = cal_.tiros();
      for (int i = 0; i < cal_.tiros(); i++) v.cal_t[i] = cal_.t(i);
      v.cal_alta = cal_.alta;
      break;
    }
    case Paso::CalFin: {
      v.cal_alta = cal_.alta;
      v.cal_n = cal_.tiros();
      for (int i = 0; i < cal_.tiros(); i++) v.cal_t[i] = cal_.t(i);
      std::string res = "Con esta molienda das en la diana";
      if (cal_.tiros() > 1) {
        res = "Diana en " + std::to_string(cal_.tiros()) + " tiros";
        const float pm = cal_.segundos_por_medio();
        if (pm > 0) res += "\nMedio número cambia unos " + fmt0(pm) + " s";
      }
      v.cal_resumen = res;
      v.cal_fin_titulo = cal_.alta ? "Café guardado" : "Molino calibrado";
      v.cal_fin_pista = cal_.alta ? "El nombre y la fecha, desde el móvil" : "Repítelo cuando cambies de café";
      v.cal_fin_boton = cal_.alta ? "Listo" : "Terminar";
      if (cal_.alta) {
        llena_edit(v);
        const Cafe& k = cafes_.at(edit_);
        v.alta_receta = fmt1(k.dosis) + " g · 1:" + fmt1(k.ratio) + " · " + diana_s(k.d_min, k.d_max()) + " s · " + std::to_string(k.temp) + " °C";
      }
      break;
    }
    case Paso::Cafes: {
      v.cafes_n = cafes_.size();
      for (int i = 0; i < cafes_.size(); i++) {
        const Cafe& k = cafes_.at(i);
        const int dias = dias_desde(hoy_, k.dia_tueste);
        CafeVista& cv = v.cafes[i];
        cv.nombre = k.nombre;
        cv.detalle = fmt1(k.dosis) + " g · 1:" + fmt1(k.ratio) + " · " + diana_s(k.d_min, k.d_max()) + " s · " + std::to_string(k.temp) + " °C · " +
                     (dias < 0 ? std::string("–") : std::to_string(dias) + " d");
        cv.activo = i == cafes_.en_uso();
        cv.puede_borrar = cafes_.size() > 1;
        cv.momento = momento(dias, punto_de(k));
        cv.reciente = cv.momento == Momento::Reposando;
      }
      break;
    }
    case Paso::EditarCafe:
    case Paso::AltaTueste:
    case Paso::AltaSage:
      llena_edit(v);
      break;
    default: break;
  }

  if (paso_ == Paso::Extraccion || paso_ == Paso::Resultado) {
    v.curva_n = cur_n_;
    for (int i = 0; i < cur_n_; i++) v.curva[i] = curva_[(cur_i_ + i) % CURVA_MAX];
  }
}

}  // namespace espresso
