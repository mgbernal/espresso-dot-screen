// Pantalla Lavado (diseño esLavado): aro con sonrisa, «Toca lavar el grupo», Luego / Ya está lavado.
#include "prep_util.h"

namespace espresso::ui {

namespace {

class PLavado : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    // Aro (círculo de radio 84 y trazo 10, centro 360,160), disco interior (r 44) y sonrisa
    lv_obj_t* aro = contenedor(raiz, 271, 71, 178, 178);
    lv_obj_set_style_radius(aro, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(aro, 10, 0);
    lv_obj_set_style_border_color(aro, c(col::MOLIDO), 0);
    lv_obj_set_style_border_opa(aro, LV_OPA_COVER, 0);
    pasivo(aro);
    lv_obj_t* disco = contenedor(raiz, 316, 116, 88, 88, col::SUPERFICIE, LV_RADIUS_CIRCLE);
    pasivo(disco);
    static const lv_point_precise_t SONRISA[5] = {{70, 150}, {85, 162}, {100, 166}, {115, 162}, {130, 150}};
    lv_obj_t* s = lv_line_create(raiz);
    lv_obj_remove_style_all(s);
    pasivo(s);
    lv_obj_set_pos(s, 260, 60);
    lv_line_set_points(s, SONRISA, 5);
    lv_obj_set_style_line_width(s, 8, 0);
    lv_obj_set_style_line_color(s, c(col::MOLIDO), 0);
    lv_obj_set_style_line_rounded(s, true, 0);

    etiqueta(raiz, F76, col::BLANCO, "Toca lavar el grupo", 40, ey(290, F76), 640, LV_TEXT_ALIGN_CENTER);
    txt_ = etiqueta(raiz, F40, col::TEXTO2, "", 40, ey(384, F40), 640, LV_TEXT_ALIGN_CENTER);

    boton(raiz, "Luego", Estilo::Secundario, 40, 604, 200, 92, []() { flujo().lavado_luego(); }, F40);
    boton(raiz, "Ya está lavado", Estilo::Primario, 256, 604, 424, 92, []() { flujo().lavado_hecho(); }, F44);
  }

  void actualizar(const Flujo::Vista& v) override {
    texto(txt_, v.lavado_txt + "\nDisco ciego, pastilla y el ciclo\nde limpieza de la Sage");
  }

 private:
  lv_obj_t* txt_ = nullptr;
};

}  // namespace

Pantalla* nueva_lavado() { return new PLavado(); }

}  // namespace espresso::ui
