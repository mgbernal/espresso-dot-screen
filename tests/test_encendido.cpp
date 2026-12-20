// Pruebas de core/encendido.h. Con un argumento (carpeta) guarda además fotogramas en PPM para verlos.
#include <cstdio>
#include <string>
#include <vector>
#include "espresso/core/encendido.h"
using namespace espresso;

static int fallos = 0;
#define CHECK(c)                                                \
  do {                                                          \
    if (!(c)) {                                                 \
      std::printf("FALLO %s:%d  %s\n", __FILE__, __LINE__, #c); \
      fallos++;                                                 \
    }                                                           \
  } while (0)

constexpr int L = Encendido::LADO, PASO = L + 16;  // filas más largas que la pantalla, como puede pedirlas LVGL

static void ppm(const std::string& f, const std::vector<uint16_t>& v) {
  FILE* o = std::fopen(f.c_str(), "wb");
  if (!o) return;
  std::fprintf(o, "P6 %d %d 255\n", L, L);
  for (int y = 0; y < L; y++)
    for (int x = 0; x < L; x++) {
      const uint16_t p = v[y * PASO + x];
      const uint8_t c[3] = {uint8_t((p >> 11) * 255 / 31), uint8_t(((p >> 5) & 63) * 255 / 63), uint8_t((p & 31) * 255 / 31)};
      std::fwrite(c, 1, 3, o);
    }
  std::fclose(o);
}

int main(int argc, char** argv) {
  static Encendido enc;
  std::vector<uint16_t> foto(PASO * L, 0xDEAD);
  for (int y = 0; y < L; y++)
    for (int x = 0; x < L; x++)
      foto[y * PASO + x] = y > 604 ? 0xFFFF : (y > 269 && y < 361) ? 0xFD87 : (y > 130 && y < 240 && x > 200 && x < 520) ? 0xCF0D : 0x1082;
  const int puntos[][2] = {{360, 360}, {0, 0}, {719, 719}, {700, 30}, {40, 655}, {-5, 800}};
  for (int paso_ms : {33, 90, 700}) {
    for (auto& p : puntos) {
      std::vector<uint16_t> lz(PASO * L, 0), antes;
      enc.empezar(p[0], p[1]);
      float s = 0;
      int n_cuadros = 0;
      for (; n_cuadros < 200; n_cuadros++) {
        antes = lz;
        Encendido::Zona z[Encendido::MAX_ZONAS];
        const int n = enc.cuadro(s, lz.data(), foto.data(), PASO, z);
        CHECK(n >= 0 && n <= Encendido::MAX_ZONAS);
        std::vector<uint8_t> dentro(L * L, 0);
        bool zonas_bien = true;
        for (int i = 0; i < n; i++) {
          if (z[i].x1 < 0 || z[i].y1 < 0 || z[i].x2 >= L || z[i].y2 >= L || z[i].x1 > z[i].x2 || z[i].y1 > z[i].y2) { zonas_bien = false; continue; }
          for (int y = z[i].y1; y <= z[i].y2; y++)
            for (int x = z[i].x1; x <= z[i].x2; x++) dentro[y * L + x] = 1;
        }
        CHECK(zonas_bien);
        int fuera = 0;
        for (int y = 0; y < L; y++)
          for (int x = 0; x < PASO; x++)
            if (lz[y * PASO + x] != antes[y * PASO + x] && (x >= L || !dentro[y * L + x])) fuera++;
        CHECK(fuera == 0);  // lo que cambia está siempre en lo que se manda repintar
        if (argc > 1 && paso_ms == 33 && &p == &puntos[0]) ppm(std::string(argv[1]) + "/f" + std::to_string(100 + n_cuadros) + ".ppm", lz);
        if (enc.acabado(s)) break;
        s += paso_ms / 1000.f;
      }
      CHECK(s > 1.f && s < 2.2f);
      int mal = 0;
      for (int y = 0; y < L; y++)
        for (int x = 0; x < L; x++) mal += lz[y * PASO + x] != foto[y * PASO + x];
      CHECK(mal == 0);  // acaba exactamente en la pantalla de verdad
    }
  }
  if (fallos) { std::printf("%d fallos\n", fallos); return 1; }
  std::printf("test_encendido OK\n");
}
