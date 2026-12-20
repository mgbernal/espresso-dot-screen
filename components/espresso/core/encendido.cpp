#include "encendido.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace espresso {

namespace {
uint16_t rgb(float r, float g, float b) {
  return (uint16_t) (((int) (r * 31.f / 255.f + 0.5f) << 11) | ((int) (g * 63.f / 255.f + 0.5f) << 5) |
                     (int) (b * 31.f / 255.f + 0.5f));
}
// Mezcla de dos colores RGB565; a = 0 (todo `x`) .. 32 (todo `y`)
uint16_t mezcla(uint16_t x, uint16_t y, int a) {
  if (a <= 0) return x;
  if (a >= 32) return y;
  const uint32_t p = (x | ((uint32_t) x << 16)) & 0x07E0F81F, q = (y | ((uint32_t) y << 16)) & 0x07E0F81F;
  const uint32_t m = (p + (((q - p) * (uint32_t) a) >> 5)) & 0x07E0F81F;
  return (uint16_t) (m | (m >> 16));
}
// 1/raíz(x) aproximada (0,2 %): solo multiplica
float inversa(float x) {
  uint32_t i;
  std::memcpy(&i, &x, 4);
  i = 0x5F3759DFu - (i >> 1);
  float r;
  std::memcpy(&r, &i, 4);
  return r * (1.5f - 0.5f * x * r * r);
}
float lim(float x) { return x < 0.f ? 0.f : x > 1.f ? 1.f : x; }
// La gota salpica rápido y luego la crema se abre con calma
float avance(float x) {
  x = lim(x);
  const float golpe = 1.f - (1.f - x) * (1.f - x) * (1.f - x);
  return 0.35f * golpe + 0.65f * x * x * (3.f - 2.f * x);
}
}  // namespace

Encendido::Encendido() {
  static constexpr float K[7][4] = {{0.f, 30, 16, 9},       {0.22f, 58, 32, 16},   {0.45f, 112, 66, 28}, {0.66f, 176, 112, 48},
                                    {0.85f, 214, 152, 78}, {0.96f, 246, 206, 140}, {1.f, 255, 232, 190}};
  for (int i = 0, k = 0; i < TONOS; i++) {
    const float u = (float) i / (TONOS - 1);
    while (k < 5 && u > K[k + 1][0]) k++;
    const float t = (u - K[k][0]) / (K[k + 1][0] - K[k][0]);
    tono_[i] = rgb(K[k][1] + t * (K[k + 1][1] - K[k][1]), K[k][2] + t * (K[k + 1][2] - K[k][2]),
                   K[k][3] + t * (K[k + 1][3] - K[k][3]));
  }
  // Ruido suave que se repite sin costura: tres rejillas al azar, cada una más fina y más floja
  auto azar = [](int x, int y, int n, uint32_t s) {
    uint32_t h = ((uint32_t) (x % n) * 374761393u + (uint32_t) (y % n) * 668265263u) ^ (s * 2246822519u);
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float) ((h ^ (h >> 16)) & 1023) / 1023.f;
  };
  for (int y = 0; y < RUIDO; y++) {
    for (int x = 0; x < RUIDO; x++) {
      float v = 0;
      for (int o = 0, n = 8; o < 3; o++, n *= 2) {
        const int c = RUIDO / n, ix = x / c, iy = y / c;
        float fx = (float) (x % c) / c, fy = (float) (y % c) / c;
        fx = fx * fx * (3.f - 2.f * fx);
        fy = fy * fy * (3.f - 2.f * fy);
        const float a = azar(ix, iy, n, o), b = azar(ix + 1, iy, n, o), d = azar(ix, iy + 1, n, o),
                    e = azar(ix + 1, iy + 1, n, o);
        v += (a + (b - a) * fx + (d - a) * fy + (a - b - d + e) * fx * fy) * (o == 0 ? 0.55f : o == 1 ? 0.3f : 0.15f);
      }
      ruido_[y * RUIDO + x] = (uint8_t) (v * 255.f);
    }
  }
}

void Encendido::empezar(int x, int y) {
  px_ = std::min(std::max(x, 0), LADO - 1);
  py_ = std::min(std::max(y, 0), LADO - 1);
  const float dx = std::max(px_, LADO - px_), dy = std::max(py_, LADO - py_);
  radio_ = std::sqrt(dx * dx + dy * dy) + 8.f;
  hueco_ = 0;
  gota_ = {0, 0, -1, -1};
}

