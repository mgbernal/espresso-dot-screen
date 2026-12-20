// Pantalla Sonidos y pantalla: volumen (0..10), apagado de la pantalla y ocho muestras para escuchar. Se llega con pulsación larga en el volumen.
#include "prep_util.h"

namespace espresso::ui {

namespace {

struct Prueba {
  const char *nombre, *uso;
  Evento ev;
};
// «Cuenta atrás» suena como su primer pitido (Mi5); el diseño los encadena de uno en uno.
constexpr Prueba MUESTRAS[8] = {
    {"En su punto", "Grano en su dosis", Evento::EnSuPunto}, {"Molido", "Molino terminado", Evento::Molido},
    {"Primera gota", "Empieza a contar", Evento::PrimeraGota}, {"Cuenta atrás", "Antes del STOP", Evento::Pip3},
    {"STOP", "Corta ya", Evento::Stop},                       {"En la diana", "Resultado bueno", Evento::Diana},
    {"Fuera de la diana", "Rápido o lento", Evento::Fuera},   {"Aviso", "Algo falla", Evento::Aviso}};

class PSonidos : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    etiqueta(raiz, F44, col::BLANCO, "Sonidos y pantalla", 112, ey(30, F44), 360);
    boton(raiz, "Apagar", Estilo::Primario, 500, 8, 180, 80, []() {
      flujo().volver();  // al encenderla sale el inicio, no los ajustes
      ctx().apagar_ya = true;
    }, F40);
    // Volumen: [−]  valor 0..10  [+]; cada cambio lo recoge Espresso y suena «En su punto» como muestra.
    vol_ = paso_valor(raiz, 40, 100, 640, 84, F44, col::BLANCO, [this]() { cambiar(-1); }, [this]() { cambiar(1); });
    apaga_ = paso_valor(raiz, 40, 192, 640, 84, F44, col::BLANCO, [this]() { minutos(-1); }, [this]() { minutos(1); });
    mostrar_volumen();
    for (int i = 0; i < 8; i++) {
      const Evento e = MUESTRAS[i].ev;
      Boton2 b = boton_dos(raiz, MUESTRAS[i].nombre, MUESTRAS[i].uso, 40 + (i % 2) * 326, 288 + (i / 2) * 106, 314,
                           98, [e]() { sonido_pendiente() = (int) e; }, F40, F36, 3, 49, 22);
      (void) b;
    }
  }
  void actualizar(const Flujo::Vista& v) override {
    (void) v;
    mostrar_volumen();
  }

 private:
  void cambiar(int d) {
    int n = (int) ctx().volumen + d;
    ctx().volumen = (uint8_t) (n < 0 ? 0 : (n > 10 ? 10 : n));
    mostrar_volumen();
  }
  void minutos(int d) {
    ctx().apagar_min = Reposo::otro(ctx().apagar_min, d);
    mostrar_volumen();
  }
  void mostrar_volumen() {
    texto(vol_.valor, "Volumen " + std::to_string((int) ctx().volumen));
    const int m = ctx().apagar_min;
    texto(apaga_.valor, m == 0 ? "No se apaga sola" : "Se apaga a los " + std::to_string(m) + " min");
  }
  PasoValor vol_, apaga_;
};

}  // namespace

Pantalla* nueva_sonidos() { return new PSonidos(); }

}  // namespace espresso::ui
