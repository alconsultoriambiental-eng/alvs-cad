#pragma once
// Polígonos e medidas: área (fórmula de Gauss), perímetro, centroide, ponto interno,
// azimute e formatação em graus, minutos e segundos. Portado de geo.js do ALVS Infra 0.3.

#include <string>
#include <vector>

#include "alvs/geometria/analitica.hpp"

namespace alvs::geo {

/// Área com sinal (positiva no sentido anti-horário), calculada a partir de uma origem local
/// para não perder precisão com coordenadas UTM grandes.
double areaAssinada(const std::vector<Vec2>& v);
inline double area(const std::vector<Vec2>& v) { return std::abs(areaAssinada(v)); }
double perimetro(const std::vector<Vec2>& v, bool fechado = true);
/// Centroide da área; para polígono degenerado, a média dos vértices.
Vec2 centroide(const std::vector<Vec2>& v);
/// Ponto dentro do polígono (regra par-ímpar).
bool dentro(const std::vector<Vec2>& v, Vec2 p);
/// Pares de lados que se cruzam (lados vizinhos não contam). Índices dos lados (i, j).
std::vector<std::pair<int, int>> autoIntersecoes(const std::vector<Vec2>& v);

/// Douglas-Peucker: tira os vértices que se afastam menos de `tolerancia` da linha simplificada.
/// Fechado: o primeiro vértice não se repete no fim; o resultado fica com pelo menos 3 vértices.
std::vector<Vec2> simplificar(const std::vector<Vec2>& v, double tolerancia, bool fechado);

/// Azimute de a para b, em graus, horário a partir do norte (eixo y), em [0, 360).
double azimute(Vec2 a, Vec2 b);

struct Rumo {
  double angulo;          ///< 0 a 90°
  std::string quadrante;  ///< "NE", "SE", "SO" ou "NO"
};
Rumo rumoDe(double azimuteGraus);

/// Graus decimais → texto em graus, minutos e segundos: 94°16'17" (ou com casas nos segundos).
std::string gms(double graus, int casas = 0);

struct Caixa {
  Vec2 min{1e300, 1e300}, max{-1e300, -1e300};
  bool vazia() const { return min.x > max.x; }
  void incluir(Vec2 p) {
    if (p.x < min.x) min.x = p.x;
    if (p.y < min.y) min.y = p.y;
    if (p.x > max.x) max.x = p.x;
    if (p.y > max.y) max.y = p.y;
  }
  void incluir(const Caixa& c) {
    if (!c.vazia()) { incluir(c.min); incluir(c.max); }
  }
  bool cruza(const Caixa& o) const { return !(o.min.x > max.x || o.max.x < min.x || o.min.y > max.y || o.max.y < min.y); }
  Vec2 centro() const { return (min + max) * 0.5; }
  double largura() const { return max.x - min.x; }
  double altura() const { return max.y - min.y; }
};

}  // namespace alvs::geo