// k < 0: solo borra la anterior
int Encendido::gota(float k, uint16_t* lienzo, int paso, Zona* zonas) {
  Zona cambia = gota_;
  for (int y = gota_.y1; y <= gota_.y2; y++)
    std::fill(lienzo + y * paso + gota_.x1, lienzo + y * paso + gota_.x2 + 1, (uint16_t) 0);
  gota_ = {0, 0, -1, -1};
  if (k >= 0) {
    const float cy = -40.f + ((float) py_ + 40.f) * k * k;
    const float largo = 16.f + 16.f * k, ancho = 13.f;  // se estira al caer; por arriba acaba en punta
    Zona z = {std::max(px_ - 15, 0), std::max((int) (cy - 1.7f * largo) - 1, 0), std::min(px_ + 15, LADO - 1),
              std::min((int) (cy + largo) + 2, LADO - 1)};
    for (int y = z.y1; y <= z.y2; y++) {
      const float v = ((float) y - cy) / largo;
      float w;
      if (v > 0) w = v < 1.f ? ancho * std::sqrt(1.f - v * v) : 0.f;
      else w = v > -1.7f ? ancho * (1.f + v / 1.7f) * std::sqrt(std::max(0.f, 1.f + v / 1.7f)) * (1.f - 0.55f * v) : 0.f;
      w = std::min(w, 14.f);
      for (int x = z.x1; x <= z.x2; x++) {
        const float d = std::fabs((float) (x - px_));
        const float borde = lim(w - d + 0.5f);
        if (borde <= 0) continue;
        const float luz = lim(1.f - std::fabs((float) (x - px_) + 0.4f * w) / (0.3f * w + 1.f)) * lim(1.2f - std::fabs(v));
        const float u = 0.42f + 0.30f * (1.f - d / (w + 1.f)) + 0.28f * luz;
        lienzo[y * paso + x] = mezcla(0, tono_[(int) (lim(u) * (TONOS - 1))], (int) (borde * 32.f));
      }
    }
    if (z.y1 <= z.y2) {
      cambia = cambia.y1 <= cambia.y2
                   ? Zona{std::min(z.x1, cambia.x1), std::min(z.y1, cambia.y1), std::max(z.x2, cambia.x2), std::max(z.y2, cambia.y2)}
                   : z;
      gota_ = z;
    }
  }
  if (cambia.y1 > cambia.y2) return 0;
  zonas[0] = cambia;
  return 1;
}

