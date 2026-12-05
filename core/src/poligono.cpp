#include "alvs/geometria/poligono.hpp"

#include <cmath>
#include <cstdio>

namespace alvs::geo {

double areaAssinada(const std::vector<Vec2>& v) {
  const size_t n = v.size();
  if (n < 3) return 0;
  const Vec2 o = v[0];
  double s = 0;
  for (size_t i = 0, j = n - 1; i < n; j = i++) {
    const Vec2 a = v[j] - o, b = v[i] - o;
    s += vetorial(a, b);
  }
  return s / 2;
}

double perimetro(const std::vector<Vec2>& v, bool fechado) {
  double p = 0;
  const size_t n = v.size();
  if (n < 2) return 0;
  for (size_t i = 0; i + 1 < n; ++i) p += distancia(v[i], v[i + 1]);
  if (fechado) p += distancia(v[n - 1], v[0]);
  return p;
}

Vec2 centroide(const std::vector<Vec2>& v) {
  if (v.empty()) return {};
  const double a = areaAssinada(v);
  if (std::abs(a) < 1e-12) {
    Vec2 s;
    for (auto p : v) s = s + p;
    return s / double(v.size());
  }
  const Vec2 o = v[0];
  double cx = 0, cy = 0;
  for (size_t i = 0, j = v.size() - 1; i < v.size(); j = i++) {
    const Vec2 p = v[j] - o, q = v[i] - o;
    const double f = vetorial(p, q);
    cx += (p.x + q.x) * f;
    cy += (p.y + q.y) * f;
  }
  return o + Vec2{cx, cy} / (6 * a);
}

bool dentro(const std::vector<Vec2>& v, Vec2 p) {
  bool in = false;
  for (size_t i = 0, j = v.size() - 1; i < v.size(); j = i++) {
    const Vec2 a = v[i], b = v[j];
    if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) in = !in;
  }
  return in;
}

std::vector<std::pair<int, int>> autoIntersecoes(const std::vector<Vec2>& v) {
  std::vector<std::pair<int, int>> out;
  const int n = int(v.size());
  for (int i = 0; i < n; ++i) {
    for (int j = i + 1; j < n; ++j) {
      if (j == i + 1 || (i == 0 && j == n - 1)) continue;
      const Segmento a{v[i], v[(i + 1) % n]}, b{v[j], v[(j + 1) % n]};
      if (intersecao(a, b)) out.emplace_back(i, j);
    }
  }
  return out;
}

double azimute(Vec2 a, Vec2 b) {
  double az = graus(std::atan2(b.x - a.x, b.y - a.y));
  if (az < 0) az += 360;
  return az >= 360 ? az - 360 : az;
}

Rumo rumoDe(double az) {
  const double a = std::fmod(std::fmod(az, 360.0) + 360.0, 360.0);
  if (a <= 90) return {a, "NE"};
  if (a <= 180) return {180 - a, "SE"};
  if (a <= 270) return {a - 180, "SO"};
  return {360 - a, "NO"};
}

std::string gms(double g, int casas) {
  const bool neg = g < 0;
  g = std::abs(g);
  const double fator = std::pow(10.0, casas);
  double totalSeg = std::round(g * 3600 * fator) / fator;
  int graus = int(totalSeg / 3600);
  totalSeg -= graus * 3600.0;
  int min = int(totalSeg / 60);
  double seg = totalSeg - min * 60.0;
  char buf[64];
  if (casas > 0) {
    std::snprintf(buf, sizeof buf, "%s%d°%02d'%0*.*f\"", neg ? "-" : "", graus, min, casas + 3, casas, seg);
  } else {
    std::snprintf(buf, sizeof buf, "%s%d°%02d'%02d\"", neg ? "-" : "", graus, min, int(std::lround(seg)));
  }
  std::string s(buf);
  for (auto& ch : s) if (ch == '.') ch = ',';  // padrão brasileiro: vírgula decimal nos segundos
  return s;
}

}  // namespace alvs::geo
