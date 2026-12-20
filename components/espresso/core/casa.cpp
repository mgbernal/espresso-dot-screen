#include "casa.h"

namespace espresso {

Casa casa(const Cuaderno* q, const Cafe& en_uso, int32_t hoy, uint16_t tiros, uint16_t lavar_cada, uint32_t cambios) {
  static const char* const SAB[] = {"Sin marcar", "Ácido", "Rico", "Amargo"};
  Casa r;
  r.cafe = en_uso.nombre;
  const int dias = dias_desde(hoy, en_uso.dia_tueste);
  if (dias >= 0) r.dias = (float) dias;
  r.momento = momento_nombre(momento(dias, punto(en_uso, q != nullptr ? q->cata(en_uso.id) : Cata{})));
  r.hasta_lavado = tiros < lavar_cada ? lavar_cada - tiros : 0;
  r.cambios = cambios;

  const Tiro* u = nullptr;
  for (int i = 0; q != nullptr && i < Cuaderno::MAX; i++) {
    const Tiro& t = q->hueco(i);
    if (t.num && !(t.marcas & (PRUEBA | RARO)) && (u == nullptr || t.num > u->num)) u = &t;
  }
  if (u == nullptr) return r;
  r.num = (float) u->num;
  r.taza = u->taza / 10.f;
  r.seg = u->seg / 10.f;
  if (u->molido) r.ratio = std::round(u->ratio_real() * 10.f) / 10.f;
  r.tiro_cafe = u->nombre;
  r.molino = u->marcas & SIN_VUELTA ? fmt_dial(u->dial / 100.f) : fmt_eureka(u->dial / 100.f);
  r.sabor = SAB[(int) u->sabor & 3];
  return r;
}

static bool igual(float a, float b) { return a == b || (std::isnan(a) && std::isnan(b)); }

bool iguales(const Casa& a, const Casa& b) {
  return a.cafe == b.cafe && igual(a.dias, b.dias) && a.momento == b.momento && a.hasta_lavado == b.hasta_lavado && igual(a.num, b.num) &&
         igual(a.taza, b.taza) && igual(a.seg, b.seg) && igual(a.ratio, b.ratio) && a.tiro_cafe == b.tiro_cafe &&
         a.molino == b.molino && a.sabor == b.sabor && a.cambios == b.cambios;
}

}  // namespace espresso
