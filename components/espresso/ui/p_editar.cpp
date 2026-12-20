// Pantalla EditarCafe (diseño esEditar): nombre, botón Móvil, tueste y seis ajustes con − y +.
#include "prep_util.h"

namespace espresso::ui {

namespace {

class PEditar : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    nombre_ = etiqueta(raiz, F44, col::BLANCO, "", 112, ey(32, F44), 358);
    lv_label_set_long_mode(nombre_, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(nombre_, 54);
    boton(raiz, "Móvil", Estilo::Secundario, 520, 8, 160, 92, []() { flujo().abrir(Paso::Movil); }, F40);

    static const char* const N[3] = {"Claro", "Medio", "Oscuro"};
    static const Tueste T[3] = {Tueste::Claro, Tueste::Medio, Tueste::Oscuro};
    for (int i = 0; i < 3; i++) {
      const Tueste t = T[i];
      tueste_[i] = boton(raiz, N[i], Estilo::Secundario, 40 + i * 217, 116, i == 2 ? 206 : 205, 92,
                         [t]() { flujo().editar_tueste(t); }, F40);
    }

    campo(raiz, 0, "Dosis (g)", Campo::Dosis);
    campo(raiz, 1, "Ratio", Campo::Ratio);
    campo(raiz, 2, "Tiempo objetivo (s)", Campo::Diana);
    campo(raiz, 3, "Temperatura", Campo::Temp);
    campo(raiz, 4, "Molino: vuelta · número", Campo::Dial, F36);
    campo(raiz, 5, "Tostado hace", Campo::Dias);
  }

  void actualizar(const Flujo::Vista& v) override {
    texto(nombre_, v.edit_nombre);
    for (int i = 0; i < 3; i++) {
      const bool s = (int) v.edit_tueste == i;
      if (s != sel_[i]) {
        sel_[i] = s;
        boton_estilo(tueste_[i], s ? Estilo::Molido : Estilo::Secundario);
      }
    }
    texto(val_[0].valor, v.edit_dosis_txt);
    texto(val_[1].valor, v.edit_ratio_txt);
    texto(val_[2].valor, v.edit_diana_txt);
    texto(val_[3].valor, v.edit_temp_txt);
    texto(val_[4].valor, v.edit_dial_txt);
    texto(val_[5].valor, sin_raya(v.edit_dias_txt));
  }

 private:
  // Celda i (2 columnas x 3 filas): título gris de 36 px y debajo el paso − valor +.
  void campo(lv_obj_t* raiz, int i, const char* titulo, Campo cp, Fte f = F44) {
    const int x = 40 + (i % 2) * 340, y = 228 + (i / 2) * 154;
    etiqueta(raiz, F36, col::TEXTO3, titulo, x, ey(y, F36), 300);
    val_[i] = paso_valor(raiz, x, y + 44, 300, 92, f, col::MOLIDO, [cp]() { flujo().ajusta(cp, -1); },
                         [cp]() { flujo().ajusta(cp, 1); });
  }

  lv_obj_t* nombre_ = nullptr;
  lv_obj_t* tueste_[3] = {};
  bool sel_[3] = {};
  PasoValor val_[6];
};

}  // namespace

Pantalla* nueva_editar() { return new PEditar(); }

}  // namespace espresso::ui
