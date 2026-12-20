// Pantallas Café en grano y Café molido (tableros 1, 1b y 2 del diseño): número enorme, estado, objetivo,
// aguja de ajuste fino y un montón que sube con el peso (granos o polvo).
#include <algorithm>
#include <cmath>

#include "tiro_util.h"

namespace espresso::ui {

namespace {
using namespace tiro;

constexpr int FILAS = 4, POR_FILA = 19;  // granos: 76 + 76 surcos
constexpr int MOTAS = 64;
constexpr int GOTAS = 3;

// ---- Montón ----
// La cima (granos o loma) se dibuja una sola vez en una imagen RGB565 opaca, con el fondo de pantalla ya puesto; debajo
// todo es color liso. Al subir o bajar solo se copia esa tira y se repinta la banda que cambia, no 150 piezas redondas
// ni el montón entero. La imagen va a la PSRAM y se guarda hasta apagar (173 KB grano, 346 KB molido).
class Monton {
 public:
  void crear(lv_obj_t* raiz, bool molido, uint32_t cuerpo, const uint32_t (&tono)[3]) {
    cuerpo_ = cuerpo;
    alto_ = molido ? 240 : 120;
    static lv_draw_buf_t* tiras[2] = {};
    lv_draw_buf_t*& t = tiras[molido ? 1 : 0];
    if (t == nullptr) {
      t = lv_draw_buf_create(ANCHO, alto_, LV_COLOR_FORMAT_RGB565, LV_STRIDE_AUTO);
      if (t != nullptr) dibujar_tira(raiz, t, molido, cuerpo, tono);
    }
    tira_ = t;
    obj_ = contenedor(raiz, 0, 0, ANCHO, ALTO);
    pasivo(obj_);
    lv_obj_add_event_cb(
        obj_, [](lv_event_t* e) { static_cast<Monton*>(lv_event_get_user_data(e))->pintar(e); }, LV_EVENT_DRAW_MAIN,
        this);
  }

  // Borde de arriba de la tira, en coordenadas de la pantalla; ALTO = no se ve.
  void cima(int y) {
    if (y == y_) return;
    lv_area_t a;
    lv_obj_get_coords(obj_, &a);
    const int y0 = a.y1;
    a.y1 = y0 + std::min(y, y_);
    // Por debajo de la tira más baja el color es el mismo antes y después
    a.y2 = y0 + std::min(ALTO, std::max(y, y_) + alto_) - 1;
    y_ = y;
    lv_obj_invalidate_area(obj_, &a);
  }

 private:
  static void pieza(lv_layer_t* l, int x, int y, int w, int h, uint32_t color, int radio) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c(color);
    d.radius = radio;
    const lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(l, &d, &a);
  }

