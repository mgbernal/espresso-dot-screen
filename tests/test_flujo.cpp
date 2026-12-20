// Pruebas de flujo.* y stop.*: trazas sintéticas de la báscula a 10 Hz (sin ESPHome).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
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

// Báscula simulada: aplica la tara que pide el Flujo con un muestreo a 10 Hz.
struct Banco {
  Cafes cafes;
  Flujo f;
  uint32_t ms = 1000;
  float real = 0, tara = 0, ruido = 0;
  bool sorda = false;    // la báscula no hace caso a la tara
  uint32_t retraso = 0;  // ms que tarda el loop, como mucho, en atender cada trama
  uint32_t sem = 12345;
  std::vector<Evento> ev;
  Banco() : f(cafes) {  // Brasil Cerrado: 18 g, 1:2,0, diana 18-23 s
    cafes.usar(1);
    f.peso(0, ms - 100);  // la báscula está conectada
  }
  float rnd() {
    sem = sem * 1664525u + 1013904223u;
    return ((sem >> 8) & 0xFFFF) / 65535.f * 2 - 1;
  }
  void muestra(float r) {
    real = r;
    const uint32_t tarde = retraso ? (uint32_t) ((rnd() + 1) / 2 * retraso) : 0;
    f.tick(ms + tarde);
    f.peso(real - tara + ruido * rnd(), ms);
    f.tick(ms + tarde);
    while (f.sacar_tara())
      if (!sorda) tara = real;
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
  // Desde Dosis (con la báscula vacía) hasta tener la taza puesta y tarada, esperando la primera gota.
  void hasta_taza(float dosis, float molido) {
    f.empezar();
    quieto(0, 1.0f);
    quieto(84, 1.5f);                 // recipiente
    rampa(84, 84 + dosis, 5.0f);      // grano
    quieto(84 + dosis, 1.5f);
    f.mano();                         // «Usar 18,0 g»
    quieto(0, 1.0f);                  // retirado
    quieto(84 + molido, 2.0f);        // lo molido, mismo recipiente
    quieto(0, 1.0f);                  // retirado
    quieto(150, 2.0f);                // taza
  }
  // Extracción lineal a `caudal` g/s hasta `final_g` y luego quieto.
  void extrae(float caudal, float final_g, float cola_s = 5.0f) {
    rampa(150, 150 + final_g, final_g / caudal);
    quieto(150 + final_g, cola_s);
  }
  int cuenta(Evento e) const {
    int n = 0;
    for (Evento x : ev) n += x == e;
    return n;
  }
};

int main() {
  // ---- stop.*
  CHECK_NEAR(aprende_margen(1.5f, 36.2f, 35.6f), 1.8f, 0.001);
  CHECK_NEAR(aprende_margen(1.5f, 30.f, 35.6f), 0.5f, 0.001);  // recorta abajo
  CHECK_NEAR(aprende_margen(3.9f, 45.f, 35.6f), 4.0f, 0.001);  // recorta arriba
  CHECK_NEAR(aprende_margen(1.5f, 35.64f, 35.6f), 1.5f, 0.001);  // redondeo a 0,1
  CHECK_NEAR(segundos_hasta_stop(20, 2, 36, 1.5f), 7.25f, 0.001);
  CHECK(segundos_hasta_stop(35, 2, 36, 1.5f) == 0.f);
  CHECK(segundos_hasta_stop(10, 0, 36, 1.5f) < 0);
  // anticipación en segundos: el margen en g crece con el caudal
  CHECK_NEAR(margen_g(0.8f, 2.f), 1.9f, 0.001);
  CHECK_NEAR(margen_g(0.8f, 1.f), 1.1f, 0.001);
  CHECK_NEAR(margen_g(0.8f, 0.f), 0.3f, 0.001);
  CHECK_NEAR(margen_g(3.f, 5.f), 6.f, 0.001);  // tope
  CHECK_NEAR(aprende_antic(0.8f, 36.6f, 35.6f, 2.f), 1.1f, 0.001);  // 1 g de más a 2 g/s: +0,25 s
  CHECK_NEAR(aprende_antic(0.8f, 34.6f, 35.6f, 2.f), 0.6f, 0.001);
  CHECK_NEAR(aprende_antic(0.3f, 30.f, 35.6f, 2.f), ANTIC_MIN, 0.001);
  CHECK_NEAR(aprende_antic(2.9f, 45.f, 35.6f, 2.f), ANTIC_MAX, 0.001);
  CHECK_NEAR(aprende_antic(0.8f, 36.6f, 35.6f, 0.1f), 1.8f, 0.001);  // caudal raro: cuenta como 0,5 g/s
  CHECK_NEAR(antic_desde_gramos(1.5f), 0.6f, 0.001);
  CHECK_NEAR(antic_desde_gramos(4.f), 1.9f, 0.001);
  CHECK_NEAR(antic_desde_gramos(0.f / 0.f), ANTIC_DEF, 0.001);

  // ---- flujo completo normal
  {
    Banco b;
    CHECK(b.f.paso() == Paso::Dosis);
    b.hasta_taza(18.0f, 17.8f);
    CHECK(b.f.paso() == Paso::Taza);
    CHECK(b.f.vista().taza_puesta);
    CHECK_STR(b.f.vista().taza_titulo, "Lista, pulsa Manual");
    b.extrae(1.8f, 36.2f);
    CHECK(b.f.paso() == Paso::Resultado);
    CHECK(b.f.t() >= 18.f && b.f.t() <= 23.f);
    const std::vector<Evento> esperado = {Evento::EnSuPunto, Evento::Molido, Evento::PrimeraGota, Evento::Pip3,
                                          Evento::Pip2, Evento::Pip1, Evento::Stop, Evento::Objetivo, Evento::Diana};
    CHECK(b.ev == esperado);
    Flujo::Vista v = b.f.vista();
    CHECK_STR(v.veredicto, "En la diana");
    CHECK(v.veredicto_ok);
    CHECK_STR(v.cifras[0].valor, "17,8");
    CHECK_STR(v.cifras[1].valor, "36,2");
    CHECK_STR(v.cifras[3].nombre, "segundos");
    CHECK(v.pregunta_sabor);
    CHECK_STR(v.consejo_txt, "¿Cómo sabe?");
    CHECK_NEAR(b.f.margen(), 1.0f, 0.001);  // 0,8 s + 0,6 g de más a 1,8 g/s / 2
    CHECK_STR(v.margen_txt, "STOP avisará 1,0 s antes");
    CHECK(v.goteo_s >= 0.f && v.goteo_s < 1.f);  // la rampa no tiene goteo: chorro desde el principio
    CHECK_STR(v.goteo_txt, "");
    CHECK(v.curva_n > 100 && v.curva_n <= Flujo::CURVA_MAX);
    CHECK(v.curva[0].t == 0.f && v.curva[v.curva_n - 1].t > v.curva[0].t);
    CHECK(b.f.tiros() == 1);
    b.f.sabor(Sabor::Acido);
    CHECK_STR(b.f.vista().consejo_txt, "Alarga el ratio a 1:2,2");
    CHECK_STR(b.f.vista().margen_txt, "En su tiempo, pero le falta extraer");
    CHECK(b.f.vista().consejo_cambia);
    CHECK(!b.f.vista().pregunta_sabor);
    b.f.terminar();
    CHECK(b.f.paso() == Paso::Dosis);
    // segundo tiro del mismo grano: margen ya ajustado
    b.quieto(0, 1.0f);
    b.hasta_taza(18.0f, 17.8f);
  }

  // ---- STOP sin pips ni stop antes de tiempo: el STOP llega cuando falta `margen` g
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    b.rampa(150, 150 + 20, 20 / 1.8f);  // 20 g: aún lejos
    CHECK(b.cuenta(Evento::Stop) == 0 && b.cuenta(Evento::Pip3) == 0);
    CHECK(b.f.paso() == Paso::Extraccion);
    Flujo::Vista v = b.f.vista();
    CHECK(v.stop_en_s > 7.f && v.stop_en_s < 9.f);  // (35,6-1,5-20)/1,8 = 7,8
    CHECK(!v.stop_activo);
  }

