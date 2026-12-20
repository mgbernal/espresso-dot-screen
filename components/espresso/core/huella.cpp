#include "huella.h"

#include <cmath>
#include <cstring>

namespace espresso {

Huella hacer_huella(const Muestra* mu, int n, float t_fin, uint32_t num, uint8_t cafe_id, int inicio, int cap) {
  auto m = [&](int k) -> const Muestra& { return cap > 0 ? mu[(inicio + k) % cap] : mu[k]; };
  Huella h;
  std::memset(&h, 0, sizeof h);
  h.num = num;
  h.cafe_id = cafe_id;
  if (n < 2 || !(t_fin > 0.f)) return h;
  int j = 0;
  for (int i = 0; i < Huella::N; i++) {
    const float t = i * Huella::PASO_S;
    if (t > t_fin + Huella::PASO_S - 1e-3f) break;  // hasta el primer punto en o tras el final
    while (j < n - 2 && m(j + 1).t < t) j++;
    const Muestra& a = m(j);
    const Muestra& b = m(j + 1);
    float w;
    if (t <= a.t) w = a.peso;
    else if (t >= b.t) w = b.peso;
    else w = a.peso + (b.peso - a.peso) * (t - a.t) / (b.t - a.t);
    if (!(w > 0.f)) w = 0.f;
    if (w > 6553.f) w = 6553.f;
    h.g[i] = (uint16_t) std::lround(w * 10.f);
    h.n = (uint8_t) (i + 1);
  }
  return h;
}

Huellas::Huellas() {
  std::memset(h_, 0, sizeof h_);
  std::memset(sucia_, 0, sizeof sucia_);
}

const Huella* Huellas::de(uint8_t cafe_id) const {
  if (!cafe_id) return nullptr;
  for (const Huella& h : h_)
    if (h.num && h.cafe_id == cafe_id && h.n >= 2) return &h;
  return nullptr;
}

void Huellas::cargar(int hueco, const Huella& h) {
  if (hueco < 0 || hueco >= MAX) return;
  h_[hueco] = h;
  if (h_[hueco].n > Huella::N) h_[hueco].n = Huella::N;
  version_++;
}

bool Huellas::revisar(const Cuaderno& q, const Cafes& cafes, const Huella* ultima) {
  bool cambio = false;
  for (int i = 0; i < MAX; i++) {
    Huella& h = h_[i];
    if (!h.num) continue;
    bool existe = false;
    for (int k = 0; k < cafes.size(); k++) existe |= cafes.at(k).id == h.cafe_id;
    const Tiro* t = q.tiro(h.num);
    if (!existe || t == nullptr || t->cafe_id != h.cafe_id) {
      std::memset(&h, 0, sizeof h);
      sucia_[i] = cambio = true;
    }
  }
  if (ultima != nullptr && ultima->num && ultima->cafe_id && ultima->n >= 2) {
    const Tiro* mejor = q.mejor(ultima->cafe_id);
    const Huella* ya = de(ultima->cafe_id);
    if (mejor != nullptr && mejor->num == ultima->num && (ya == nullptr || ya->num != ultima->num)) {
      int hueco = -1;
      for (int i = 0; i < MAX && hueco < 0; i++)
        if (h_[i].num && h_[i].cafe_id == ultima->cafe_id) hueco = i;
      for (int i = 0; i < MAX && hueco < 0; i++)
        if (!h_[i].num) hueco = i;
      if (hueco >= 0) {
        h_[hueco] = *ultima;
        sucia_[hueco] = cambio = true;
      }
    }
  }
  if (cambio) version_++;
  return cambio;
}

int Huellas::sacar_sucia() {
  for (int i = 0; i < MAX; i++)
    if (sucia_[i]) {
      sucia_[i] = false;
      return i;
    }
  return -1;
}

}  // namespace espresso