  static void dibujar_tira(lv_obj_t* raiz, lv_draw_buf_t* buf, bool molido, uint32_t cuerpo,
                           const uint32_t (&tono)[3]) {
    lv_obj_t* lienzo = lv_canvas_create(raiz);
    lv_canvas_set_draw_buf(lienzo, buf);
    lv_canvas_fill_bg(lienzo, c(col::FONDO), LV_OPA_COVER);
    lv_layer_t l;
    lv_canvas_init_layer(lienzo, &l);
    uint32_t sem = molido ? 77u : 1234u;
    auto azar = [&sem](int n) {  // 0..n-1, determinista
      sem = sem * 1664525u + 1013904223u;
      return (int) ((sem >> 16) % (uint32_t) n);
    };
    // 22 px por encima del cuerpo para que asomen los granos
    if (molido) {
      pieza(&l, -90, 22, 900, 260, cuerpo, LV_RADIUS_CIRCLE);  // la loma
      pieza(&l, 0, 152, ANCHO, 608, cuerpo, 0);
      for (int i = 0; i < MOTAS; i++) {
        const int w = 10 + azar(14), h = 7 + azar(6);
        const int x = azar(ANCHO) - w / 2;
        const int u = x + w / 2 - 360;  // la loma baja hacia los lados
        const int y = 22 + (int) (130.f * (1.f - std::sqrt(std::max(0.f, 1.f - (u * u) / (450.f * 450.f))))) + 6 +
                      azar(60);
        pieza(&l, x, y, w, h, tono[azar(3)], LV_RADIUS_CIRCLE);
      }
    } else {
      pieza(&l, 0, 22, ANCHO, 738, cuerpo, 0);
      for (int f = 0; f < FILAS; f++) {
        for (int i = 0; i < POR_FILA; i++) {
          const int w = 44 + azar(16), h = 30 + azar(8);
          const int cx = i * 40 + (f % 2) * 20 + azar(10) - 5;
          const int cy = 22 + f * 24 + azar(8) - 4;
          pieza(&l, cx - w / 2, cy - h / 2, w, h, tono[azar(3)], LV_RADIUS_CIRCLE);
          pieza(&l, cx - w / 2 + w / 2 - 2, cy - h / 2 + 5, 4, h - 10, 0x23140B, 2);  // el surco del grano
        }
      }
    }
    lv_canvas_finish_layer(lienzo, &l);
    lv_obj_delete(lienzo);  // la imagen no es suya: sigue viva
  }

  void pintar(lv_event_t* e) {
    if (y_ >= ALTO) return;
    lv_layer_t* l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj_, &a);
    const int x0 = a.x1, y0 = a.y1;
    if (tira_ != nullptr) {
      lv_draw_image_dsc_t d;
      lv_draw_image_dsc_init(&d);
      d.src = tira_;
      const lv_area_t t = {x0, y0 + y_, x0 + ANCHO - 1, y0 + y_ + alto_ - 1};
      lv_draw_image(l, &d, &t);
    }
    const int bajo = y_ + (tira_ != nullptr ? alto_ : 22);
    if (bajo < ALTO) pieza(l, x0, y0 + bajo, ANCHO, ALTO - bajo, cuerpo_, 0);
  }

  lv_obj_t* obj_ = nullptr;
  lv_draw_buf_t* tira_ = nullptr;
  uint32_t cuerpo_ = 0;
  int alto_ = 0, y_ = ALTO;
};

class PPesaje : public Pantalla {
 public:
  explicit PPesaje(bool molido) : molido_(molido) {}

  void crear(lv_obj_t* raiz) override {
    const uint32_t cuerpo = molido_ ? 0x3A2213 : 0x23140B;
    const uint32_t tono[3] = {molido_ ? 0x24140Au : 0x4C2E19u, molido_ ? 0x5C3A22u : 0x5C3920u,
                              molido_ ? 0x4B2D18u : 0x6B4426u};

    monton_.crear(raiz, molido_, cuerpo, tono);  // sube con el peso

    // ---- Granos o polvo que caen mientras el peso sube ----
    for (int i = 0; i < GOTAS; i++) {
      cae_[i] = rect(raiz, 340 + i * 20, 0, molido_ ? 18 : 30, molido_ ? 12 : 20, tono[(i + 1) % 3], LV_RADIUS_CIRCLE);
      mostrar(cae_[i], false);
    }

    // ---- Cabecera ----
    titulo_ = etiqueta(raiz, F40, col::BLANCO, "", 112, y_css(F40, 32), 560);
    objetivo_ = etiqueta(raiz, F36, col::GRANO, "", 40, y_css(F36, 142), 640, LV_TEXT_ALIGN_RIGHT);
    linea_ = rect(raiz, 0, 188, ANCHO, 4, col::GRANO);

    // ---- Aguja de ajuste fino (solo en grano, a menos de 1 g) ----
    fino_ = contenedor(raiz, 40, 100, 440, 72);
    pasivo(fino_);
    rect(fino_, 0, 24, 440, 24, col::SUPERFICIE, 12);
    zona_ = rect(fino_, 176, 24, 88, 24, col::GRANO);
    aguja_ = rect(fino_, 215, 8, 10, 56, col::BLANCO, 5);
    mostrar(fino_, false);

    // ---- Número, estado y pista ----
    peso_ = numero_grande(raiz, F320, F80, col::BLANCO, "g", 0, 365, ANCHO);
    lv_obj_set_style_text_letter_space(peso_.num, -6, 0);
    estado_ = etiqueta(raiz, F48, col::BLANCO, "", 0, y_css(F48, 522), ANCHO, LV_TEXT_ALIGN_CENTER);
    pista_ = etiqueta(raiz, F40, col::TEXTO2, "", 0, y_css(F40, 626), ANCHO, LV_TEXT_ALIGN_CENTER);

    avisos_.crear(raiz);
  }

