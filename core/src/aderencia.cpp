#include "alvs/documento/aderencia.hpp"

#include <cmath>

#include "alvs/documento/aparar.hpp"
#include "alvs/documento/operacoes.hpp"

namespace alvs::doc {
namespace {

using geo::Vec2;

template <class... Ts>
struct Visita : Ts... {
  using Ts::operator()...;
};
template <class... Ts>
Visita(Ts...) -> Visita<Ts...>;

Vec2 noCirculo(Vec2 c, double r, double graus) { return c + Vec2{std::cos(geo::rad(graus)), std::sin(geo::rad(graus))} * r; }

/// O ângulo (graus) está dentro do arco anti-horário de ini a fim?
bool noArco(double graus, double ini, double fim) {
  auto norm = [](double a) { a = std::fmod(a, 360.0); return a < 0 ? a + 360 : a; };
  const double v = norm(fim - ini), d = norm(graus - ini);
  return v == 0 || d <= v + 1e-9;
}

/// Desempate quando dois pontos coincidem: interseção e extremo antes de meio, quadrante etc.
int prioridade(TipoAderencia t) {
  switch (t) {
    case TipoAderencia::Intersecao: return 5;
    case TipoAderencia::Extremo: case TipoAderencia::No: case TipoAderencia::Insercao: return 4;
    case TipoAderencia::Centro: return 3;
    case TipoAderencia::Meio: case TipoAderencia::Quadrante: return 2;
    default: return 1;
  }
}

struct Candidatos {
  Vec2 cursor;
  double raio = 0;
  std::optional<Aderencia> melhor, proximo;
  double dMelhor = 1e300, dProximo = 1e300;
  void add(Vec2 p, TipoAderencia t) {
    const double d = geo::distancia(cursor, p);
    if (d > raio) return;
    if (t == TipoAderencia::Proximo) {
      if (d < dProximo) { dProximo = d; proximo = Aderencia{p, t}; }
    } else if (d < dMelhor - 1e-9 * raio || (d <= dMelhor + 1e-9 * raio && melhor && prioridade(t) > prioridade(melhor->tipo))) {
      dMelhor = std::min(d, dMelhor);
      melhor = Aderencia{p, t};
    }
  }
};

void pontosDo(const Entidade& e, const ModosAderencia& m, std::optional<Vec2> anterior, Candidatos& c) {
  using T = TipoAderencia;
  auto circulo = [&](Vec2 ctr, double r, std::optional<std::pair<double, double>> arco) {
    if (m.centro) c.add(ctr, T::Centro);
    if (m.quadrante)
      for (double a : {0.0, 90.0, 180.0, 270.0})
        if (!arco || noArco(a, arco->first, arco->second)) c.add(noCirculo(ctr, r, a), T::Quadrante);
    if (anterior && m.perpendicular && !geo::quase(*anterior, ctr)) {
      // Perpendicular a uma curva: o ponto da curva na reta que passa pelo centro.
      const Vec2 u = geo::unitario(*anterior - ctr);
      for (const Vec2 q : {ctr + u * r, ctr - u * r}) {
        const double ang = geo::graus(std::atan2(q.y - ctr.y, q.x - ctr.x));
        if (!arco || noArco(ang, arco->first, arco->second)) c.add(q, T::Perpendicular);
      }
    }
    if (anterior && m.tangente)
      for (const Vec2 q : geo::tangentesPorPonto(*anterior, geo::Circulo{ctr, r})) {
        const double ang = geo::graus(std::atan2(q.y - ctr.y, q.x - ctr.x));
        if (!arco || noArco(ang, arco->first, arco->second)) c.add(q, T::Tangente);
      }
  };
  auto segmento = [&](Vec2 a, Vec2 b) {
    if (m.extremo) { c.add(a, T::Extremo); c.add(b, T::Extremo); }
    if (m.meio) c.add((a + b) * 0.5, T::Meio);
    if (anterior && m.perpendicular && !geo::quase(a, b)) {
      const Vec2 pe = geo::projetar(*anterior, geo::Reta::porDoisPontos(a, b));
      const double t = geo::escalar(pe - a, b - a) / geo::escalar(b - a, b - a);
      if (t >= -1e-9 && t <= 1 + 1e-9) c.add(pe, T::Perpendicular);
    }
  };
  std::visit(Visita{
                 [&](const Ponto& p) { c.add(p.p, T::No); },
                 [&](const Texto& t) { c.add(t.p, T::Insercao); },
                 [&](const Linha& l) { segmento(l.a, l.b); },
                 [&](const Circulo& ci) { circulo(ci.c, ci.r, std::nullopt); },
                 [&](const Arco& a) {
                   const Vec2 p0 = noCirculo(a.c, a.r, a.anguloInicial), p1 = noCirculo(a.c, a.r, a.anguloFinal);
                   if (m.extremo) { c.add(p0, T::Extremo); c.add(p1, T::Extremo); }
                   double v = std::fmod(a.anguloFinal - a.anguloInicial, 360.0);
                   if (v <= 0) v += 360;
                   if (m.meio) c.add(noCirculo(a.c, a.r, a.anguloInicial + v / 2), T::Meio);
                   circulo(a.c, a.r, std::pair{a.anguloInicial, a.anguloFinal});
                 },
                 [&](const Polilinha& pl) {
                   const size_t n = pl.v.size();
                   const size_t trechos = pl.fechada ? n : (n ? n - 1 : 0);
                   if (n == 1 && m.extremo) c.add(pl.v[0], T::Extremo);
                   for (size_t i = 0; i < trechos; ++i) {
                     const Vec2 a = pl.v[i], b = pl.v[(i + 1) % n];
                     const double bulge = i < pl.bulge.size() ? pl.bulge[i] : 0.0;
                     if (bulge == 0 || geo::quase(a, b)) {
                       segmento(a, b);
                       continue;
                     }
                     if (m.extremo) { c.add(a, T::Extremo); c.add(b, T::Extremo); }
                     const auto t = trechoCurvo(a, b, bulge);
                     if (m.meio) {
                       const double meio = t.a0 + t.varia / 2;
                       c.add(t.c + Vec2{std::cos(meio), std::sin(meio)} * t.r, T::Meio);
                     }
                     if (m.centro) c.add(t.c, T::Centro);
                   }
                 },
             },
             e.g);
  if (m.proximo)
    if (auto q = maisProximo(e.g, c.cursor)) c.add(*q, T::Proximo);
}

}  // namespace

std::optional<Aderencia> aderir(const Documento& d, Vec2 cursor, double raio, std::optional<Vec2> anterior,
                                const ModosAderencia& m, const std::vector<Vec2>& extras) {
  Candidatos c;
  c.cursor = cursor;
  c.raio = raio;
  geo::Caixa busca;
  busca.incluir(cursor - Vec2{raio, raio});
  busca.incluir(cursor + Vec2{raio, raio});
  std::vector<const Entidade*> perto;
  d.naRegiao(busca, [&](const Entidade& e) {
    const Camada* cam = d.camada(e.camada);
    if (cam && !cam->visivel) return;
    pontosDo(e, m, anterior, c);  // inclui o centro de círculos cujo traçado está longe
    // Para as interseções, só os objetos cujo traçado passa perto do cursor.
    if (distancia(cursor, e.g) <= raio) perto.push_back(&e);
  });
  if (m.intersecao && perto.size() <= 200) {
    for (size_t i = 0; i < perto.size(); ++i)
      for (size_t j = i + 1; j < perto.size(); ++j)
        for (const Vec2& x : intersecoes(perto[i]->g, perto[j]->g)) c.add(x, TipoAderencia::Intersecao);
  }
  if (m.extremo)
    for (const Vec2& q : extras) c.add(q, TipoAderencia::Extremo);
  return c.melhor ? c.melhor : c.proximo;
}

const char* nomeAderencia(TipoAderencia t) {
  switch (t) {
    case TipoAderencia::Extremo: return "Extremo";
    case TipoAderencia::Meio: return "Meio";
    case TipoAderencia::Centro: return "Centro";
    case TipoAderencia::Quadrante: return "Quadrante";
    case TipoAderencia::Intersecao: return "Interseção";
    case TipoAderencia::Perpendicular: return "Perpendicular";
    case TipoAderencia::Tangente: return "Tangente";
    case TipoAderencia::Proximo: return "Mais próximo";
    case TipoAderencia::No: return "Ponto";
    case TipoAderencia::Insercao: return "Inserção";
  }
  return "";
}

}  // namespace alvs::doc
