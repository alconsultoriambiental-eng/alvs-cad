#include "alvs/superficie/tin.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>

namespace alvs::superficie {

using geo::Vec2;

namespace {

// ------------------------------------------------------------------ Delaunay por varredura radial
// Convenção interna (a mesma do Delaunator): triângulos no sentido horário com y para cima;
// a saída é virada para anti-horário. Meia-aresta e vai de tri[e] a tri[proxima(e)].

bool antiHorario(double px, double py, double qx, double qy, double rx, double ry) {
  return (qy - py) * (rx - qx) - (qx - px) * (ry - qy) < 0;
}

bool dentroDoCirculo(double ax, double ay, double bx, double by, double cx, double cy, double px, double py) {
  const double dx = ax - px, dy = ay - py, ex = bx - px, ey = by - py, fx = cx - px, fy = cy - py;
  const double ap = dx * dx + dy * dy, bp = ex * ex + ey * ey, cp = fx * fx + fy * fy;
  return dx * (ey * cp - bp * fy) - dy * (ex * cp - bp * fx) + ap * (ex * fy - ey * fx) < 0;
}

double raioCircunscrito2(double ax, double ay, double bx, double by, double cx, double cy) {
  const double dx = bx - ax, dy = by - ay, ex = cx - ax, ey = cy - ay;
  const double bl = dx * dx + dy * dy, cl = ex * ex + ey * ey;
  const double den = dx * ey - dy * ex;
  if (den == 0) return std::numeric_limits<double>::infinity();
  const double d = 0.5 / den;
  const double x = (ey * bl - dy * cl) * d, y = (dx * cl - ex * bl) * d;
  return x * x + y * y;
}

Vec2 circuncentro(double ax, double ay, double bx, double by, double cx, double cy) {
  const double dx = bx - ax, dy = by - ay, ex = cx - ax, ey = cy - ay;
  const double bl = dx * dx + dy * dy, cl = ex * ex + ey * ey;
  const double d = 0.5 / (dx * ey - dy * ex);
  return {ax + (ey * bl - dy * cl) * d, ay + (dx * cl - ex * bl) * d};
}

double pseudoAngulo(double dx, double dy) {
  const double p = dx / (std::abs(dx) + std::abs(dy));
  return (dy > 0 ? 3 - p : 1 + p) / 4;  // [0, 1)
}

class Delaunay {
 public:
  explicit Delaunay(const std::vector<Vec2>& pts) : c_(pts) {
    const size_t n = c_.size();
    const size_t maxTri = n >= 3 ? 2 * n - 5 : 0;
    tri_.assign(maxTri * 3, 0);
    adj_.assign(maxTri * 3, -1);
    hashTam_ = std::max<int>(1, int(std::ceil(std::sqrt(double(n)))));
    hullPrev_.assign(n, 0);
    hullNext_.assign(n, 0);
    hullTri_.assign(n, 0);
    hullHash_.assign(size_t(hashTam_), -1);
    if (n >= 3) construir();
    tri_.resize(len_);
  }
  std::vector<int> tri_;

 private:
  const std::vector<Vec2>& c_;
  std::vector<int> adj_, hullPrev_, hullNext_, hullTri_, hullHash_;
  int hashTam_ = 1, hullInicio_ = 0;
  size_t len_ = 0;
  double cx_ = 0, cy_ = 0;
  int pilha_[512];

  int chave(double x, double y) const {
    return int(std::floor(pseudoAngulo(x - cx_, y - cy_) * hashTam_)) % hashTam_;
  }
  void ligar(int a, int b) {
    adj_[size_t(a)] = b;
    if (b != -1) adj_[size_t(b)] = a;
  }
  int adicionar(int i0, int i1, int i2, int a, int b, int c) {
    const int t = int(len_);
    tri_[size_t(t)] = i0;
    tri_[size_t(t) + 1] = i1;
    tri_[size_t(t) + 2] = i2;
    ligar(t, a);
    ligar(t + 1, b);
    ligar(t + 2, c);
    len_ += 3;
    return t;
  }

