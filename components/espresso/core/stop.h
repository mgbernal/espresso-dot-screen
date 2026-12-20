// Aviso de STOP: anticipación aprendida y cuenta atrás. Puro.
//
// Lo que cae después del aviso (lo que tarda la báscula en contarlo, lo que tardas en pulsar y lo que gotea la
// pastilla al cortar) crece con el caudal: un tiro rápido se pasa más que uno lento. Por eso el aviso se adelanta
// un tiempo (s) que se multiplica por el caudal del momento, más un resto fijo pequeño de goteo.
#pragma once

namespace espresso {

constexpr float ANTIC_DEF = 0.8f, ANTIC_MIN = 0.2f, ANTIC_MAX = 3.f;  // s
constexpr float RESTO_G = 0.3f;                                       // g que gotean pase lo que pase
constexpr float CAUDAL_MIN_STOP = 0.5f;                                // g/s: por debajo el caudal no es fiable

// Gramos antes del objetivo en que suena el STOP con esta anticipación y este caudal (0,3..6 g).
float margen_g(float antic_s, float caudal);

// Tras cada tiro: la mitad de lo que se pasó (o le faltó), en segundos al caudal que había al sonar el STOP.
// Recortado a ANTIC_MIN..ANTIC_MAX y redondeado a 0,1 s.
float aprende_antic(float antic_s, float final_g, float objetivo_g, float caudal_stop);

// Antes (hasta la versión 2 de las preferencias) el margen se guardaba en g: lo pasa a segundos a 2 g/s.
float antic_desde_gramos(float margen_g);

// Lo anterior, en gramos fijos (se conserva para las pruebas y la conversión).
float aprende_margen(float margen, float final_g, float objetivo_g);

// Segundos hasta el corte: el peso previsto (a `caudal` g/s) llega a objetivo - margen.
// 0 si ya se ha alcanzado; -1 si no se puede prever (caudal < 0,05 g/s).
float segundos_hasta_stop(float peso, float caudal, float objetivo, float margen);

}  // namespace espresso
