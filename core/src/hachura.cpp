#include "alvs/documento/hachura.hpp"

#include <algorithm>
#include <cmath>

#include "alvs/documento/operacoes.hpp"
#include "alvs/geometria/poligono.hpp"

namespace alvs::doc {

using geo::Vec2;

bool contornoFechado(const Geometria& g) {
  if (const auto* c = std::get_if<Circulo>(&g)) return c->r > 0;
  if (const auto* p = std::get_if<Polilinha>(&g)) return p->fechada && p->v.size() >= 2;
  return false;
}

/// Contorno como polígono: trechos curvos viram cordas curtas (erro ≤ 2,4 milionésimos do raio, invisível na hachura).
std::vector<Vec2> poligonoDe(const Geometria& g) {
  constexpr double PASSO = geo::PI / 720;  // 0,25°
  std::vector<Vec2> out;
  auto curva = [&](Vec2 c, double r, double a0, double varia) {
    const int n = std::max(1, int(std::ceil(std::abs(varia) / PASSO)));
    for (int i = 0; i < n; ++i) {
      const double t = a0 + varia * double(i) / n;
      out.push_back(c + Vec2{std::cos(t), std::sin(t)} * r);
    }
  };
  if (const auto* c = std::get_if<Circulo>(&g)) {
    curva(c->c, c->r, 0, 2 * geo::PI);
  } else if (const auto* p = std::get_if<Polilinha>(&g)) {
    const size_t n = p->v.size();
    for (size_t i = 0; i < n; ++i) {
      const Vec2 a = p->v[i], b = p->v[(i + 1) % n];
      const double bulge = i < p->bulge.size() ? p->bulge[i] : 0.0;
      if (bulge == 0 || geo::quase(a, b)) {
        out.push_back(a);
      } else {
        const auto t = trechoCurvo(a, b, bulge);
        curva(t.c, t.r, t.a0, t.varia);
      }
    }
  }
  return out;
}

double areaDe(const Geometria& g) {
  if (const auto* c = std::get_if<Circulo>(&g)) return geo::PI * c->r * c->r;
  const auto* p = std::get_if<Polilinha>(&g);
  if (!p || !p->fechada || p->v.size() < 2) return 0;
  double a = geo::areaAssinada(p->v);
  const size_t n = p->v.size();
  for (size_t i = 0; i < n && i < p->bulge.size(); ++i) {
    const double b = p->bulge[i];
    if (b == 0 || geo::quase(p->v[i], p->v[(i + 1) % n])) continue;
    // Segmento circular entre a corda e o arco: r²/2·(θ − sen θ), com o sinal do bulge.
    const double th = 4 * std::atan(std::abs(b)), r = trechoCurvo(p->v[i], p->v[(i + 1) % n], b).r;
    a += (b > 0 ? 1 : -1) * r * r / 2 * (th - std::sin(th));
  }
  return std::abs(a);
}

namespace {

void familia(const std::vector<std::vector<Vec2>>& polis, const geo::Caixa& cx, double anguloGraus, double passo, size_t limite,
             std::vector<Linha>& out, bool& estourou) {
  const double t = geo::rad(anguloGraus);
  const Vec2 u{std::cos(t), std::sin(t)};
  const Vec2 n = geo::perpendicular(u);
  const Vec2 cantos[4] = {cx.min, {cx.max.x, cx.min.y}, cx.max, {cx.min.x, cx.max.y}};
  double n0 = 1e300, n1 = -1e300;
  for (const Vec2& c : cantos) {
    n0 = std::min(n0, geo::escalar(c, n));
    n1 = std::max(n1, geo::escalar(c, n));
  }
  // As linhas passam por múltiplos inteiros do passo, e a hachura de contornos vizinhos fica alinhada.
  const long k0 = long(std::ceil(n0 / passo)), k1 = long(std::floor(n1 / passo));
  if (k1 - k0 > long(limite)) { estourou = true; return; }
  // Coordenadas de cada vértice nas direções n (altura) e u (ao longo da linha), calculadas uma vez.
  std::vector<std::vector<std::pair<double, double>>> nu;
  for (const auto& p : polis) {
    auto& v = nu.emplace_back();
    for (const Vec2& q : p) v.push_back({geo::escalar(q, n), geo::escalar(q, u)});
  }
  std::vector<double> ts;
  for (long k = k0; k <= k1; ++k) {
    const double d = double(k) * passo;
    ts.clear();
    // Regra semiaberta: um lado conta se um vértice está acima da linha (> d) e o outro não.
    // Assim um vértice sobre a linha nunca é contado duas vezes, e a paridade fecha sempre.
    for (const auto& v : nu) {
      const size_t m = v.size();
      for (size_t i = 0; i < m; ++i) {
        const auto [ha, ua] = v[i];
        const auto [hb, ub] = v[(i + 1) % m];
        if ((ha > d) == (hb > d)) continue;
        ts.push_back(ua + (ub - ua) * (d - ha) / (hb - ha));
      }
    }
    std::sort(ts.begin(), ts.end());
    for (size_t i = 0; i + 1 < ts.size(); i += 2) {
      if (ts[i + 1] - ts[i] <= passo * 1e-9) continue;
      out.push_back(Linha{n * d + u * ts[i], n * d + u * ts[i + 1], 0, 0});
      if (out.size() > limite) { estourou = true; return; }
    }
  }
}

}  // namespace

std::vector<Linha> hachurar(const std::vector<Geometria>& contornos, const EstiloHachura& e, size_t limite) {
  std::vector<Linha> out;
  if (!(e.espacamento > 0) || !std::isfinite(e.espacamento) || !std::isfinite(e.angulo)) return out;
  std::vector<std::vector<Vec2>> cs;
  geo::Caixa cx;
  for (const auto& g : contornos)
    if (contornoFechado(g)) {
      cs.push_back(poligonoDe(g));
      cx.incluir(caixa(g));
    }
  if (cs.empty()) return out;
  bool estourou = false;
  familia(cs, cx, e.angulo, e.espacamento, limite, out, estourou);
  if (e.cruzada && !estourou) familia(cs, cx, e.angulo + 90, e.espacamento, limite, out, estourou);
  if (estourou) out.clear();
  return out;
}

}  // namespace alvs::doc
