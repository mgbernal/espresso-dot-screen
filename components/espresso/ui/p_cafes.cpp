// Pantalla Cafes «Tu café» (diseño esCafes): lista de hasta 6 cafés.
//   toque corto = usar · deslizar a la izquierda > 100 px = Modificar / Eliminar · mantener 0,6 s = opciones
//   (en las opciones, Eliminar pide un segundo toque).
#include <cstdlib>

#include "prep_util.h"

namespace espresso::ui {

namespace {

constexpr int FILA_H = 112, FILA_PASO = 124, BTN_W = 150, SWIPE_PX = 100, MANTENER_MS = 600, TOLERANCIA = 12;

class PCafes : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    etiqueta(raiz, F44, col::BLANCO, "Tu café", 112, ey(32, F44), 300);
    etiqueta(raiz, F36, col::TEXTO3, "Mantén o desliza ‹", 280, ey(36, F36), 400, LV_TEXT_ALIGN_RIGHT);

    lista_ = contenedor(raiz, 40, 108, 640, 472);
    lv_obj_add_flag(lista_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(lista_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(lista_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_remove_flag(lista_, LV_OBJ_FLAG_SCROLL_ELASTIC);
    for (int i = 0; i < Cafes::MAX; i++) {
      Fila& f = fila_[i];
      f.p = this;
      f.i = i;
      f.holder = contenedor(lista_, 0, i * FILA_PASO, 640, FILA_H, col::SUPERFICIE, 16);
      f.b_mod = boton(f.holder, "Modificar", Estilo::Molido, 340, 0, BTN_W, FILA_H, [i]() { flujo().editar(i); }, F40);
      f.b_del = boton(f.holder, "Eliminar", Estilo::Error, 490, 0, BTN_W, FILA_H, [i]() { flujo().eliminar_cafe(i); }, F40);
      lv_obj_set_style_radius(f.b_mod, 0, 0);
      lv_obj_set_style_radius(f.b_del, 0, 0);
      mostrar(f.b_mod, false);
      mostrar(f.b_del, false);
      f.front = contenedor(f.holder, 0, 0, 640, FILA_H, col::SUPERFICIE, 16);
      lv_obj_add_flag(f.front, LV_OBJ_FLAG_CLICKABLE);
      f.nom = etiqueta(f.front, F44, col::BLANCO, "", 24, 6, 592);
      lv_label_set_long_mode(f.nom, LV_LABEL_LONG_MODE_DOTS);
      lv_obj_set_height(f.nom, 54);
      f.det = etiqueta(f.front, F36, col::TEXTO3, "", 24, 58, 592);
      lv_label_set_long_mode(f.det, LV_LABEL_LONG_MODE_DOTS);
      lv_obj_set_height(f.det, 46);
      lv_obj_add_event_cb(f.front, &PCafes::cb_fila, LV_EVENT_ALL, &f);
    }

    nuevo_ = boton(raiz, "Café nuevo", Estilo::Secundario, 40, 604, 250, 92, []() { flujo().cafe_nuevo(); }, F40);
    movil_ = boton(raiz, "Editar en el móvil", Estilo::Primario, 306, 604, 374, 92, []() { flujo().abrir(Paso::Movil); }, F44);

    crear_menu(raiz);
  }

  // Deslizar a la derecha cierra una fila abierta: mientras haya una abierta (o la hoja de opciones) no es «volver».
  bool permite_volver_deslizando() const override {
    if (menu_abierto_ || cierre_en_toque_) return false;
    for (const auto& f : fila_)
      if (f.abierta) return false;
    return true;
  }

  bool animando(const Flujo::Vista&) override { return sin_red_ != (ctx().red != Red::Conectada); }

  void actualizar(const Flujo::Vista& v) override {
    sin_red_ = ctx().red != Red::Conectada;
    texto(boton_etiqueta(movil_), sin_red_ ? "Conectar el Wi-Fi" : "Editar en el móvil");
    if (v.cafes_n != n_ant_) {  // altas o bajas: indices nuevos, nada abierto
      n_ant_ = v.cafes_n;
      for (auto& f : fila_) cerrar_fila(f);
      cerrar_menu();
    }
    for (int i = 0; i < Cafes::MAX; i++) {
      Fila& f = fila_[i];
      const bool hay = i < v.cafes_n;
      mostrar(f.holder, hay);
      if (!hay) continue;
      const auto& k = v.cafes[i];
      texto(f.nom, k.nombre);
      texto(f.det, sin_raya(k.detalle));
      color_fondo(f.front, k.activo ? col::MOLIDO : col::SUPERFICIE);
      color_texto(f.nom, k.activo ? col::TEXTO_OSCURO : col::BLANCO);
      // Su momento según el tueste: reposando en ámbar, en su punto en verde, pasándose en rojo
      color_texto(f.det, k.activo ? col::TEXTO_OSCURO
                                  : (k.momento == Momento::Reposando  ? col::BEBIDA
                                     : k.momento == Momento::EnSuPunto ? col::GRANO
                                     : k.momento == Momento::Pasandose ? col::ERROR
                                                                       : col::TEXTO3));
      f.ancho = k.puede_borrar ? 2 * BTN_W : BTN_W;
      f.borrable = k.puede_borrar;
      mostrar(f.b_del, k.puede_borrar && f.x != 0);
      lv_obj_set_x(f.b_mod, k.puede_borrar ? 340 : 490);
    }
    // Lista llena: los colores del botón al 40 % sobre el fondo, ya mezclados (la opacidad de grupo pide una capa)
    const bool llena = v.cafes_n >= Cafes::MAX;
    color_fondo(nuevo_, llena ? 0x1A1A1F : col::SUPERFICIE);
    color_texto(boton_etiqueta(nuevo_), llena ? 0x707072 : col::BLANCO);
    puede_borrar_ = v.cafes_n > 1;
    mostrar(menu_borrar_, puede_borrar_);
  }

 private:
  struct Fila {
    PCafes* p = nullptr;
    int i = 0, ancho = BTN_W, x0 = 0, x = 0;
    lv_obj_t *holder = nullptr, *front = nullptr, *nom = nullptr, *det = nullptr, *b_mod = nullptr, *b_del = nullptr;
    bool borrable = false, abierta = false, pulsada = false, movida = false, larga = false;
    lv_point_t p0{};
    uint32_t t0 = 0;
  };

  static void cb_fila(lv_event_t* e) {
    Fila& f = *static_cast<Fila*>(lv_event_get_user_data(e));
    f.p->evento_fila(f, lv_event_get_code(e));
  }

  void evento_fila(Fila& f, lv_event_code_t code) {
    lv_point_t p{};
    if (lv_indev_t* in = lv_indev_active()) lv_indev_get_point(in, &p);
    switch (code) {
      case LV_EVENT_PRESSED:
        for (auto& o : fila_)
          if (&o != &f && o.abierta) {
            cerrar_fila(o);
            cierre_en_toque_ = true;  // este toque ya cerró una fila: su deslizamiento no es «volver»
          }
        f.pulsada = true;
        f.movida = f.larga = false;
        f.p0 = p;
        f.t0 = lv_tick_get();
        f.x0 = f.abierta ? -f.ancho : 0;
        break;
      case LV_EVENT_PRESSING: {
        if (!f.pulsada || f.larga) break;
        const int dx = p.x - f.p0.x, dy = p.y - f.p0.y;
        if (!f.movida && std::abs(dx) > TOLERANCIA && std::abs(dx) > std::abs(dy)) f.movida = true;
        if (f.movida) {
          int x = f.x0 + dx;
          if (x > 0) x = 0;
          if (x < -f.ancho) x = -f.ancho;
          mover(f, x);
        } else if (std::abs(dx) <= TOLERANCIA && std::abs(dy) <= TOLERANCIA &&
                   lv_tick_elaps(f.t0) >= (uint32_t) MANTENER_MS) {
          f.larga = true;
          abrir_menu(f.i);
        }
        break;
      }
      case LV_EVENT_RELEASED: {
        cierre_en_toque_ = false;
        if (!f.pulsada) break;
        f.pulsada = false;
        if (f.larga) break;
        if (f.movida) {
          const int dx = p.x - f.p0.x;
          const bool abrir = f.abierta ? dx < SWIPE_PX / 2 : dx < -SWIPE_PX;
          if (abrir) {
            f.abierta = true;
            mover(f, -f.ancho);
          } else {
            cerrar_fila(f);
          }
        } else if (f.abierta) {
          cerrar_fila(f);
        } else {
          flujo().usar_cafe(f.i);
        }
        break;
      }
      case LV_EVENT_PRESS_LOST:  // el gesto pasó a ser desplazamiento vertical
        cierre_en_toque_ = false;
        f.pulsada = false;
        if (f.movida) {
          if (f.abierta) mover(f, -f.ancho);
          else cerrar_fila(f);
        }
        break;
      default: break;
    }
  }

  static void cerrar_fila(Fila& f) {
    f.abierta = false;
    f.pulsada = false;
    mover(f, 0);
  }

  // Los botones de detrás y el recorte de las esquinas (caro: una capa aparte) solo existen con la fila corrida.
  static void mover(Fila& f, int x) {
    if (x == f.x) return;
    if ((x != 0) != (f.x != 0)) {
      lv_obj_set_style_clip_corner(f.holder, x != 0, 0);
      mostrar(f.b_mod, x != 0);
      mostrar(f.b_del, x != 0 && f.borrable);
    }
    f.x = x;
    lv_obj_set_x(f.front, x);
  }

  // ---- Hoja de opciones (mantener 0,6 s) ----
  void crear_menu(lv_obj_t* raiz) {
    velo_ = contenedor(raiz, 0, 0, ANCHO, ALTO, col::FONDO);
    lv_obj_set_style_bg_opa(velo_, LV_OPA_70, 0);
    lv_obj_add_flag(velo_, LV_OBJ_FLAG_CLICKABLE);
    al_pulsar(velo_, [this]() { cerrar_menu(); });
    hoja_ = contenedor(raiz, 0, 260, ANCHO, 484, 0x1C1C22, 24);
    lv_obj_add_flag(hoja_, LV_OBJ_FLAG_CLICKABLE);  // los toques en la hoja no llegan al velo
    menu_nom_ = etiqueta(hoja_, F52, col::BLANCO, "", 40, ey(28, F52), 640);
    lv_label_set_long_mode(menu_nom_, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(menu_nom_, 62);
    boton(hoja_, "Usar este café", Estilo::Primario, 40, 104, 312, 92, [this]() {
      flujo().usar_cafe(menu_i_);
      cerrar_menu();
    }, F40);
    boton(hoja_, "Modificar", Estilo::Molido, 368, 104, 312, 92, [this]() {
      const int i = menu_i_;
      cerrar_menu();
      flujo().editar(i);
    }, F40);
    boton(hoja_, "En el móvil", Estilo::Secundario, 40, 212, 312, 92, [this]() {
      cerrar_menu();
      flujo().abrir(Paso::Movil);
    }, F40);
    menu_borrar_ = boton(hoja_, "Eliminar", Estilo::Secundario, 368, 212, 312, 92, [this]() {
      if (!confirmar_) {
        confirmar_ = true;
        estilo_borrar();
      } else {
        const int i = menu_i_;
        cerrar_menu();
        flujo().eliminar_cafe(i);
      }
    }, F40);
    estilo_borrar();
    lv_obj_t* cancelar = boton(hoja_, "Cancelar", Estilo::Transparente, 40, 320, 640, 92, [this]() { cerrar_menu(); }, F40);
    lv_obj_set_style_text_color(boton_etiqueta(cancelar), c(col::TEXTO2), 0);
    mostrar(velo_, false);
    mostrar(hoja_, false);
  }

  void estilo_borrar() {
    boton_estilo(menu_borrar_, confirmar_ ? Estilo::Error : Estilo::Secundario);
    lv_obj_t* l = boton_etiqueta(menu_borrar_);
    texto(l, confirmar_ ? "Toca para borrar" : "Eliminar");
    lv_obj_set_style_text_color(l, c(confirmar_ ? col::TEXTO_OSCURO : col::ERROR), 0);
    lv_obj_center(l);
  }

  void abrir_menu(int i) {
    for (auto& f : fila_) cerrar_fila(f);
    menu_i_ = i;
    confirmar_ = false;
    texto(menu_nom_, lv_label_get_text(fila_[i].nom));
    estilo_borrar();
    mostrar(menu_borrar_, puede_borrar_);
    mostrar(velo_, true);
    mostrar(hoja_, true);
    menu_abierto_ = true;
  }

  void cerrar_menu() {
    menu_abierto_ = false;
    confirmar_ = false;
    estilo_borrar();
    mostrar(velo_, false);
    mostrar(hoja_, false);
  }

  Fila fila_[Cafes::MAX];
  bool sin_red_ = false;
  lv_obj_t *movil_ = nullptr, *lista_ = nullptr, *nuevo_ = nullptr, *velo_ = nullptr, *hoja_ = nullptr, *menu_nom_ = nullptr,
           *menu_borrar_ = nullptr;
  int n_ant_ = -1, menu_i_ = 0;
  bool confirmar_ = false, puede_borrar_ = true, menu_abierto_ = false, cierre_en_toque_ = false;
};

}  // namespace

Pantalla* nueva_cafes() { return new PCafes(); }

}  // namespace espresso::ui
