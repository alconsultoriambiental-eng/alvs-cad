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
