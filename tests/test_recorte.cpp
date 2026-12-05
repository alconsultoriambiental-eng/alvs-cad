// Operações entre polígonos e faixa fechada (sobre o Clipper).

#include <cmath>

#include "alvs/geometria/poligono.hpp"
#include "alvs/geometria/recorte.hpp"
#include "teste.hpp"

using namespace alvs;
using geo::Aneis;
using geo::Vec2;

namespace {
std::vector<Vec2> quadrado(double x, double y, double lado) { return {{x, y}, {x + lado, y}, {x + lado, y + lado}, {x, y + lado}}; }
}  // namespace

TESTE("Recorte: interseção, união e diferença de dois quadrados sobrepostos") {
  const Aneis a{quadrado(0, 0, 10)}, b{quadrado(5, 5, 10)};
  PERTO(geo::areaAneis(geo::intersecao(a, b)), 25.0, 1e-6);
  PERTO(geo::areaAneis(geo::uniao(a, b)), 175.0, 1e-6);
  PERTO(geo::areaAneis(geo::diferenca(a, b)), 75.0, 1e-6);
  // Sem sobreposição: interseção vazia.
  VERIFICA(geo::intersecao(a, Aneis{quadrado(50, 50, 1)}).empty());
}

TESTE("Recorte: coordenadas UTM grandes mantêm a precisão e o sentido sai anti-horário") {
  const Aneis a{quadrado(500000, 9400000, 100)}, b{quadrado(500050, 9400000, 100)};
  const auto r = geo::intersecao(a, b);
  VERIFICA(r.size() == 1);
  PERTO(geo::areaAneis(r), 5000.0, 1e-3);
  if (!r.empty()) VERIFICA(geo::areaAssinada(r[0]) > 0);
}

TESTE("Recorte: buraco por par-ímpar e área do conjunto com buraco") {
  // Quadrado 20×20 com buraco 10×10 no meio, recortado pela metade direita.
  const Aneis lote{quadrado(0, 0, 20), quadrado(5, 5, 10)};
  PERTO(geo::areaAneis(geo::uniao(lote)), 300.0, 1e-6);
  PERTO(geo::areaAneis(geo::intersecao(lote, Aneis{quadrado(10, -10, 40)})), 150.0, 1e-6);
}

TESTE("Recorte: faixa fechada de linha (pontas redondas), de ponto (círculo) e de polígono") {
  // Linha de 100 m com faixa de 30 m: retângulo 100×60 mais um círculo de raio 30 (as duas pontas).
  const double esperado = 100 * 60 + geo::PI * 30 * 30;
  PERTO(geo::areaAneis(geo::faixaEmVolta(Aneis{{{0, 0}, {100, 0}}}, 30)), esperado, esperado * 1e-4);
  // Nascente: círculo de 50 m.
  const auto c = geo::faixaEmVolta(Aneis{{{500000, 9400000}}}, 50);
  VERIFICA(c.size() == 1);
  PERTO(geo::areaAneis(c), geo::PI * 2500, geo::PI * 2500 * 1e-4);
  // Polígono 10×10 crescendo 1: 100 + 4·10 + π.
  PERTO(geo::areaAneis(geo::faixaEmVolta(Aneis{quadrado(0, 0, 10)}, 1, true)), 140 + geo::PI, 1e-2);
  VERIFICA(geo::faixaEmVolta(Aneis{{{0, 0}, {1, 0}}}, 0).empty());
}

