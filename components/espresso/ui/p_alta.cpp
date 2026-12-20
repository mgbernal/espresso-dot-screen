// Pantallas del alta de café nuevo: AltaTueste (1 de 3) y AltaSage (2 de 3). El paso 3 (tiros) es la calibración.
#include "prep_util.h"

namespace espresso::ui {

namespace {

// Fila «etiqueta  [−]  valor  [+]» de 92 px de alto a partir de y (como el diseño: valor de 150 px entre botones).
PasoValor fila_paso(lv_obj_t* raiz, const char* nombre, int y, std::function<void()> menos, std::function<void()> mas,
                    Fte f = F52) {
  etiqueta(raiz, F40, col::BLANCO, nombre, 40, cy_txt(y + 46, F40), 330);
  return paso_valor(raiz, 314, y, 366, 92, f, col::MOLIDO, std::move(menos), std::move(mas));
}

class PAltaTueste : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    etiqueta(raiz, F44, col::BLANCO, "Café nuevo · 1 de 3", 112, ey(32, F44), 560);
    etiqueta(raiz, F52, col::BLANCO, "¿Cómo es el tueste?", 40, ey(104, F52), 640);
    static const char* const N[3] = {"Claro", "Medio", "Oscuro"};
    static const Tueste T[3] = {Tueste::Claro, Tueste::Medio, Tueste::Oscuro};
    for (int i = 0; i < 3; i++) {
      const Tueste t = T[i];
      op_[i] = boton_dos(raiz, N[i], "", 40, 172 + i * 116, 640, 104, [t]() { flujo().alta_tueste(t); }, F44, F36, 6, 54);
    }
    dias_ = fila_paso(raiz, "Tostado hace", 520, []() { flujo().ajusta(Campo::Dias, -1); },
                      []() { flujo().ajusta(Campo::Dias, 1); });
    boton(raiz, "Siguiente", Estilo::Primario, 40, 616, 640, 92, []() { flujo().siguiente(); }, F44);
  }

  void actualizar(const Flujo::Vista& v) override {
    for (int i = 0; i < 3; i++) {
      texto(op_[i].nota, v.alta_recetas[i]);
      boton_dos_estilo(op_[i], (int) v.edit_tueste == i);
    }
    texto(dias_.valor, sin_raya(v.edit_dias_txt));
  }

 private:
  Boton2 op_[3];
  PasoValor dias_;
};

class PAltaSage : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    etiqueta(raiz, F44, col::BLANCO, "Café nuevo · 2 de 3", 112, ey(32, F44), 560);
    etiqueta(raiz, F52, col::BLANCO, "Pon la Sage a", 40, ey(108, F52), 640);
    temp_ = numero_grande(raiz, F208, F64, col::BEBIDA, "°C", 0, 268, ANCHO);
    pista_ = etiqueta(raiz, F36, col::TEXTO2, "", 40, ey(350, F36), 640, LV_TEXT_ALIGN_CENTER);
    dial_ = fila_paso(raiz, "Molino al empezar", 444, []() { flujo().ajusta(Campo::Dial, -1); },
                      []() { flujo().ajusta(Campo::Dial, 1); }, F44);
    etiqueta(raiz, F36, col::TEXTO3, "Luego, tiros de prueba hasta la diana", 40, ey(546, F36), 640);
    boton(raiz, "Ajustar luego", Estilo::Secundario, 40, 604, 250, 92, []() { flujo().alta_luego(); }, F40);
    boton(raiz, "Empezar los tiros", Estilo::Primario, 306, 604, 374, 92, []() { flujo().alta_calibrar(); }, F44);
  }

  void actualizar(const Flujo::Vista& v) override {
    texto(temp_.num, std::to_string(v.edit_temp));
    texto(pista_, v.alta_pista);
    texto(dial_.valor, v.edit_dial_txt);
  }

 private:
  NumeroGrande temp_;
  lv_obj_t* pista_ = nullptr;
  PasoValor dial_;
};

}  // namespace

Pantalla* nueva_alta_tueste() { return new PAltaTueste(); }
Pantalla* nueva_alta_sage() { return new PAltaSage(); }

}  // namespace espresso::ui
