#include "alvs/documento/modelo3d.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

#include "alvs/geometria/poligono.hpp"
#include "alvs/texto/texto.hpp"

namespace alvs::doc {

namespace {
double areaSinal(const std::vector<geo::Vec2>& p) {
  double a = 0;
  for (size_t i = 0; i < p.size(); ++i) a += geo::vetorial(p[i], p[(i + 1) % p.size()]);
  return a / 2;
}
std::vector<geo::Vec2> antiHorario(std::vector<geo::Vec2> p) {
  if (areaSinal(p) < 0) std::reverse(p.begin(), p.end());
  return p;
}
bool dentroTriangulo(geo::Vec2 q, geo::Vec2 a, geo::Vec2 b, geo::Vec2 c) {
  const double d1 = geo::vetorial(b - a, q - a), d2 = geo::vetorial(c - b, q - b), d3 = geo::vetorial(a - c, q - c);
  return d1 >= -1e-12 && d2 >= -1e-12 && d3 >= -1e-12;
}
}  // namespace

double Malha::volume() const {
  double s = 0;
  for (const auto& t : f) {
    const Vec3 &a = v[t[0]], &b = v[t[1]], &c = v[t[2]];
    s += a.x * (b.y * c.z - b.z * c.y) - a.y * (b.x * c.z - b.z * c.x) + a.z * (b.x * c.y - b.y * c.x);
  }
  return s / 6;
}

std::vector<std::array<int, 3>> triangularPoligono(const std::vector<geo::Vec2>& p) {
  std::vector<std::array<int, 3>> tri;
  const int n = int(p.size());
  if (n < 3) return tri;
  std::vector<int> idx(n);
  for (int i = 0; i < n; ++i) idx[i] = i;
  if (areaSinal(p) < 0) std::reverse(idx.begin(), idx.end());
  int guarda = 0;
  while (idx.size() > 3 && guarda++ < 10 * n) {
    bool cortou = false;
    const int m = int(idx.size());
    for (int i = 0; i < m; ++i) {
      const int a = idx[(i + m - 1) % m], b = idx[i], c = idx[(i + 1) % m];
      if (geo::vetorial(p[b] - p[a], p[c] - p[b]) <= 1e-12) continue;  // vértice reflexo ou alinhado
      bool vazio = true;
      for (int k : idx)
        if (k != a && k != b && k != c && dentroTriangulo(p[k], p[a], p[b], p[c])) { vazio = false; break; }
      if (!vazio) continue;
      tri.push_back({a, b, c});
      idx.erase(idx.begin() + i);
      cortou = true;
      break;
    }
    if (!cortou) {  // polígono degenerado: tira um vértice alinhado e segue
      idx.erase(idx.begin());
    }
  }
  if (idx.size() == 3) tri.push_back({idx[0], idx[1], idx[2]});
  return tri;
}

void extrudar(Malha& m, const std::vector<geo::Vec2>& p0, double z0, double z1) {
  const auto p = antiHorario(p0);
  const int n = int(p.size());
  if (n < 3) return;
  const int base = int(m.v.size());
  for (const auto& q : p) m.v.push_back({q.x, q.y, z0});
  for (const auto& q : p) m.v.push_back({q.x, q.y, z1});
  for (const auto& t : triangularPoligono(p)) {
    m.f.push_back({base + t[0], base + t[2], base + t[1]});          // fundo, virado para baixo
    m.f.push_back({base + n + t[0], base + n + t[1], base + n + t[2]});  // topo
  }
  for (int i = 0; i < n; ++i) {
    const int j = (i + 1) % n;
    m.f.push_back({base + i, base + j, base + n + j});
    m.f.push_back({base + i, base + n + j, base + n + i});
  }
}

void extrudarAnel(Malha& m, const std::vector<geo::Vec2>& fora0, const std::vector<geo::Vec2>& dentro0, double z0, double z1) {
  const int n = int(fora0.size());
  if (n < 3 || int(dentro0.size()) != n) return;
  // Os dois no mesmo sentido (anti-horário), vértice com vértice como saem de contornoDeParede.
  auto fora = fora0, dentro = dentro0;
  if (areaSinal(fora) < 0) {
    std::reverse(fora.begin(), fora.end());
    std::reverse(dentro.begin(), dentro.end());
  }
  const int base = int(m.v.size());
  for (const auto* anel : {&fora, &dentro})
    for (double z : {z0, z1})
      for (const auto& q : *anel) m.v.push_back({q.x, q.y, z});
  auto F0 = [&](int i) { return base + i; };
  auto F1 = [&](int i) { return base + n + i; };
  auto D0 = [&](int i) { return base + 2 * n + i; };
  auto D1 = [&](int i) { return base + 3 * n + i; };
  for (int i = 0; i < n; ++i) {
    const int j = (i + 1) % n;
    m.f.push_back({F0(i), F0(j), F1(j)});  // face de fora
    m.f.push_back({F0(i), F1(j), F1(i)});
    m.f.push_back({D0(j), D0(i), D1(i)});  // face de dentro (virada para o vão)
    m.f.push_back({D0(j), D1(i), D1(j)});
    m.f.push_back({F1(i), F1(j), D1(j)});  // topo
    m.f.push_back({F1(i), D1(j), D1(i)});
    m.f.push_back({F0(j), F0(i), D0(i)});  // fundo
    m.f.push_back({F0(j), D0(i), D0(j)});
  }
}


void telhado(Malha& m, const std::vector<geo::Vec2>& p0, double z, double inclinacao) {
  const auto p = antiHorario(p0);
  const int n = int(p.size());
  if (n < 3 || !(inclinacao > 0)) return;
  const int base = int(m.v.size());
  for (const auto& q : p) m.v.push_back({q.x, q.y, z});
  for (const auto& t : triangularPoligono(p)) m.f.push_back({base + t[0], base + t[2], base + t[1]});  // forro, para baixo
  auto ortogonal = [&](int i) {
    const geo::Vec2 a = p[(i + 1) % 4] - p[i], b = p[(i + 2) % 4] - p[(i + 1) % 4];
    return std::abs(a.x * b.x + a.y * b.y) <= 1e-6 * (a.x * a.x + a.y * a.y + b.x * b.x + b.y * b.y);
  };
  if (n == 4 && ortogonal(0) && ortogonal(1) && ortogonal(2)) {
    // Quatro águas: começa pelo lado maior, para a cumeeira correr no sentido dele.
    const int k = geo::distancia(p[0], p[1]) >= geo::distancia(p[1], p[2]) ? 0 : 1;
    const int a = base + k, b = base + (k + 1) % 4, c = base + (k + 2) % 4, d = base + (k + 3) % 4;
    const geo::Vec2 pa = p[k], pb = p[(k + 1) % 4], pc = p[(k + 2) % 4];
    const double comp = geo::distancia(pa, pb), larg = geo::distancia(pb, pc);
    const geo::Vec2 u = (pb - pa) / comp;
    const geo::Vec2 centro = (pa + pc) / 2;
    const double h = larg / 2 * inclinacao, meio = (comp - larg) / 2;
    const geo::Vec2 r0 = centro - u * meio, r1 = centro + u * meio;
    const int i0 = int(m.v.size());
    m.v.push_back({r0.x, r0.y, z + h});
    m.v.push_back({r1.x, r1.y, z + h});
    const int i1 = i0 + 1;
    m.f.push_back({a, b, i1});
    m.f.push_back({a, i1, i0});
    m.f.push_back({b, c, i1});
    m.f.push_back({c, d, i0});
    m.f.push_back({c, i0, i1});
    m.f.push_back({d, a, i0});
    return;
  }
  const geo::Vec2 c = geo::centroide(p);
  double raio = 1e300;
  for (int i = 0; i < n; ++i) {
    const geo::Vec2 a = p[i], b = p[(i + 1) % n];
    const double l = geo::distancia(a, b);
    if (l > 1e-12) raio = std::min(raio, std::abs(geo::vetorial(b - a, c - a)) / l);
  }
  const int topo = int(m.v.size());
  m.v.push_back({c.x, c.y, z + raio * inclinacao});
  for (int i = 0; i < n; ++i) m.f.push_back({base + i, base + (i + 1) % n, topo});
}

namespace {
double atributoNumero(const Entidade& e, const char* nome, double padrao) {
  for (const auto& [k, v] : e.atributos)
    if (k == nome) {
      double d = 0;
      if (texto::lerDouble(v, d) && d > 0) return d;
    }
  return padrao;
}

int pavimentoDe(const Entidade& e) {
  const double p = atributoNumero(e, "pavimento", 1);
  return std::max(1, int(std::lround(p)));
}

/// Contornos fechados de uma camada, separados por pavimento (1 = térreo).
std::map<int, std::vector<const Entidade*>> porPavimento(const Documento& doc, const char* camada) {
  std::map<int, std::vector<const Entidade*>> r;
  for (const auto& e : doc.entidades()) {
    if (e.camada != camada) continue;
    if (const auto* p = std::get_if<Polilinha>(&e.g); p && p->fechada && p->v.size() >= 3) r[pavimentoDe(e)].push_back(&e);
  }
  return r;
}

void paredesDoPavimento(Malha& m, const std::vector<const Entidade*>& ents, double z0, double z1) {
  std::vector<std::vector<geo::Vec2>> aneis;
  for (const auto* e : ents) aneis.push_back(std::get<Polilinha>(e->g).v);
  // Parede fechada vem em dois anéis (fora e dentro) com o mesmo número de vértices: viram um prisma vazado.
  std::vector<bool> usado(aneis.size(), false);
  for (size_t i = 0; i < aneis.size(); ++i) {
    if (usado[i]) continue;
    for (size_t k = 0; k < aneis.size(); ++k) {
      if (k == i || usado[k] || aneis[k].size() != aneis[i].size()) continue;
      bool todosDentro = true;
      for (const auto& q : aneis[k]) todosDentro = todosDentro && geo::dentro(aneis[i], q);
      if (!todosDentro) continue;
      extrudarAnel(m, aneis[i], aneis[k], z0, z1);
      usado[i] = usado[k] = true;
      break;
    }
  }
  for (size_t i = 0; i < aneis.size(); ++i)
    if (!usado[i]) extrudar(m, aneis[i], z0, z1);
}
}  // namespace

Malha modeloDasParedes(const Documento& doc, double peDireito) { return modeloDoEdificio(doc, peDireito, false); }

Malha modeloDoEdificio(const Documento& doc, double peDireito, bool comCobertura) {
  Malha m;
  const auto paredes = porPavimento(doc, "PAREDES");
  const auto lajes = porPavimento(doc, "LAJES");  // a espessura conta na altura dos andares mesmo sem desenhar
  const auto telhados = comCobertura ? porPavimento(doc, "TELHADOS") : decltype(paredes){};
  int ultimo = 0;
  for (const auto* g : {&paredes, &lajes, &telhados})
    if (!g->empty()) ultimo = std::max(ultimo, g->rbegin()->first);
  // Cada pavimento começa onde termina a laje do de baixo (pé-direito + espessura da laje, 0,10 se não houver).
  double base = 0;
  for (int pav = 1; pav <= ultimo; ++pav) {
    if (auto it = paredes.find(pav); it != paredes.end()) paredesDoPavimento(m, it->second, base, base + peDireito);
    m.grupo.resize(m.f.size(), 0);
    double topoLaje = base + peDireito, espMax = 0;
    if (auto it = lajes.find(pav); it != lajes.end())
      for (const auto* e : it->second) {
        const double esp = atributoNumero(*e, "espessura", 0.10);
        if (comCobertura) extrudar(m, std::get<Polilinha>(e->g).v, base + peDireito, base + peDireito + esp);
        espMax = std::max(espMax, esp);
      }
    m.grupo.resize(m.f.size(), 1);
    topoLaje += espMax;
    if (auto it = telhados.find(pav); it != telhados.end())
      for (const auto* e : it->second) telhado(m, std::get<Polilinha>(e->g).v, topoLaje, atributoNumero(*e, "inclinacao", 0.30));
    m.grupo.resize(m.f.size(), 2);
    base += peDireito + (espMax > 0 ? espMax : 0.10);
  }
  if (!comCobertura) m.grupo.clear();
  return m;
}

std::string gravarObj(const Malha& m) {
  std::string s = "# ALVS CAD - modelo 3D (metros; Y para cima)\n";
  char buf[128];
  for (const auto& v : m.v) {
    // OBJ costuma ter o Y para cima (Blender, SketchUp): x, z, -y é uma rotação, não muda o sentido das faces.
    std::snprintf(buf, sizeof buf, "v %.6f %.6f %.6f\n", v.x, v.z, -v.y);
    s += buf;
  }
  for (const auto& t : m.f) {
    std::snprintf(buf, sizeof buf, "f %d %d %d\n", t[0] + 1, t[1] + 1, t[2] + 1);
    s += buf;
  }
  return s;
}

std::vector<TrianguloVisto> vistaOrbital(const Malha& m, double azimuteGraus, double elevacaoGraus) {
  std::vector<TrianguloVisto> r;
  if (m.v.empty()) return r;
  constexpr double kGrau = 3.14159265358979323846 / 180;
  const double az = azimuteGraus * kGrau;
  const double el = std::clamp(elevacaoGraus, -89.0, 89.0) * kGrau;
  // Direção do centro para o observador, e os eixos da tela (direita e cima).
  const Vec3 olho{std::sin(az) * std::cos(el), std::cos(az) * std::cos(el), std::sin(el)};
  const Vec3 dir{-std::cos(az), std::sin(az), 0};
  const Vec3 cima{olho.y * dir.z - olho.z * dir.y, olho.z * dir.x - olho.x * dir.z, olho.x * dir.y - olho.y * dir.x};
  // Luz fixa vinda de cima e um pouco de lado, para as paredes não ficarem todas iguais.
  const Vec3 luz{0.35, 0.55, 0.76};
  auto pt = [](const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
  for (size_t fi = 0; fi < m.f.size(); ++fi) {
    const auto& t = m.f[fi];
    const Vec3& a = m.v[t[0]];
    const Vec3& b = m.v[t[1]];
    const Vec3& c = m.v[t[2]];
    const Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z};
    const Vec3 w{c.x - a.x, c.y - a.y, c.z - a.z};
    Vec3 n{u.y * w.z - u.z * w.y, u.z * w.x - u.x * w.z, u.x * w.y - u.y * w.x};
    const double tam = std::sqrt(pt(n, n));
    if (tam < 1e-12) continue;
    n = {n.x / tam, n.y / tam, n.z / tam};
    if (pt(n, olho) <= 1e-9) continue;  // de costas para o observador
    TrianguloVisto v;
    const Vec3* q[3] = {&a, &b, &c};
    double prof = 0;
    for (int i = 0; i < 3; ++i) {
      v.p[i] = {pt(*q[i], dir), pt(*q[i], cima)};
      v.z[i] = -pt(*q[i], olho);
      prof += v.z[i];
    }
    v.profundidade = prof / 3;
    v.luz = 0.45 + 0.55 * std::abs(pt(n, luz));
    v.grupo = fi < m.grupo.size() ? m.grupo[fi] : 0;
    r.push_back(v);
  }
  std::stable_sort(r.begin(), r.end(), [](const TrianguloVisto& x, const TrianguloVisto& y) { return x.profundidade > y.profundidade; });
  return r;
}

}  // namespace alvs::doc
