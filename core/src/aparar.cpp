// Aparar, estender, concordar e chanfrar.
//
// Cada objeto vira uma lista de "primitivas" (trechos retos ou curvos), cada uma com um parâmetro u de 0 a 1.
// O objeto inteiro tem um parâmetro s = índice da primitiva + u, de 0 a L (L = número de primitivas).
// Aparar = achar os valores de s onde as arestas cortam o objeto e tirar o intervalo que contém o clique.

#include "alvs/documento/aparar.hpp"

#include <algorithm>
#include <cmath>

#include "alvs/documento/operacoes.hpp"

namespace alvs::doc {
namespace {

using geo::Vec2;
constexpr double DOIS_PI = 2 * geo::PI;
constexpr double TOL_U = 1e-9;  // folga nos parâmetros (as pontas contam como dentro)

struct Prim {
  bool curva = false;
  Vec2 a, b;             // trecho reto
  Vec2 c;                // trecho curvo: centro, raio, ângulo inicial e variação com sinal (radianos)
  double r = 0, a0 = 0, varia = 0;

  Vec2 em(double u) const {
    if (!curva) return a + (b - a) * u;
    const double t = a0 + varia * u;
    return c + Vec2{std::cos(t), std::sin(t)} * r;
  }
};

double normalizar(double a) {
  a = std::fmod(a, DOIS_PI);
  return a < 0 ? a + DOIS_PI : a;
}

Prim reta(Vec2 a, Vec2 b) {
  Prim p;
  p.a = a;
  p.b = b;
  return p;
}
Prim curva(Vec2 c, double r, double a0, double varia) {
  Prim p;
  p.curva = true;
  p.c = c;
  p.r = r;
  p.a0 = a0;
  p.varia = varia;
  return p;
}

double varreduraArco(const Arco& a) {
  const double v = normalizar(geo::rad(a.anguloFinal - a.anguloInicial));
  return v <= 1e-12 ? DOIS_PI : v;
}

/// Primitivas do objeto e se o parâmetro é cíclico (círculo, polilinha fechada).
std::vector<Prim> primitivas(const Geometria& g, bool& ciclico) {
  ciclico = false;
  std::vector<Prim> out;
  if (const auto* l = std::get_if<Linha>(&g)) {
    out.push_back(reta(l->a, l->b));
  } else if (const auto* a = std::get_if<Arco>(&g)) {
    out.push_back(curva(a->c, a->r, geo::rad(a->anguloInicial), varreduraArco(*a)));
  } else if (const auto* c = std::get_if<Circulo>(&g)) {
    out.push_back(curva(c->c, c->r, 0, DOIS_PI));
    ciclico = true;
  } else if (const auto* p = std::get_if<Polilinha>(&g)) {
    const size_t n = p->v.size();
    if (n < 2) return out;
    const size_t trechos = p->fechada ? n : n - 1;
    for (size_t i = 0; i < trechos; ++i) {
      const Vec2 a0 = p->v[i], b0 = p->v[(i + 1) % n];
      const double bulge = i < p->bulge.size() ? p->bulge[i] : 0.0;
      if (bulge == 0 || geo::quase(a0, b0)) {
        out.push_back(reta(a0, b0));
      } else {
        const auto t = trechoCurvo(a0, b0, bulge);
        out.push_back(curva(t.c, t.r, t.a0, t.varia));
      }
    }
    ciclico = p->fechada;
  }
  return out;
}

/// Parâmetro de um ponto (que está sobre a reta ou a circunferência suporte) na primitiva.
/// Na curva, conta o ângulo a partir do início no sentido da curva, entre 0 e 2π/|varia|.
double parametro(const Prim& p, Vec2 q) {
  if (!p.curva) {
    const Vec2 d = p.b - p.a;
    const double dd = geo::escalar(d, d);
    return dd > 0 ? geo::escalar(q - p.a, d) / dd : 0.0;
  }
  const double ang = std::atan2(q.y - p.c.y, q.x - p.c.x);
  const double delta = normalizar((ang - p.a0) * (p.varia >= 0 ? 1 : -1));
  return delta / std::abs(p.varia);
}

/// Pontos comuns às curvas suporte (reta infinita, circunferência inteira) das duas primitivas.
std::vector<Vec2> cruzamentos(const Prim& p, const Prim& q) {
  if (!p.curva && !q.curva) {
    if (geo::quase(p.a, p.b) || geo::quase(q.a, q.b)) return {};
    const auto x = geo::intersecao(geo::Reta::porDoisPontos(p.a, p.b), geo::Reta::porDoisPontos(q.a, q.b));
    return x ? std::vector<Vec2>{*x} : std::vector<Vec2>{};
  }
  if (!p.curva) return geo::quase(p.a, p.b) ? std::vector<Vec2>{} : geo::intersecao(geo::Reta::porDoisPontos(p.a, p.b), geo::Circulo{q.c, q.r});
  if (!q.curva) return geo::quase(q.a, q.b) ? std::vector<Vec2>{} : geo::intersecao(geo::Reta::porDoisPontos(q.a, q.b), geo::Circulo{p.c, p.r});
  return geo::intersecao(geo::Circulo{p.c, p.r}, geo::Circulo{q.c, q.r});
}

bool dentroDe01(double u) { return u >= -TOL_U && u <= 1 + TOL_U; }

/// A primitiva da aresta contém o ponto? (u no intervalo; na curva, u fora de [0,1] = fora do arco)
bool arestaContem(const Prim& e, Vec2 q) { return dentroDe01(parametro(e, q)); }

/// Parâmetro global do ponto do objeto mais próximo do clique.
double parametroDoClique(const std::vector<Prim>& ps, Vec2 clique) {
  double melhor = 1e300, s = 0;
  for (size_t i = 0; i < ps.size(); ++i) {
    const Prim& p = ps[i];
    double u = parametro(p, clique);
    if (p.curva && u > 1) {
      // Fora do arco: fica com a ponta mais perto.
      u = geo::distancia(clique, p.em(0)) <= geo::distancia(clique, p.em(1)) ? 0 : 1;
    }
    u = std::clamp(u, 0.0, 1.0);
    const double d = geo::distancia(clique, p.em(u));
    if (d < melhor) { melhor = d; s = double(i) + u; }
  }
  return s;
}

Vec2 pontoEm(const std::vector<Prim>& ps, double s) {
  const size_t L = ps.size();
  size_t i = std::min(size_t(std::max(0.0, std::floor(s))), L - 1);
  return ps[i].em(s - double(i));
}

/// Trecho do objeto entre os parâmetros s0 < s1 (num objeto cíclico, s1 pode passar de L e dar a volta).
std::optional<Geometria> trecho(const Geometria& g, const std::vector<Prim>& ps, double s0, double s1) {
  if (s1 - s0 <= 1e-9) return std::nullopt;
  const double L = double(ps.size());
  if (const auto* l = std::get_if<Linha>(&g)) {
    Linha n = *l;
    n.a = ps[0].em(s0);
    n.b = ps[0].em(s1);
    n.za = l->za + (l->zb - l->za) * s0;
    n.zb = l->za + (l->zb - l->za) * s1;
    return n;
  }
  if (const auto* a = std::get_if<Arco>(&g)) {
    const double v = geo::graus(varreduraArco(*a));
    return Arco{a->c, a->r, a->anguloInicial + v * s0, a->anguloInicial + v * s1};
  }
  if (const auto* c = std::get_if<Circulo>(&g)) {
    return Arco{c->c, c->r, 360.0 * s0, 360.0 * s1};
  }
  if (const auto* p = std::get_if<Polilinha>(&g)) {
    Polilinha n;
    n.elevacao = p->elevacao;
    double s = s0;
    while (s1 - s > 1e-9) {
      const double base = std::floor(s + 1e-12);
      const size_t i = size_t(base) % ps.size();
      const double uIni = s - base;
      const double fim = std::min(s1, base + 1);
      const double uFim = fim - base;
      const Prim& pr = ps[i];
      n.v.push_back(pr.em(uIni));
      n.bulge.push_back(pr.curva ? std::tan(pr.varia * (uFim - uIni) / 4) : 0.0);
      s = fim;
    }
    n.v.push_back(pontoEm(ps, std::fmod(s1, L) == 0 && s1 > 0 ? L : std::fmod(s1, L)));
    n.bulge.push_back(0);
    if (n.v.size() < 2) return std::nullopt;
    return n;
  }
  return std::nullopt;
}

}  // namespace

ResultadoAparar aparar(const Geometria& alvo, Vec2 clique, const std::vector<const Geometria*>& arestas) {
  ResultadoAparar r;
  bool ciclico = false;
  const auto ps = primitivas(alvo, ciclico);
  if (ps.empty()) return r;
  const double L = double(ps.size());

  // Valores de s onde as arestas cortam o objeto.
  std::vector<double> cortes;
  for (const Geometria* g : arestas) {
    bool c2 = false;
    const auto es = primitivas(*g, c2);
    for (size_t i = 0; i < ps.size(); ++i) {
      for (const Prim& e : es) {
        for (const Vec2& q : cruzamentos(ps[i], e)) {
          if (!arestaContem(e, q)) continue;
          const double u = parametro(ps[i], q);
          if (!dentroDe01(u)) continue;
          cortes.push_back(double(i) + std::clamp(u, 0.0, 1.0));
        }
      }
    }
  }
  // Num objeto aberto as pontas não são cortes; num cíclico, s = 0 e s = L são o mesmo ponto.
  for (double& c : cortes)
    if (ciclico && c >= L - 1e-9) c = 0;
  std::sort(cortes.begin(), cortes.end());
  cortes.erase(std::unique(cortes.begin(), cortes.end(), [](double x, double y) { return std::abs(x - y) <= 1e-9; }), cortes.end());
  if (!ciclico) std::erase_if(cortes, [&](double c) { return c <= 1e-9 || c >= L - 1e-9; });

  const double sc = parametroDoClique(ps, clique);
  if (cortes.empty()) {  // nada corta: o objeto sai inteiro
    r.mudou = true;
    return r;
  }

  if (!ciclico) {
    double lo = 0, hi = L;
    for (double c : cortes) {
      if (c < sc) lo = c;
      else if (c > sc) { hi = c; break; }
    }
    if (std::abs(lo - sc) <= 1e-12 || std::abs(hi - sc) <= 1e-12) return r;  // clique bem sobre um corte
    r.mudou = true;
    if (auto t = trecho(alvo, ps, 0, lo)) r.pedacos.push_back(*t);
    if (auto t = trecho(alvo, ps, hi, L)) r.pedacos.push_back(*t);
    return r;
  }

  if (cortes.size() < 2) return r;  // círculo ou polígono com um corte só: não há trecho a tirar
  // Cortes vizinhos ao clique, dando a volta se for preciso; fica o trecho de hi até lo (passando por L).
  double lo = cortes.back() - L, hi = cortes.front() + L;
  for (double c : cortes) {
    if (c < sc) lo = c;
    else if (c > sc) { hi = c; break; }
  }
  double ini = hi, fim = lo;
  if (ini >= L) ini -= L;
  if (fim < 0) fim += L;
  if (fim <= ini) fim += L;
  r.mudou = true;
  if (auto t = trecho(alvo, ps, ini, fim)) r.pedacos.push_back(*t);
  return r;
}

namespace {

/// Concordar (chanfro = false) ou chanfrar todos os vértices possíveis da polilinha.
CantosPolilinha cantosPolilinha(const Polilinha& p, bool chanfro, double raio, double d1, double d2) {
  CantosPolilinha r;
  const size_t n = p.v.size();
  auto bulge = [&](size_t i) { return i < p.bulge.size() ? p.bulge[i] : 0.0; };
  if (n < 3) { r.p = p; return r; }
  const size_t trechos = p.fechada ? n : n - 1;

  // Quanto cada vértice "come" de cada trecho vizinho (entrada e saída) e se o canto se faz.
  struct Canto { bool faz = false; double entra = 0, sai = 0, giro = 0; };
  std::vector<Canto> cs(n);
  for (size_t i = 0; i < n; ++i) {
    if (!p.fechada && (i == 0 || i == n - 1)) continue;
    const size_t a = (i + n - 1) % n, b = (i + 1) % n;
    if (bulge(a) != 0 || bulge(i) != 0) continue;  // só entre trechos retos
    const Vec2 u1 = p.v[i] - p.v[a], u2 = p.v[b] - p.v[i];
    const double l1 = geo::norma(u1), l2 = geo::norma(u2);
    if (l1 < 1e-12 || l2 < 1e-12) continue;
    const Vec2 e1 = u1 / l1, e2 = u2 / l2;
    const double giro = std::atan2(geo::vetorial(e1, e2), geo::escalar(e1, e2));  // deflexão com sinal
    if (std::abs(giro) < 1e-9 || std::abs(giro) > geo::PI - 1e-9) continue;     // colinear ou volta para trás
    Canto c;
    c.giro = giro;
    if (chanfro) { c.entra = d1; c.sai = d2; }
    else c.entra = c.sai = raio * std::tan(std::abs(giro) / 2);
    c.faz = true;
    cs[i] = c;
  }
  // Cada trecho precisa comportar o que as duas pontas comem; se não, os cantos das duas pontas não se fazem.
  for (size_t t = 0; t < trechos; ++t) {
    const size_t i = t, j = (t + 1) % n;
    const double comp = geo::distancia(p.v[i], p.v[j]);
    const double usa = (cs[i].faz ? cs[i].sai : 0) + (cs[j].faz ? cs[j].entra : 0);
    if (usa > comp + 1e-9) {
      if (cs[i].faz) { cs[i].faz = false; ++r.semEspaco; }
      if (cs[j].faz) { cs[j].faz = false; ++r.semEspaco; }
    }
  }
  r.p.fechada = p.fechada;
  r.p.elevacao = p.elevacao;
  for (size_t i = 0; i < n; ++i) {
    const Canto& c = cs[i];
    if (!c.faz) {
      r.p.v.push_back(p.v[i]);
      r.p.bulge.push_back(bulge(i));
      continue;
    }
    const size_t a = (i + n - 1) % n, b = (i + 1) % n;
    const Vec2 e1 = geo::unitario(p.v[i] - p.v[a]), e2 = geo::unitario(p.v[b] - p.v[i]);
    r.p.v.push_back(p.v[i] - e1 * c.entra);
    r.p.bulge.push_back(chanfro ? 0.0 : std::tan(c.giro / 4));
    r.p.v.push_back(p.v[i] + e2 * c.sai);
    r.p.bulge.push_back(0.0);
    ++r.feitos;
  }
  // Pontos repetidos (canto que come o trecho inteiro) somem, guardando o bulge do trecho que segue.
  Polilinha limpa;
  limpa.fechada = r.p.fechada;
  limpa.elevacao = r.p.elevacao;
  for (size_t k = 0; k < r.p.v.size(); ++k) {
    if (!limpa.v.empty() && geo::quase(limpa.v.back(), r.p.v[k], 1e-9)) { limpa.bulge.back() = r.p.bulge[k]; continue; }
    limpa.v.push_back(r.p.v[k]);
    limpa.bulge.push_back(r.p.bulge[k]);
  }
  if (limpa.fechada && limpa.v.size() > 1 && geo::quase(limpa.v.front(), limpa.v.back(), 1e-9)) {
    limpa.v.pop_back();
    limpa.bulge.pop_back();
  }
  r.p = std::move(limpa);
  return r;
}

}  // namespace

CantosPolilinha concordarPolilinha(const Polilinha& p, double raio) { return cantosPolilinha(p, false, std::max(0.0, raio), 0, 0); }
CantosPolilinha chanfrarPolilinha(const Polilinha& p, double d1, double d2) {
  return cantosPolilinha(p, true, 0, std::max(0.0, d1), std::max(0.0, d2));
}

ResultadoAparar quebrar(const Geometria& alvo, Vec2 p1, Vec2 p2) {
  ResultadoAparar r;
  bool ciclico = false;
  const auto ps = primitivas(alvo, ciclico);
  if (ps.empty()) return r;
  const double L = double(ps.size());
  double s1 = parametroDoClique(ps, p1), s2 = parametroDoClique(ps, p2);
  const bool noPonto = std::abs(s1 - s2) <= 1e-9;

  if (!ciclico) {
    if (s1 > s2) std::swap(s1, s2);
    auto a = trecho(alvo, ps, 0, s1);
    auto b = trecho(alvo, ps, s2, L);
    if (noPonto && (!a || !b)) return r;  // quebrar numa ponta não muda nada
    if (!a && !b && !noPonto) {           // os dois pontos cobrem o objeto inteiro: ele sai
      r.mudou = true;
      return r;
    }
    r.mudou = true;
    if (a) r.pedacos.push_back(*a);
    if (b) r.pedacos.push_back(*b);
    return r;
  }

  // Cíclico: fica o trecho de s2 até s1 dando a volta.
  if (noPonto) {
    if (!std::holds_alternative<Polilinha>(alvo)) return r;  // círculo não se quebra num ponto só
    if (auto t = trecho(alvo, ps, s1, s1 + L)) {
      r.mudou = true;
      r.pedacos.push_back(*t);
    }
    return r;
  }
  double fim = s1;
  if (fim <= s2) fim += L;
  if (auto t = trecho(alvo, ps, s2, fim)) {
    r.mudou = true;
    r.pedacos.push_back(*t);
  }
  return r;
}

namespace {

/// Objeto como cadeia de vértices com bulge (o último bulge é sempre 0).
struct Cadeia {
  std::vector<Vec2> v;
  std::vector<double> bulge;
  double elevacao = 0;
  Vec2 ini() const { return v.front(); }
  Vec2 fim() const { return v.back(); }
  void inverter() {
    const size_t n = v.size();
    std::vector<Vec2> nv(v.rbegin(), v.rend());
    std::vector<double> nb(n, 0.0);
    for (size_t k = 0; k + 1 < n; ++k) nb[k] = -bulge[n - 2 - k];
    v = std::move(nv);
    bulge = std::move(nb);
  }
};

std::optional<Cadeia> comoCadeia(const Geometria& g) {
  Cadeia c;
  if (const auto* l = std::get_if<Linha>(&g)) {
    if (geo::quase(l->a, l->b)) return std::nullopt;
    c.v = {l->a, l->b};
    c.bulge = {0, 0};
    c.elevacao = l->za;
    return c;
  }
  if (const auto* a = std::get_if<Arco>(&g)) {
    const double varre = varreduraArco(*a);
    if (varre >= DOIS_PI - 1e-12) return std::nullopt;
    const Vec2 p0 = a->c + Vec2{std::cos(geo::rad(a->anguloInicial)), std::sin(geo::rad(a->anguloInicial))} * a->r;
    const Vec2 p1 = a->c + Vec2{std::cos(geo::rad(a->anguloFinal)), std::sin(geo::rad(a->anguloFinal))} * a->r;
    c.v = {p0, p1};
    c.bulge = {std::tan(varre / 4), 0};
    return c;
  }
  if (const auto* p = std::get_if<Polilinha>(&g)) {
    if (p->fechada || p->v.size() < 2) return std::nullopt;
    c.v = p->v;
    c.bulge.assign(p->v.size(), 0.0);
    for (size_t i = 0; i + 1 < p->v.size() && i < p->bulge.size(); ++i) c.bulge[i] = p->bulge[i];
    c.elevacao = p->elevacao;
    return c;
  }
  return std::nullopt;
}

}  // namespace

std::optional<ResultadoUnir> unir(const std::vector<Geometria>& objetos, double tol) {
  if (objetos.size() < 2) return std::nullopt;

  // Caso 1: todas linhas, colineares e encostadas ou sobrepostas: uma linha só, de ponta a ponta.
  bool todasLinhas = true;
  for (const auto& g : objetos) todasLinhas = todasLinhas && std::holds_alternative<Linha>(g);
  if (todasLinhas) {
    const auto& l0 = std::get<Linha>(objetos[0]);
    const double comp = geo::distancia(l0.a, l0.b);
    if (comp > tol) {
      const Vec2 u = (l0.b - l0.a) / comp;
      const Vec2 n = geo::perpendicular(u);
      bool colineares = true;
      std::vector<std::pair<double, double>> faixas;
      for (const auto& g : objetos) {
        const auto& l = std::get<Linha>(g);
        colineares = colineares && std::abs(geo::escalar(l.a - l0.a, n)) <= tol && std::abs(geo::escalar(l.b - l0.a, n)) <= tol;
        double t0 = geo::escalar(l.a - l0.a, u), t1 = geo::escalar(l.b - l0.a, u);
        if (t0 > t1) std::swap(t0, t1);
        faixas.push_back({t0, t1});
      }
      if (colineares) {
        std::sort(faixas.begin(), faixas.end());
        bool continuo = true;
        double alcance = faixas[0].second;
        for (size_t i = 1; i < faixas.size(); ++i) {
          if (faixas[i].first > alcance + tol) continuo = false;
          alcance = std::max(alcance, faixas[i].second);
        }
        if (continuo) {
          ResultadoUnir r;
          Linha l = l0;
          l.a = l0.a + u * faixas.front().first;
          l.b = l0.a + u * alcance;
          l.zb = l.za;
          r.g = l;
          for (size_t i = 0; i < objetos.size(); ++i) r.usados.push_back(i);
          return r;
        }
      }
    }
  }

  // Caso 2: cadeia pelas pontas, crescendo para os dois lados a partir do primeiro objeto.
  std::vector<std::optional<Cadeia>> cs;
  for (const auto& g : objetos) cs.push_back(comoCadeia(g));
  if (!cs[0]) return std::nullopt;
  Cadeia cad = *cs[0];
  std::vector<bool> usado(objetos.size(), false);
  usado[0] = true;
  std::vector<size_t> ordem{0};
  auto fechada = [&] { return cad.v.size() > 2 && geo::distancia(cad.ini(), cad.fim()) <= tol; };
  bool cresceu = true;
  while (cresceu && !fechada()) {
    cresceu = false;
    for (size_t i = 1; i < cs.size() && !fechada(); ++i) {
      if (usado[i] || !cs[i]) continue;
      Cadeia c = *cs[i];
      if (geo::distancia(cad.fim(), c.ini()) <= tol || geo::distancia(cad.fim(), c.fim()) <= tol) {
        if (geo::distancia(cad.fim(), c.ini()) > tol) c.inverter();
        cad.bulge.back() = c.bulge.front();
        for (size_t k = 1; k < c.v.size(); ++k) {
          cad.v.push_back(c.v[k]);
          cad.bulge.push_back(c.bulge[k]);
        }
      } else if (geo::distancia(cad.ini(), c.fim()) <= tol || geo::distancia(cad.ini(), c.ini()) <= tol) {
        if (geo::distancia(cad.ini(), c.fim()) > tol) c.inverter();
        c.bulge.back() = cad.bulge.front();
        for (size_t k = 1; k < cad.v.size(); ++k) {
          c.v.push_back(cad.v[k]);
          c.bulge.push_back(cad.bulge[k]);
        }
        cad = std::move(c);
      } else {
        continue;
      }
      usado[i] = true;
      ordem.push_back(i);
      cresceu = true;
    }
  }
  if (ordem.size() < 2) return std::nullopt;
  // Vértices no meio de trechos retos e colineares somem (duas linhas em sequência viram um trecho só).
  for (size_t i = 1; i + 1 < cad.v.size();) {
    const Vec2 a = cad.v[i - 1], b = cad.v[i], c = cad.v[i + 1];
    const double ab = geo::distancia(a, b), bc = geo::distancia(b, c);
    const bool retos = cad.bulge[i - 1] == 0 && cad.bulge[i] == 0;
    if (retos && ab > tol && bc > tol && std::abs(geo::vetorial(b - a, c - b)) <= tol * (ab + bc) && geo::escalar(b - a, c - b) > 0) {
      cad.v.erase(cad.v.begin() + long(i));
      cad.bulge.erase(cad.bulge.begin() + long(i));
    } else {
      ++i;
    }
  }
  if (cad.v.size() == 2 && cad.bulge[0] == 0) {
    ResultadoUnir r;
    r.g = Linha{cad.v[0], cad.v[1], cad.elevacao, cad.elevacao};
    r.usados = ordem;
    std::sort(r.usados.begin(), r.usados.end());
    return r;
  }
  Polilinha p;
  p.elevacao = cad.elevacao;
  p.v = cad.v;
  p.bulge = cad.bulge;
  if (fechada()) {
    // O último vértice repete o primeiro: some, e o bulge do trecho que fecha fica no penúltimo.
    p.v.pop_back();
    p.bulge.pop_back();
    p.fechada = true;
  }
  ResultadoUnir r;
  r.g = p;
  r.usados = ordem;
  std::sort(r.usados.begin(), r.usados.end());
  return r;
}

std::optional<Geometria> estender(const Geometria& alvo, Vec2 clique, const std::vector<const Geometria*>& limites) {
  if (!std::holds_alternative<Linha>(alvo) && !std::holds_alternative<Arco>(alvo) && !std::holds_alternative<Polilinha>(alvo))
    return std::nullopt;
  bool ciclico = false;
  const auto ps = primitivas(alvo, ciclico);
  if (ps.empty() || ciclico) return std::nullopt;
  const double L = double(ps.size());
  const bool noFim = parametroDoClique(ps, clique) >= L / 2;
  const Prim& p = noFim ? ps.back() : ps.front();
  if (!p.curva && geo::quase(p.a, p.b)) return std::nullopt;

  // Quanto a ponta anda (em u da primitiva) até cada limite; fica o menor avanço positivo.
  std::optional<double> melhor;
  for (const Geometria* g : limites) {
    bool c2 = false;
    for (const Prim& e : primitivas(*g, c2)) {
      for (const Vec2& q : cruzamentos(p, e)) {
        if (!arestaContem(e, q)) continue;
        double avanco;
        if (!p.curva) {
          const double u = parametro(p, q);
          avanco = noFim ? u - 1 : -u;
        } else {
          // Ângulo além da ponta, no sentido em que o arco cresce (no fim) ou ao contrário (no início).
          const double sinal = p.varia >= 0 ? 1 : -1;
          const double ang = std::atan2(q.y - p.c.y, q.x - p.c.x);
          const double ponta = noFim ? p.a0 + p.varia : p.a0;
          const double d = normalizar((ang - ponta) * (noFim ? sinal : -sinal));
          if (d >= DOIS_PI - std::abs(p.varia) - 1e-9) continue;  // daria a volta por cima do próprio arco
          avanco = d / std::abs(p.varia);
        }
        if (avanco > 1e-9 && (!melhor || avanco < *melhor)) melhor = avanco;
      }
    }
  }
  if (!melhor) return std::nullopt;
  const double u = noFim ? 1 + *melhor : -*melhor;

  if (const auto* l = std::get_if<Linha>(&alvo)) {
    Linha n = *l;
    (noFim ? n.b : n.a) = p.em(u);
    return n;
  }
  if (const auto* a = std::get_if<Arco>(&alvo)) {
    Arco n = *a;
    const double v = geo::graus(varreduraArco(*a));
    if (noFim) n.anguloFinal = a->anguloInicial + v * u;
    else n.anguloInicial = a->anguloInicial + v * u;
    return n;
  }
  Polilinha n = std::get<Polilinha>(alvo);
  n.bulge.resize(n.v.size(), 0.0);
  if (noFim) {
    n.v.back() = p.em(u);
    if (p.curva) n.bulge[n.v.size() - 2] = std::tan(p.varia * u / 4);
  } else {
    n.v.front() = p.em(u);
    if (p.curva) n.bulge[0] = std::tan(p.varia * (1 - u) / 4);
  }
  return n;
}

namespace {

/// Vértice das duas linhas e a ponta de cada uma que fica (a do lado do clique).
struct Vertice {
  Vec2 v, fa, fb;
  bool aInvertida, bInvertida;  // a ponta que fica é a "a" da linha (então a linha nova vai de fa ao vértice)
};

std::optional<Vertice> vertice(const Linha& a, Vec2 ca, const Linha& b, Vec2 cb) {
  if (geo::quase(a.a, a.b) || geo::quase(b.a, b.b)) return std::nullopt;
  const auto ra = geo::Reta::porDoisPontos(a.a, a.b), rb = geo::Reta::porDoisPontos(b.a, b.b);
  const auto v = geo::intersecao(ra, rb);
  if (!v) return std::nullopt;
  const Prim pa = reta(a.a, a.b), pb = reta(b.a, b.b);
  const bool fa = parametro(pa, ca) < parametro(pa, *v);  // clique antes do vértice: fica a ponta "a"
  const bool fb = parametro(pb, cb) < parametro(pb, *v);
  Vertice r{*v, fa ? a.a : a.b, fb ? b.a : b.b, fa, fb};
  if (geo::quase(r.fa, r.v) || geo::quase(r.fb, r.v)) return std::nullopt;
  return r;
}

Linha refazer(const Linha& orig, bool pontaA, Vec2 fica, Vec2 nova) {
  Linha n = orig;
  if (pontaA) { n.a = fica; n.b = nova; }
  else { n.a = nova; n.b = fica; }
  return n;
}

}  // namespace

std::optional<Canto> concordarLinhas(const Linha& a, Vec2 ca, const Linha& b, Vec2 cb, double raio) {
  if (raio < 0) return std::nullopt;
  const auto vx = vertice(a, ca, b, cb);
  if (!vx) return std::nullopt;
  if (raio == 0) return Canto{refazer(a, vx->aInvertida, vx->fa, vx->v), refazer(b, vx->bInvertida, vx->fb, vx->v), std::nullopt};
  const auto k = geo::concordar(vx->fa, vx->v, vx->fb, raio);
  if (!k) return std::nullopt;
  // O arco vai de uma tangência à outra pelo lado menor (menos de meia volta), sempre anti-horário.
  double a1 = std::atan2(k->t1.y - k->centro.y, k->t1.x - k->centro.x);
  double a2 = std::atan2(k->t2.y - k->centro.y, k->t2.x - k->centro.x);
  if (normalizar(a2 - a1) > geo::PI) std::swap(a1, a2);
  return Canto{refazer(a, vx->aInvertida, vx->fa, k->t1), refazer(b, vx->bInvertida, vx->fb, k->t2),
               Arco{k->centro, raio, geo::graus(a1), geo::graus(a2)}};
}

std::optional<Canto> chanfrarLinhas(const Linha& a, Vec2 ca, const Linha& b, Vec2 cb, double d1, double d2) {
  if (d1 < 0 || d2 < 0) return std::nullopt;
  const auto vx = vertice(a, ca, b, cb);
  if (!vx) return std::nullopt;
  if (d1 == 0 && d2 == 0) return Canto{refazer(a, vx->aInvertida, vx->fa, vx->v), refazer(b, vx->bInvertida, vx->fb, vx->v), std::nullopt};
  if (d1 > geo::distancia(vx->fa, vx->v) + 1e-9 || d2 > geo::distancia(vx->fb, vx->v) + 1e-9) return std::nullopt;
  const Vec2 p1 = vx->v + geo::unitario(vx->fa - vx->v) * d1;
  const Vec2 p2 = vx->v + geo::unitario(vx->fb - vx->v) * d2;
  return Canto{refazer(a, vx->aInvertida, vx->fa, p1), refazer(b, vx->bInvertida, vx->fb, p2), Linha{p1, p2}};
}

std::vector<Vec2> intersecoes(const Geometria& a, const Geometria& b) {
  bool c1 = false, c2 = false;
  const auto pa = primitivas(a, c1), pb = primitivas(b, c2);
  std::vector<Vec2> out;
  for (const Prim& p : pa)
    for (const Prim& q : pb)
      for (const Vec2& x : cruzamentos(p, q))
        if (arestaContem(p, x) && arestaContem(q, x)) {
          bool repetido = false;
          for (const Vec2& y : out) repetido |= geo::quase(x, y, 1e-9);
          if (!repetido) out.push_back(x);
        }
  return out;
}

std::optional<Vec2> maisProximo(const Geometria& g, Vec2 p) {
  if (const auto* pt = std::get_if<Ponto>(&g)) return pt->p;
  if (const auto* t = std::get_if<Texto>(&g)) return t->p;
  bool ciclico = false;
  const auto ps = primitivas(g, ciclico);
  if (ps.empty()) return std::nullopt;
  return pontoEm(ps, parametroDoClique(ps, p));
}

}  // namespace alvs::doc
