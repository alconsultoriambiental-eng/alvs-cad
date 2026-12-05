#include "alvs/documento/cotas.hpp"

#include <cmath>
#include <cstdio>

namespace alvs::doc {

using geo::Vec2;

std::string valorCota(double v, int casas) {
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.*f", std::max(0, casas), std::abs(v));
  std::string s(buf);
  for (auto& c : s)
    if (c == '.') c = ',';
  return s;
}

std::vector<Geometria> cota(Vec2 p1, Vec2 p2, Vec2 pos, Vec2 u, const EstiloCota& e) {
  std::vector<Geometria> out;
  auto linha = [&](Vec2 a, Vec2 b) { out.emplace_back(std::in_place_type<Linha>, Linha{a, b, 0, 0}); };
  u = geo::unitario(u);
  if (geo::norma(u) == 0) return out;
  const Vec2 n = geo::perpendicular(u);
  const double k = e.mm();
  // Pés da linha de cota: cada origem projetada, na direção n, até a reta da posição.
  const Vec2 d1 = p1 + n * geo::escalar(pos - p1, n);
  const Vec2 d2 = p2 + n * geo::escalar(pos - p2, n);
  const double valor = std::abs(geo::escalar(p2 - p1, u));
  if (valor < 1e-12) return out;

  // Linhas de chamada: começam a "afastamento" do objeto e passam "alem" da linha de cota.
  for (auto [p, d] : {std::pair{p1, d1}, std::pair{p2, d2}}) {
    const double comp = geo::distancia(p, d);
    if (comp < 1e-12) continue;
    const Vec2 dir = (d - p) / comp;
    if (comp > e.afastamento * k) linha(p + dir * (e.afastamento * k), d + dir * (e.alem * k));
  }
  linha(d1, d2);
  // Traços oblíquos a 45° nas pontas da linha de cota.
  const Vec2 t = geo::unitario(u + n) * (e.marca * k / 2);
  for (const Vec2& d : {d1, d2}) linha(d - t, d + t);

  // Texto: acima da linha de cota, centrado, legível de baixo ou da direita (ângulo entre -90° e 90°).
  Vec2 dirTexto = geo::unitario(d2 - d1);
  if (dirTexto.x < -1e-12 || (std::abs(dirTexto.x) <= 1e-12 && dirTexto.y < 0)) dirTexto = dirTexto * -1.0;
  const Vec2 cima = geo::perpendicular(dirTexto);
  const std::string s = valorCota(valor, e.casas);
  const double h = e.alturaTexto * k;
  const double largura = 0.55 * h * double(s.size());  // estimativa da largura dos algarismos
  const Vec2 meio = (d1 + d2) * 0.5;
  Texto tx;
  tx.p = meio - dirTexto * (largura / 2) + cima * (0.5 * h);
  tx.altura = h;
  tx.rotacao = geo::graus(std::atan2(dirTexto.y, dirTexto.x));
  tx.conteudo = s;
  out.emplace_back(std::in_place_type<Texto>, std::move(tx));
  return out;
}

std::vector<Geometria> cotaAlinhada(Vec2 p1, Vec2 p2, Vec2 pos, const EstiloCota& e) { return cota(p1, p2, pos, p2 - p1, e); }

std::vector<Geometria> cotaLinear(Vec2 p1, Vec2 p2, Vec2 pos, const EstiloCota& e) {
  const double x0 = std::min(p1.x, p2.x), x1 = std::max(p1.x, p2.x);
  const double y0 = std::min(p1.y, p2.y), y1 = std::max(p1.y, p2.y);
  const bool foraEmY = pos.y < y0 || pos.y > y1, foraEmX = pos.x < x0 || pos.x > x1;
  bool horizontal;
  if (foraEmY && !foraEmX) horizontal = true;
  else if (foraEmX && !foraEmY) horizontal = false;
  else horizontal = (x1 - x0) >= (y1 - y0);
  return cota(p1, p2, pos, horizontal ? Vec2{1, 0} : Vec2{0, 1}, e);
}

}  // namespace alvs::doc
