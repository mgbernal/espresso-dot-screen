// Pruebas de calibracion.* y de los pasos Cal*/Alta* de Flujo (sin ESPHome).
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "espresso/core/calibracion.h"
#include "espresso/core/flujo.h"
using namespace espresso;

static int fallos = 0;
#define CHECK(c)                                                         \
  do {                                                                   \
    if (!(c)) {                                                          \
      std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #c);          \
      fallos++;                                                          \
    }                                                                    \
  } while (0)
#define CHECK_STR(a, b)                                                                     \
  do {                                                                                      \
    std::string _a = (a), _b = (b);                                                         \
    if (_a != _b) {                                                                         \
      std::printf("FALLO %s:%d  \"%s\" != \"%s\"\n", __FILE__, __LINE__, _a.c_str(), _b.c_str()); \
      fallos++;                                                                             \
    }                                                                                       \
  } while (0)
#define CHECK_NEAR(a, b, e)                                                                  \
  do {                                                                                       \
    double _a = (a), _b = (b);                                                               \
    if (_a < _b - (e) || _a > _b + (e)) {                                                    \
      std::printf("FALLO %s:%d  %s=%g esperaba %g +-%g\n", __FILE__, __LINE__, #a, _a, _b, (double) (e)); \
      fallos++;                                                                              \
    }                                                                                        \
  } while (0)

struct Banco {
  Cafes cafes;
  Flujo f;
  uint32_t ms = 1000;
  float real = 0, tara = 0;
  std::vector<Evento> ev;
  Banco() : f(cafes) { cafes.usar(1); }  // Brasil Cerrado 18 g 1:2,0 diana 18-23
  void muestra(float r) {
    real = r;
    f.peso(real - tara, ms);
    f.tick(ms);
    while (f.sacar_tara()) tara = real;
    while (f.hay_evento()) ev.push_back(f.sacar_evento());
    ms += 100;
  }
  void quieto(float r, float s) {
    for (int i = 0; i < (int) (s * 10 + 0.5f); i++) muestra(r);
  }
  void rampa(float a, float b, float s) {
    const int n = (int) (s * 10 + 0.5f);
    for (int i = 1; i <= n; i++) muestra(a + (b - a) * i / n);
  }
  // Desde Grano (recién entrado, báscula vacía) hasta la taza puesta.
  void grano_a_taza(float dosis, float molido) {
    quieto(0, 1.0f);
    quieto(84, 1.5f);
    rampa(84, 84 + dosis, 5.0f);
    quieto(84 + dosis, 1.5f);
    f.mano();                         // «Usar 18,0 g»
    quieto(0, 1.0f);
    quieto(84 + molido, 2.0f);
    quieto(0, 1.0f);
    quieto(150, 2.0f);
  }
  void extrae(float caudal, float final_g) {
    rampa(150, 150 + final_g, final_g / caudal);
    quieto(150 + final_g, 5.0f);
  }
  int cuenta(Evento e) const {
    int n = 0;
    for (Evento x : ev) n += x == e;
    return n;
  }
};

int main() {
  // ---- giro
  CHECK_NEAR(giro(14.5f, 20, 25), 0.5, 1e-6);
  CHECK_NEAR(giro(21.f, 20, 25), 0.25, 1e-6);
  CHECK_NEAR(giro(25.5f, 20, 25), -0.25, 1e-6);  // d = -3: no pasa de 3 -> un cuarto
  // El plan decía giro(27) = -0,25, pero d = 22,5 - 27 = -4,5 y la spec dice |d| > 3 -> medio número.
  CHECK_NEAR(giro(27.f, 20, 25), -0.5, 1e-6);
  CHECK_NEAR(giro(14.4f, 20, 25), 1.0, 1e-6);  // a más de 8 s, un número entero
  CHECK_NEAR(giro(31.f, 20, 25), -1.0, 1e-6);
  CHECK_NEAR(giro(22.5f, 20, 25), 0.0, 1e-6);

  // ---- Calibracion: tres tiros hasta la diana
  {
    Calibracion c(20, 25);
    CHECK(c.tiros() == 0 && !c.terminada() && !c.nulo());
    c.tiro(15.1f, 17.8f);
    CHECK(!c.terminada() && c.tiros() == 1);
    c.tiro(18.2f, 17.9f);
    CHECK(!c.terminada() && !c.nulo() && c.tiros() == 2);
    c.tiro(21.4f, 17.8f);
    CHECK(c.terminada() && c.tiros() == 3);
    CHECK_NEAR(c.segundos_por_medio(), 3.15, 0.1);
    CHECK(!c.alta);
  }
  // ---- tiro nulo: dosis molida distinta de la del primero en más de 0,25 g
  {
    Calibracion c(20, 25);
    c.tiro(15.f, 17.8f);
    c.tiro(18.f, 17.5f);  // 0,3 g menos
    CHECK(c.nulo() && c.tiros() == 1 && !c.terminada());
    CHECK_NEAR(c.ultimo_molido(), 17.5, 1e-6);
    CHECK_NEAR(c.ref(), 17.8, 1e-6);
    c.tiro(18.f, 17.6f);  // 0,2 g: vale
    CHECK(!c.nulo() && c.tiros() == 2);
  }

  // ---- Flujo: calibración con tiro nulo y fin en la diana
  {
    Banco b;
    b.f.abrir(Paso::CalInicio);
    CHECK(b.f.paso() == Paso::CalInicio);
    b.f.cal_afinar();
    CHECK(b.f.paso() == Paso::Grano);
    CHECK_STR(b.f.vista().titulo, "Tiro 1 · Café en grano");
    b.grano_a_taza(18.0f, 17.8f);
    b.extrae(2.4f, 36.2f);  // ~15 s: rápido
    CHECK(b.f.paso() == Paso::CalGiro);
    Flujo::Vista v = b.f.vista();
    CHECK_NEAR(v.giro_g, 0.5, 1e-6);
    CHECK_STR(v.giro_titulo, "Medio número a la derecha");
    CHECK_STR(v.giro_pista, "Más fino, con el molino en marcha");
    CHECK_STR(v.giro_boton, "Ya lo he girado");
    CHECK(v.cal_n == 1 && !v.giro_nula);
    CHECK(v.cal_paso.rfind("Tiro 1: 1", 0) == 0);
    b.f.siguiente();
    CHECK(b.f.paso() == Paso::CalPurga);
    CHECK(b.cafes.at(1).dial == 15.5f && b.f.ult_dial() == 15.5f);  // lo girado queda en la receta
    b.f.siguiente();
    CHECK(b.f.paso() == Paso::Grano);
    CHECK_STR(b.f.vista().titulo, "Tiro 2 · Café en grano");

    b.quieto(0, 1.0f);
    b.grano_a_taza(18.0f, 17.5f);  // 0,3 g menos que el primero
    b.extrae(1.8f, 36.2f);
    CHECK(b.f.paso() == Paso::CalGiro);
    v = b.f.vista();
    CHECK(v.giro_nula);
    CHECK_STR(v.giro_titulo, "Este tiro no cuenta");
    CHECK_STR(v.giro_pista, "Entraron 17,5 g en vez de 17,8 g.\nRepite sin tocar el molino.");
    CHECK_STR(v.giro_boton, "Repetir tiro");
    CHECK(v.cal_n == 1);
    b.f.siguiente();
    CHECK(b.f.paso() == Paso::Grano);

    b.quieto(0, 1.0f);
    b.grano_a_taza(18.0f, 17.8f);
    b.extrae(1.8f, 36.2f);  // ~20 s: diana
    CHECK(b.f.paso() == Paso::CalFin);
    v = b.f.vista();
    CHECK(v.cal_n == 2);
    CHECK_STR(v.cal_fin_titulo, "Molino calibrado");
    CHECK_STR(v.cal_fin_boton, "Terminar");
    CHECK(v.cal_resumen.rfind("Diana en 2 tiros", 0) == 0);
    CHECK(b.cuenta(Evento::Diana) == 1);
    b.f.siguiente();
    CHECK(b.f.paso() == Paso::Dosis);
    b.f.empezar();
    CHECK_STR(b.f.vista().titulo, "Café en grano");  // ya no hay "Tiro N"
  }

  // ---- Calibración desde cero: los tres pasos
  {
    Banco b;
    b.f.abrir(Paso::CalInicio);
    b.f.cal_desde_cero();
    CHECK(b.f.paso() == Paso::CalCero);
    Flujo::Vista v = b.f.vista();
    CHECK_STR(v.giro_titulo, "Vacíalo de café");
    CHECK_STR(v.cal_paso, "1 de 3");
    CHECK_STR(v.giro_boton, "Siguiente");
    b.f.siguiente();
    CHECK_STR(b.f.vista().giro_titulo, "Gira a la derecha");
    b.f.volver();
    CHECK_STR(b.f.vista().giro_titulo, "Vacíalo de café");
    b.f.siguiente();
    b.f.siguiente();
    v = b.f.vista();
    CHECK_STR(v.giro_titulo, "3 números a la izquierda");
    CHECK_STR(v.giro_boton, "Primer tiro");
    b.f.siguiente();
    CHECK(b.f.paso() == Paso::Grano);
    b.f.volver();
    CHECK(b.f.paso() == Paso::Dosis);
  }

  // ---- «Al molino» en la calibración
  {
    Banco b;
    auto al_molino = [&b]() {
      b.quieto(0, 1.0f); b.quieto(84, 1.5f); b.rampa(84, 102, 5.0f); b.quieto(102, 1.5f); b.f.mano(); b.quieto(0, 1.0f);
      CHECK(b.f.vista().al_molino);
    };
    b.f.abrir(Paso::CalInicio);
    b.f.cal_desde_cero();
    for (int i = 0; i < 3; i++) b.f.siguiente();
    al_molino();
    CHECK_STR(b.f.vista().titulo, "Tiro 1 · Al molino");
    CHECK_STR(b.f.vista().dial_giro_txt, "¿En qué número está?");  // desde cero nadie lo sabe
    CHECK_STR(b.f.vista().dial_nota, "Gira el dial hasta ese número");
    b.f.dial_uso(-2);
    CHECK_STR(b.f.vista().dial_giro_txt, "¿En qué número está?");
    b.quieto(101.8f, 2.0f);
    b.quieto(0, 1.0f);
    b.quieto(150, 2.0f);
    b.extrae(2.4f, 36.2f);
    CHECK(b.f.paso() == Paso::CalGiro);
    b.f.siguiente();
    b.f.siguiente();
    CHECK(b.cafes.at(1).dial == 15.0f);
    al_molino();
    CHECK_STR(b.f.vista().dial_giro_txt, "No lo toques");
    CHECK_STR(b.f.vista().dial_nota, "Ya lo has girado");
  }

  // ---- Alta de café nuevo: tueste, Sage, "Ajustar luego"
  {
    Banco b;
    b.f.abrir(Paso::Cafes);
    CHECK(b.f.paso() == Paso::Cafes);
    CHECK(b.f.vista().cafes_n == 3);
    CHECK(b.f.cafe_nuevo());
    CHECK(b.f.paso() == Paso::AltaTueste);
    CHECK(b.cafes.size() == 4);
    CHECK_STR(b.cafes.at(3).nombre, "Café nuevo 1");
    b.f.alta_tueste(Tueste::Claro);
    CHECK(b.cafes.at(3).ratio == 2.2f && b.cafes.at(3).d_min == 20 && b.cafes.at(3).temp == 94);
    CHECK(b.cafes.at(3).dosis == 18.0f && b.cafes.at(3).dial == 16.0f);  // los del café en uso
    Flujo::Vista v = b.f.vista();
    CHECK_STR(v.alta_recetas[0], "1:2,2 · 20–25 s · 94 °C");
    CHECK_STR(v.alta_recetas[2], "1:1,8 · 16–21 s · 91 °C");
    b.f.siguiente();
    CHECK(b.f.paso() == Paso::AltaSage);
    b.f.ajusta(Campo::Temp, +1);
    CHECK(b.cafes.at(3).temp == 95);
    CHECK_STR(b.f.vista().edit_temp_txt, "95 °C");
    b.f.alta_luego();
    CHECK(b.f.paso() == Paso::Dosis);
    CHECK(b.cafes.en_uso() == 3);
    CHECK_STR(b.f.vista().cafe_nombre, "Café nuevo 1");
    CHECK_STR(b.f.vista().ratio_txt, "1:2,2");
  }

  // ---- Alta con calibración: al terminar queda en uso y el dial apuntado se guarda
  {
    Banco b;
    b.f.abrir(Paso::Cafes);
    CHECK(b.f.cafe_nuevo());
    b.f.alta_tueste(Tueste::Medio);  // 18-23, 18 g
    b.f.siguiente();
    b.f.alta_calibrar();
    CHECK(b.f.paso() == Paso::Grano && b.cafes.en_uso() == 3);
    b.grano_a_taza(18.0f, 17.8f);
    b.extrae(2.4f, 36.2f);  // rápido
    CHECK(b.f.paso() == Paso::CalGiro);
    b.f.siguiente();
    b.f.siguiente();
    b.quieto(0, 1.0f);
    b.grano_a_taza(18.0f, 17.8f);
    b.extrae(1.8f, 36.2f);
    CHECK(b.f.paso() == Paso::CalFin);
    Flujo::Vista v = b.f.vista();
    CHECK(v.cal_alta);
    CHECK_STR(v.cal_fin_titulo, "Café guardado");
    CHECK_STR(v.cal_fin_pista, "El nombre y la fecha, desde el móvil");
    CHECK_STR(v.cal_fin_boton, "Listo");
    CHECK_STR(v.alta_receta, "18,0 g · 1:2,0 · 18–23 s · 93 °C");
    b.f.fijar_dial(15.5f);
    CHECK(b.f.ult_dial() == 15.5f);  // lo que se lee en el molino es donde está
    b.f.ajusta(Campo::Dial, 1);
    CHECK(b.f.ult_dial() == 15.75f);
    b.f.ajusta(Campo::Dial, -1);
    CHECK_STR(b.f.vista().edit_dial_txt, "0 · 15,5");
    b.f.ajusta(Campo::Dial, 1);  // de cuarto en cuarto
    CHECK_STR(b.f.vista().edit_dial_txt, "0 · 15,75");
    b.f.ajusta(Campo::Dial, -1);
    b.f.siguiente();
    CHECK(b.f.paso() == Paso::Dosis);
    CHECK(b.cafes.en_uso() == 3 && b.cafes.at(3).dial == 15.5f);
  }

  // ---- cafés: más de 6 no se pueden añadir; eliminar el en uso deja uno válido
  {
    Banco b;
    b.f.abrir(Paso::Cafes);
    for (int i = 0; i < 3; i++) {  // cada alta se guarda ("Ajustar luego"): abandonarla la quitaría
      CHECK(b.f.cafe_nuevo());
      b.f.siguiente();
      b.f.alta_luego();
      CHECK(b.f.paso() == Paso::Dosis);
      b.f.abrir(Paso::Cafes);
      CHECK(b.f.paso() == Paso::Cafes);
    }
    CHECK(b.cafes.size() == 6);
    CHECK(!b.f.cafe_nuevo());
    CHECK(b.f.paso() == Paso::Cafes);
    b.f.usar_cafe(5);
    CHECK(b.cafes.en_uso() == 5);
    CHECK(b.f.eliminar_cafe(5));
    CHECK(b.cafes.en_uso() == 0 && b.cafes.size() == 5);
    b.f.editar(2);
    CHECK(b.f.paso() == Paso::EditarCafe && b.f.cafe_editado() == 2);
    b.f.ajusta(Campo::Diana, +1);
    CHECK_STR(b.f.vista().edit_diana_txt, "17–22");
    b.f.ajusta(Campo::Ratio, -3);
    CHECK_STR(b.f.vista().edit_ratio_txt, "1:1,5");
    b.f.editar_listo();
    CHECK(b.f.paso() == Paso::Cafes);
    CHECK(b.f.vista().cafes[2].detalle.find("17–22 s") != std::string::npos);
  }

  if (fallos) { std::printf("%d fallos\n", fallos); return 1; }
  std::printf("test_calibracion OK\n");
  return 0;
}
