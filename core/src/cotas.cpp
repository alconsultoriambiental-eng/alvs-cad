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

std::vector<Geometria> cotaRaio(Vec2 c, double r, Vec2 pos, const EstiloCota& e, bool diametro) {
  std::vector<Geometria> out;
  if (!(r > 0)) return out;
  auto linha = [&](Vec2 a, Vec2 b) { out.emplace_back(std::in_place_type<Linha>, Linha{a, b, 0, 0}); };
  Vec2 dir = geo::unitario(pos - c);
  if (geo::norma(dir) == 0) dir = {1, 0};
  const Vec2 n = geo::perpendicular(dir);
  const double k = e.mm(), h = e.alturaTexto * k;
  const std::string s = (diametro ? "\xC3\x98 " : "R ") + valorCota(diametro ? 2 * r : r, e.casas);
  const double largura = 0.55 * h * double(s.size() - (diametro ? 1 : 0));  // Ø ocupa 2 bytes e 1 letra
  const Vec2 q = c + dir * r;  // onde a linha toca o círculo
  const bool fora = geo::distancia(pos, c) > r;
  // Linha: do centro (ou do lado oposto, no diâmetro) até o círculo; fora, segue até caber o valor.
  const Vec2 inicio = diametro ? c - dir * r : c;
  const Vec2 fim = fora ? q + dir * (largura + 2 * e.marca * k) : q;
  linha(inicio, fim);
  // Setas abertas apontando para o círculo (de dentro para fora quando o valor está dentro).
  auto seta = [&](Vec2 ponta, Vec2 para) {
    const Vec2 b = ponta - para * (1.5 * e.marca * k);
    linha(ponta, b + n * (0.5 * e.marca * k));
    linha(ponta, b - n * (0.5 * e.marca * k));
  };
  seta(q, fora ? dir * -1.0 : dir);
  if (diametro) seta(c - dir * r, fora ? dir : dir * -1.0);
  // Valor acima da linha, legível de baixo ou da direita.
  Vec2 dirTexto = dir;
  if (dirTexto.x < -1e-12 || (std::abs(dirTexto.x) <= 1e-12 && dirTexto.y < 0)) dirTexto = dirTexto * -1.0;
  const Vec2 cima = geo::perpendicular(dirTexto);
  const Vec2 meio = fora ? q + dir * (e.marca * k + largura / 2) : (diametro ? c : (c + q) * 0.5);
  Texto tx;
  tx.p = meio - dirTexto * (largura / 2) + cima * (0.5 * h);
  tx.altura = h;
  tx.rotacao = geo::graus(std::atan2(dirTexto.y, dirTexto.x));
  tx.conteudo = s;
  out.emplace_back(std::in_place_type<Texto>, std::move(tx));
  return out;
}

std::vector<Geometria> cotaAngular(Vec2 v, Vec2 a, Vec2 b, Vec2 pos, const EstiloCota& e) {
  std::vector<Geometria> out;
  const double r = geo::distancia(v, pos);
  if (geo::distancia(v, a) < 1e-12 || geo::distancia(v, b) < 1e-12 || r < 1e-12) return out;
  auto linha = [&](Vec2 p, Vec2 q) { out.emplace_back(std::in_place_type<Linha>, Linha{p, q, 0, 0}); };
  const double k = e.mm(), dois = 2 * geo::PI;
  auto ang = [&](Vec2 p) { double t = std::atan2(p.y - v.y, p.x - v.x); return t < 0 ? t + dois : t; };
  const double ta = ang(a), tb = ang(b), tp = ang(pos);
  // Varredura anti-horária de a até b; se a posição não está nela, o ângulo cotado é o de b até a.
  auto varre = [&](double de, double ate) { double d = ate - de; return d < 0 ? d + dois : d; };
  double t0 = ta, t1 = tb;
  if (varre(ta, tp) > varre(ta, tb)) std::swap(t0, t1);
  const double abertura = varre(t0, t1);
  if (abertura < 1e-12) return out;
  out.emplace_back(std::in_place_type<Arco>, Arco{v, r, geo::graus(t0), geo::graus(t0 + abertura)});
  // Linhas de chamada: do lado do objeto (com afastamento) até além do arco, quando o arco passa do lado.
  for (auto [t, p] : {std::pair{t0, t0 == ta ? a : b}, std::pair{t1, t1 == ta ? a : b}}) {
    const Vec2 u{std::cos(t), std::sin(t)};
    const double lado = geo::distancia(v, p);
    if (r > lado + e.afastamento * k) linha(v + u * (lado + e.afastamento * k), v + u * (r + e.alem * k));
  }
  // Setas abertas nas pontas do arco, apontando para fora (para os lados).
  auto seta = [&](double t, double sentido) {
    const Vec2 ponta = v + Vec2{std::cos(t), std::sin(t)} * r;
    const Vec2 tang = Vec2{-std::sin(t), std::cos(t)} * sentido;  // da ponta para dentro do arco
    const Vec2 nrm{std::cos(t), std::sin(t)};
    const Vec2 base = ponta + tang * (1.5 * e.marca * k);
    linha(ponta, base + nrm * (0.5 * e.marca * k));
    linha(ponta, base - nrm * (0.5 * e.marca * k));
  };
  seta(t0, 1);
  seta(t0 + abertura, -1);
  // Valor no meio do arco, por fora, tangente ao arco e legível.
  const double tm = t0 + abertura / 2;
  const Vec2 radial{std::cos(tm), std::sin(tm)};
  Vec2 dirTexto{-std::sin(tm), std::cos(tm)};
  if (dirTexto.x < -1e-12 || (std::abs(dirTexto.x) <= 1e-12 && dirTexto.y < 0)) dirTexto = dirTexto * -1.0;
  const std::string s = valorCota(geo::graus(abertura), e.casas) + "\xC2\xB0";
  const double h = e.alturaTexto * k;
  const double largura = 0.55 * h * double(s.size() - 1);  // ° ocupa 2 bytes e 1 letra
  const Vec2 cima = geo::perpendicular(dirTexto);
  const Vec2 meio = v + radial * r;
  Texto tx;
  tx.p = meio - dirTexto * (largura / 2) + cima * (geo::escalar(cima, radial) >= 0 ? 0.5 * h : -1.5 * h);
  tx.altura = h;
  tx.rotacao = geo::graus(std::atan2(dirTexto.y, dirTexto.x));
  tx.conteudo = s;
  out.emplace_back(std::in_place_type<Texto>, std::move(tx));
  return out;
}

}  // namespace alvs::doc