  int legalizar(int a) {
    int i = 0, ar = 0;
    while (true) {
      const int b = adj_[size_t(a)];
      const int a0 = a - a % 3;
      ar = a0 + (a + 2) % 3;
      if (b == -1) {
        if (i == 0) break;
        a = pilha_[--i];
        continue;
      }
      const int b0 = b - b % 3;
      const int al = a0 + (a + 1) % 3;
      const int bl = b0 + (b + 2) % 3;
      const int p0 = tri_[size_t(ar)], pr = tri_[size_t(a)], pl = tri_[size_t(al)], p1 = tri_[size_t(bl)];
      const Vec2 &P0 = c_[size_t(p0)], &PR = c_[size_t(pr)], &PL = c_[size_t(pl)], &P1 = c_[size_t(p1)];
      if (dentroDoCirculo(P0.x, P0.y, PR.x, PR.y, PL.x, PL.y, P1.x, P1.y)) {
        tri_[size_t(a)] = p1;
        tri_[size_t(b)] = p0;
        const int hbl = adj_[size_t(bl)];
        if (hbl == -1) {  // a aresta trocada está na casca: corrige a referência do triângulo da casca
          int e = hullInicio_;
          do {
            if (hullTri_[size_t(e)] == bl) { hullTri_[size_t(e)] = a; break; }
            e = hullPrev_[size_t(e)];
          } while (e != hullInicio_);
        }
        ligar(a, hbl);
        ligar(b, adj_[size_t(ar)]);
        ligar(ar, bl);
        const int br = b0 + (b + 1) % 3;
        if (i < 512) pilha_[i++] = br;
      } else {
        if (i == 0) break;
        a = pilha_[--i];
      }
    }
    return ar;
  }

