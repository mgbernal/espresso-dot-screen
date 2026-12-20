// Pruebas del cuaderno de tiros: orden, límites, mejor tiro, cata e identificadores de café.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "espresso/core/cuaderno.h"
using namespace espresso;

static int fallos = 0;
#define CHECK(c)                                                \
  do {                                                          \
    if (!(c)) {                                                 \
      std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #c); \
      fallos++;                                                 \
    }                                                           \
  } while (0)

struct Q {
  std::vector<Tiro> mem{(size_t) Cuaderno::MAX};
  Cuaderno c{mem.data()};
  Cuaderno* operator->() { return &c; }
};

static Tiro mk(uint8_t cafe, float seg = 21, SaborTiro s = SaborTiro::SinMarcar, uint8_t marcas = 0) {
  Tiro t{};
  t.cafe_id = cafe; t.dosis = 170; t.molido = 170; t.taza = 374; t.seg = (uint16_t)(seg * 10 + 0.5f);
  t.dial = 1450; t.ratio = 22; t.d_min = 20; t.temp = 94; t.marcas = marcas; t.sabor = s;
  t.cuando = 1000; t.dias_tueste = 12;
  std::strcpy(t.nombre, "Guji");
  return t;
}

static void numeros() {
  Q q;
  CHECK(q->anadir(mk(1)) == 1 && q->anadir(mk(1)) == 2 && q->anadir(mk(1)) == 3);
  CHECK(q->borrar(3) && !q->borrar(3) && q->tiro(3) == nullptr);
  CHECK(q->anadir(mk(1)) == 4);  // el número no se repite aunque se borre el último
  q->cargar_siguiente(9);
  q->cargar_siguiente(5);
  CHECK(q->anadir(mk(1)) == 9 && q->siguiente() == 10);
  Q r;  // cargar un tiro también adelanta el contador
  Tiro t = mk(1);
  t.num = 41;
  r->cargar_tiro(7, t);
  CHECK(r->anadir(mk(1)) == 42 && r->sacar_tiro_sucio() != 7);
  Tiro s = mk(1);
  s.cuando = 0;
  s.dias_tueste = -1;
  const uint32_t n = q->anadir(s);
  CHECK(q->tiro(n)->cuando == 0 && q->tiro(n)->dias_tueste == -1);
}

static void lleno() {
  Q q;
  for (int i = 0; i < Cuaderno::MAX; i++) q->anadir(mk(1, 21, SaborTiro::SinMarcar, i == 0 ? FAVORITO : 0));
  CHECK(q->cuenta(1) == 500);
  CHECK(q->anadir(mk(1)) == 501);
  CHECK(q->cuenta(1) == 500 && q->tiro(1) && !q->tiro(2) && q->tiro(3) && q->tiro(501));
}

static void favoritos() {
  Q q;
  for (int i = 0; i < Cuaderno::MAX_FAV; i++) {
    CHECK(q->puede_favorito());
    q->anadir(mk(1, 21, SaborTiro::SinMarcar, FAVORITO));
  }
  const uint32_t n = q->anadir(mk(1));
  CHECK(!q->puede_favorito());
  Tiro t = *q->tiro(n);
  t.marcas |= FAVORITO;
  CHECK(!q->cambiar(n, t) && !(q->tiro(n)->marcas & FAVORITO));
  t = *q->tiro(5);  // uno que ya lo es se puede seguir cambiando
  t.sabor = SaborTiro::Rico;
  CHECK(q->cambiar(5, t) && q->tiro(5)->sabor == SaborTiro::Rico);
}

static void cambiar() {
  Q q;
  const uint32_t n = q->anadir(mk(1, 21, SaborTiro::SinMarcar, PRUEBA));
  Tiro t = mk(9, 99, SaborTiro::Amargo, FAVORITO | RARO);
  t.num = 77; t.cuando = 5; t.dial = 1300; t.temp = 92;
  std::strcpy(t.nota, "hola");
  std::strcpy(t.nombre, "Otro");
  CHECK(q->cambiar(n, t) && !q->cambiar(99, t));
  const Tiro& r = *q->tiro(n);
  CHECK(r.num == n && r.cuando == 1000 && r.cafe_id == 1 && r.seg == 210 && !std::strcmp(r.nombre, "Guji"));
  CHECK(r.sabor == SaborTiro::Amargo && r.dial == 1300 && r.temp == 92 && !std::strcmp(r.nota, "hola"));
  CHECK(r.marcas == (PRUEBA | FAVORITO));  // PRUEBA y RARO no se tocan desde fuera
}