  bool animando(const Flujo::Vista& v) override {
    return std::fabs(vis_ - v.nivel) > 0.002f || (t_mov_ >= 0 && v.seg_en_paso - t_mov_ < 0.7f);
  }

  void actualizar(const Flujo::Vista& v) override {
    texto(titulo_, v.titulo);
    texto(objetivo_, v.objetivo_txt);
    color_texto(objetivo_, v.color);
    color_fondo(linea_, v.color);
    color_fondo(zona_, v.color);
    texto(peso_.num, v.peso_txt);
    texto(estado_, v.estado);
    texto(pista_, v.pista);

    const bool fino = v.ajuste_fino && v.recipiente_puesto;
    mostrar(fino_, fino);
    if (fino) lv_obj_set_x(aguja_, (int) std::lround(215.f - v.aguja * 215.f));

    // Nivel suavizado
    if (std::fabs(v.peso - peso_prev_) > 0.04f) {
      t_mov_ = v.seg_en_paso;
      peso_prev_ = v.peso;
    }
    // Aproximación exponencial según el reloj (no según los cuadros): igual de suave a 30 que a 60 fps
    const uint32_t ahora = lv_tick_get();
    float dt = t_tick_ == 0 ? 0.033f : (float) (ahora - t_tick_) / 1000.f;
    if (dt > 0.1f) dt = 0.1f;
    t_tick_ = ahora ? ahora : 1;
    vis_ += (v.nivel - vis_) * (1.f - std::exp(-dt / 0.08f));
    if (std::fabs(vis_ - v.nivel) < 0.002f) vis_ = v.nivel;
    const int alto = (int) std::lround(std::min(536.f, vis_ * 530.f));
    const int cima = alto > 1 ? ALTO - alto - 22 : ALTO;
    monton_.cima(cima);
    const bool mueve = t_mov_ >= 0 && v.seg_en_paso - t_mov_ < 0.6f && !v.perdida;
    for (int i = 0; i < GOTAS; i++) {
      mostrar(cae_[i], mueve);
      if (mueve) {
        const float f = std::fmod(v.seg_en_paso * 2.2f + i / (float) GOTAS, 1.f);
        const int y = (int) (f * std::max(60, cima + 22));
        lv_obj_set_y(cae_[i], y);
      }
    }
    avisos_.actualizar(v);
  }

 private:
  bool molido_;
  lv_obj_t *titulo_ = nullptr, *objetivo_ = nullptr, *linea_ = nullptr, *fino_ = nullptr,
           *zona_ = nullptr, *aguja_ = nullptr, *estado_ = nullptr, *pista_ = nullptr;
  lv_obj_t* cae_[GOTAS] = {};
  NumeroGrande peso_;
  Avisos avisos_;
  Monton monton_;
  float vis_ = 0, peso_prev_ = 0, t_mov_ = -1;
  uint32_t t_tick_ = 0;
};

}  // namespace

Pantalla* nueva_pesaje(Paso p) { return new PPesaje(p == Paso::Molido); }

}  // namespace espresso::ui
