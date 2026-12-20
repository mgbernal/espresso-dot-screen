// Pantalla Báscula («Solo pesar»): una báscula normal, con el peso enorme y un botón de tara de casi todo el ancho.
#include "tiro_util.h"

namespace espresso::ui {

namespace {
using namespace tiro;

class PBascula : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    titulo_ = etiqueta(raiz, F44, col::BLANCO, "", 112, y_css(F44, 32), 560);
    peso_ = numero_grande(raiz, F208, F76, col::BLANCO, "g", 0, 258, ANCHO);
    lv_obj_set_style_text_align(peso_.num, LV_TEXT_ALIGN_RIGHT, 0);
    estado_ = etiqueta(raiz, F40, col::TEXTO2, "", 40, y_css(F40, 408), 640, LV_TEXT_ALIGN_CENTER);

    tara_ = boton(raiz, "Tara", Estilo::Primario, 40, 508, 640, 192, []() { flujo().tara(); }, F76);
    lv_obj_align(boton_etiqueta(tara_), LV_ALIGN_CENTER, 0, -26);
    pie_ = etiqueta(tara_, F36, col::TEXTO_OSCURO, "Poner a cero", 0, 0);
    lv_obj_align(pie_, LV_ALIGN_CENTER, 0, 44);
  }

  void actualizar(const Flujo::Vista& v) override {
    texto(titulo_, v.titulo);
    // El 1 es más estrecho que el resto: con el ancho de «000,0» la «g» no baila mientras cambian las cifras
    std::string molde = v.peso_txt;
    for (char& k : molde)
      if (k >= '0' && k <= '9') k = '0';
    if (molde != molde_) {
      molde_ = molde;
      lv_obj_set_width(peso_.num, LV_SIZE_CONTENT);
      texto(peso_.num, molde);
      lv_obj_update_layout(peso_.num);
      lv_obj_set_width(peso_.num, lv_obj_get_width(peso_.num) + 8);
    }
    texto(peso_.num, v.peso_txt);
    texto(estado_, v.estado);
    if ((int) v.bascula != hay_) {
      hay_ = v.bascula;
      color_texto(estado_, v.bascula ? col::TEXTO2 : col::ERROR);
      mostrar(peso_.unidad, v.bascula);
      boton_estilo(tara_, v.bascula ? Estilo::Primario : Estilo::Secundario);
      color_texto(pie_, v.bascula ? col::TEXTO_OSCURO : col::TEXTO2);
    }
  }

 private:
  lv_obj_t *titulo_ = nullptr, *estado_ = nullptr, *tara_ = nullptr, *pie_ = nullptr;
  NumeroGrande peso_;
  std::string molde_;
  int hay_ = -1;
};

}  // namespace

Pantalla* nueva_bascula() { return new PBascula(); }

}  // namespace espresso::ui