static void mejor() {
  Tiro t = mk(1);
  t.seg = 199; CHECK(!t.en_diana());
  t.seg = 200; CHECK(t.en_diana());
  t.seg = 250; CHECK(t.en_diana());
  t.seg = 251; CHECK(!t.en_diana());
  CHECK(std::fabs(t.ratio_real() - 2.2f) < 0.001f);
  t.molido = 0; CHECK(t.ratio_real() == 0);

  Q q;
  CHECK(q->mejor(1) == nullptr && q->ultimo(1) == nullptr);
  q->anadir(mk(1, 21, SaborTiro::Acido));
  CHECK(q->mejor(1) == nullptr);
  const uint32_t a = q->anadir(mk(1, 21, SaborTiro::Rico));
  const uint32_t b = q->anadir(mk(1, 22, SaborTiro::Rico));
  q->anadir(mk(1, 28, SaborTiro::Rico));          // fuera de su objetivo
  q->anadir(mk(1, 21, SaborTiro::Rico, PRUEBA));
  q->anadir(mk(1, 21, SaborTiro::Rico, RARO));
  q->anadir(mk(1, 21, SaborTiro::Rico, RARO | FAVORITO));
  const uint32_t otro = q->anadir(mk(2, 21, SaborTiro::Rico));
  CHECK(q->mejor(1)->num == b && q->mejor(2)->num == otro && q->mejor(3) == nullptr);
  Tiro f = *q->tiro(a);
  f.marcas |= FAVORITO;
  q->cambiar(a, f);
  CHECK(q->mejor(1)->num == a);  // un favorito gana aunque sea más viejo
  CHECK(q->ultimo(1)->num == 7 && q->ultimo(2)->num == otro);
}

static void paginas() {
  Q q;
  for (int i = 0; i < 35; i++) { q->anadir(mk(1)); q->anadir(mk(2)); }
  Tiro out[30];
  CHECK(q->pagina(1, 0, out, 30) == 30 && out[0].num == 69 && out[29].num == 11);
  for (auto& t : out) CHECK(t.cafe_id == 1);
  CHECK(q->pagina(1, 11, out, 30) == 5 && out[0].num == 9 && out[4].num == 1);
  CHECK(q->pagina(3, 0, out, 30) == 0);
  CHECK(q->siguiente_a(0)->num == 1);
  q->borrar(2);
  CHECK(q->siguiente_a(1)->num == 3 && q->siguiente_a(70) == nullptr);
}

static void ids() {
  Q q;
  Cafes cafes;
  CHECK(q->asignar_ids(cafes) && cafes.at(0).id == 1 && cafes.at(1).id == 2 && cafes.at(2).id == 3);
  CHECK(!q->asignar_ids(cafes));
  Cata c{};
  c.sabores = 3; c.acidez = 9; c.dulzor = 4;
  std::strcpy(c.nota, "Jazmín");
  CHECK(q->poner_cata(1, c) && q->cata(1).acidez == 5 && q->cata(1).dulzor == 4 && !std::strcmp(q->cata(1).nota, "Jazmín"));
  CHECK(q->hay_cata(1) && !q->hay_cata(2) && q->cata(2).sabores == 0);
  CHECK(q->sacar_cata_sucia() == 1 && q->sacar_cata_sucia() == -1);
  Cata mal{};
  mal.sabores = 0b11111;
  CHECK(!q->poner_cata(1, mal) && q->cata(1).sabores == 3);
  const uint32_t n = q->anadir(mk(1));
  cafes.eliminar(0);
  Cafe nuevo = cafes.at(0);
  nuevo.id = 0;
  cafes.anadir(nuevo);
  CHECK(q->asignar_ids(cafes) && cafes.at(2).id == 4);  // el 1 lo lleva un tiro: no se reutiliza
  CHECK(!q->hay_cata(1) && q->sacar_cata_sucia() == 1);
  CHECK(q->tiro(n) && q->tiro(n)->cafe_id == 1);
  cafes.at(1).id = 2;  // repetido
  CHECK(q->asignar_ids(cafes) && cafes.at(0).id == 2 && cafes.at(1).id == 5);
}