TESTE("Recorte: região fechada por linhas em volta de um ponto (contorno), com ilha e ponta solta") {
  // Quadrado 10 × 10 feito de quatro linhas que se tocam pelas pontas.
  geo::Aneis linhas{{{0, 0}, {10, 0}}, {{10, 0}, {10, 10}}, {{10, 10}, {0, 10}}, {{0, 10}, {0, 0}}};
  auto r = geo::regiaoFechadaEm(linhas, {5, 5});
  VERIFICA(r.size() == 1);
  VERIFICA(r[0].size() == 4);
  PERTO(geo::areaAssinada(r[0]), 100.0, 1e-9);  // vértices exatos, sentido anti-horário
  // Fora do quadrado não há região.
  VERIFICA(geo::regiaoFechadaEm(linhas, {20, 5}).empty());
  // Ponta solta para dentro não muda o contorno.
  linhas.push_back({{5, 0}, {5, 4}});
  r = geo::regiaoFechadaEm(linhas, {2, 8});
  VERIFICA(r.size() == 1);
  PERTO(geo::area(r[0]), 100.0, 1e-3);
  // Uma ilha (quadradinho 2 × 2) vira um anel horário.
  linhas.push_back({{6, 6}, {8, 6}, {8, 8}, {6, 8}, {6, 6}});
  r = geo::regiaoFechadaEm(linhas, {2, 8});
  VERIFICA(r.size() == 2);
  VERIFICA(geo::areaAssinada(r[1]) < 0);
  PERTO(geo::areaAneis(r), 96.0, 1e-3);
  // Clicando dentro da ilha, a região é a própria ilha.
  r = geo::regiaoFechadaEm(linhas, {7, 7});
  VERIFICA(r.size() == 1);
  PERTO(geo::areaAneis(r), 4.0, 1e-9);
  // Linhas que se cruzam (jogo da velha): a casa do meio sai com os cantos nos cruzamentos.
  geo::Aneis velha{{{-1, 3}, {10, 3}}, {{-1, 6}, {10, 6}}, {{3, -1}, {3, 10}}, {{6, -1}, {6, 10}}};
  r = geo::regiaoFechadaEm(velha, {4.5, 4.5});
  VERIFICA(r.size() == 1);
  PERTO(geo::areaAneis(r), 9.0, 1e-3);
  // Abertura de 1 m: não fecha.
  geo::Aneis aberto{{{0, 0}, {10, 0}, {10, 10}, {0, 10}, {0, 1}}};
  VERIFICA(geo::regiaoFechadaEm(aberto, {5, 5}).empty());
  // Coordenadas UTM grandes.
  geo::Aneis utm{{{500000, 7500000}, {500030, 7500000}, {500030, 7500020}, {500000, 7500020}, {500000, 7500000}}};
  r = geo::regiaoFechadaEm(utm, {500010, 7500010});
  VERIFICA(r.size() == 1 && r[0].size() == 4);
  PERTO(geo::areaAneis(r), 600.0, 1e-6);
}

TESTE("Recorte: dividir polígono por área com reta paralela (desmembramento)") {
  const std::vector<geo::Vec2> q{{0, 0}, {100, 0}, {100, 100}, {0, 100}};
  double t = 0;
  auto [parte, resto] = geo::dividirPorArea(q, {0, 0}, {1, 0}, {50, -1}, 2500, &t);
  PERTO(geo::areaAneis(parte), 2500.0, 0.05);
  PERTO(geo::areaAneis(resto), 7500.0, 0.05);
  PERTO(std::abs(t), 25.0, 1e-6);  // corte em y = 25
  // Lado oposto: a área fica em cima.
  auto [cima, baixo] = geo::dividirPorArea(q, {0, 0}, {1, 0}, {50, 200}, 1000);
  PERTO(geo::areaAneis(cima), 1000.0, 0.05);
  double ymin = 1e300;
  for (const auto& p : cima[0]) ymin = std::min(ymin, p.y);
  PERTO(ymin, 90.0, 1e-3);
  // Polígono em L (côncavo), corte vertical: a parte da esquerda com 3000 m².
  const std::vector<geo::Vec2> l{{0, 0}, {100, 0}, {100, 20}, {20, 20}, {20, 100}, {0, 100}};
  auto [esq, dir] = geo::dividirPorArea(l, {0, 0}, {0, 1}, {-5, 0}, 3000);
  PERTO(geo::areaAneis(esq), 3000.0, 0.05);
  PERTO(geo::areaAneis(esq) + geo::areaAneis(dir), 3600.0, 0.05);
  // Área impossível.
  VERIFICA(geo::dividirPorArea(q, {0, 0}, {1, 0}, {0, -1}, 20000).first.empty());
}
