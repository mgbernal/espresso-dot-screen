#include "ui.h"

#include "src/themes/lv_theme_private.h"  // struct lv_theme_t (para el tema vacío)

#include <cmath>
#include <cstdlib>
#include <cstring>

namespace espresso::ui {

// ============================================================================
// REGISTRO DE PANTALLAS: una línea por Paso. Para sustituir un marcador, declara la fábrica de tu archivo
// (Pantalla* nueva_algo();) en tu bloque de abajo y cambia SOLO tu línea del switch.
// ============================================================================
// -- p_dosis.cpp: Dosis (ya hecha, arriba en ui.h)
// -- p_pesaje.cpp (Grano, Molido, Taza):
Pantalla* nueva_pesaje(Paso p);  // Grano o Molido

// -- p_molino.cpp (Molido, mientras se muele):
Pantalla* nueva_al_molino();

Pantalla* nueva_taza();

// -- p_extraccion.cpp (Extraccion):
Pantalla* nueva_extraccion();

// -- p_resultado.cpp (Resultado):
Pantalla* nueva_resultado();

// -- p_calibracion.cpp (CalInicio, CalCero, CalGiro, CalPurga, CalFin):
Pantalla* nueva_calibracion(Paso p);

// -- p_cafes.cpp (Cafes), p_editar.cpp (EditarCafe), p_movil.cpp (Movil):
Pantalla* nueva_cafes();
Pantalla* nueva_editar();
Pantalla* nueva_movil();

// -- p_alta.cpp (AltaTueste, AltaSage):
Pantalla* nueva_alta_tueste();
Pantalla* nueva_alta_sage();

// -- p_lavado.cpp (Lavado), p_sonidos.cpp (Sonidos):
Pantalla* nueva_lavado();
Pantalla* nueva_sonidos();

// -- p_bascula.cpp (Bascula, «Solo pesar»):
Pantalla* nueva_bascula();

// -- p_avisos.cpp (avisos A1/A2 sobre Grano, Molido, Taza, Extraccion: se activan desde esas pantallas):

static Pantalla* crear_pantalla(Paso p, bool al_molino) {
  switch (p) {
    case Paso::Dosis: return nueva_dosis();
    case Paso::Grano: return nueva_pesaje(p);
    case Paso::Molido: return al_molino ? nueva_al_molino() : nueva_pesaje(p);
    case Paso::Taza: return nueva_taza();
    case Paso::Extraccion: return nueva_extraccion();
    case Paso::Resultado: return nueva_resultado();
    case Paso::Lavado: return nueva_lavado();
    case Paso::CalInicio: return nueva_calibracion(p);
    case Paso::CalCero: return nueva_calibracion(p);
    case Paso::CalGiro: return nueva_calibracion(p);
    case Paso::CalPurga: return nueva_calibracion(p);
    case Paso::CalFin: return nueva_calibracion(p);
    case Paso::AltaTueste: return nueva_alta_tueste();
    case Paso::AltaSage: return nueva_alta_sage();
    case Paso::Cafes: return nueva_cafes();
    case Paso::EditarCafe: return nueva_editar();
    case Paso::Movil: return nueva_movil();
    case Paso::Sonidos: return nueva_sonidos();
    case Paso::Bascula: return nueva_bascula();
  }
  return nueva_generica(p);
}

// ============================================================================

namespace {
constexpr uint32_t CUADRO_MS = 33;  // ~30 fps
constexpr uint32_t ENTRADA_MS = 280;
constexpr int ENTRADA_DY = 18;
constexpr int SWIPE_PX = 90;

// FNV-1a sobre valores sueltos
struct Hash {
  uint32_t h = 2166136261u;
  void b(const void* p, size_t n) {
    const uint8_t* q = static_cast<const uint8_t*>(p);
    for (size_t i = 0; i < n; i++) h = (h ^ q[i]) * 16777619u;
  }
  void f(float x) { int32_t v = (int32_t) std::lround(x * 100.f); b(&v, sizeof(v)); }
  void i(int32_t x) { b(&x, sizeof(x)); }
  void s(const std::string& x) { b(x.data(), x.size()); b("\0", 1); }
};
}  // namespace

// Resume todos los campos de la Vista (salvo seg_en_paso y la curva entera): si no cambia, no se repinta.
uint32_t Ui::firma(const Flujo::Vista& v) {
  Hash h;
  h.i((int) v.paso); h.i((int) v.cambio_n); h.i(v.hay_volver); h.i(v.mano_visible); h.s(v.mano_txt);
  h.i(v.perdida); h.i(v.perdida_en_tiro); h.s(v.perdida_titulo); h.s(v.perdida_l1); h.s(v.perdida_l2);
  h.s(v.perdida_boton); h.i(v.bascula); h.i(v.bateria_baja); h.i(v.bateria_pct);
  h.s(v.cafe_nombre); h.s(v.dot_txt); h.i((int32_t) v.dot_color); h.i(v.dias_tueste); h.f(v.dosis); h.f(v.ratio);
  h.f(v.meta_g); h.f(v.pct_dosis); h.s(v.dosis_txt); h.s(v.meta_txt); h.s(v.ratio_txt); h.s(v.guardar_txt);
  h.i(v.dosis_cambiada);
  h.s(v.titulo); h.f(v.peso); h.s(v.peso_txt); h.f(v.objetivo); h.s(v.objetivo_txt); h.s(v.estado); h.s(v.pista);
  h.f(v.nivel); h.f(v.aguja); h.i(v.recipiente_puesto); h.i(v.en_su_punto); h.i(v.sobra); h.i(v.ajuste_fino);
  h.i((int32_t) v.color);
  h.i(v.al_molino); h.f(v.dial); h.f(v.dial_ant); h.i(v.dial_lado); h.s(v.dial_giro_txt); h.s(v.dial_nota);
  h.s(v.taza_titulo); h.s(v.taza_pista); h.i(v.taza_puesta); h.i(v.taza_cae);
  h.f(v.t_s); h.s(v.t_txt); h.f(v.caudal); h.s(v.caudal_txt); h.f(v.stop_en_s); h.s(v.faltan_txt); h.f(v.stop_sube);
  h.i(v.stop_activo); h.i(v.diana_min); h.i(v.diana_max); h.s(v.diana_txt); h.f(v.prevision_t); h.f(v.eje_s); h.i(v.curva_n);
  if (v.curva_n > 0) { h.f(v.curva[v.curva_n - 1].t); h.f(v.curva[v.curva_n - 1].peso); }
  h.s(v.ratio_vivo_txt); h.s(v.meta_ratio_txt); h.i(v.objetivo_ok); h.s(v.fin_txt); h.i(v.goteando); h.f(v.goteo_s);
  h.s(v.goteo_txt); h.i(v.ref_n);
  if (v.ref_n > 0) h.f(v.ref[v.ref_n - 1].peso);
  h.s(v.veredicto); h.i(v.veredicto_ok); h.i((int32_t) v.veredicto_color);
  for (const auto& c : v.cifras) { h.s(c.valor); h.s(c.nombre); }
  h.i(v.pregunta_sabor); h.s(v.consejo_txt); h.i(v.consejo_cambia); h.s(v.margen_txt); h.f(v.margen); h.f(v.final_g); h.f(v.t_fin);
  h.s(v.lavado_txt);
  h.i(v.cero); h.s(v.cal_paso); h.s(v.giro_titulo); h.s(v.giro_pista); h.s(v.giro_boton); h.f(v.giro_g);
  h.i(v.giro_nula); h.i(v.cal_alta); h.i(v.cal_n);
  for (int i = 0; i < v.cal_n && i < Flujo::CAL_MAX; i++) h.f(v.cal_t[i]);
  h.s(v.cal_resumen); h.s(v.cal_fin_titulo); h.s(v.cal_fin_pista); h.s(v.cal_fin_boton); h.s(v.alta_receta);
  h.f(v.edit_dial); h.s(v.edit_dial_txt);
  h.i(v.cafes_n);
  for (int i = 0; i < v.cafes_n && i < Cafes::MAX; i++) {
    h.s(v.cafes[i].nombre); h.s(v.cafes[i].detalle); h.i(v.cafes[i].activo); h.i(v.cafes[i].puede_borrar);
    h.i(v.cafes[i].reciente);
  }
  h.i(v.edit_idx); h.s(v.edit_nombre); h.i((int) v.edit_tueste); h.s(v.edit_dosis_txt); h.s(v.edit_ratio_txt);
  h.s(v.edit_diana_txt); h.s(v.edit_temp_txt); h.i(v.edit_temp); h.s(v.edit_dias_txt);
  for (const auto& s : v.alta_recetas) h.s(s);
  h.s(v.alta_pista);
  return h.h;
}

namespace {
// Tema vacío: el tema por defecto de LVGL (azul, sombras, bordes, brillos) no pinta nada. Todo el aspecto sale de
// piezas.cpp y de cada pantalla.
lv_theme_t g_tema_vacio;
void aplica_tema_vacio(lv_theme_t*, lv_obj_t*) {}
}  // namespace

void Ui::iniciar() {
  for (int i = 0; i < F_N; i++)
    if (px((Fte) i) >= 72) ctx().fuentes[i] = con_memoria(ctx().fuentes[i]);
  pantalla_lv_ = lv_screen_active();
  g_tema_vacio = lv_theme_t();
  g_tema_vacio.apply_cb = aplica_tema_vacio;
  g_tema_vacio.disp = lv_obj_get_display(pantalla_lv_);
  g_tema_vacio.font_small = g_tema_vacio.font_normal = g_tema_vacio.font_large = LV_FONT_DEFAULT;
  lv_display_set_theme(g_tema_vacio.disp, &g_tema_vacio);
  lv_obj_remove_style_all(pantalla_lv_);
  lv_obj_set_style_bg_color(pantalla_lv_, c(col::FONDO), 0);
  lv_obj_set_style_bg_opa(pantalla_lv_, LV_OPA_COVER, 0);
  lv_obj_remove_flag(pantalla_lv_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(pantalla_lv_, LV_OBJ_FLAG_CLICKABLE);

  // Flecha ‹ en la capa superior (queda por encima de las pantallas y de las transiciones).
  flecha_ = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(flecha_);
  lv_obj_remove_flag(flecha_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(flecha_, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(flecha_, 12, 8);
  lv_obj_set_size(flecha_, 92, 92);
  lv_obj_t* l = etiqueta(flecha_, F72, col::BLANCO, "\xE2\x80\xB9", 0, 0);  // ‹ U+2039
  lv_obj_center(l);
  al_pulsar(flecha_, [this]() { if (v_.hay_volver && ctx().flujo != nullptr) ctx().flujo->volver(); });
  lv_obj_add_flag(flecha_, LV_OBJ_FLAG_HIDDEN);
  listo_ = true;
  forzar_ = true;
}

// Transición barata: la pantalla vieja se borra al momento y la nueva sube 18 px -> 0 con ease-out (~280 ms).
// Sin opacidad: un nodo con opa < 255 y todos sus hijos obliga a LVGL a dibujar en una capa de 720x720 por cuadro.
void Ui::cambiar_pantalla(uint32_t ms) {
  const bool primera = actual_ == nullptr;
  if (raiz_ != nullptr) lv_obj_delete(raiz_);
  delete actual_;
  actual_ = nullptr;
  raiz_ = lv_obj_create(pantalla_lv_);
  lv_obj_remove_style_all(raiz_);
  lv_obj_remove_flag(raiz_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(raiz_, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(raiz_, 0, 0);
  lv_obj_set_size(raiz_, ANCHO, ALTO);
  lv_obj_set_style_bg_color(raiz_, c(col::FONDO), 0);  // con fondo propio, la foto para el encendido sale completa
  lv_obj_set_style_bg_opa(raiz_, LV_OPA_COVER, 0);
  actual_ = crear_pantalla(v_.paso, v_.al_molino);
  actual_->crear(raiz_);
  if (tapa_ != nullptr) lv_obj_move_foreground(tapa_);
  paso_actual_ = v_.paso;
  cambio_n_ = v_.cambio_n;
  entrada_t0_ = ms;
  entrando_ = !primera;  // la primera pantalla aparece sin animar
  if (entrando_) lv_obj_set_style_translate_y(raiz_, ENTRADA_DY, 0);
  forzar_ = true;
}

// Avanza la transición según el reloj (no según los cuadros). true mientras dure.
bool Ui::animar(uint32_t ms) {
  if (!entrando_) return false;
  const float p = (float) (ms - entrada_t0_) / (float) ENTRADA_MS;
  if (p >= 1.f) {
    lv_obj_set_style_translate_y(raiz_, 0, 0);
    entrando_ = false;
    return false;
  }
  const int dy = (int) std::lround(ENTRADA_DY * (1.f - suave(p)));
  if (lv_obj_get_style_translate_y(raiz_, LV_PART_MAIN) != dy) lv_obj_set_style_translate_y(raiz_, dy, 0);
  return true;
}

// Deslizar a la derecha (> 90 px, sobre todo horizontal) = volver, donde la Vista lo permita.
void Ui::gestos() {
  lv_indev_t* in = nullptr;
  while ((in = lv_indev_get_next(in)) != nullptr)
    if (lv_indev_get_type(in) == LV_INDEV_TYPE_POINTER) break;
  if (in == nullptr) return;
  const bool pulsa = lv_indev_get_state(in) == LV_INDEV_STATE_PRESSED;
  lv_point_t p;
  lv_indev_get_point(in, &p);
  if (pulsa && !pulsado_) {
    p0_ = p1_ = p;
    toque_++;
    veto_swipe_ = noche_ != Noche::No || (actual_ != nullptr && !actual_->permite_volver_deslizando());
  } else if (!pulsa && pulsado_) {
    const int dx = p1_.x - p0_.x, dy = p1_.y - p0_.y;
    if (dx > SWIPE_PX && std::abs(dy) < dx && v_.hay_volver && !veto_swipe_ && !entrando_ &&
        ctx().flujo != nullptr)
      ctx().flujo->volver();
  }
  if (pulsa) p1_ = p;
  pulsado_ = pulsa;
  // En el inicio, deslizar hacia abajo apaga la pantalla (menos empezando en el deslizador del ratio)
  const int dx = p1_.x - p0_.x, dy = p1_.y - p0_.y;
  if (pulsa && !veto_swipe_ && v_.paso == Paso::Dosis && dy > 120 && std::abs(dx) < dy / 2 &&
      (p0_.y < 370 || p0_.y > 480))
    ctx().apagar_ya = true;
}

void Ui::cada_cuadro(uint32_t ms) {
  if (!listo_) return;
  gestos();
  reposo(ms);
  if (noche_ == Noche::Apagada || noche_ == Noche::Encendiendo) {
    noche(ms);
    return;
  }
  if (noche_ == Noche::Apagando) noche(ms);
  // Durante la transición se avanza a cada vuelta del loop (la fluidez la da el reloj); el resto, a ~30 fps.
  if (ms - ult_cuadro_ < CUADRO_MS && !forzar_ && !entrando_) return;
  ult_cuadro_ = ms;

  // Flujo::vista() reconstruye todas las cadenas: solo se pide si Flujo cambió, si la pantalla se anima o cada VISTA_MS.
  const uint32_t cambios = ctx().flujo->cambios();
  const bool nueva = forzar_ || actual_ == nullptr || cambios != cambios_vista_ || animando_prev_ ||
                     ms - ult_vista_ >= VISTA_MS;
  if (nueva) {
    ctx().flujo->vista(v_);
    cambios_vista_ = cambios;
    ult_vista_ = ms;
    if (actual_ == nullptr || v_.cambio_n != cambio_n_ || v_.paso != paso_actual_) cambiar_pantalla(ms);
  }
  const bool anima = animar(ms);
  const bool termina = anima_prev_ && !anima;  // acaba de terminar la transición: la flecha ya puede aparecer
  anima_prev_ = anima;
  if (!nueva && !termina) return;

  mostrar(flecha_, v_.hay_volver && !anima);

  const uint32_t f = firma(v_);
  animando_prev_ = actual_->animando(v_);
  if (forzar_ || f != firma_ || animando_prev_) {
    actual_->actualizar(v_);
    firma_ = f;
    forzar_ = false;
  }
}

}  // namespace espresso::ui
