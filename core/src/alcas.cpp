#include "alvs/documento/alcas.hpp"

#include <algorithm>
#include <cmath>

#include "alvs/documento/operacoes.hpp"

namespace alvs::doc {
namespace {
using geo::Vec2;
Vec2 noCirculo(Vec2 c, double r, double graus) { return c + Vec2{std::cos(geo::rad(graus)), std::sin(geo::rad(graus))} * r; }
double varredura(const Arco& a) {
  double v = std::fmod(a.anguloFinal - a.anguloInicial, 360.0);
  return v <= 0 ? v + 360 : v;
}
}  // namespace

std::vector<Vec2> alcas(const Geometria& g) {
  if (const auto* p = std::get_if<Ponto>(&g)) return {p->p};
  if (const auto* t = std::get_if<Texto>(&g)) return {t->p};
  if (const auto* l = std::get_if<Linha>(&g)) return {l->a, l->b, (l->a + l->b) * 0.5};
  if (const auto* pl = std::get_if<Polilinha>(&g)) return pl->v;
  if (const auto* c = std::get_if<Circulo>(&g))
    return {c->c, c->c + Vec2{c->r, 0}, c->c + Vec2{0, c->r}, c->c - Vec2{c->r, 0}, c->c - Vec2{0, c->r}};
  if (const auto* a = std::get_if<Arco>(&g))
    return {noCirculo(a->c, a->r, a->anguloInicial), noCirculo(a->c, a->r, a->anguloInicial + varredura(*a) / 2),
            noCirculo(a->c, a->r, a->anguloFinal), a->c};
  return {};
}

std::optional<Geometria> moverAlca(const Geometria& g, size_t i, Vec2 q) {
  const auto pts = alcas(g);
  if (i >= pts.size()) return std::nullopt;
  if (std::holds_alternative<Ponto>(g) || std::holds_alternative<Texto>(g)) return transformar(g, Afim::translacao(q - pts[0]));
  if (const auto* l = std::get_if<Linha>(&g)) {
    if (i == 2) return transformar(g, Afim::translacao(q - pts[2]));
    Linha n = *l;
    (i == 0 ? n.a : n.b) = q;
    if (geo::quase(n.a, n.b)) return std::nullopt;
    return n;
  }
  if (const auto* pl = std::get_if<Polilinha>(&g)) {
    Polilinha n = *pl;
    n.v[i] = q;
    // Vértices vizinhos iguais deixariam um trecho de comprimento zero.
    const size_t k = n.v.size();
    if (k >= 2) {
      const bool temAnt = i > 0 || n.fechada, temProx = i + 1 < k || n.fechada;
      if (temAnt && geo::quase(n.v[(i + k - 1) % k], q)) return std::nullopt;
      if (temProx && geo::quase(n.v[(i + 1) % k], q)) return std::nullopt;
    }
    return n;
  }
  if (const auto* c = std::get_if<Circulo>(&g)) {
    if (i == 0) return Circulo{q, c->r};
    const double r = geo::distancia(c->c, q);
    if (!(r > 1e-12)) return std::nullopt;
    return Circulo{c->c, r};
  }
  if (std::holds_alternative<Arco>(g)) {
    if (i == 3) return transformar(g, Afim::translacao(q - pts[3]));
    // Arco pelos três pontos (início, meio, fim) com um deles no lugar novo.
    Vec2 p0 = pts[0], pm = pts[1], p1 = pts[2];
    (i == 0 ? p0 : i == 1 ? pm : p1) = q;
    const auto circ = geo::circuloPor3Pontos(p0, pm, p1);
    if (!circ) return std::nullopt;
    const double a0 = geo::graus(std::atan2(p0.y - circ->c.y, p0.x - circ->c.x));
    const double a1 = geo::graus(std::atan2(p1.y - circ->c.y, p1.x - circ->c.x));
    // O arco guardado é anti-horário: de p0 a p1 se o trio p0 → meio → p1 gira no sentido anti-horário,
    // senão de p1 a p0. Assim ele sempre passa pelo ponto do meio.
    const bool antiHorario = geo::vetorial(pm - p0, p1 - p0) > 0;
    return antiHorario ? Arco{circ->c, circ->r, a0, a1} : Arco{circ->c, circ->r, a1, a0};
  }
  return std::nullopt;
}

std::optional<Geometria> esticarNaJanela(const Geometria& g, const geo::Caixa& j, Vec2 delta) {
  auto dentro = [&](Vec2 p) { return p.x >= j.min.x && p.x <= j.max.x && p.y >= j.min.y && p.y <= j.max.y; };
  if (geo::quase(delta, Vec2{0, 0})) return std::nullopt;
  if (dentroDaJanela(g, j)) return transformar(g, Afim::translacao(delta));
  if (std::holds_alternative<Ponto>(g) || std::holds_alternative<Texto>(g) || std::holds_alternative<Circulo>(g)) {
    if (!dentro(alcas(g)[0])) return std::nullopt;
    return transformar(g, Afim::translacao(delta));
  }
  if (const auto* l = std::get_if<Linha>(&g)) {
    Linha n = *l;
    bool mudou = false;
    if (dentro(n.a)) { n.a = n.a + delta; mudou = true; }
    if (dentro(n.b)) { n.b = n.b + delta; mudou = true; }
    if (!mudou || geo::quase(n.a, n.b)) return std::nullopt;
    return n;
  }
  if (const auto* pl = std::get_if<Polilinha>(&g)) {
    Polilinha n = *pl;
    bool mudou = false;
    for (auto& v : n.v)
      if (dentro(v)) { v = v + delta; mudou = true; }
    if (!mudou) return std::nullopt;
    // Vértices vizinhos que ficaram iguais deixariam um trecho de comprimento zero.
    const size_t k = n.v.size();
    for (size_t i = 0; i + 1 < k + (n.fechada ? 1 : 0); ++i)
      if (geo::quase(n.v[i], n.v[(i + 1) % k])) return std::nullopt;
    return n;
  }
  if (std::holds_alternative<Arco>(g)) {
    // Pontas dentro da janela andam; o ponto do meio fica (o arco é refeito pelos três pontos).
    const auto pts = alcas(g);
    const bool ini = dentro(pts[0]), fim = dentro(pts[2]);
    if (!ini && !fim) return std::nullopt;
    if (ini && fim) return transformar(g, Afim::translacao(delta));
    return moverAlca(g, ini ? 0 : 2, (ini ? pts[0] : pts[2]) + delta);
  }
  return std::nullopt;
}

std::optional<Polilinha> incluirVertice(const Polilinha& pl, Vec2 p) {
  const size_t k = pl.v.size();
  const size_t trechos = pl.fechada ? k : (k ? k - 1 : 0);
  if (trechos == 0) return std::nullopt;
  size_t melhor = 0;
  double dMelhor = 1e300;
  Vec2 pe;
  for (size_t i = 0; i < trechos; ++i) {
    const Vec2 a = pl.v[i], b = pl.v[(i + 1) % k];
    const double b2 = i < pl.bulge.size() ? pl.bulge[i] : 0;
    double d;
    Vec2 q;
    if (b2 != 0) {
      // Trecho curvo: distância pelo arco (só o trecho), só para saber se é ele o mais perto.
      d = distancia(p, Polilinha{{a, b}, {b2, 0}, false, 0});
      q = p;
    } else {
      const Vec2 ab = b - a;
      const double l2 = geo::escalar(ab, ab);
      const double u = l2 > 0 ? std::clamp(geo::escalar(p - a, ab) / l2, 0.0, 1.0) : 0;
      q = a + ab * u;
      d = geo::distancia(p, q);
    }
    if (d < dMelhor) { dMelhor = d; melhor = i; pe = q; }
  }
  if (melhor < pl.bulge.size() && pl.bulge[melhor] != 0) return std::nullopt;
  const Vec2 a = pl.v[melhor], b = pl.v[(melhor + 1) % k];
  const double tol = 1e-9 * std::max(1.0, geo::distancia(a, b));
  if (geo::quase(pe, a, tol) || geo::quase(pe, b, tol)) return std::nullopt;
  Polilinha n = pl;
  if (n.bulge.size() != k) n.bulge.assign(k, 0.0);
  n.v.insert(n.v.begin() + long(melhor + 1), pe);
  n.bulge.insert(n.bulge.begin() + long(melhor + 1), 0.0);
  return n;
}

std::optional<Polilinha> tirarVertice(const Polilinha& pl, size_t i) {
  const size_t k = pl.v.size();
  if (i >= k || k <= (pl.fechada ? 3u : 2u)) return std::nullopt;
  Polilinha n = pl;
  if (n.bulge.size() != k) n.bulge.assign(k, 0.0);
  // O trecho que chegava ao vértice (i - 1 → i) passa a ir até o vizinho seguinte: fica reto.
  if (i > 0) n.bulge[i - 1] = 0;
  else if (pl.fechada) n.bulge[k - 1] = 0;
  n.v.erase(n.v.begin() + long(i));
  n.bulge.erase(n.bulge.begin() + long(i));
  if (!n.fechada) n.bulge.back() = 0;  // a última ponta da aberta não tem trecho
  return n;
}

}  // namespace alvs::doc