int Encendido::cuadro(float s, uint16_t* lienzo, const uint16_t* foto, int paso, Zona* zonas) {
  if (s < GOTA_S) return gota(s / GOTA_S, lienzo, paso, zonas);
  int n = gota(-1.f, lienzo, paso, zonas);

  const float t = s - GOTA_S, dura = FIN_S - GOTA_S;
  const bool fin = acabado(s);
  const float fuera = fin ? radio_ + 4.f : (radio_ + 30.f) * avance(t / (dura * 0.82f));
  const float dentro = fin ? radio_ + 4.f : std::max(0.f, (radio_ + 30.f) * avance((t - 0.15f) / (dura - 0.17f)));
  const float inv_ancho = 1.f / std::max(fuera - dentro, 1.f);
  const float limpio = std::max(0.f, hueco_ - 6.f);  // de aquí hacia dentro ya está la pantalla
  const uint16_t brillo = rgb(255, 178, 62);          // el ámbar de la bebida

  // Vetas: el ruido se lee según la dirección, así que salen del centro hacia fuera y giran un poco
  auto crema = [&](float dx, float dy, float d, float inv) {
    const int vx = (int) (dx * inv * 118.f + d * 0.10f) & (RUIDO - 1);
    const int vy = (int) (dy * inv * 118.f - d * 0.16f) & (RUIDO - 1);
    const float u = (d - dentro) * inv_ancho;
    const float w = 0.12f + 0.78f * u + ((float) ruido_[vy * RUIDO + vx] * (1.f / 255.f) - 0.5f) * 1.05f * (1.f - u * u);
    return tono_[(int) (lim(w) * (TONOS - 1))];
  };
  auto borde = [&](float dx, float dy, uint16_t real) {
    const float d = std::sqrt(dx * dx + dy * dy);
    if (d <= dentro - 5.f) return real;
    uint16_t col = crema(dx, dy, d, d > 1.f ? 1.f / d : 1.f);
    const float de = fuera - d;  // reborde claro de la crema y suavizado contra el negro
    if (de < 7.f) {
      col = mezcla(col, tono_[TONOS - 1], (int) (lim(1.f - std::fabs(de - 3.f) * 0.25f) * 24.f));
      if (de < 1.f) col = mezcla(0, col, (int) (lim(de) * 32.f));
    }
    const float di = d - dentro;
    if (dentro > 0 && di < 5.f) {  // filo ámbar del hueco
      col = mezcla(col, brillo, (int) (lim(1.4f - std::fabs(di) * 0.28f) * 32.f));
      if (di < -4.f) col = mezcla(real, col, (int) ((di + 5.f) * 32.f));
    }
    return col;
  };

  // Cada fila se parte en tramos por distancia al centro. En la placa lo caro es el cálculo por píxel: lo descubierto se
  // copia entero y el cuerpo de la crema, que es suave, se calcula en bloques de 2x2. Solo los bordes van uno a uno.
  struct Tramo {
    int a, b;  // |dx| de a a b, incluidos
  };
  Tramo cuerpo_ant = {0, -1};
  for (int y0 = 0; y0 < LADO; y0 += TIRA) {
    const int y1 = std::min(y0 + TIRA, LADO) - 1;
    Zona izq = {LADO, y0, -1, y1}, der = {LADO, y0, -1, y1};
    for (int y = y0; y <= y1; y++) {
      const float dy = (float) (y - py_), dy2 = dy * dy;
      auto cuerda = [dy2](float r) {  // mayor |dx| dentro del círculo, o -1
        const float q = r <= 0 ? -1.f : r * r - dy2;
        return q >= 0 ? (int) std::sqrt(q) : -1;
      };
      const int xo = cuerda(fuera + 1.f);
      Tramo cuerpo = {0, -1};
      if (xo >= 0) {
        const int x1 = cuerda(limpio) + 1;                                            // lo que hay que tocar empieza aquí
        const int x2 = std::max(x1, cuerda(dentro - 6.f) + 1);                        // pantalla ya descubierta
        const int x3 = std::max(x2, dentro > 0 ? cuerda(dentro + 6.f) + 1 : x2);      // filo ámbar
        const int x4 = std::min(std::max(x3, cuerda(fuera - 8.f) + 1), xo + 1);       // cuerpo de la crema; luego, el reborde
        cuerpo = {x3, x4 - 1};
        uint16_t* fila = lienzo + y * paso;
        const uint16_t* real = foto + y * paso;
        const bool repite = ((y - y0) & 1) != 0;
        for (int lado = 0; lado < 2; lado++) {
          const int sg = lado == 0 ? -1 : 1;
          const int tope = lado == 0 ? px_ : LADO - 1 - px_;  // |dx| máximo dentro de la pantalla
          const int ini = std::max(x1, lado), ult = std::min(xo, tope);
          if (ini > ult) continue;
          Zona& z = lado == 0 ? izq : der;
          z.x1 = std::min(z.x1, lado == 0 ? px_ - ult : px_ + ini);
          z.x2 = std::max(z.x2, lado == 0 ? px_ - ini : px_ + ult);
          auto copia = [&](const uint16_t* de, int a, int b) {
            a = std::max(a, lado);
            b = std::min(b, tope);
            if (a > b) return;
            const int x = lado == 0 ? px_ - b : px_ + a;
            std::memcpy(fila + x, de + x, (size_t) (b - a + 1) * 2);
          };
          auto fino = [&](int a, int b) {
            for (int k = std::max(a, lado), m = std::min(b, tope); k <= m; k++)
              fila[px_ + sg * k] = borde((float) (sg * k), dy, real[px_ + sg * k]);
          };
          auto grueso = [&](int a, int b) {
            for (int k = std::max(a, lado), m = std::min(b, tope); k <= m; k += 2) {
              const float dx = (float) (sg * k), d2 = std::max(dx * dx + dy2, 1.f);
              const float inv = inversa(d2);
              const uint16_t col = crema(dx, dy, d2 * inv, inv);
              fila[px_ + sg * k] = col;
              if (k < m) fila[px_ + sg * (k + 1)] = col;
            }
          };
          copia(real, x1, x2 - 1);
          fino(x2, x3 - 1);
          const int ca = std::max(x3, cuerpo_ant.a), cb = std::min(x4 - 1, cuerpo_ant.b);
          if (repite && ca <= cb) {
            grueso(x3, ca - 1);
            copia(fila - paso, ca, cb);
            grueso(cb + 1, x4 - 1);
          } else {
            grueso(x3, x4 - 1);
          }
          fino(x4, xo);
        }
      }
      cuerpo_ant = cuerpo;
    }
    const bool hi = izq.x1 <= izq.x2, hd = der.x1 <= der.x2;
    if (hi && hd && der.x1 - izq.x2 < 24) {
      izq.x2 = std::max(izq.x2, der.x2);
      izq.x1 = std::min(izq.x1, der.x1);
      zonas[n++] = izq;
    } else {
      if (hi) zonas[n++] = izq;
      if (hd) zonas[n++] = der;
    }
  }
  hueco_ = dentro;
  return n;
}

}  // namespace espresso