  void construir() {
    const size_t n = c_.size();
    double minX = 1e300, minY = 1e300, maxX = -1e300, maxY = -1e300;
    for (const auto& q : c_) {
      minX = std::min(minX, q.x); minY = std::min(minY, q.y);
      maxX = std::max(maxX, q.x); maxY = std::max(maxY, q.y);
    }
    const double cx = (minX + maxX) / 2, cy = (minY + maxY) / 2;
    auto d2 = [](double ax, double ay, double bx, double by) { return (ax - bx) * (ax - bx) + (ay - by) * (ay - by); };
    int i0 = 0, i1 = -1, i2 = -1;
    double m = 1e300;
    for (size_t i = 0; i < n; ++i) {
      const double d = d2(cx, cy, c_[i].x, c_[i].y);
      if (d < m) { i0 = int(i); m = d; }
    }
    const Vec2 p0 = c_[size_t(i0)];
    m = 1e300;
    for (size_t i = 0; i < n; ++i) {
      if (int(i) == i0) continue;
      const double d = d2(p0.x, p0.y, c_[i].x, c_[i].y);
      if (d < m && d > 0) { i1 = int(i); m = d; }
    }
    if (i1 < 0) return;
    Vec2 p1 = c_[size_t(i1)];
    double raio = std::numeric_limits<double>::infinity();
    for (size_t i = 0; i < n; ++i) {
      if (int(i) == i0 || int(i) == i1) continue;
      const double r = raioCircunscrito2(p0.x, p0.y, p1.x, p1.y, c_[i].x, c_[i].y);
      if (r < raio) { i2 = int(i); raio = r; }
    }
    if (i2 < 0 || !std::isfinite(raio)) return;  // todos colineares: não há triângulo
    Vec2 p2 = c_[size_t(i2)];
    if (antiHorario(p0.x, p0.y, p1.x, p1.y, p2.x, p2.y)) {
      std::swap(i1, i2);
      std::swap(p1, p2);
    }
    const Vec2 centro = circuncentro(p0.x, p0.y, p1.x, p1.y, p2.x, p2.y);
    cx_ = centro.x;
    cy_ = centro.y;
    std::vector<double> dist(n);
    std::vector<int> ids(n);
    for (size_t i = 0; i < n; ++i) {
      dist[i] = d2(c_[i].x, c_[i].y, centro.x, centro.y);
      ids[i] = int(i);
    }
    std::sort(ids.begin(), ids.end(), [&](int a, int b) { return dist[size_t(a)] < dist[size_t(b)]; });

    hullInicio_ = i0;
    hullNext_[size_t(i0)] = hullPrev_[size_t(i2)] = i1;
    hullNext_[size_t(i1)] = hullPrev_[size_t(i0)] = i2;
    hullNext_[size_t(i2)] = hullPrev_[size_t(i1)] = i0;
    hullTri_[size_t(i0)] = 0;
    hullTri_[size_t(i1)] = 1;
    hullTri_[size_t(i2)] = 2;
    hullHash_[size_t(chave(p0.x, p0.y))] = i0;
    hullHash_[size_t(chave(p1.x, p1.y))] = i1;
    hullHash_[size_t(chave(p2.x, p2.y))] = i2;
    adicionar(i0, i1, i2, -1, -1, -1);

    double xp = 0, yp = 0;
    for (size_t k = 0; k < n; ++k) {
      const int i = ids[k];
      const double x = c_[size_t(i)].x, y = c_[size_t(i)].y;
      if (k > 0 && std::abs(x - xp) <= 1e-12 && std::abs(y - yp) <= 1e-12) continue;
      xp = x;
      yp = y;
      if (i == i0 || i == i1 || i == i2) continue;
      // Aresta visível da casca, a partir do palpite pelo ângulo.
      int inicio = 0;
      const int ch = chave(x, y);
      for (int j = 0; j < hashTam_; ++j) {
        inicio = hullHash_[size_t((ch + j) % hashTam_)];
        if (inicio != -1 && inicio != hullNext_[size_t(inicio)]) break;
      }
      inicio = hullPrev_[size_t(inicio)];
      int e = inicio, q;
      while (q = hullNext_[size_t(e)],
             !antiHorario(x, y, c_[size_t(e)].x, c_[size_t(e)].y, c_[size_t(q)].x, c_[size_t(q)].y)) {
        e = q;
        if (e == inicio) { e = -1; break; }
      }
      if (e == -1) continue;  // ponto praticamente repetido
      int t = adicionar(e, i, hullNext_[size_t(e)], -1, -1, hullTri_[size_t(e)]);
      hullTri_[size_t(i)] = legalizar(t + 2);
      hullTri_[size_t(e)] = t;
      int nx = hullNext_[size_t(e)];
      while (q = hullNext_[size_t(nx)], antiHorario(x, y, c_[size_t(nx)].x, c_[size_t(nx)].y, c_[size_t(q)].x, c_[size_t(q)].y)) {
        t = adicionar(nx, i, q, hullTri_[size_t(i)], -1, hullTri_[size_t(nx)]);
        hullTri_[size_t(i)] = legalizar(t + 2);
        hullNext_[size_t(nx)] = nx;  // sai da casca
        nx = q;
      }
      if (e == inicio) {
        while (q = hullPrev_[size_t(e)], antiHorario(x, y, c_[size_t(q)].x, c_[size_t(q)].y, c_[size_t(e)].x, c_[size_t(e)].y)) {
          t = adicionar(q, i, e, -1, hullTri_[size_t(e)], hullTri_[size_t(q)]);
          legalizar(t + 2);
          hullTri_[size_t(q)] = t;
          hullNext_[size_t(e)] = e;
          e = q;
        }
      }
      hullInicio_ = hullPrev_[size_t(i)] = e;
      hullNext_[size_t(e)] = hullPrev_[size_t(nx)] = i;
      hullNext_[size_t(i)] = nx;
      hullHash_[size_t(chave(x, y))] = i;
      hullHash_[size_t(chave(c_[size_t(e)].x, c_[size_t(e)].y))] = e;
    }
  }
};

}  // namespace

Tin triangular(const std::vector<Vec2>& p, const std::vector<double>& z, double arestaMaxima) {
  Tin tin;
  // Repetidos (na mesma posição, ao décimo de milímetro) saem; o primeiro fica.
  std::map<std::pair<long long, long long>, int> vistos;
  for (size_t i = 0; i < p.size() && i < z.size(); ++i) {
    if (!std::isfinite(p[i].x) || !std::isfinite(p[i].y) || !std::isfinite(z[i])) continue;
    const auto k = std::make_pair(std::llround(p[i].x * 1e4), std::llround(p[i].y * 1e4));
    if (vistos.count(k)) continue;
    vistos[k] = int(tin.p.size());
    tin.p.push_back(p[i]);
    tin.z.push_back(z[i]);
  }
  if (tin.p.size() < 3) return tin;
  // Coordenadas centradas: em UTM os números são grandes e os determinantes perdem precisão.
  Vec2 o{0, 0};
  for (const auto& q : tin.p) o = o + q;
  o = o / double(tin.p.size());
  std::vector<Vec2> loc;
  loc.reserve(tin.p.size());
  for (const auto& q : tin.p) loc.push_back(q - o);
  Delaunay d(loc);
  const double lim2 = arestaMaxima > 0 ? arestaMaxima * arestaMaxima : 0;
  for (size_t k = 0; k + 2 < d.tri_.size(); k += 3) {
    const int a = d.tri_[k], b = d.tri_[k + 1], c = d.tri_[k + 2];
    if (lim2 > 0) {
      auto l2 = [&](int u, int v) { const Vec2 w = loc[size_t(u)] - loc[size_t(v)]; return w.x * w.x + w.y * w.y; };
      if (l2(a, b) > lim2 || l2(b, c) > lim2 || l2(c, a) > lim2) continue;
    }
    {
      // Pontos alinhados no contorno geram triângulos achatados (área nula) ao longo da borda: saem.
      const Vec2 A = loc[size_t(a)], B = loc[size_t(b)], C = loc[size_t(c)];
      const double m = std::max({geo::escalar(B - A, B - A), geo::escalar(C - B, C - B), geo::escalar(A - C, A - C)});
      if (std::abs(geo::vetorial(B - A, C - A)) <= 1e-9 * m) continue;
    }
    tin.t.push_back({a, c, b});  // de horário para anti-horário
  }
  return tin;
}

std::optional<double> cotaEm(const Tin& tin, Vec2 q) {
  for (const auto& t : tin.t) {
    const Vec2 a = tin.p[size_t(t[0])], b = tin.p[size_t(t[1])], c = tin.p[size_t(t[2])];
    const double den = geo::vetorial(b - a, c - a);
    if (den == 0) continue;
    const double u = geo::vetorial(b - q, c - q) / den, v = geo::vetorial(c - q, a - q) / den, w = 1 - u - v;
    if (u < -1e-12 || v < -1e-12 || w < -1e-12) continue;
    return u * tin.z[size_t(t[0])] + v * tin.z[size_t(t[1])] + w * tin.z[size_t(t[2])];
  }
  return std::nullopt;
}

std::vector<std::array<int, 2>> arestas(const Tin& tin) {
  std::vector<std::array<int, 2>> out;
  out.reserve(tin.t.size() * 2);
  for (const auto& t : tin.t)
    for (int k = 0; k < 3; ++k) {
      const int a = t[size_t(k)], b = t[size_t((k + 1) % 3)];
      out.push_back({std::min(a, b), std::max(a, b)});
    }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::vector<Curva> curvasDeNivel(const Tin& tin, double intervalo, int mestraCada) {
  std::vector<Curva> out;
  if (!(intervalo > 0) || tin.t.empty()) return out;
  double zmin = 1e300, zmax = -1e300;
  for (double z : tin.z) { zmin = std::min(zmin, z); zmax = std::max(zmax, z); }
  const long k0 = long(std::ceil(zmin / intervalo)), k1 = long(std::floor(zmax / intervalo));
  if (k1 < k0 || k1 - k0 > 100000) return out;
  // Segmentos por nível; cada ponto é identificado pela aresta da TIN onde cai (encadear sem tolerância).
  struct Seg { std::array<long long, 2> a, b; Vec2 pa, pb; };
  std::vector<std::vector<Seg>> porNivel(size_t(k1 - k0 + 1));
  const long long N = (long long)tin.p.size();
  auto chaveAresta = [&](int u, int v) { return (long long)std::min(u, v) * N + std::max(u, v); };
  for (const auto& t : tin.t) {
    const double z0 = tin.z[size_t(t[0])], z1 = tin.z[size_t(t[1])], z2 = tin.z[size_t(t[2])];
    const double lo = std::min({z0, z1, z2}), hi = std::max({z0, z1, z2});
    long a = std::max(k0, long(std::ceil(lo / intervalo))), b = std::min(k1, long(std::floor(hi / intervalo)));
    for (long k = a; k <= b; ++k) {
      const double L = double(k) * intervalo;
      // Vértice exatamente no nível conta como acima: cada aresta é cortada no máximo uma vez.
      std::array<long long, 2> ch{};
      std::array<Vec2, 2> pt{};
      int m = 0;
      for (int e = 0; e < 3 && m < 2; ++e) {
        const int u = t[size_t(e)], v = t[size_t((e + 1) % 3)];
        const double zu = tin.z[size_t(u)], zv = tin.z[size_t(v)];
        if ((zu >= L) == (zv >= L)) continue;
        const double s = (L - zu) / (zv - zu);
        pt[size_t(m)] = tin.p[size_t(u)] + (tin.p[size_t(v)] - tin.p[size_t(u)]) * s;
        ch[size_t(m)] = chaveAresta(u, v);
        ++m;
      }
      if (m == 2) porNivel[size_t(k - k0)].push_back({{ch[0], 0}, {ch[1], 0}, pt[0], pt[1]});
    }
  }
  for (long k = k0; k <= k1; ++k) {
    auto& segs = porNivel[size_t(k - k0)];
    if (segs.empty()) continue;
    Curva c;
    c.nivel = double(k) * intervalo;
    c.mestra = mestraCada > 0 && k % mestraCada == 0;
    // Encadeia: cada ponto (aresta) pertence a no máximo dois segmentos.
    std::multimap<long long, size_t> ponta;
    for (size_t i = 0; i < segs.size(); ++i) {
      ponta.insert({segs[i].a[0], i});
      ponta.insert({segs[i].b[0], i});
    }
    std::vector<bool> usado(segs.size(), false);
    auto outro = [&](long long chave, size_t atual) -> long {
      auto [ini, fim] = ponta.equal_range(chave);
      for (auto it = ini; it != fim; ++it)
        if (it->second != atual && !usado[it->second]) return long(it->second);
      return -1;
    };
    // Começa pelas pontas soltas (trechos abertos) e depois pelos laços.
    std::vector<size_t> ordem(segs.size());
    std::iota(ordem.begin(), ordem.end(), 0);
    std::stable_partition(ordem.begin(), ordem.end(), [&](size_t i) {
      return ponta.count(segs[i].a[0]) == 1 || ponta.count(segs[i].b[0]) == 1;
    });
    for (size_t i0 : ordem) {
      if (usado[i0]) continue;
      usado[i0] = true;
      const bool aSolta = ponta.count(segs[i0].a[0]) == 1;
      std::vector<Vec2> linha;
      long long fimChave;
      if (aSolta || ponta.count(segs[i0].b[0]) != 1) {
        linha = {segs[i0].pa, segs[i0].pb};
        fimChave = segs[i0].b[0];
      } else {
        linha = {segs[i0].pb, segs[i0].pa};
        fimChave = segs[i0].a[0];
      }
      size_t atual = i0;
      while (true) {
        const long j = outro(fimChave, atual);
        if (j < 0) break;
        usado[size_t(j)] = true;
        const Seg& s = segs[size_t(j)];
        if (s.a[0] == fimChave) { linha.push_back(s.pb); fimChave = s.b[0]; }
        else { linha.push_back(s.pa); fimChave = s.a[0]; }
        atual = size_t(j);
      }
      // Pontos repetidos (a curva passando exatamente por um vértice) somem; trecho sem comprimento não vira curva.
      std::vector<Vec2> limpa;
      for (const Vec2& q : linha)
        if (limpa.empty() || !geo::quase(limpa.back(), q, 1e-12)) limpa.push_back(q);
      if (limpa.size() >= 2) c.linhas.push_back(std::move(limpa));
    }
    if (!c.linhas.empty()) out.push_back(std::move(c));
  }
  return out;
}

VolumePlano volumeAoPlano(const Tin& tin, double cota) {
  VolumePlano r;
  if (tin.t.empty()) return r;
  r.minima = std::numeric_limits<double>::infinity();
  r.maxima = -r.minima;
  for (const auto& t : tin.t) {
    const Vec2 a = tin.p[size_t(t[0])], b = tin.p[size_t(t[1])], c = tin.p[size_t(t[2])];
    const double area = std::abs(geo::vetorial(b - a, c - a)) / 2;
    std::array<double, 3> h{};
    for (size_t k = 0; k < 3; ++k) {
      const double z = tin.z[size_t(t[k])];
      h[k] = z - cota;
      r.minima = std::min(r.minima, z);
      r.maxima = std::max(r.maxima, z);
    }
    r.area += area;
    // Integral de (z − cota) no triângulo: área × média das três alturas.
    const double integral = area * (h[0] + h[1] + h[2]) / 3;
    const int pos = (h[0] > 0) + (h[1] > 0) + (h[2] > 0);
    const int neg = (h[0] < 0) + (h[1] < 0) + (h[2] < 0);
    if (neg == 0) { r.corte += integral; continue; }
    if (pos == 0) { r.aterro -= integral; continue; }
    // Um vértice isolado de um lado do plano: o pedaço do lado dele é um triângulo semelhante,
    // com área × t1 × t2 (frações das arestas até a passagem) e volume área' × h / 3.
    const bool sozinhoAcima = pos == 1;
    size_t i = 0;
    for (size_t k = 0; k < 3; ++k)
      if (sozinhoAcima ? h[k] > 0 : h[k] < 0) i = k;
    const double hi = h[i], hj = h[(i + 1) % 3], hk = h[(i + 2) % 3];
    const double t1 = hi / (hi - hj), t2 = hi / (hi - hk);
    const double pedaco = area * t1 * t2 * hi / 3;  // com sinal de hi
    if (sozinhoAcima) {
      r.corte += pedaco;
      r.aterro += pedaco - integral;
    } else {
      r.aterro -= pedaco;
      r.corte += integral - pedaco;
    }
  }
  return r;
}

std::optional<double> cotaDeEquilibrio(const Tin& tin) {
  // corte − aterro = ∫(z − c) dA = ∫z dA − c·A: zero na cota média ponderada pela área.
  double area = 0, integral = 0;
  for (const auto& t : tin.t) {
    const Vec2 a = tin.p[size_t(t[0])], b = tin.p[size_t(t[1])], c = tin.p[size_t(t[2])];
    const double ar = std::abs(geo::vetorial(b - a, c - a)) / 2;
    area += ar;
    integral += ar * (tin.z[size_t(t[0])] + tin.z[size_t(t[1])] + tin.z[size_t(t[2])]) / 3;
  }
  if (!(area > 0)) return std::nullopt;
  return integral / area;
}

std::vector<std::vector<PontoPerfil>> perfil(const Tin& tin, const std::vector<Vec2>& eixo) {
  std::vector<std::vector<PontoPerfil>> partes;
  if (tin.t.empty() || eixo.size() < 2) return partes;
  const auto as = arestas(tin);
  std::vector<PontoPerfil> atual;
  auto fechar = [&] {
    if (atual.size() >= 2) partes.push_back(std::move(atual));
    atual.clear();
  };
  double base = 0;
  for (size_t k = 0; k + 1 < eixo.size(); ++k) {
    const Vec2 a = eixo[k], b = eixo[k + 1], d = b - a;
    const double comp = geo::norma(d);
    if (comp < 1e-12) continue;
    // Parâmetros t em [0, 1] onde o segmento cruza arestas da TIN.
    std::vector<double> ts{0.0, 1.0};
    for (const auto& ar : as) {
      const Vec2 p = tin.p[size_t(ar[0])], q = tin.p[size_t(ar[1])], e = q - p;
      const double den = geo::vetorial(d, e);
      if (std::abs(den) < 1e-15) continue;
      const Vec2 w = p - a;
      const double t = geo::vetorial(w, e) / den, u = geo::vetorial(w, d) / den;
      if (t > 1e-12 && t < 1 - 1e-12 && u >= -1e-12 && u <= 1 + 1e-12) ts.push_back(t);
    }
    std::sort(ts.begin(), ts.end());
    // Meio de cada intervalo fora da superfície interrompe o perfil (bordas côncavas, buracos).
    for (size_t i = 0; i < ts.size(); ++i) {
      if (i > 0 && ts[i] - ts[i - 1] < 1e-12) continue;
      if (i > 0 && !cotaEm(tin, a + d * ((ts[i - 1] + ts[i]) / 2))) fechar();
      const auto z = cotaEm(tin, a + d * ts[i]);
      if (!z) { fechar(); continue; }
      const double dist = base + comp * ts[i];
      if (!atual.empty() && std::abs(atual.back().distancia - dist) < 1e-9) continue;
      atual.push_back({dist, *z});
    }
    base += comp;
  }
  fechar();
  return partes;
}

std::vector<SecaoTransversal> secoesTransversais(const Tin& tin, const std::vector<Vec2>& eixo, double intervalo,
                                                 double meiaLargura) {
  std::vector<SecaoTransversal> r;
  if (eixo.size() < 2 || !(intervalo > 0) || !(meiaLargura > 0)) return r;
  double total = 0;
  for (size_t k = 0; k + 1 < eixo.size(); ++k) total += geo::distancia(eixo[k], eixo[k + 1]);
  if (total < 1e-12) return r;
  std::vector<double> estacas;
  for (double d = 0; d < total - 1e-9; d += intervalo) estacas.push_back(d);
  estacas.push_back(total);
  size_t k = 0;
  double base = 0;  // distância até eixo[k]
  for (double d : estacas) {
    // Avança até o segmento que contém d (pula segmentos de comprimento zero).
    while (k + 2 < eixo.size() && base + geo::distancia(eixo[k], eixo[k + 1]) < d - 1e-9) {
      base += geo::distancia(eixo[k], eixo[k + 1]);
      ++k;
    }
    size_t j = k;
    while (j + 2 < eixo.size() && geo::distancia(eixo[j], eixo[j + 1]) < 1e-12) ++j;
    const Vec2 a = eixo[j], b = eixo[j + 1];
    const double comp = geo::distancia(a, b);
    if (comp < 1e-12) continue;
    const Vec2 t = (b - a) * (1.0 / comp), n{-t.y, t.x};  // n aponta para a esquerda
    SecaoTransversal s;
    s.estaca = d;
    s.centro = a + t * std::clamp(d - base, 0.0, comp);
    s.esquerda = s.centro + n * meiaLargura;
    s.direita = s.centro - n * meiaLargura;
    s.partes = perfil(tin, {s.esquerda, s.direita});
    for (auto& pt : s.partes)
      for (auto& q : pt) q.distancia -= meiaLargura;
    r.push_back(std::move(s));
  }
  return r;
}

std::vector<double> declividades(const Tin& tin) {
  std::vector<double> r;
  r.reserve(tin.t.size());
  for (const auto& t : tin.t) {
    const Vec2 A = tin.p[size_t(t[0])], B = tin.p[size_t(t[1])], C = tin.p[size_t(t[2])];
    const double za = tin.z[size_t(t[0])], db = tin.z[size_t(t[1])] - za, dc = tin.z[size_t(t[2])] - za;
    const double den = geo::vetorial(B - A, C - A);
    if (std::abs(den) < 1e-15) { r.push_back(0); continue; }
    // Gradiente do plano z = za + gx (x − xa) + gy (y − ya) que passa pelos três vértices.
    const double gx = (db * (C.y - A.y) - dc * (B.y - A.y)) / den;
    const double gy = (dc * (B.x - A.x) - db * (C.x - A.x)) / den;
    r.push_back(100 * std::hypot(gx, gy));
  }
  return r;
}

std::vector<ClasseDeclividade> classificarDeclividade(const Tin& tin, const std::vector<double>& limites) {
  std::vector<ClasseDeclividade> c(limites.size() + 1);
  for (size_t i = 0; i < c.size(); ++i) {
    c[i].de = i == 0 ? 0 : limites[i - 1];
    c[i].ate = i < limites.size() ? limites[i] : std::numeric_limits<double>::infinity();
  }
  const auto d = declividades(tin);
  for (size_t k = 0; k < d.size(); ++k) {
    const size_t i = size_t(std::upper_bound(limites.begin(), limites.end(), d[k]) - limites.begin());
    const auto& t = tin.t[k];
    const Vec2 A = tin.p[size_t(t[0])], B = tin.p[size_t(t[1])], C = tin.p[size_t(t[2])];
    c[i].area += std::abs(geo::vetorial(B - A, C - A)) / 2;
    c[i].triangulos.push_back(int(k));
  }
  return c;
}

}  // namespace alvs::superficie
