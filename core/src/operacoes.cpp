#include "alvs/documento/operacoes.hpp"

#include <algorithm>
#include <cmath>

namespace alvs::doc {
namespace {

template <class... Ts>
struct Visita : Ts... {
  using Ts::operator()...;
};
template <class... Ts>
Visita(Ts...) -> Visita<Ts...>;

constexpr double PASSO_CURVA = geo::PI / 36;  // 5°

double normalizar(double graus) {
  graus = std::fmod(graus, 360.0);
  return graus < 0 ? graus + 360 : graus;
}

/// Ângulo (rad) dentro da varredura que começa em a0 e varia `varia` (com sinal)?
bool naVarredura(double ang, double a0, double varia) {
  double rel = varia >= 0 ? ang - a0 : a0 - ang;
  rel = std::fmod(rel, 2 * geo::PI);
  if (rel < 0) rel += 2 * geo::PI;
  return rel <= std::abs(varia) + 1e-12;
}

double distanciaArco(geo::Vec2 p, geo::Vec2 c, double r, double a0, double varia) {
  const double ang = std::atan2(p.y - c.y, p.x - c.x);
  if (naVarredura(ang, a0, varia)) return std::abs(geo::distancia(p, c) - r);
  const geo::Vec2 i = c + geo::Vec2{std::cos(a0), std::sin(a0)} * r;
  const geo::Vec2 f = c + geo::Vec2{std::cos(a0 + varia), std::sin(a0 + varia)} * r;
  return std::min(geo::distancia(p, i), geo::distancia(p, f));
}

void amostrarArco(std::vector<geo::Vec2>& out, geo::Vec2 c, double r, double a0, double varia, bool incluirInicio) {
  const int n = std::max(1, int(std::ceil(std::abs(varia) / PASSO_CURVA)));
  for (int k = incluirInicio ? 0 : 1; k <= n; ++k) {
    const double t = a0 + varia * k / n;
    out.push_back(c + geo::Vec2{std::cos(t), std::sin(t)} * r);
  }
}

double varreduraArco(const Arco& a) {
  double v = normalizar(a.anguloFinal) - normalizar(a.anguloInicial);
  if (v <= 0) v += 360;
  return geo::rad(v);
}

std::vector<geo::Vec2> cantosTexto(const Texto& t) {
  const double w = 0.6 * t.altura * double(t.conteudo.size());
  const double r = geo::rad(t.rotacao);
  std::vector<geo::Vec2> v;
  for (geo::Vec2 q : {geo::Vec2{0, 0}, geo::Vec2{w, 0}, geo::Vec2{w, t.altura}, geo::Vec2{0, t.altura}})
    v.push_back(t.p + geo::girar(q, r));
  return v;
}

bool dentro(geo::Vec2 p, const geo::Caixa& c) { return p.x >= c.min.x && p.x <= c.max.x && p.y >= c.min.y && p.y <= c.max.y; }

bool segmentoTocaCaixa(geo::Vec2 a, geo::Vec2 b, const geo::Caixa& c) {
  if (dentro(a, c) || dentro(b, c)) return true;
  // Recorte de Liang–Barsky: existe trecho do segmento dentro da caixa?
  double t0 = 0, t1 = 1;
  const double dx = b.x - a.x, dy = b.y - a.y;
  const double p[4] = {-dx, dx, -dy, dy};
  const double q[4] = {a.x - c.min.x, c.max.x - a.x, a.y - c.min.y, c.max.y - a.y};
  for (int i = 0; i < 4; ++i) {
    if (p[i] == 0) {
      if (q[i] < 0) return false;
      continue;
    }
    const double r = q[i] / p[i];
    if (p[i] < 0) t0 = std::max(t0, r);
    else t1 = std::min(t1, r);
    if (t0 > t1) return false;
  }
  return true;
}

}  // namespace

// ------------------------------------------------------------------ transformação afim

Afim Afim::translacao(geo::Vec2 delta) { return {1, 0, 0, 1, delta.x, delta.y}; }

Afim Afim::rotacao(geo::Vec2 o, double rad) {
  const double c = std::cos(rad), s = std::sin(rad);
  return {c, -s, s, c, o.x - c * o.x + s * o.y, o.y - s * o.x - c * o.y};
}

Afim Afim::escala(geo::Vec2 o, double f) { return {f, 0, 0, f, o.x * (1 - f), o.y * (1 - f)}; }

Afim Afim::espelho(geo::Vec2 p1, geo::Vec2 p2) {
  const geo::Vec2 u = geo::unitario(p2 - p1);
  // Reflexão pela direção u: R = 2·u·uᵀ − I, aplicada em relação a p1.
  const double a = 2 * u.x * u.x - 1, b = 2 * u.x * u.y, d = 2 * u.y * u.y - 1;
  return {a, b, b, d, p1.x - a * p1.x - b * p1.y, p1.y - b * p1.x - d * p1.y};
}

double Afim::fator() const { return std::sqrt(std::abs(determinante())); }

TrechoCurvo trechoCurvo(geo::Vec2 a, geo::Vec2 b, double bulge) {
  const double varia = 4 * std::atan(bulge);
  const double corda = geo::distancia(a, b);
  const double r = corda / (2 * std::sin(std::abs(varia) / 2));
  const geo::Vec2 meio = (a + b) * 0.5, dir = geo::unitario(b - a);
  const double h = r * std::cos(std::abs(varia) / 2);
  // Bulge positivo = anti-horário: o centro fica à esquerda de a→b (h fica negativo além de meia volta).
  const geo::Vec2 c = meio + geo::perpendicular(dir) * (bulge > 0 ? h : -h);
  return {c, r, std::atan2(a.y - c.y, a.x - c.x), varia};
}

namespace {
double aberturaArco(const Arco& a) {
  double v = std::fmod(a.anguloFinal - a.anguloInicial, 360.0);
  if (v <= 0) v += 360;
  return geo::rad(v);
}
}  // namespace

double comprimento(const Geometria& g) {
  if (const auto* l = std::get_if<Linha>(&g)) return geo::distancia(l->a, l->b);
  if (const auto* c = std::get_if<Circulo>(&g)) return 2 * geo::PI * c->r;
  if (const auto* a = std::get_if<Arco>(&g)) return a->r * aberturaArco(*a);
  if (std::holds_alternative<Polilinha>(g)) {
    double t = 0;
    for (const auto& parte : explodir(g)) t += comprimento(parte);
    return t;
  }
  return 0;
}

std::optional<geo::Vec2> pontoNaDistancia(const Geometria& g, double d) {
  const double total = comprimento(g);
  if (!(total > 0) || d < -1e-9 || d > total + 1e-9) return std::nullopt;
  d = std::clamp(d, 0.0, total);
  if (const auto* l = std::get_if<Linha>(&g)) return l->a + (l->b - l->a) * (d / total);
  if (const auto* c = std::get_if<Circulo>(&g)) {
    const double t = d / c->r;
    return c->c + geo::Vec2{std::cos(t), std::sin(t)} * c->r;
  }
  if (const auto* a = std::get_if<Arco>(&g)) {
    const double t = geo::rad(a->anguloInicial) + d / a->r;
    return a->c + geo::Vec2{std::cos(t), std::sin(t)} * a->r;
  }
  if (const auto* pl = std::get_if<Polilinha>(&g)) {
    // Percorre os trechos na ordem dos vértices (o arco explodido pode estar invertido: trata o curvo aqui).
    const size_t n = pl->v.size(), trechos = pl->fechada ? n : n - 1;
    double base = 0;
    for (size_t i = 0; i < trechos; ++i) {
      const geo::Vec2 a = pl->v[i], b = pl->v[(i + 1) % n];
      const double bulge = i < pl->bulge.size() ? pl->bulge[i] : 0.0;
      double len = 0;
      TrechoCurvo t{};
      if (std::abs(bulge) < 1e-12) len = geo::distancia(a, b);
      else { t = trechoCurvo(a, b, bulge); len = t.r * std::abs(t.varia); }
      if (len <= 0) continue;
      if (d <= base + len + 1e-12 || i + 1 == trechos) {
        const double f = std::clamp((d - base) / len, 0.0, 1.0);
        if (std::abs(bulge) < 1e-12) return a + (b - a) * f;
        const double ang = t.a0 + t.varia * f;
        return t.c + geo::Vec2{std::cos(ang), std::sin(ang)} * t.r;
      }
      base += len;
    }
  }
  return std::nullopt;
}

std::vector<Geometria> explodir(const Geometria& g) {
  std::vector<Geometria> r;
  const auto* pl = std::get_if<Polilinha>(&g);
  if (!pl || pl->v.size() < 2) return r;
  const size_t n = pl->v.size(), trechos = pl->fechada ? n : n - 1;
  for (size_t i = 0; i < trechos; ++i) {
    const geo::Vec2 a = pl->v[i], b = pl->v[(i + 1) % n];
    if (geo::quase(a, b)) continue;
    const double bulge = i < pl->bulge.size() ? pl->bulge[i] : 0.0;
    if (std::abs(bulge) < 1e-12) {
      r.emplace_back(std::in_place_type<Linha>, a, b, 0.0, 0.0);
      continue;
    }
    const auto t = trechoCurvo(a, b, bulge);
    // Arco do documento é anti-horário em graus: um trecho horário vira o mesmo arco percorrido ao contrário.
    const double i0 = t.varia > 0 ? t.a0 : t.a0 + t.varia, i1 = t.varia > 0 ? t.a0 + t.varia : t.a0;
    r.emplace_back(std::in_place_type<Arco>, t.c, t.r, geo::graus(i0), geo::graus(i1));
  }
  return r;
}

Geometria transformar(const Geometria& g, const Afim& t) {
  const double f = t.fator();
  return std::visit(
      Visita{
          [&](const Ponto& p) -> Geometria { return Ponto{t(p.p), p.z}; },
          [&](const Linha& l) -> Geometria { return Linha{t(l.a), t(l.b), l.za, l.zb}; },
          [&](const Polilinha& pl) -> Geometria {
            Polilinha r = pl;
            for (auto& v : r.v) v = t(v);
            if (t.inverte())
              for (auto& b : r.bulge) b = -b;
            return r;
          },
          [&](const Circulo& c) -> Geometria { return Circulo{t(c.c), c.r * f}; },
          [&](const Arco& a) -> Geometria {
            const geo::Vec2 c = t(a.c);
            auto angDe = [&](double graus) {
              const geo::Vec2 q = t(a.c + geo::Vec2{std::cos(geo::rad(graus)), std::sin(geo::rad(graus))});
              return normalizar(geo::graus(std::atan2(q.y - c.y, q.x - c.x)));
            };
            const double i = angDe(a.anguloInicial), fim = angDe(a.anguloFinal);
            // Espelhar inverte o sentido: o arco anti-horário passa a ir do antigo final ao antigo início.
            return t.inverte() ? Arco{c, a.r * f, fim, i} : Arco{c, a.r * f, i, fim};
          },
          [&](const Texto& tx) -> Geometria {
            Texto r = tx;
            r.altura = tx.altura * f;
            const double rot = geo::rad(tx.rotacao);
            const geo::Vec2 dir{std::cos(rot), std::sin(rot)}, cima{-std::sin(rot), std::cos(rot)};
            const geo::Vec2 d2 = t.linear(dir);
            if (!t.inverte()) {
              r.p = t(tx.p);
              r.rotacao = normalizar(geo::graus(std::atan2(d2.y, d2.x)));
              return r;
            }
            // Espelhado: lê-se ao longo da base refletida, ancorado no canto que fica embaixo à esquerda.
            const double w = 0.6 * tx.altura * double(tx.conteudo.size());
            const double angA = std::atan2(d2.y, d2.x);
            if (std::cos(angA) >= -1e-9) {
              r.p = t(tx.p + cima * tx.altura);
              r.rotacao = normalizar(geo::graus(angA));
            } else {
              r.p = t(tx.p + dir * w);
              r.rotacao = normalizar(geo::graus(angA) + 180);
            }
            return r;
          },
      },
      g);
}

// ------------------------------------------------------------------ distância e janelas

double distancia(geo::Vec2 p, const Geometria& g) {
  return std::visit(
      Visita{
          [&](const Ponto& q) { return geo::distancia(p, q.p); },
          [&](const Linha& l) { return geo::distancia(p, geo::Segmento{l.a, l.b}); },
          [&](const Polilinha& pl) {
            double m = 1e300;
            const size_t n = pl.v.size();
            if (n == 1) return geo::distancia(p, pl.v[0]);
            const size_t trechos = pl.fechada ? n : (n ? n - 1 : 0);
            for (size_t i = 0; i < trechos; ++i) {
              const geo::Vec2 a = pl.v[i], b = pl.v[(i + 1) % n];
              const double bulge = i < pl.bulge.size() ? pl.bulge[i] : 0;
              if (bulge == 0 || geo::quase(a, b)) {
                m = std::min(m, geo::distancia(p, geo::Segmento{a, b}));
              } else {
                const auto t = trechoCurvo(a, b, bulge);
                m = std::min(m, distanciaArco(p, t.c, t.r, t.a0, t.varia));
              }
            }
            return m;
          },
          [&](const Circulo& c) { return std::abs(geo::distancia(p, c.c) - c.r); },
          [&](const Arco& a) { return distanciaArco(p, a.c, a.r, geo::rad(a.anguloInicial), varreduraArco(a)); },
          [&](const Texto& t) {
            // Dentro do retângulo do texto conta como em cima dele.
            const auto v = cantosTexto(t);
            bool fora = false;
            for (int i = 0; i < 4; ++i)
              if (geo::vetorial(v[(i + 1) % 4] - v[i], p - v[i]) < 0) fora = true;
            if (!fora) return 0.0;
            double m = 1e300;
            for (int i = 0; i < 4; ++i) m = std::min(m, geo::distancia(p, geo::Segmento{v[i], v[(i + 1) % 4]}));
            return m;
          },
      },
      g);
}

std::vector<std::vector<geo::Vec2>> tracado(const Geometria& g) {
  std::vector<std::vector<geo::Vec2>> out(1);
  auto& v = out[0];
  std::visit(Visita{
                 [&](const Ponto& q) { v.push_back(q.p); },
                 [&](const Linha& l) { v = {l.a, l.b}; },
                 [&](const Polilinha& pl) {
                   const size_t n = pl.v.size();
                   if (n == 0) return;
                   v.push_back(pl.v[0]);
                   const size_t trechos = pl.fechada ? n : n - 1;
                   for (size_t i = 0; i < trechos; ++i) {
                     const geo::Vec2 a = pl.v[i], b = pl.v[(i + 1) % n];
                     const double bulge = i < pl.bulge.size() ? pl.bulge[i] : 0;
                     if (bulge == 0 || geo::quase(a, b)) { v.push_back(b); continue; }
                     const auto t = trechoCurvo(a, b, bulge);
                     amostrarArco(v, t.c, t.r, t.a0, t.varia, false);
                     v.back() = b;  // fecha exatamente no vértice
                   }
                 },
                 [&](const Circulo& c) { amostrarArco(v, c.c, c.r, 0, 2 * geo::PI, true); },
                 [&](const Arco& a) { amostrarArco(v, a.c, a.r, geo::rad(a.anguloInicial), varreduraArco(a), true); },
                 [&](const Texto& t) {
                   v = cantosTexto(t);
                   v.push_back(v.front());
                 },
             },
             g);
  return out;
}

bool dentroDaJanela(const Geometria& g, const geo::Caixa& janela) {
  for (const auto& parte : tracado(g))
    for (const auto& p : parte)
      if (!dentro(p, janela)) return false;
  return true;
}

bool tocaJanela(const Geometria& g, const geo::Caixa& janela) {
  if (!caixa(g).cruza(janela)) return false;
  for (const auto& parte : tracado(g)) {
    if (parte.size() == 1 && dentro(parte[0], janela)) return true;
    for (size_t i = 1; i < parte.size(); ++i)
      if (segmentoTocaCaixa(parte[i - 1], parte[i], janela)) return true;
  }
  // Texto: a janela pode estar inteira dentro do retângulo das letras.
  if (std::holds_alternative<Texto>(g)) return distancia(janela.centro(), g) == 0;
  return false;
}

// ------------------------------------------------------------------ deslocamento paralelo (offset)

std::optional<Geometria> deslocar(const Geometria& g, double dist, geo::Vec2 lado) {
  if (!(dist > 0)) return std::nullopt;
  return std::visit(
      Visita{
          [&](const Ponto&) -> std::optional<Geometria> { return std::nullopt; },
          [&](const Texto&) -> std::optional<Geometria> { return std::nullopt; },
          [&](const Linha& l) -> std::optional<Geometria> {
            if (geo::quase(l.a, l.b)) return std::nullopt;
            const geo::Vec2 n = geo::perpendicular(geo::unitario(l.b - l.a));
            const double s = geo::vetorial(l.b - l.a, lado - l.a) >= 0 ? 1 : -1;
            return Linha{l.a + n * (dist * s), l.b + n * (dist * s), l.za, l.zb};
          },
          [&](const Circulo& c) -> std::optional<Geometria> {
            const double r = geo::distancia(lado, c.c) > c.r ? c.r + dist : c.r - dist;
            if (!(r > 1e-12)) return std::nullopt;
            return Circulo{c.c, r};
          },
          [&](const Arco& a) -> std::optional<Geometria> {
            const double r = geo::distancia(lado, a.c) > a.r ? a.r + dist : a.r - dist;
            if (!(r > 1e-12)) return std::nullopt;
            return Arco{a.c, r, a.anguloInicial, a.anguloFinal};
          },
          [&](const Polilinha& pl) -> std::optional<Geometria> {
            const size_t n = pl.v.size();
            if (n < 2) return std::nullopt;
            struct Trecho {
              geo::Vec2 s, e;
              double bulge;
            };
            std::vector<Trecho> tr;
            const size_t qt = pl.fechada ? n : n - 1;
            for (size_t i = 0; i < qt; ++i) {
              const geo::Vec2 a = pl.v[i], b = pl.v[(i + 1) % n];
              if (geo::quase(a, b)) continue;  // vértices repetidos não têm direção
              tr.push_back({a, b, i < pl.bulge.size() ? pl.bulge[i] : 0});
            }
            if (tr.empty()) return std::nullopt;

            // Lado: o do trecho mais próximo do ponto indicado. o > 0 = à esquerda do sentido da polilinha.
            size_t k = 0;
            double dk = 1e300;
            for (size_t i = 0; i < tr.size(); ++i) {
              Polilinha um{{tr[i].s, tr[i].e}, {tr[i].bulge, 0}, false, 0};
              const double d = distancia(lado, Geometria{um});
              if (d < dk) { dk = d; k = i; }
            }
            bool esquerda;
            if (tr[k].bulge == 0) {
              esquerda = geo::vetorial(tr[k].e - tr[k].s, lado - tr[k].s) >= 0;
            } else {
              const auto t = trechoCurvo(tr[k].s, tr[k].e, tr[k].bulge);
              const bool dentroCurva = geo::distancia(lado, t.c) < t.r;
              esquerda = dentroCurva == (tr[k].bulge > 0);
            }
            const double o = esquerda ? dist : -dist;

            for (auto& t : tr) {
              if (t.bulge == 0) {
                const geo::Vec2 nn = geo::perpendicular(geo::unitario(t.e - t.s)) * o;
                t.s = t.s + nn;
                t.e = t.e + nn;
              } else {
                const auto c = trechoCurvo(t.s, t.e, t.bulge);
                // Arco anti-horário (bulge > 0) tem o centro à esquerda: deslocar para a esquerda encolhe o raio.
                const double r = t.bulge > 0 ? c.r - o : c.r + o;
                if (!(r > 1e-9)) return std::nullopt;
                t.s = c.c + geo::unitario(t.s - c.c) * r;
                t.e = c.c + geo::unitario(t.e - c.c) * r;
              }
            }
            // Emendas entre trechos retos: prolonga os dois até se encontrarem (canto vivo).
            const size_t m = tr.size();
            const size_t emendas = pl.fechada ? m : m - 1;
            for (size_t i = 0; i < emendas; ++i) {
              Trecho& a = tr[i];
              Trecho& b = tr[(i + 1) % m];
              if (a.bulge != 0 || b.bulge != 0) continue;
              if (auto j = geo::intersecao(geo::Reta::porDoisPontos(a.s, a.e), geo::Reta::porDoisPontos(b.s, b.e))) {
                a.e = *j;
                b.s = *j;
              }
            }
            Polilinha r;
            r.fechada = pl.fechada;
            r.elevacao = pl.elevacao;
            r.v.push_back(tr[0].s);
            for (const auto& t : tr) {
              if (!geo::quase(r.v.back(), t.s, 1e-9)) {  // emenda curva desencontrada: liga com um trecho reto
                r.bulge.push_back(0);
                r.v.push_back(t.s);
              }
              r.bulge.push_back(t.bulge);
              r.v.push_back(t.e);
            }
            if (pl.fechada) {
              if (geo::quase(r.v.back(), r.v.front(), 1e-9)) r.v.pop_back();
              else r.bulge.push_back(0);
            } else {
              r.bulge.push_back(0);
            }
            return Geometria{r};
          },
      },
      g);
}

std::optional<Geometria> inverter(const Geometria& g) {
  if (const auto* l = std::get_if<Linha>(&g)) return Geometria{Linha{l->b, l->a, l->zb, l->za}};
  const auto* pl = std::get_if<Polilinha>(&g);
  if (!pl || pl->v.size() < 2) return std::nullopt;
  const size_t n = pl->v.size();
  auto bulge = [&](size_t i) { return pl->bulge.size() == n ? pl->bulge[i] : 0.0; };
  Polilinha r = *pl;
  r.bulge.assign(n, 0.0);
  // O trecho k da invertida é o trecho n-2-k da original percorrido ao contrário: a curvatura troca de sinal.
  for (size_t k = 0; k < n; ++k) {
    r.v[k] = pl->v[n - 1 - k];
    if (k + 1 < n) r.bulge[k] = -bulge(n - 2 - k);
  }
  r.bulge[n - 1] = pl->fechada ? -bulge(n - 1) : 0.0;  // fechamento: de v[n-1] para v[0], ao contrário
  return Geometria{std::move(r)};
}

std::optional<Geometria> alongar(const Geometria& g, geo::Vec2 perto, double delta) {
  // Move a ponta `p` de um trecho reto que vem de `q`; nullopt se o trecho sumiria.
  auto moverPonta = [&](geo::Vec2 q, geo::Vec2& p) {
    const double l = geo::norma(p - q);
    if (!(l > 0) || !(l + delta > 1e-9)) return false;
    p = q + (p - q) * ((l + delta) / l);
    return true;
  };
  if (const auto* l = std::get_if<Linha>(&g)) {
    Linha r = *l;
    const bool fim = geo::norma(perto - l->b) < geo::norma(perto - l->a);
    if (!(fim ? moverPonta(r.a, r.b) : moverPonta(r.b, r.a))) return std::nullopt;
    return Geometria{r};
  }
  if (const auto* a = std::get_if<Arco>(&g)) {
    if (!(a->r > 0)) return std::nullopt;
    const double abertura = aberturaArco(*a), dAng = delta / a->r;
    if (!(abertura + dAng > 1e-12) || abertura + dAng >= 2 * geo::PI) return std::nullopt;
    const geo::Vec2 ini = a->c + geo::Vec2{std::cos(geo::rad(a->anguloInicial)), std::sin(geo::rad(a->anguloInicial))} * a->r;
    const geo::Vec2 fim = a->c + geo::Vec2{std::cos(geo::rad(a->anguloFinal)), std::sin(geo::rad(a->anguloFinal))} * a->r;
    Arco r = *a;
    // Anti-horário: o fim avança somando ângulo; o início avança subtraindo.
    if (geo::norma(perto - fim) < geo::norma(perto - ini)) r.anguloFinal += geo::graus(dAng);
    else r.anguloInicial -= geo::graus(dAng);
    return Geometria{r};
  }
  if (const auto* pl = std::get_if<Polilinha>(&g)) {
    const size_t n = pl->v.size();
    if (pl->fechada || n < 2) return std::nullopt;
    auto bulge = [&](size_t i) { return pl->bulge.size() == n ? pl->bulge[i] : 0.0; };
    Polilinha r = *pl;
    const bool fim = geo::norma(perto - pl->v[n - 1]) < geo::norma(perto - pl->v[0]);
    if (fim ? bulge(n - 2) != 0 : bulge(0) != 0) return std::nullopt;  // ponta curva: fica para depois
    if (!(fim ? moverPonta(r.v[n - 2], r.v[n - 1]) : moverPonta(r.v[1], r.v[0]))) return std::nullopt;
    return Geometria{std::move(r)};
  }
  return std::nullopt;
}

}  // namespace alvs::doc