  // ---- ruido de +-0,2 g con la taza puesta: ninguna falsa primera gota
  {
    Banco b;
    b.ruido = 0.2f;
    b.hasta_taza(18.0f, 17.8f);
    CHECK(b.f.paso() == Paso::Taza);
    b.quieto(150, 60.0f);
    CHECK(b.f.paso() == Paso::Taza);
    CHECK(b.cuenta(Evento::PrimeraGota) == 0);
    // y con deriva lenta de 0,01 g/s tampoco
    for (int i = 0; i < 300; i++) b.muestra(150 + 0.001f * (float) i);
    CHECK(b.f.paso() == Paso::Taza);
    // pero una gota real se detecta aun con ruido
    b.rampa(150.3f, 156, 3.0f);
    CHECK(b.f.paso() == Paso::Extraccion);
    CHECK(b.cuenta(Evento::PrimeraGota) == 1);
  }

  // ---- sin taza 8 s: botón manual; con taza detectada, desaparece
  {
    Banco b;
    b.f.empezar();
    b.quieto(0, 1.0f);
    b.quieto(84, 1.5f);
    b.rampa(84, 102, 5.0f);
    b.quieto(102, 1.5f);
    b.f.mano();
    b.quieto(0, 1.0f);
    b.quieto(84 + 17.8f, 2.0f);
    b.quieto(0, 1.0f);
    CHECK(b.f.paso() == Paso::Taza);
    b.quieto(-84, 6.0f);
    CHECK(!b.f.vista().mano_visible);
    b.quieto(-84, 3.0f);  // ya >= 8 s
    Flujo::Vista v = b.f.vista();
    CHECK(v.mano_visible);
    CHECK_STR(v.mano_txt, "Ya está puesta");
    CHECK_STR(v.taza_titulo, "Pon la taza");
    b.f.mano();  // "Ya está puesta": tara
    b.quieto(150, 3.0f);
    CHECK(b.f.vista().taza_puesta);
    CHECK(!b.f.vista().mano_visible);
    b.quieto(150, 7.0f);
    CHECK(b.f.vista().mano_visible);
    CHECK_STR(b.f.vista().mano_txt, "Ya está cayendo");
    b.f.mano();
    CHECK(b.f.paso() == Paso::Extraccion);
  }

