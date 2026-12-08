#include "alvs/documento/edificacao.hpp"

#include <cmath>

namespace alvs::doc {

namespace {
// Um lado da parede: o eixo deslocado de `d` para a esquerda (d negativo = direita), com meia-esquadria.
std::vector<geo::Vec2> lado(const std::vector<geo::Vec2>& p, bool fechado, double d) {
  const size_t n = p.size();
  std::vector<geo::Vec2> r;
  r.reserve(n);
  auto normal = [&](size_t i, size_t j) { return geo::perpendicular(geo::unitario(p[j] - p[i])); };
  for (size_t i = 0; i < n; ++i) {
    const bool temAntes = fechado || i > 0, temDepois = fechado || i + 1 < n;
    const geo::Vec2 n1 = temAntes ? normal((i + n - 1) % n, i) : normal(i, i + 1);
    const geo::Vec2 n2 = temDepois ? normal(i, (i + 1) % n) : n1;
    geo::Vec2 m = geo::unitario(n1 + n2);
    double c = geo::escalar(m, n1);
    if (c < 0.2) {  // volta quase completa: sem meia-esquadria longa demais
      m = n1;
      c = 1;
    }
    r.push_back(p[i] + m * (d / c));
  }
  return r;
}
}  // namespace

std::vector<std::vector<geo::Vec2>> contornoDeParede(const std::vector<geo::Vec2>& eixo, bool fechado, double espessura) {
  std::vector<geo::Vec2> p;
  for (const auto& q : eixo)
    if (p.empty() || geo::distancia(p.back(), q) > 1e-9) p.push_back(q);
  if (fechado && p.size() > 2 && geo::distancia(p.front(), p.back()) <= 1e-9) p.pop_back();
  if (p.size() < 2 || !(espessura > 0) || (fechado && p.size() < 3)) return {};
  const double h = espessura / 2;
  auto esq = lado(p, fechado, h), dir = lado(p, fechado, -h);
  if (fechado) return {esq, dir};
  std::vector<geo::Vec2> contorno = esq;
  contorno.insert(contorno.end(), dir.rbegin(), dir.rend());
  return {contorno};
}

}  // namespace alvs::doc