// Un móvil con la página vieja no puede acabar cambiando otro café: el número de uno eliminado no vuelve enseguida
static void ids_no_vuelven() {
  Q q;
  Cafes cafes;
  q->asignar_ids(cafes);
  Cafe c = cafes.at(0);
  c.id = 0;
  cafes.anadir(c);
  q->asignar_ids(cafes);
  CHECK(cafes.at(3).id == 4);
  cafes.eliminar(3);  // sin tiros ni cata
  q->asignar_ids(cafes);
  cafes.anadir(c);
  q->asignar_ids(cafes);
  CHECK(cafes.at(3).id == 5 && q->ult_id() == 5);

  Q r;  // tras reiniciar sigue por donde iba, y al llegar a 255 da la vuelta saltando los ocupados
  r->cargar_ult_id(254);
  Cafes k;
  r->asignar_ids(k);
  CHECK(k.at(0).id == 255 && k.at(1).id == 1 && k.at(2).id == 2);
}

// Los tiros guardados por la primera versión llevan el dial en décimas
static void tiros_antiguos() {
  Tiro t{};
  t.dial = 145;
  t.taza = 374;
  CHECK(actualizar_tiro(t, 1) && t.dial == 1450 && t.taza == 374);
  CHECK(t.marcas == SIN_VUELTA);  // no apuntaba la vuelta del dial
  t.marcas = 0;
  CHECK(actualizar_tiro(t, VERSION_TIRO) && t.dial == 1450 && t.marcas == 0);
  CHECK(!actualizar_tiro(t, 0) && !actualizar_tiro(t, VERSION_TIRO + 1));
}

// Tiro con el molino en `dial`; la taza sale en su ratio salvo que se diga otra cosa
static Tiro md(float dial, float seg, uint8_t cafe = 1) {
  Tiro t = mk(cafe, seg);
  t.dial = (uint16_t)(dial * 100 + 0.5f);
  return t;
}
static bool cerca(float a, float b) { return a > b - 0.05f && a < b + 0.05f; }

static void aprende_molino() {
  {
    Q q;
    CHECK(q->s_por_numero(1) == 0);  // sin tiros
    q->anadir(md(14.5f, 15));
    CHECK(q->s_por_numero(1) == 0);  // con uno no se puede
    q->anadir(md(14.5f, 17));
    CHECK(q->s_por_numero(1) == 0);  // mismo molido
    q->anadir(md(14.25f, 20));
    CHECK(q->s_por_numero(1) == 0);  // un cuarto no llega: pesa más lo que varía un tiro de otro
    CHECK(q->s_por_numero(2) == 0 && q->s_por_numero(0) == 0);
  }
  {
    Q q;
    q->anadir(md(15.f, 15));
    q->anadir(md(14.f, 23));
    CHECK(cerca(q->s_por_numero(1), 8));  // un número más fino, 8 s más
    q->anadir(md(13.f, 31));
    q->anadir(md(14.f, 60, 2));  // otro café no cuenta
    CHECK(cerca(q->s_por_numero(1), 8));
  }
  {  // más agua tarda más: se compara al mismo ratio
    Q q;
    q->anadir(md(15.f, 15));
    Tiro t = md(14.f, 23 * 1.2f);
    t.taza = (uint16_t)(t.taza * 1.2f + 0.5f);
    q->anadir(t);
    CHECK(cerca(q->s_por_numero(1) * 1.f, 8 * 1.2f));  // en segundos del último tiro
  }
  {  // lo que no es comparable con el último tiro
    Q q;
    q->anadir(md(15.f, 15));
    q->anadir(md(14.f, 23));
    Tiro t = md(13.f, 5);
    t.marcas = RARO; q->anadir(t);
    t.marcas = SIN_VUELTA; q->anadir(t);
    t.marcas = 0; t.taza = 0; q->anadir(t);
    t = md(13.f, 5); t.molido = 150; q->anadir(t);
    q->anadir(md(14.f, 23));
    CHECK(cerca(q->s_por_numero(1), 8));
    t = md(34.f, 23); q->borrar(7);  // se apuntó otra vuelta: no son 20 números de diferencia
    q->anadir(t);
    CHECK(q->s_por_numero(1) == 0);
  }
  {  // el agua pasó por un lado: ese tiempo no lo da la molienda
    Q q;
    q->anadir(md(15.f, 15));
    Tiro t = md(13.f, 40); t.sabor = SaborTiro::Acido; q->anadir(t);   // lento y ácido
    t = md(15.f, 9); t.sabor = SaborTiro::Amargo; q->anadir(t);        // rápido y amargo
    q->anadir(md(14.f, 23));
    CHECK(cerca(q->s_por_numero(1), 8));
  }
  {  // resultados imposibles: más fino y más rápido, o casi igual
    Q q;
    q->anadir(md(15.f, 23));
    q->anadir(md(14.f, 15));
    CHECK(q->s_por_numero(1) == 0);
    Q r;
    r->anadir(md(15.f, 20));
    r->anadir(md(14.f, 21));
    CHECK(r->s_por_numero(1) == 0);
    Q s;
    s->anadir(md(14.5f, 10));
    s->anadir(md(14.f, 40));
    CHECK(s->s_por_numero(1) == 0);
  }
  {  // solo los 12 últimos: el café envejece
    Q q;
    for (int i = 0; i < 6; i++) { q->anadir(md(15.f, 5)); q->anadir(md(14.f, 25)); }
    for (int i = 0; i < 6; i++) { q->anadir(md(15.f, 15)); q->anadir(md(14.f, 23)); }
    CHECK(cerca(q->s_por_numero(1), 8));
  }
}