  // ---- pérdida de la Dot
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    b.rampa(150, 150 + 12, 12 / 1.8f);
    CHECK(b.f.paso() == Paso::Extraccion);
    CHECK(!b.f.vista().perdida);
    b.f.sin_tramas(3000);
    Flujo::Vista v = b.f.vista();
    CHECK(v.perdida && v.perdida_en_tiro);
    CHECK_STR(v.perdida_titulo, "Báscula sin conexión");
    CHECK_STR(v.perdida_l1, "Corta a ojo, 18–23 s");
    CHECK_STR(v.perdida_l2, "Último peso fiable: 12,0 g");
    CHECK_STR(v.perdida_boton, "Terminar");
    while (b.f.hay_evento()) b.ev.push_back(b.f.sacar_evento());
    CHECK(b.cuenta(Evento::Aviso) == 1);
    b.f.terminar();
    CHECK(b.f.paso() == Paso::Dosis);
    CHECK(b.f.tiros() == 1);
  }
  {
    Banco b;  // perdida por falta de tramas medida con tick, sin llamar a sin_tramas
    b.f.empezar();
    b.quieto(0, 1.0f);
    b.quieto(84, 1.5f);
    b.rampa(84, 90, 2.0f);
    CHECK(b.f.paso() == Paso::Grano);
    for (uint32_t t = b.ms; t < b.ms + 3500; t += 100) b.f.tick(t);
    b.ms += 3500;
    Flujo::Vista v = b.f.vista();
    CHECK(v.perdida && !v.perdida_en_tiro);
    CHECK_STR(v.perdida_titulo, "Buscando la Dot");
    CHECK_STR(v.perdida_l2, "Seguimos donde lo dejaste.");
    CHECK(b.f.paso() == Paso::Grano);  // espera sin cambiar de paso
    b.rampa(90, 100, 1.0f);            // vuelven las tramas
    CHECK(!b.f.vista().perdida && b.f.paso() == Paso::Grano);
  }
  {
    Banco b;  // sin_tramas en grano, tras empezar
    b.f.empezar();
    b.f.sin_tramas(3000);
    CHECK(b.f.vista().perdida && b.f.paso() == Paso::Grano);
    b.quieto(0, 0.5f);
    CHECK(!b.f.vista().perdida);
  }
  {
    Banco b;  // sin_tramas en cada paso: nunca cambia de paso ni se cuelga
    b.f.empezar();
    b.quieto(0, 1.0f);
    b.quieto(84, 1.5f);
    b.f.sin_tramas(5000);
    CHECK(b.f.paso() == Paso::Grano && b.f.vista().perdida);
    b.quieto(84 + 0, 0.5f);
    b.rampa(84, 102, 5.0f);
    b.quieto(102, 1.5f);
    b.f.mano();
    b.quieto(0, 1.0f);
    CHECK(b.f.paso() == Paso::Molido);
    b.f.sin_tramas(5000);
    CHECK(b.f.paso() == Paso::Molido && b.f.vista().perdida);
  }

  // ---- taza retirada a mitad de extracción: termina con el último peso fiable
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    b.rampa(150, 150 + 12, 12 / 1.8f);
    b.quieto(0, 2.0f);  // retiran la taza
    CHECK(b.f.paso() == Paso::Resultado);
    CHECK_NEAR(b.f.vista().final_g, 12.0, 0.4);
    CHECK_NEAR(b.f.margen(), ANTIC_DEF, 0.001);  // un tiro cortado no enseña al STOP
  }

  // ---- un tiro imposible (71 g en 7 s, o 12 g de más) no enseña al STOP; uno con 4,4 g de más, sí
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    b.extrae(10.f, 71.1f);
    CHECK(b.f.paso() == Paso::Resultado);
    CHECK_NEAR(b.f.margen(), ANTIC_DEF, 0.001);
    CHECK_STR(b.f.vista().margen_txt, "Tiro raro: el STOP no cambia");
  }
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    b.extrae(1.8f, 48.f);
    CHECK_NEAR(b.f.margen(), ANTIC_DEF, 0.001);
  }
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    b.extrae(1.8f, 40.f);
    CHECK_NEAR(b.f.margen(), 2.0, 0.001);  // 0,8 + 4,4 / 1,8 / 2
  }

  // ---- el margen converge: 5 tiros que se pasan 0,6 g
  {
    Banco b;
    for (int i = 0; i < 5; i++) {
      b.quieto(0, 1.0f);
      b.hasta_taza(18.0f, 17.8f);
      b.extrae(1.8f, 36.2f);
      CHECK(b.f.paso() == Paso::Resultado);
      b.f.terminar();
    }
    CHECK_NEAR(b.f.margen(), 1.8f, 0.001);  // +0,17 s por tiro, redondeado a 0,1
    CHECK(b.f.tiros() == 5);
  }

  // ---- tiro lento y rápido: veredicto
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    b.extrae(1.3f, 36.2f, 6.0f);  // ~27 s
    CHECK(b.f.paso() == Paso::Resultado);
    CHECK_STR(b.f.vista().veredicto, "Lento");
    CHECK(!b.f.vista().veredicto_ok);
    CHECK(b.cuenta(Evento::Fuera) == 1);
    b.f.sabor(Sabor::Acido);
    CHECK_STR(b.f.vista().consejo_txt, "Reparte mejor el café");
    CHECK(!b.f.vista().consejo_cambia);
    b.f.aplicar_consejo();  // nada que cambiar
    CHECK(b.f.paso() == Paso::Resultado);
  }

  // ---- terminar con tiros >= 100: Lavado
  {
    Banco b;
    b.f.set_tiros(99);
    b.hasta_taza(18.0f, 17.8f);
    b.extrae(1.8f, 36.2f);
    CHECK(b.f.tiros() == 100);
    b.f.terminar();
    CHECK(b.f.paso() == Paso::Lavado);
    CHECK_STR(b.f.vista().lavado_txt, "Llevas 100 tiros desde el último lavado.");
    b.f.lavado_luego();
    CHECK(b.f.paso() == Paso::Dosis && b.f.tiros() == 90);
  }
  {
    Banco b;
    b.f.cargar(2.0f, 99, 100);
    CHECK(b.f.tiros() == 99 && b.f.lavar_cada() == 100);
    CHECK_NEAR(b.f.margen(), 2.0f, 0.001);
    b.hasta_taza(18.0f, 17.8f);
    b.extrae(1.8f, 36.2f);
    b.f.terminar();
    CHECK(b.f.paso() == Paso::Lavado);
    b.f.lavado_hecho();
    CHECK(b.f.paso() == Paso::Dosis && b.f.tiros() == 0);
  }

  // ---- dosis y ratio
  {
    Banco b;
    Flujo::Vista v = b.f.vista();
    CHECK_STR(v.cafe_nombre, "Brasil Cerrado");
    CHECK_STR(v.dosis_txt, "18,0");
    CHECK_STR(v.meta_txt, "36");
    CHECK_STR(v.ratio_txt, "1:2");
    CHECK_STR(v.guardar_txt, "18,0 g");
    b.f.dosis_delta(+2);
    v = b.f.vista();
    CHECK_STR(v.dosis_txt, "19,0");
    CHECK_STR(v.guardar_txt, "Guardar");
    CHECK(v.dosis_cambiada);
    CHECK(b.cafes.at(1).dosis == 18.0f);  // sin guardar
    b.f.guardar_dosis();
    CHECK(b.cafes.at(1).dosis == 19.0f);
    CHECK_STR(b.f.vista().guardar_txt, "19,0 g");
    b.f.ratio_delta(+2);
    CHECK_STR(b.f.vista().ratio_txt, "1:2,2");
    CHECK(b.cafes.at(1).ratio == 2.2f);  // se guarda al momento
    b.f.ratio_set(3.5f);
    CHECK(b.cafes.at(1).ratio == 3.0f);
    b.f.dosis_delta(-100);
    CHECK_STR(b.f.vista().dosis_txt, "5,0");
    // Sin báscula no se empieza, y la pantalla principal lo dice
    Cafes k;
    Flujo f(k);
    f.tick(1000);
    CHECK(!f.vista().bascula);
    f.empezar();
    CHECK(f.paso() == Paso::Dosis);
    f.peso(0, 1500);
    CHECK(f.vista().bascula);
    uint32_t antes = f.cambios();
    f.tick(4600);  // 3 s sin tramas: se ha apagado
    CHECK(!f.vista().bascula && f.cambios() != antes);
    f.empezar();
    CHECK(f.paso() == Paso::Dosis);
    f.peso(0, 5000);
    f.empezar();
    CHECK(f.paso() == Paso::Grano && f.vista().bascula);

    b.f.bateria(8);
    CHECK_STR(b.f.vista().dot_txt, "Dot al 8 %");
    CHECK(b.cuenta(Evento::Aviso) == 0);
    while (b.f.hay_evento()) b.ev.push_back(b.f.sacar_evento());
    CHECK(b.cuenta(Evento::Aviso) == 1);
    b.f.bateria(80);
    b.f.hoy(100);
    b.cafes.at(1).dia_tueste = 97;
    CHECK_STR(b.f.vista().dot_txt, "Reposando: en su punto en 4 días");
    CHECK(b.f.vista().dot_color == 0xFFB23E);
    b.cafes.at(1).dia_tueste = 88;
    CHECK_STR(b.f.vista().dot_txt, "En su punto: tostado hace 12 días");
    CHECK(b.f.vista().dot_color == 0xC8E06A);
    b.cafes.at(1).dia_tueste = 70;
    CHECK_STR(b.f.vista().dot_txt, "Pasándose: tostado hace 30 días");
    // Con su propio mejor momento (de la cata)
    Flujo::Puntos pts;
    pts.n = 1;
    b.cafes.at(1).id = 5;
    pts.id[0] = 5;
    pts.p[0] = {3, 40};
    b.f.cargar_puntos(pts);
    CHECK_STR(b.f.vista().dot_txt, "En su punto: tostado hace 30 días");
    // Primer tiro del día: la previsión del molino va antes que el momento
    Pista pi;
    pi.cafe_id = 5;
    pi.hoy = prevision(15, 3, b.cafes.at(1));
    b.f.cargar_pista(pi);
    CHECK_STR(b.f.vista().dot_txt, pi.hoy.txt.c_str());
    CHECK(pi.hoy.cambio == Consejo::Cambio::Dial && pi.hoy.txt.rfind("Hoy muele más fino, a ", 0) == 0);
    pi.cafe_id = 6;  // de otro café: no se enseña
    b.f.cargar_pista(pi);
    CHECK_STR(b.f.vista().dot_txt, "En su punto: tostado hace 30 días");
  }

  // ---- Grano: textos, volver
  {
    Banco b;
    b.f.empezar();
    CHECK(b.f.paso() == Paso::Grano);
    CHECK_STR(b.f.vista().estado, "Pon el recipiente");
    b.quieto(0, 1.0f);
    b.quieto(84, 1.5f);
    CHECK_STR(b.f.vista().estado, "Faltan 18,0 g");
    b.rampa(84, 84 + 10, 3.0f);
    b.quieto(94, 1.0f);
    Flujo::Vista v = b.f.vista();
    CHECK_STR(v.estado, "Faltan 8,0 g");
    CHECK_STR(v.titulo, "Café en grano");
    CHECK_STR(v.objetivo_txt, "Objetivo 18,0 g");
    CHECK(v.recipiente_puesto && !v.en_su_punto);
    b.rampa(94, 84 + 18.7f, 1.5f);
    b.quieto(84 + 18.7f, 1.0f);
    v = b.f.vista();
    CHECK_STR(v.estado, "Sobran 0,7 g");
    CHECK(v.sobra && v.color == 0xFF7A66u);
    b.f.volver();
    CHECK(b.f.paso() == Paso::Dosis);
  }


  // ---- Molido a mano con la báscula vacía: no acepta 0 g (queda en Molido)
  {
    Banco b;
    b.f.empezar();
    b.quieto(0, 1.0f);
    b.quieto(84, 1.5f);
    b.rampa(84, 102, 5.0f);
    b.quieto(102, 1.5f);
    b.f.mano();
    b.quieto(0, 1.0f);
    CHECK(b.f.paso() == Paso::Molido);
    b.quieto(0, 9.0f);
    CHECK(!b.f.vista().mano_visible);  // moliendo no hay nada que forzar
    b.f.mano();  // "Ya está puesto" con 0 g
    CHECK(b.f.paso() == Paso::Molido && !b.f.vista().recipiente_puesto);
    b.quieto(84 + 1.0f, 1.0f);  // 1 g tampoco
    b.f.mano();
    CHECK(b.f.paso() == Paso::Molido && !b.f.vista().recipiente_puesto);
    b.quieto(84 + 17.8f, 2.5f);  // con café molido sí (se detecta solo)
    CHECK(b.f.paso() == Paso::Molido && b.f.vista().recipiente_puesto);
  }

  // ---- «Al molino»: el ajuste, al retirar el grano
  {
    Banco b;
    auto al_molino = [&b]() {
      b.f.empezar(); b.quieto(0, 1.0f); b.quieto(84, 1.5f); b.rampa(84, 102, 5.0f); b.quieto(102, 1.5f); b.f.mano(); b.quieto(0, 1.0f);
      CHECK(b.f.paso() == Paso::Molido && b.f.vista().al_molino);
    };
    b.cafes.at(1).dial = 34.5f;
    al_molino();
    Flujo::Vista v = b.f.vista();
    CHECK_STR(v.titulo, "Al molino");
    CHECK_STR(v.objetivo_txt, "18,0 g");
    CHECK_STR(v.dial_num_txt, "14,5");
    CHECK(v.dial_vuelta == 1 && v.dial == 34.5f && v.dial_ant < 0 && v.dial_lado == 0);
    CHECK_STR(v.dial_giro_txt, "Compruébalo antes de moler");  // aún no se sabe dónde está
    CHECK_STR(v.dial_nota, "Si no coincide, gíralo con el dedo");
    b.f.cargar_ult_dial(36.f);
    v = b.f.vista();
    CHECK(v.dial_lado == 1 && v.dial_ant == 36.f);
    CHECK_STR(v.dial_giro_txt, "1,5 números a la derecha");
    CHECK_STR(v.dial_nota, "Estaba en 1 · 16,0 · más fino, moliendo");
    b.f.cargar_ult_dial(34.25f);
    CHECK(b.f.vista().dial_lado == -1);
    CHECK_STR(b.f.vista().dial_giro_txt, "Un cuarto a la izquierda");
    CHECK_STR(b.f.vista().dial_nota, "Estaba en 1 · 14,25 · más grueso");
    b.f.cargar_ult_dial(57.5f);
    CHECK_STR(b.f.vista().dial_giro_txt, "1 vuelta y 3 a la derecha");
    CHECK_STR(b.f.vista().dial_nota, "Estaba en 2 · 17,5 · de 2 en 2, moliendo");
    b.f.cargar_ult_dial(54.5f);
    CHECK_STR(b.f.vista().dial_giro_txt, "1 vuelta a la derecha");
    b.f.cargar_ult_dial(34.5f);
    CHECK_STR(b.f.vista().dial_giro_txt, "No lo toques");
    CHECK_STR(b.f.vista().dial_nota, "Igual que en el último café");
    b.f.dial_uso(-1);
    CHECK(b.cafes.at(1).dial == 34.25f);
    CHECK_STR(b.f.vista().dial_giro_txt, "Un cuarto a la derecha");
    for (int i = 0; i < 4; i++) b.f.dial_vuelta();  // 2, 3, 4, 0
    CHECK(b.cafes.at(1).dial == 14.25f);
    b.f.dial_vuelta();
    const uint32_t n = b.f.vista().cambio_n;
    b.quieto(101.8f, 2.0f);  // vuelve con lo molido: pantalla del peso
    v = b.f.vista();
    CHECK(!v.al_molino && v.cambio_n == n + 1 && b.f.ult_dial() == 34.25f);
    CHECK_STR(v.titulo, "Café molido");
    b.f.dial_uso(4);  // aquí ya no se toca
    b.f.dial_vuelta();
    CHECK(b.cafes.at(1).dial == 34.25f);
    b.f.volver();
    b.f.volver();
    al_molino();
    CHECK_STR(b.f.vista().dial_giro_txt, "No lo toques");
  }

  // ---- la Dot en automático se pone a cero ella sola al poner y al quitar el recipiente
  {
    Banco b;
    b.f.empezar();
    b.quieto(0, 1.0f);
    b.muestra(60); b.muestra(120); b.muestra(120);
    b.tara = 120;  // sin que la placa se lo pida
    b.quieto(120, 1.5f);
    CHECK(b.f.vista().recipiente_puesto);
    b.rampa(120, 137, 5.0f);
    b.quieto(137, 1.5f);
    b.f.mano();
    b.quieto(0, 0.5f);
    b.tara = 0;
    b.quieto(0, 2.0f);
    CHECK(b.f.vista().al_molino);
    b.muestra(60); b.muestra(136.8f); b.muestra(136.8f);
    b.tara = 136.8f;  // y al volver con lo molido: no hay peso que leer
    b.quieto(136.8f, 2.0f);
    CHECK(b.f.vista().al_molino);
    b.quieto(136.8f, 8.0f);
    CHECK(b.f.vista().mano_visible);
    CHECK_STR(b.f.vista().mano_txt, "Ya está puesto");
    b.f.mano();
    CHECK(b.f.paso() == Paso::Taza);
    b.quieto(0, 0.5f);
    b.tara = 0;
    b.quieto(0, 1.0f);
    b.muestra(150); b.muestra(150);
    b.tara = 150;
    b.quieto(150, 1.5f);
    CHECK(b.f.vista().taza_puesta);
    b.extrae(1.8f, 34.0f);
    CHECK(b.f.paso() == Paso::Resultado);
    CHECK_STR(b.f.vista().cifras[0].valor, "17,0");  // sin peso de lo molido, cuenta lo que entró
  }

  // ---- la báscula aguanta el negativo al quitar el recipiente y se pone a cero sola después: no es una taza
  {
    Banco b;
    b.f.empezar();
    b.quieto(0, 1.0f); b.quieto(118, 1.5f); b.rampa(118, 135, 5.0f); b.quieto(135, 1.5f); b.f.mano(); b.quieto(0, 1.0f);
    b.quieto(135, 2.0f);
    b.sorda = true;
    b.quieto(0, 2.0f);
    CHECK(b.f.paso() == Paso::Taza);
    b.tara = 0;
    b.quieto(0, 3.0f);
    CHECK(!b.f.vista().taza_puesta);
    b.sorda = false;
    b.quieto(150, 2.0f);
    CHECK(b.f.paso() == Paso::Taza && b.f.vista().taza_puesta);
    b.extrae(1.8f, 34.0f);
    CHECK(b.f.paso() == Paso::Resultado && !b.f.vista().veredicto.empty());
    CHECK_NEAR(b.f.vista().final_g, 34.0, 0.4);
    // y al empezar otro café con la taza recién quitada: tampoco es el recipiente
    b.f.sabor(Sabor::Saltar);
    b.f.terminar();
    b.sorda = true;
    b.quieto(0, 1.0f);
    b.f.empezar();
    b.quieto(0, 1.0f);
    b.tara = 0;
    b.quieto(0, 2.0f);
    CHECK(!b.f.vista().recipiente_puesto);
    b.sorda = false;
    b.quieto(118, 2.0f);
    CHECK(b.f.vista().recipiente_puesto);
    CHECK_STR(b.f.vista().peso_txt, "0,0");
  }
  {  // sin esperar a que se ponga a cero: la taza se nota igual, pese más o menos que el recipiente
    for (float taza : {150.f, 90.f}) {
      Banco b;
      b.f.empezar();
      b.quieto(0, 1.0f);
      CHECK(!b.f.sacar_tara());  // vacía y a cero: no hace falta tararla
      b.f.volver();
      b.f.empezar();
      b.quieto(0, 1.0f); b.quieto(118, 1.5f); b.rampa(118, 135, 5.0f); b.quieto(135, 1.5f); b.f.mano(); b.quieto(0, 1.0f);
      b.quieto(135, 2.0f);
      b.quieto(0, 2.0f);
      b.quieto(taza, 2.0f);
      CHECK(b.f.paso() == Paso::Taza && b.f.vista().taza_puesta);
    }
  }

  // ---- algo tomado por taza (la báscula al dejarla en la cafetera) y luego la taza de verdad: es taza, no café
  for (float s : {0.2f, 0.6f, 1.5f}) {
    Banco b;
    b.hasta_taza(18.0f, 18.0f);
    CHECK(b.f.vista().taza_puesta);
    b.rampa(150, 450, s);  // la taza de verdad, más o menos deprisa
    b.quieto(450, 2.0f);
    CHECK(b.f.paso() == Paso::Taza && b.f.vista().taza_puesta);
    CHECK(b.cuenta(Evento::PrimeraGota) == 0 || b.f.paso() == Paso::Taza);
    b.rampa(450, 486, 36.0f / 1.8f);
    b.quieto(486, 5.0f);
    CHECK(b.f.paso() == Paso::Resultado);
    CHECK_NEAR(b.f.vista().final_g, 36.0, 0.5);
  }

  // ---- los segundos del tiro no dependen de lo que tarde la placa en atender cada trama
  for (float caudal : {1.2f, 1.8f, 2.6f}) {
    for (uint32_t retraso : {0u, 80u}) {
      Banco b;
      b.retraso = retraso;
      b.hasta_taza(18.0f, 18.0f);
      CHECK(b.f.paso() == Paso::Taza && b.f.vista().taza_puesta);
      b.extrae(caudal, 36.0f);
      CHECK(b.f.paso() == Paso::Resultado);
      CHECK_NEAR(b.f.t(), (36.0f - 0.3f) / caudal, 0.15);
    }
  }
  {  // y un toque entre la llegada de la trama y su turno no se lía con la hora
    Banco b;
    b.f.empezar();
    b.quieto(0, 1.0f);
    b.quieto(15, 1.0f);  // recipiente muy ligero: no se nota solo
    b.f.tick(b.ms + 60);
    b.f.mano();
    b.f.peso(15, b.ms);
    b.f.tick(b.ms + 60);
    CHECK(!b.f.vista().recipiente_puesto);  // aún espera la tara
    b.f.mano();
    b.f.peso(15, b.ms + 10);
    CHECK(b.f.vista().seg_en_paso < 100.f);
  }

  // ---- el cero se pierde mientras se muele: se descuenta el recipiente, que ya se pesó
  {
    Banco b;
    b.f.empezar();
    b.quieto(0, 1.0f); b.quieto(84, 1.5f); b.rampa(84, 102, 5.0f); b.quieto(102, 1.5f); b.f.mano(); b.quieto(0, 1.0f);
    b.tara = 0;
    b.quieto(0, 1.0f);
    b.quieto(101.8f, 2.0f);
    CHECK(!b.f.vista().al_molino);
    CHECK_STR(b.f.vista().peso_txt, "17,8");
    b.quieto(0, 1.0f);
    CHECK(b.f.paso() == Paso::Taza);
  }

  // ---- el grano no avanza solo: se confirma la cantidad
  {
    Banco b;
    b.f.empezar();
    b.quieto(0, 1.0f);
    b.quieto(84, 1.5f);
    CHECK(!b.f.vista().mano_visible);
    b.rampa(84, 101, 5.0f);
    b.quieto(101, 1.5f);
    CHECK(b.f.vista().mano_visible);
    CHECK_STR(b.f.vista().mano_txt, "Usar 17,0 g");
    b.quieto(0, 2.0f);  // lo levanta sin confirmar: sigue aquí y no se pierde el peso
    CHECK(b.f.paso() == Paso::Grano);
    CHECK_STR(b.f.vista().mano_txt, "Usar 17,0 g");
    b.quieto(101.6f, 1.5f);  // añade un poco
    CHECK_STR(b.f.vista().mano_txt, "Usar 17,6 g");
    b.f.mano();
    b.quieto(101.6f, 3.0f);  // aún no lo ha quitado: eso no es lo molido
    CHECK(b.f.vista().al_molino);
    CHECK_STR(b.f.vista().objetivo_txt, "17,6 g");
    b.quieto(0, 1.0f);
    b.quieto(101.4f, 2.0f);
    CHECK(!b.f.vista().al_molino);
    CHECK_STR(b.f.vista().peso_txt, "17,4");
  }

  // ---- el consejo se pasa a la receta con un toque
  {
    Banco b;
    b.f.cargar_ult_dial(16.f);
    b.hasta_taza(18.0f, 17.8f);
    b.extrae(2.4f, 36.2f);  // ~15 s: rápido
    b.f.aplicar_consejo();  // aún no ha dicho el sabor
    CHECK(b.f.paso() == Paso::Resultado && !b.f.vista().consejo_cambia);
    b.f.sabor(Sabor::Saltar);
    CHECK_STR(b.f.vista().consejo_txt, "Muele más fino, a 0 · 15,5");
    b.f.cargar_s_num(5.f);  // lo aprendido de los tiros anteriores
    CHECK_STR(b.f.vista().consejo_txt, "Muele más fino, a 0 · 15,0");
    b.f.cargar_s_num(0.f);
    b.f.aplicar_consejo();
    CHECK(b.f.paso() == Paso::Dosis && b.cafes.at(1).dial == 15.5f);
    b.hasta_taza(18.0f, 17.8f);
    b.extrae(1.8f, 36.2f);
    b.f.sabor(Sabor::Amargo);
    b.f.terminar();  // «Dejar igual»
    CHECK(b.cafes.at(1).ratio == 2.0f && b.cafes.at(1).dial == 15.5f);
    b.hasta_taza(18.0f, 17.8f);
    b.extrae(1.8f, 36.2f);
    b.f.sabor(Sabor::Amargo);
    b.cafes.at(1).id = 7;  // se cambió por otro desde el móvil: no se toca
    b.f.aplicar_consejo();
    CHECK(b.f.paso() == Paso::Dosis && b.cafes.at(1).ratio == 2.0f);
    b.hasta_taza(18.0f, 17.8f);
    b.extrae(1.8f, 36.2f);
    b.f.sabor(Sabor::Amargo);
    CHECK(b.f.poner_en_uso(0));
    b.f.aplicar_consejo();  // el café del tiro, no el que está en uso ahora
    CHECK_NEAR(b.cafes.at(1).ratio, 1.8f, 0.001);
    CHECK_NEAR(b.cafes.at(0).ratio, 2.2f, 0.001);
  }

  // ---- objetivo ridículo (molido 4 g -> 8 g en taza): el margen de STOP no aprende
  {
    Banco b;
    b.hasta_taza(5.0f, 4.0f);
    CHECK(b.f.paso() == Paso::Taza);
    b.extrae(1.0f, 10.0f);
    CHECK(b.f.paso() == Paso::Resultado);
    CHECK_NEAR(b.f.margen(), ANTIC_DEF, 0.001);
  }

  // ---- terminar a mano antes del STOP: tras 3 s sin caudal, o dMax + 10 s
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    b.rampa(150, 160, 5.0f);  // 10 g en 5 s y se para
    CHECK(b.f.paso() == Paso::Extraccion);
    CHECK(!b.f.vista().mano_visible);
    b.quieto(160, 2.0f);
    CHECK(!b.f.vista().mano_visible);
    b.quieto(160, 3.0f);  // el caudal baja de 0,1 g/s ~1,3 s después de pararse; luego 3 s
    Flujo::Vista v = b.f.vista();
    CHECK(v.mano_visible);
    CHECK_STR(v.mano_txt, "Terminar");
    b.f.mano();
    CHECK(b.f.paso() == Paso::Resultado);
    CHECK_NEAR(b.f.vista().final_g, 10.0, 0.4);
    CHECK(b.f.tiros() == 1);
    CHECK_NEAR(b.f.margen(), ANTIC_DEF, 0.001);  // sin STOP no se aprende
  }
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    b.rampa(150, 150 + 6.0f, 30.0f);  // 0,2 g/s: ni para ni llega al STOP; dMax = 23
    CHECK(!b.f.vista().mano_visible);
    b.rampa(156, 156.4f, 2.0f);  // t = 32 s
    CHECK(!b.f.vista().mano_visible);
    b.rampa(156.4f, 157.0f, 3.0f);  // t = 35 s > 33
    CHECK(b.f.paso() == Paso::Extraccion && b.f.vista().mano_visible);
    b.f.mano();
    CHECK(b.f.paso() == Paso::Resultado && b.f.t() >= 33.f);
  }
  {
    Banco b;  // el chorro normal nunca enseña el botón antes del STOP
    b.hasta_taza(18.0f, 17.8f);
    b.rampa(150, 150 + 20, 20 / 1.8f);
    CHECK(!b.f.vista().mano_visible);
  }

  // ---- alta de café abandonada: se quita el café a medio hacer
  {
    Banco b;
    b.f.abrir(Paso::Cafes);
    CHECK(b.f.cafe_nuevo() && b.cafes.size() == 4 && b.f.paso() == Paso::AltaTueste);
    b.f.volver();
    CHECK(b.f.paso() == Paso::Cafes && b.cafes.size() == 3);
    CHECK(b.cafes.en_uso() == 1);
    CHECK(b.f.cafe_nuevo() && b.cafes.size() == 4);
    b.f.alta_tueste(Tueste::Oscuro);
    b.f.siguiente();  // AltaSage
    CHECK(b.f.paso() == Paso::AltaSage);
    b.f.volver();  // vuelve a AltaTueste: el café sigue ahí
    CHECK(b.f.paso() == Paso::AltaTueste && b.cafes.size() == 4);
    b.f.volver();
    CHECK(b.f.paso() == Paso::Cafes && b.cafes.size() == 3);
    // guardado con "Ajustar luego": se queda
    CHECK(b.f.cafe_nuevo());
    b.f.siguiente();
    b.f.alta_luego();
    CHECK(b.f.paso() == Paso::Dosis && b.cafes.size() == 4 && b.cafes.en_uso() == 3);
    // empezando los tiros: se queda
    b.f.abrir(Paso::Cafes);
    CHECK(b.f.cafe_nuevo() && b.cafes.size() == 5);
    b.f.siguiente();
    b.f.alta_calibrar();
    CHECK(b.f.paso() == Paso::Grano);
    b.f.volver();
    CHECK(b.f.paso() == Paso::Dosis && b.cafes.size() == 5);
  }

  // ---- borrar cafés (también desde la web) no deja índices inválidos
  {
    Banco b;
    b.f.abrir(Paso::Cafes);
    b.f.editar(2);
    CHECK(b.f.paso() == Paso::EditarCafe && b.f.cafe_editado() == 2);
    CHECK(b.f.eliminar_cafe(0));  // un índice anterior: el editado se desplaza
    CHECK(b.f.paso() == Paso::EditarCafe && b.f.cafe_editado() == 1 && b.cafes.size() == 2);
    CHECK_STR(b.f.vista().edit_nombre, "Sumatra");
    CHECK(b.f.eliminar_cafe(1));  // el que se edita: se vuelve a Dosis
    CHECK(b.f.paso() == Paso::Dosis && b.cafes.size() == 1);
    CHECK(!b.f.eliminar_cafe(0));  // el último no se borra
    CHECK(b.f.cafe_editado() >= 0 && b.f.cafe_editado() < b.cafes.size());
  }
  {
    Banco b;  // dosis sin guardar y se borra un café anterior: la dosis no se queda colgada
    b.f.dosis_delta(+4);
    CHECK(b.f.vista().dosis_cambiada);
    CHECK(b.f.eliminar_cafe(0));
    CHECK(!b.f.vista().dosis_cambiada);
    CHECK_STR(b.f.vista().dosis_txt, "18,0");
  }
  {
    Banco b;  // alta en curso y la web borra el café nuevo
    b.f.abrir(Paso::Cafes);
    CHECK(b.f.cafe_nuevo());
    const int nuevo = b.cafes.size() - 1;
    CHECK(b.f.eliminar_cafe(nuevo));
    CHECK(b.f.paso() == Paso::Dosis && b.cafes.size() == 3);
    b.f.abrir(Paso::Cafes);
    CHECK(b.f.cafe_nuevo());  // y se puede empezar otra
    CHECK(b.f.eliminar_cafe(0));  // borra otro: el nuevo se desplaza
    CHECK(b.f.paso() == Paso::AltaTueste && b.f.cafe_editado() == b.cafes.size() - 1);
    b.f.volver();  // abandonar quita el nuevo y no otro
    CHECK(b.f.paso() == Paso::Cafes && b.cafes.size() == 2);
    CHECK_STR(b.cafes.at(0).nombre, "Brasil Cerrado");
  }
  {
    Banco b;  // se borra el café en uso en pleno tiro: a Dosis
    b.hasta_taza(18.0f, 17.8f);
    CHECK(b.f.paso() == Paso::Taza);
    CHECK(b.f.eliminar_cafe(1));
    CHECK(b.f.paso() == Paso::Dosis);
  }
  {
    Banco b;  // la web cambia un café: se recorta y la dosis pendiente no queda obsoleta
    b.f.dosis_delta(+2);
    b.cafes.at(1).ratio = 5.0f;
    b.cafes.at(1).dosis = 22.0f;
    b.f.cafe_modificado(1);
    CHECK(b.cafes.at(1).ratio == 3.0f);
    CHECK(!b.f.vista().dosis_cambiada);
    CHECK_STR(b.f.vista().dosis_txt, "22,0");
    Cafe c = receta_partida(Tueste::Claro, b.cafes.at(0));
    CHECK(b.f.anadir_cafe(c) && b.cafes.size() == 4);
    CHECK(b.f.eliminar_cafe(3) && b.cafes.size() == 3);
  }
  {
    Banco b;  // ajusta Dosis acepta 5..30
    b.f.abrir(Paso::Cafes);
    b.f.editar(1);
    b.f.ajusta(Campo::Dosis, -100);
    CHECK(b.cafes.at(1).dosis == 5.0f);
    b.f.ajusta(Campo::Dosis, 100);
    CHECK(b.cafes.at(1).dosis == 30.0f);
  }

  // ---- contador de cambios (la UI solo pide la vista si cambió algo)
  {
    Banco b;
    const uint32_t n0 = b.f.cambios();
    Flujo::Vista v = b.f.vista();  // leer no cambia nada
    (void) v;
    CHECK(b.f.cambios() == n0);
    b.f.dosis_delta(1);
    CHECK(b.f.cambios() != n0);
    uint32_t n1 = b.f.cambios();
    b.f.empezar();
    CHECK(b.f.cambios() != n1);
    n1 = b.f.cambios();
    b.muestra(0);  // llega una trama
    CHECK(b.f.cambios() != n1);
    n1 = b.f.cambios();
    b.f.hoy(100);
    CHECK(b.f.cambios() != n1);
    n1 = b.f.cambios();
    b.f.hoy(100);  // sin cambio real
    CHECK(b.f.cambios() == n1);
  }

  {  // Recipiente ya puesto al entrar en Grano: cuenta como puesto y se tara (no muestra el peso bruto)
    Banco b;
    b.f.empezar();
    b.quieto(199.4f, 3.0f);
    Flujo::Vista v = b.f.vista();
    CHECK(v.recipiente_puesto);
    CHECK_NEAR(v.peso, 0.0, 0.3);
    b.rampa(199.4f, 199.4f + 18.f, 4.0f);  // el grano suma sobre la tara
    b.quieto(199.4f + 18.f, 2.0f);
    CHECK_NEAR(b.f.vista().peso, 18.0, 0.3);
  }

  // ---- cada tiro terminado se entrega una vez, con la receta de ese momento
  {
    Banco b;
    Tiro t{};
    SaborTiro s{};
    b.cafes.at(1).dia_tueste = 20000;
    b.f.hoy(20009);
    CHECK(!b.f.sacar_tiro(t));
    b.hasta_taza(18.0f, 17.8f);
    CHECK(!b.f.sacar_tiro(t));
    b.extrae(1.8f, 36.2f);
    CHECK(b.f.paso() == Paso::Resultado);
    CHECK(b.f.sacar_tiro(t) && !b.f.sacar_tiro(t));
    CHECK_STR(t.nombre, b.cafes.at(1).nombre);
    CHECK(t.dosis == 180 && t.ratio == 20 && t.d_min == 18 && t.temp == b.cafes.at(1).temp);
    CHECK(t.dial == 1600);  // centésimas
    CHECK_NEAR(t.molido, 178, 2);
    CHECK_NEAR(t.taza, 362, 4);
    CHECK_NEAR(t.seg, b.f.t() * 10, 1);
    CHECK(t.marcas == 0 && t.sabor == SaborTiro::SinMarcar && t.num == 0 && t.cuando == 0);
    CHECK(t.dias_tueste == 9);
    CHECK(!b.f.sacar_sabor(s));
    b.f.sabor(Sabor::Saltar);
    CHECK(!b.f.sacar_sabor(s));
    b.f.sabor(Sabor::Rico);
    CHECK(b.f.sacar_sabor(s) && s == SaborTiro::Rico && !b.f.sacar_sabor(s));
    b.f.terminar();
    b.f.sabor(Sabor::Acido);  // fuera de Resultado no cuenta
    CHECK(!b.f.sacar_sabor(s));
  }
  {
    Banco b;  // sin hora de red y con la dosis cambiada a mano
    Tiro t{};
    b.f.dosis_delta(+2);
    b.hasta_taza(19.0f, 18.8f);
    b.extrae(10.f, 71.1f);
    CHECK(b.f.sacar_tiro(t) && t.marcas == RARO && t.dias_tueste == -1 && t.dosis == 190);
  }
  {
    Banco b;  // calibración: de prueba
    Tiro t{};
    b.f.abrir(Paso::CalInicio);
    b.f.cal_afinar();
    b.quieto(0, 1.0f);
    b.quieto(84, 1.5f);
    b.rampa(84, 102, 5.0f);
    b.quieto(102, 1.5f);
    b.f.mano();
    b.quieto(0, 1.0f);
    b.quieto(101.8f, 2.0f);
    b.quieto(0, 1.0f);
    b.quieto(150, 2.0f);
    b.extrae(1.8f, 36.2f);
    CHECK(b.f.sacar_tiro(t) && t.marcas == PRUEBA);
    CHECK(b.f.puede_gestionar() == false);
  }
  {
    Banco b;  // con la báscula perdida no hay peso final: no se apunta
    Tiro t{};
    b.hasta_taza(18.0f, 17.8f);
    b.rampa(150, 162, 12 / 1.8f);
    b.f.sin_tramas(3000);
    b.f.terminar();
    CHECK(b.f.paso() == Paso::Dosis && !b.f.sacar_tiro(t));
  }

  // ---- en Resultado, cambiar de café o su receta no cambia el veredicto ni el consejo de ese tiro
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    b.extrae(1.8f, 36.2f);
    b.f.sabor(Sabor::Acido);
    const Flujo::Vista a = b.f.vista();
    b.cafes.at(1).temp = 88;
    b.cafes.at(1).d_min = 30;
    b.f.cafe_modificado(1);
    CHECK(b.f.puede_gestionar() && b.f.poner_en_uso(0) && b.cafes.en_uso() == 0);
    const Flujo::Vista d = b.f.vista();
    CHECK(d.paso == Paso::Resultado && a.veredicto_ok);
    CHECK_STR(d.veredicto, a.veredicto);
    CHECK_STR(d.consejo_txt, a.consejo_txt);
    CHECK_STR(d.diana_txt, a.diana_txt);
    b.f.terminar();
    CHECK_STR(b.f.vista().cafe_nombre, b.cafes.at(0).nombre);
  }

  // ---- desde el móvil solo se gestionan cafés fuera del tiro
  {
    Banco b;
    CHECK(b.f.puede_gestionar() && !b.f.poner_en_uso(-1) && !b.f.poner_en_uso(3));
    b.f.abrir(Paso::Cafes);
    CHECK(b.f.puede_gestionar() && b.f.poner_en_uso(2) && b.f.paso() == Paso::Cafes && b.cafes.en_uso() == 2);
    b.f.editar(0);
    CHECK(!b.f.puede_gestionar());
    b.f.volver();
    b.f.cafe_nuevo();
    CHECK(!b.f.puede_gestionar());
  }
  {
    Banco b;
    b.f.empezar();
    CHECK(!b.f.puede_gestionar() && !b.f.poner_en_uso(0) && b.cafes.en_uso() == 1);
    b.f.volver();
    b.hasta_taza(18.0f, 17.8f);
    CHECK(!b.f.puede_gestionar());
    b.rampa(150, 160, 5.f);
    CHECK(b.f.paso() == Paso::Extraccion && !b.f.puede_gestionar());
  }

  // ---- proporción en directo y objetivo
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    b.rampa(150, 150 + 20, 20 / 1.8f);
    Flujo::Vista v = b.f.vista();
    CHECK_STR(v.ratio_vivo_txt, "1:1,1");
    CHECK_STR(v.meta_ratio_txt, "36 g · 1:2");
    CHECK_STR(v.caudal_txt, "1,8 g/s · 1:1,1");
    CHECK(!v.objetivo_ok && !v.goteando);
    // sigue hasta pasar el STOP pero sin llegar al objetivo
    b.rampa(150 + 20, 150 + 34.8f, 14.8f / 1.8f);
    v = b.f.vista();
    CHECK(v.stop_activo && !v.objetivo_ok);
    CHECK_STR(v.fin_txt, "Faltan 0,8 g");
    CHECK(b.cuenta(Evento::Objetivo) == 0);
    b.rampa(150 + 34.8f, 150 + 35.6f, 1.f);
    v = b.f.vista();
    CHECK(v.objetivo_ok);
    CHECK_STR(v.fin_txt, "Objetivo alcanzado");
    CHECK(b.cuenta(Evento::Objetivo) == 1);
    b.rampa(150 + 35.6f, 150 + 36.5f, 1.f);
    CHECK(b.cuenta(Evento::Objetivo) == 1);  // una sola vez
  }

  // ---- el STOP se adelanta más con un chorro rápido que con uno lento
  {
    float peso_stop[2] = {0, 0};
    const float caudales[2] = {1.2f, 3.0f};
    for (int k = 0; k < 2; k++) {
      Banco b;
      b.hasta_taza(18.0f, 17.8f);
      const float c = caudales[k];
      const int n = (int) (36.f / c * 10);
      for (int i = 1; i <= n && !peso_stop[k]; i++) {
        b.muestra(150 + c * i / 10.f);
        if (b.cuenta(Evento::Stop)) peso_stop[k] = b.f.vista().peso;
      }
    }
    // 35,6 - (0,8 s x caudal + 0,3)
    CHECK_NEAR(peso_stop[0], 35.6f - 1.26f, 0.35);
    CHECK_NEAR(peso_stop[1], 35.6f - 2.7f, 0.5);
    CHECK(peso_stop[0] - peso_stop[1] > 1.f);
  }

  // ---- goteo del principio (preinfusión): poco a poco y luego chorro
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    b.rampa(150, 151.5f, 5.f);  // 0,3 g/s
    CHECK(b.f.paso() == Paso::Extraccion);
    b.rampa(151.5f, 152.f, 1.f);
    Flujo::Vista v = b.f.vista();
    CHECK(v.goteando && v.goteo_s < 0);
    CHECK(v.caudal_txt.rfind("Goteando · ", 0) == 0);
    b.extrae(2.f, 36.4f - 2.f);  // desde los 152 g
    CHECK(b.f.paso() == Paso::Resultado);
    v = b.f.vista();
    CHECK(v.goteo_s > 3.f && v.goteo_s < 7.f);
    CHECK(v.goteo_txt.rfind("Goteo ", 0) == 0);
  }

  // ---- curva del mejor tiro de este café detrás de la del tiro
  {
    Banco b;
    b.cafes.at(1).id = 7;
    Muestra m[3] = {{0, 0}, {10, 18}, {20, 36}};
    Huella h = hacer_huella(m, 3, 20.f, 42, 7);
    CHECK(h.n == 41 && h.g[40] == 360);
    b.f.referencia(&h);
    CHECK(b.f.referencia_num() == 42);
    b.hasta_taza(18.0f, 17.8f);
    b.rampa(150, 160, 5.f);
    Flujo::Vista v = b.f.vista();
    CHECK(v.ref_n == 41);
    CHECK_NEAR(v.ref[20].t, 10.f, 0.001);
    CHECK_NEAR(v.ref[20].peso, 18.f, 0.001);
    b.rampa(160, 186.2f, 26.2f / 1.8f);
    b.quieto(186.2f, 5.f);
    CHECK(b.f.paso() == Paso::Resultado && b.f.vista().ref_n == 41);
    Huella u = b.f.huella_tiro(9);
    CHECK(u.num == 9 && u.cafe_id == 7);
    CHECK_NEAR(u.t_fin(), std::ceil(b.f.t() / Huella::PASO_S - 0.002f) * Huella::PASO_S, 0.001);
    CHECK_NEAR(u.peso(u.n - 1), 36.2f, 0.5f);
    b.f.terminar();
    b.cafes.usar(0);  // otro café: no es su curva
    b.quieto(0, 1.0f);
    b.hasta_taza(18.0f, 17.8f);
    b.rampa(150, 160, 5.f);
    CHECK(b.f.vista().ref_n == 0);
    b.f.referencia(nullptr);
    CHECK(b.f.referencia_num() == 0);
  }

  // ---- La pantalla del tiro no se mueve a saltos: goteo lento y chorro irregular, con el ruido de la báscula
  for (uint32_t semilla : {1u, 77u, 4321u}) {
    Banco b;
    b.sem = semilla;
    b.ruido = 0.06f;
    b.hasta_taza(18.0f, 18.0f);
    float w = 0.4f, eje = 0, ambar = 0, t_stop = -1;
    int n = -1, suben = 0, cambios = 0, dentro = 0;
    for (int i = 0; i < 400 && b.f.paso() != Paso::Resultado; i++) {
      const float t = i / 10.f;
      float q = t < 6 ? 0.25f : t < 10 ? 0.25f + (t - 6) * 0.35f : 1.65f + 0.35f * std::sin(t * 1.7f);
      if (b.f.vista().stop_activo) q = 0;
      w += q * 0.1f;
      b.muestra(150 + w);
      if (b.f.paso() != Paso::Extraccion) continue;
      const Flujo::Vista v = b.f.vista();
      CHECK(v.eje_s >= eje && v.eje_s >= v.t_s && v.eje_s >= 30.f && v.eje_s <= 40.f);  // solo crece, y por el tiempo
      eje = v.eje_s;
      if (v.stop_activo) {
        if (t_stop < 0) t_stop = v.t_s;
        continue;
      }
      CHECK(v.stop_sube >= ambar);  // el ámbar no baja
      ambar = v.stop_sube;
      if (v.goteando) CHECK(v.faltan_txt.empty() && v.prevision_t < 0);  // goteando no se puede prever
      if (v.faltan_txt.empty()) continue;
      dentro++;
      const int k = std::atoi(v.faltan_txt.c_str());
      if (n >= 0 && k > n) suben++;
      if (n >= 0 && k != n) cambios++;
      n = k;
    }
    CHECK(t_stop > 25 && t_stop < 30);  // el STOP sigue saliendo del peso, en su momento
    CHECK(dentro > 80 && suben <= 2 && cambios <= 20 && n <= 1);
  }

  // ---- «Solo pesar»: báscula normal con tara, sin tocar nada del café
  {
    Banco b;
    const uint32_t antes = b.f.cambios();
    b.f.abrir(Paso::Bascula);
    CHECK(b.f.paso() == Paso::Bascula && b.f.cambios() != antes && b.f.vista().hay_volver);
    b.quieto(0, 1.f);
    CHECK_STR(b.f.vista().peso_txt, "0,0");
    b.rampa(0, 250.3f, 0.5f);
    CHECK_STR(b.f.vista().estado, "Pesando");
    b.quieto(250.3f, 1.f);
    CHECK_STR(b.f.vista().peso_txt, "250,3");  // ni se tara sola ni pasa de pantalla
    CHECK_STR(b.f.vista().estado, "Peso quieto");
    b.f.tara();
    CHECK_STR(b.f.vista().estado, "Poniendo a cero");
    b.quieto(250.3f, 1.f);
    CHECK_STR(b.f.vista().peso_txt, "0,0");
    CHECK_STR(b.f.vista().estado, "A cero");
    b.quieto(268.f, 1.f);
    CHECK_STR(b.f.vista().peso_txt, "17,7");
    b.quieto(0, 1.f);
    CHECK_STR(b.f.vista().peso_txt, "-250,3");  // al quitar el recipiente, negativo
    b.f.tara();
    b.quieto(0, 1.f);
    CHECK_STR(b.f.vista().peso_txt, "0,0");
    b.quieto(1.2f, 1.f);  // poca cosa también se tara de verdad
    b.f.tara();
    b.quieto(1.2f, 1.f);
    CHECK_STR(b.f.vista().peso_txt, "0,0");
    b.quieto(100, 30.f);  // ni tirones ni avisos por dejarla puesta
    CHECK(b.f.paso() == Paso::Bascula && b.ev.empty());
    b.f.volver();
    Tiro t;
    CHECK(b.f.paso() == Paso::Dosis && !b.f.sacar_tiro(t));
    b.f.abrir(Paso::Bascula);
    CHECK(b.f.puede_gestionar() && b.f.poner_en_uso(0) && b.f.paso() == Paso::Bascula);
    b.f.volver();
    b.f.tara();  // fuera de su pantalla no hace nada
    CHECK(!b.f.sacar_tara());
  }
  {  // la báscula no hace caso a la tara: se resta aquí
    Banco b;
    b.sorda = true;
    b.f.abrir(Paso::Bascula);
    b.quieto(80, 1.f);
    b.f.tara();
    b.quieto(80, 3.f);
    CHECK_STR(b.f.vista().peso_txt, "0,0");
    b.quieto(95, 1.f);
    CHECK_STR(b.f.vista().peso_txt, "15,0");
    b.f.volver();
    b.f.abrir(Paso::Bascula);
    b.quieto(95, 1.f);
    CHECK_STR(b.f.vista().peso_txt, "95,0");
  }
  {  // peso que no se queda quieto: la tara acaba igualmente
    Banco b;
    b.sorda = true;
    b.ruido = 2.f;
    b.f.abrir(Paso::Bascula);
    b.quieto(80, 1.f);
    b.f.tara();
    b.quieto(80, 4.f);
    CHECK(std::fabs(b.f.vista().peso) < 5.f && b.f.vista().estado != "Poniendo a cero");
  }
  {  // sin báscula se puede entrar, y lo dice
    Cafes cafes;
    Flujo f(cafes);
    f.tick(1000);
    f.abrir(Paso::Bascula);
    f.tick(9000);
    Flujo::Vista v = f.vista();
    CHECK(v.paso == Paso::Bascula && !v.bascula && !v.perdida && !f.hay_evento());
    CHECK_STR(v.peso_txt, "\xE2\x80\x93");
    CHECK_STR(v.estado, "Enciende la báscula");
    f.tara();
    CHECK(!f.sacar_tara());
    f.peso(12, 9100);
    f.tick(9100);
    CHECK_STR(f.vista().peso_txt, "12,0");
  }

  // ---- vasito del molino: se aprende al pesar el grano y luego basta con ponerlo
  {
    Banco b;
    CHECK(b.f.vasito() == 0.f);
    b.quieto(0, 2.0f);
    b.quieto(84, 2.0f);  // sin saber el vasito no arranca nada
    CHECK(b.f.paso() == Paso::Dosis);
    b.quieto(0, 2.0f);
    b.hasta_taza(18.0f, 17.8f);
    CHECK_NEAR(b.f.vasito(), 84, 0.5);
    b.extrae(1.8f, 36.2f);
    CHECK(b.f.paso() == Paso::Resultado);
    b.f.terminar();
    CHECK(b.f.paso() == Paso::Dosis);
    b.quieto(150 + 36.2f, 2.0f);  // la taza aún encima al volver al inicio: no arranca
    CHECK(b.f.paso() == Paso::Dosis);
    b.quieto(0, 2.0f);   // se quita la taza
    b.quieto(150, 2.0f); // otra taza: tampoco
    CHECK(b.f.paso() == Paso::Dosis);
    b.quieto(0, 2.0f);
    b.quieto(85, 2.0f);  // el vasito: arranca solo y tara
    CHECK(b.f.paso() == Paso::Grano);
    CHECK(b.f.vista().recipiente_puesto);
    b.rampa(85, 85 + 18, 5.0f);
    b.quieto(85 + 18, 1.5f);
    CHECK_STR(b.f.vista().estado, "En su punto");
  }
  // ---- vasito puesto por error y quitado sin grano: vuelta al inicio
  {
    Banco b;
    b.f.cargar_vasito(60);
    b.quieto(0, 2.0f);
    b.quieto(61, 2.0f);
    CHECK(b.f.paso() == Paso::Grano);
    b.quieto(0, 2.0f);
    CHECK(b.f.paso() == Paso::Dosis);
    // la Dot en automático se pone a cero sola: solo se ve pasar el salto
    b.quieto(0, 2.0f);
    b.quieto(60, 0.3f);
    b.tara = 60;
    b.quieto(60, 2.0f);
    CHECK(b.f.paso() == Paso::Grano);
  }
  // ---- temperatura de la Sage antes de extraer y recordatorio del portafiltro
  {
    Banco b;
    b.hasta_taza(18.0f, 17.8f);
    Flujo::Vista v = b.f.vista();
    CHECK_STR(v.temp_txt, "Sage a " + std::to_string(b.cafes.at(1).temp) + " °C");
    CHECK(!v.temp_cambia);  // sin tiro anterior no se sabe
    b.extrae(1.8f, 36.2f, 2.5f);
    CHECK(b.f.paso() == Paso::Resultado);
    CHECK(b.f.vista().portafiltro);
    b.ev.clear();
    b.quieto(150 + 36.2f, 4.0f);
    CHECK(b.cuenta(Evento::Aviso) == 1);  // pita una vez
    b.f.sabor(Sabor::Rico);
    CHECK(!b.f.vista().portafiltro);
    b.f.terminar();
    b.cafes.at(1).temp = b.f.ult_temp() + 2;
    b.ev.clear();
    b.quieto(0, 1.0f);
    b.hasta_taza(18.0f, 17.8f);
    v = b.f.vista();
    CHECK(v.temp_cambia);
    CHECK_STR(v.temp_antes_txt, "Estaba a " + std::to_string(b.f.ult_temp()) + " °C: cámbiala");
    CHECK(b.cuenta(Evento::Aviso) == 1);
  }

  if (fallos) { std::printf("%d fallos\n", fallos); return 1; }
  std::printf("test_flujo OK\n");
  return 0;
}
