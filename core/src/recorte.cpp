#include "alvs/geometria/recorte.hpp"

#include <algorithm>
#include <cmath>

#include "alvs/geometria/poligono.hpp"
#include "clipper.hpp"

namespace alvs::geo {

namespace {

namespace CL = ClipperLib;
constexpr double ESCALA = 1e4;  // 0,1 mm

/// Origem local: o canto inferior esquerdo de tudo o que entra na operação.
Vec2 origemDe(std::initializer_list<const Aneis*> conjuntos) {
  Vec2 o{1e300, 1e300};
  for (const auto* c : conjuntos)
    for (const auto& anel : *c)
      for (const auto& p : anel) o = {std::min(o.x, p.x), std::min(o.y, p.y)};
  return o.x > 1e299 ? Vec2{0, 0} : o;
}

CL::Paths paraClipper(const Aneis& a, Vec2 o) {
  CL::Paths r;
  for (const auto& anel : a) {
    CL::Path p;
    for (const auto& v : anel)
      p.push_back({CL::cInt(std::llround((v.x - o.x) * ESCALA)), CL::cInt(std::llround((v.y - o.y) * ESCALA))});
    if (!p.empty()) r.push_back(std::move(p));
  }
  return r;
}

Aneis deClipper(const CL::Paths& ps, Vec2 o) {
  Aneis r;
  for (const auto& p : ps) {
    if (p.size() < 3) continue;
    std::vector<Vec2> anel;
    anel.reserve(p.size());
    for (const auto& q : p) anel.push_back({double(q.X) / ESCALA + o.x, double(q.Y) / ESCALA + o.y});
    r.push_back(std::move(anel));
  }
  return r;
}

Aneis operar(CL::ClipType tipo, const Aneis& a, const Aneis& b) {
  const Vec2 o = origemDe({&a, &b});
  CL::Clipper c;
  c.AddPaths(paraClipper(a, o), CL::ptSubject, true);
  c.AddPaths(paraClipper(b, o), CL::ptClip, true);
  CL::Paths saida;
  c.Execute(tipo, saida, CL::pftEvenOdd, CL::pftEvenOdd);
  return deClipper(saida, o);
}

}  // namespace

Aneis intersecao(const Aneis& a, const Aneis& b) { return operar(CL::ctIntersection, a, b); }
Aneis uniao(const Aneis& a, const Aneis& b) { return operar(CL::ctUnion, a, b); }
Aneis diferenca(const Aneis& a, const Aneis& b) { return operar(CL::ctDifference, a, b); }

Aneis faixaEmVolta(const Aneis& linhas, double d, bool fechados, double erro) {
  if (!(d > 0)) return {};
  const Vec2 o = origemDe({&linhas});
  CL::ClipperOffset off;
  off.ArcTolerance = std::max(erro, 1e-4) * ESCALA;
  for (const auto& p : paraClipper(linhas, o)) {
    // Um ponto só (nascente, poço) vira círculo: o Clipper trata o caminho de um vértice como ponto.
    const CL::EndType fim = p.size() == 1 ? CL::etOpenRound : (fechados ? CL::etClosedPolygon : CL::etOpenRound);
    off.AddPath(p, CL::jtRound, fim);
  }
  CL::Paths saida;
  off.Execute(saida, d * ESCALA);
  // União com ela mesma para normalizar o sentido (externos anti-horários, buracos horários).
  CL::Clipper c;
  c.AddPaths(saida, CL::ptSubject, true);
  CL::Paths limpa;
  c.Execute(CL::ctUnion, limpa, CL::pftNonZero, CL::pftNonZero);
  return deClipper(limpa, o);
}

Aneis afastar(const Aneis& poligonos, double d) {
  if (poligonos.empty() || d == 0) return poligonos;
  const Vec2 o = origemDe({&poligonos});
  CL::ClipperOffset off(4.0);
  off.AddPaths(paraClipper(poligonos, o), CL::jtMiter, CL::etClosedPolygon);
  CL::Paths saida;
  off.Execute(saida, d * ESCALA);
  CL::CleanPolygons(saida);
  return deClipper(saida, o);
}

Aneis regiaoFechadaEm(const Aneis& linhas, Vec2 p, double folga) {
  // As linhas viram uma faixa fina; os buracos dessa faixa são as regiões fechadas. O buraco que contém o
  // ponto, afastado de volta pela folga, é o contorno; as faixas dentro dele, encolhidas, são as ilhas.
  if (!(folga > 0)) return {};
  const Aneis faixa = faixaEmVolta(linhas, folga, false, folga / 4);
  int escolhido = -1;
  double menor = 1e300;
  for (size_t i = 0; i < faixa.size(); ++i) {
    const double a = areaAssinada(faixa[i]);
    if (a < 0 && -a < menor && dentro(faixa[i], p)) { menor = -a; escolhido = int(i); }
  }
  if (escolhido < 0) return {};
  auto furo = faixa[size_t(escolhido)];
  std::reverse(furo.begin(), furo.end());
  Aneis externo = afastar({furo}, folga);
  if (externo.empty()) return {};
  // Fica o maior pedaço (o afastamento não deve partir o anel, mas por segurança).
  std::sort(externo.begin(), externo.end(), [](const auto& a, const auto& b) { return std::abs(areaAssinada(a)) > std::abs(areaAssinada(b)); });
  Aneis r{externo[0]};
  for (size_t i = 0; i < faixa.size(); ++i) {
    if (int(i) == escolhido || areaAssinada(faixa[i]) <= 0 || !dentro(furo, faixa[i][0])) continue;
    for (auto& ilha : afastar({faixa[i]}, -folga)) {
      if (areaAssinada(ilha) > 0) std::reverse(ilha.begin(), ilha.end());
      r.push_back(std::move(ilha));
    }
  }
  // Vértices de volta nas coordenadas exatas das linhas (a faixa passa por inteiros de 0,1 mm).
  const double raio2 = 9 * folga * folga;
  for (auto& anel : r)
    for (auto& v : anel) {
      double melhor = raio2;
      for (const auto& l : linhas)
        for (const auto& q : l) {
          const double dx = q.x - v.x, dy = q.y - v.y, d2 = dx * dx + dy * dy;
          if (d2 < melhor) { melhor = d2; v = q; }
        }
    }
  // Vértices repetidos depois do ajuste.
  for (auto& anel : r) {
    std::vector<Vec2> limpo;
    for (const auto& v : anel)
      if (limpo.empty() || std::abs(v.x - limpo.back().x) + std::abs(v.y - limpo.back().y) > 1e-12) limpo.push_back(v);
    while (limpo.size() > 1 && std::abs(limpo.front().x - limpo.back().x) + std::abs(limpo.front().y - limpo.back().y) <= 1e-12) limpo.pop_back();
    anel = std::move(limpo);
  }
  r.erase(std::remove_if(r.begin(), r.end(), [](const auto& a) { return a.size() < 3; }), r.end());
  return r;
}

namespace {
/// Área da parte do polígono com escalar(p - o, n) >= t (Sutherland-Hodgman contra um semiplano: a área sai
/// certa mesmo em polígono côncavo, que pode ganhar arestas de ida e volta sem área).
double areaNoSemiplano(const std::vector<Vec2>& v, Vec2 o, Vec2 n, double t) {
  std::vector<Vec2> r;
  const size_t m = v.size();
  for (size_t i = 0; i < m; ++i) {
    const Vec2 p = v[i], q = v[(i + 1) % m];
    const double dp = escalar(p - o, n) - t, dq = escalar(q - o, n) - t;
    if (dp >= 0) r.push_back(p);
    if ((dp >= 0) != (dq >= 0)) r.push_back(p + (q - p) * (dp / (dp - dq)));
  }
  return r.size() < 3 ? 0.0 : std::abs(areaAssinada(r));
}
}  // namespace

std::pair<Aneis, Aneis> dividirPorArea(const std::vector<Vec2>& poligono, Vec2 a, Vec2 b, Vec2 lado, double area,
                                       double* deslocamento) {
  if (poligono.size() < 3 || norma(b - a) <= 0) return {};
  const double total = std::abs(areaAssinada(poligono));
  if (!(area > 0) || area >= total) return {};
  Vec2 n = perpendicular(unitario(b - a));
  if (escalar(lado - a, n) < 0) n = n * -1.0;  // n aponta para o lado que fica com a área
  double lo = 1e300, hi = -1e300;
  for (const auto& p : poligono) {
    const double d = escalar(p - a, n);
    lo = std::min(lo, d);
    hi = std::max(hi, d);
  }
  // A área do lado de n cai de `total` (t = lo) a 0 (t = hi): bisseção.
  for (int i = 0; i < 200 && hi - lo > 1e-9; ++i) {
    const double t = 0.5 * (lo + hi);
    if (areaNoSemiplano(poligono, a, n, t) > area) lo = t;
    else hi = t;
  }
  const double t = 0.5 * (lo + hi);
  if (deslocamento) *deslocamento = t;
  // Recorte de verdade com o Clipper: retângulo grande de cada lado da reta de corte.
  Caixa cx;
  for (const auto& p : poligono) cx.incluir(p);
  const double R = 4 * (cx.largura() + cx.altura()) + 1;
  const Vec2 u = perpendicular(n) * -1.0, base = a + n * t;
  const std::vector<Vec2> lado1{base - u * R, base + u * R, base + u * R + n * R, base - u * R + n * R};
  const std::vector<Vec2> lado2{base - u * R, base - u * R - n * R, base + u * R - n * R, base + u * R};
  return {intersecao({poligono}, {lado1}), intersecao({poligono}, {lado2})};
}

double areaAneis(const Aneis& a) {
  double s = 0;
  for (const auto& anel : a) s += areaAssinada(anel);
  return s;
}

}  // namespace alvs::geo