static void queda_por_escribir() {
  Q q;
  Cafes cafes;
  q->asignar_ids(cafes);
  CHECK(!q->sucio());
  Cata c{};
  c.acidez = 3;
  q->poner_cata(1, c);
  CHECK(q->sucio());
  q->sacar_cata_sucia();
  CHECK(!q->sucio());
  cafes.eliminar(0);
  q->asignar_ids(cafes);  // quita la cata huérfana: hay que borrarla también de la memoria
  CHECK(q->sucio());
  q->sacar_cata_sucia();
  q->anadir(mk(2));
  CHECK(q->sucio());
}

static void sucios() {
  Q q;
  CHECK(q->sacar_tiro_sucio() == -1);
  const uint32_t n = q->anadir(mk(1));
  const int h = q->sacar_tiro_sucio();
  CHECK(h >= 0 && q->hueco(h).num == n && q->sacar_tiro_sucio() == -1);
  q->marcar_tiro_sucio(h);
  CHECK(q->sacar_tiro_sucio() == h);
  q->borrar(n);
  CHECK(q->sacar_tiro_sucio() == h && q->hueco(h).num == 0);
}

static std::string u8(const std::string& s, size_t cap) {
  std::vector<char> b(cap, 'z');
  copia_utf8(b.data(), cap, s.c_str());
  return b.data();
}

static void textos() {
  const std::string a79(79, 'a');
  CHECK(u8(a79 + "é", 81) == a79);          // la é no cabe entera
  CHECK(u8(std::string(78, 'a') + "é", 81) == std::string(78, 'a') + "é");
  CHECK(u8("a\nb", 81) == "a b");
  CHECK(u8("\xff", 81) == " ");
  CHECK(u8("a\xc3", 81) == "a ");           // letra a medias al final
  CHECK(u8("café 🍋 <b>", 81) == "café 🍋 <b>");
  CHECK(u8("\xed\xa0\x80", 81) == "   ");   // sustituto UTF-16: no es UTF-8 válido
}

int main() {
  numeros(); lleno(); favoritos(); cambiar(); mejor(); paginas(); ids(); ids_no_vuelven(); queda_por_escribir(); tiros_antiguos(); aprende_molino(); sucios(); textos();
  if (fallos) { std::printf("%d fallos\n", fallos); return 1; }
  std::printf("test_cuaderno OK\n");
  return 0;
}
