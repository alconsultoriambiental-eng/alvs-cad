#include "alvs/geometria/analitica.hpp"

#include <algorithm>

namespace alvs::geo {

Vec2 projetar(Vec2 p, const Reta& r) {
  const double dd = escalar(r.d, r.d);
  if (dd <= 0) return r.p;
  return r.p + r.d * (escalar(p - r.p, r.d) / dd);
}

double distancia(Vec2 p, const Reta& r) {
  const double n = norma(r.d);
  return n > 0 ? std::abs(vetorial(r.d, p - r.p)) / n : distancia(p, r.p);
}

double distancia(Vec2 p, const Segmento& s) {
  const Vec2 d = s.b - s.a;
  const double dd = escalar(d, d);
  if (dd <= 0) return distancia(p, s.a);
  const double t = std::clamp(escalar(p - s.a, d) / dd, 0.0, 1.0);
  return distancia(p, s.a + d * t);
}

int lado(Vec2 p, const Reta& r, double tol) {
  const double n = norma(r.d);
  if (n <= 0) return 0;
  const double v = vetorial(r.d, p - r.p) / n;
  return v > tol ? 1 : (v < -tol ? -1 : 0);
}

std::optional<Vec2> intersecao(const Reta& r1, const Reta& r2) {
  const double den = vetorial(r1.d, r2.d);
  const double escala = norma(r1.d) * norma(r2.d);
  if (escala <= 0 || std::abs(den) <= 1e-12 * escala) return std::nullopt;
  const double t = vetorial(r2.p - r1.p, r2.d) / den;
  return r1.p + r1.d * t;
}

std::optional<Vec2> intersecao(const Segmento& s1, const Segmento& s2) {
  const Vec2 d1 = s1.b - s1.a, d2 = s2.b - s2.a;
  const double den = vetorial(d1, d2);
  const double escala = norma(d1) * norma(d2);
  if (escala <= 0 || std::abs(den) <= 1e-12 * escala) return std::nullopt;
  const double t = vetorial(s2.a - s1.a, d2) / den;
  const double u = vetorial(s2.a - s1.a, d1) / den;
  const double tolT = EPS / std::max(norma(d1), EPS), tolU = EPS / std::max(norma(d2), EPS);
  if (t < -tolT || t > 1 + tolT || u < -tolU || u > 1 + tolU) return std::nullopt;
  return s1.a + d1 * t;
}

std::vector<Vec2> intersecao(const Reta& r, const Circulo& c) {
  const Vec2 pe = projetar(c.c, r);
  const double h = distancia(c.c, pe);
  if (h > c.r + EPS) return {};
  const Vec2 u = unitario(r.d);
  if (std::abs(h - c.r) <= EPS) return {pe};
  const double meia = std::sqrt(std::max(0.0, c.r * c.r - h * h));
  return {pe - u * meia, pe + u * meia};
}

std::vector<Vec2> intersecao(const Circulo& a, const Circulo& b) {
  const double d = distancia(a.c, b.c);
  if (d <= EPS) return {};
  if (d > a.r + b.r + EPS || d < std::abs(a.r - b.r) - EPS) return {};
  const double x = (d * d + a.r * a.r - b.r * b.r) / (2 * d);
  const double h2 = a.r * a.r - x * x;
  const Vec2 u = (b.c - a.c) / d;
  const Vec2 base = a.c + u * x;
  if (h2 <= EPS * EPS * 4 || std::abs(d - (a.r + b.r)) <= EPS || std::abs(d - std::abs(a.r - b.r)) <= EPS) return {base};
  const double h = std::sqrt(h2);
  const Vec2 n = perpendicular(u);
  return {base + n * h, base - n * h};
}

std::optional<Circulo> circuloPor3Pontos(Vec2 a, Vec2 b, Vec2 c) {
  const auto centro = intersecao(mediatriz(a, b), mediatriz(b, c));
  if (!centro) return std::nullopt;
  return Circulo{*centro, distancia(*centro, a)};
}

Reta mediatriz(Vec2 a, Vec2 b) { return {(a + b) * 0.5, perpendicular(b - a)}; }

Reta bissetriz(Vec2 a, Vec2 o, Vec2 b) {
  const Vec2 ua = unitario(a - o), ub = unitario(b - o);
  Vec2 d = ua + ub;
  if (norma(d) <= 1e-12) d = perpendicular(ua);  // ângulo raso: a bissetriz é a perpendicular
  return {o, unitario(d)};
}

std::vector<Vec2> tangentesPorPonto(Vec2 p, const Circulo& c) {
  const double d = distancia(p, c.c);
  if (d < c.r - EPS) return {};
  if (std::abs(d - c.r) <= EPS) return {p};
  // Os pontos de tangência estão na circunferência de diâmetro p–centro (ângulo reto no ponto de tangência).
  return intersecao(c, Circulo{(p + c.c) * 0.5, d / 2});
}

std::vector<Tangente> tangentesComuns(const Circulo& a, const Circulo& b, bool internas) {
  // Reta tangente n·x = k, com n unitário apontando do centro de A para a reta: n·ca + ra = k.
  // Em B: n·cb + rb' = k, com rb' = rb (externas, mesmo lado) ou −rb (internas, lados opostos).
  // Subtraindo: n·(cb − ca) = ra − rb', isto é, a componente de n ao longo do eixo dos centros é (ra − rb')/d.
  std::vector<Tangente> out;
  const Vec2 dc = b.c - a.c;
  const double d = norma(dc);
  if (d <= EPS) return out;
  const double rb = internas ? -b.r : b.r;
  const double cosT = (a.r - rb) / d;
  if (std::abs(cosT) > 1 + 1e-12) return out;
  const double c0 = std::clamp(cosT, -1.0, 1.0);
  const double s0 = std::sqrt(std::max(0.0, 1 - c0 * c0));
  const Vec2 u = dc / d, v = perpendicular(u);
  const int vezes = s0 <= 1e-12 ? 1 : 2;
  for (int i = 0; i < vezes; ++i) {
    const double s = i == 0 ? s0 : -s0;
    const Vec2 n = u * c0 + v * s;
    out.push_back({a.c + n * a.r, b.c + n * rb});
  }
  return out;
}

std::optional<Concordancia> concordar(Vec2 a1, Vec2 v, Vec2 b2, double raio) {
  if (!(raio > 0)) return std::nullopt;
  const Vec2 ua = unitario(a1 - v), ub = unitario(b2 - v);
  if (norma(ua) == 0 || norma(ub) == 0) return std::nullopt;
  const double cosAng = std::clamp(escalar(ua, ub), -1.0, 1.0);
  const double ang = std::acos(cosAng);  // ângulo entre os dois lados, no vértice
  if (ang <= 1e-9 || std::abs(PI - ang) <= 1e-9) return std::nullopt;
  const double dt = raio / std::tan(ang / 2);  // distância do vértice aos pontos de tangência
  if (dt > distancia(a1, v) + EPS || dt > distancia(b2, v) + EPS) return std::nullopt;
  const double dc = raio / std::sin(ang / 2);  // distância do vértice ao centro, sobre a bissetriz
  const Vec2 bis = unitario(ua + ub);
  return Concordancia{v + bis * dc, v + ua * dt, v + ub * dt, raio};
}

std::vector<Vec2> dividir(Vec2 a, Vec2 b, int n) {
  std::vector<Vec2> out;
  for (int i = 1; i < n; ++i) out.push_back(a + (b - a) * (double(i) / n));
  return out;
}

std::vector<Vec2> poligonoRegular(Vec2 centro, double r, int n, bool inscrito, double anguloInicial) {
  std::vector<Vec2> out;
  if (n < 3) return out;
  const double rv = inscrito ? r : r / std::cos(PI / n);
  for (int i = 0; i < n; ++i) {
    const double t = anguloInicial + 2 * PI * i / n;
    out.push_back(centro + Vec2{std::cos(t), std::sin(t)} * rv);
  }
  return out;
}

Vec2 Elipse::ponto(double t) const { return c + girar({a * std::cos(t), b * std::sin(t)}, rotacao); }

double Elipse::perimetro() const {
  const double h = ((a - b) * (a - b)) / ((a + b) * (a + b));
  return PI * (a + b) * (1 + 3 * h / (10 + std::sqrt(4 - 3 * h)));
}

Vec2 Parabola::vertice() const {
  const Vec2 pe = projetar(foco, diretriz);
  return (foco + pe) * 0.5;
}

double Parabola::p() const { return distancia(foco, diretriz) / 2; }

Vec2 Parabola::ponto(double u) const {
  // No sistema local: vértice na origem, eixo y apontando para o foco: y = u² / (4p).
  const Vec2 pe = projetar(foco, diretriz);
  const Vec2 eixo = unitario(foco - pe);
  const Vec2 lateral = unitario(diretriz.d);
  const double pp = p();
  return vertice() + lateral * u + eixo * (u * u / (4 * pp));
}

}  // namespace alvs::geo
