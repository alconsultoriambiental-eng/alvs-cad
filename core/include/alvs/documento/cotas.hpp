#pragma once
// Cotas (dimensões) no estilo da NBR 10126: linhas de chamada com afastamento da peça, linha de cota com
// traços oblíquos nas pontas e o valor acima da linha, legível de baixo ou da direita.
// As medidas do estilo são em milímetros do papel e viram unidades do desenho pela escala (desenho em metros).
// Nesta versão a cota é gravada como linhas e texto soltos (ainda não associativa).

#include <string>
#include <vector>

#include "alvs/documento/documento.hpp"

namespace alvs::doc {

struct EstiloCota {
  double escala = 100;        ///< 1:N da folha (o desenho em metros)
  double alturaTexto = 2.5;   ///< mm no papel
  double afastamento = 1.0;   ///< folga entre o objeto e a linha de chamada (mm)
  double alem = 2.0;          ///< quanto a linha de chamada passa da linha de cota (mm)
  double marca = 2.0;         ///< comprimento do traço oblíquo (mm)
  int casas = 2;              ///< casas decimais do valor
  /// Fator de mm do papel para unidades do desenho.
  double mm() const { return escala / 1000.0; }
};

/// Cota medida ao longo da direção `u` (unitária), com a linha de cota passando por `posicao`.
std::vector<Geometria> cota(geo::Vec2 p1, geo::Vec2 p2, geo::Vec2 posicao, geo::Vec2 u, const EstiloCota& e);
/// Cota alinhada (paralela a p1–p2).
std::vector<Geometria> cotaAlinhada(geo::Vec2 p1, geo::Vec2 p2, geo::Vec2 posicao, const EstiloCota& e);
/// Cota horizontal ou vertical, escolhida pela posição (como o DIMLINEAR do AutoCAD).
std::vector<Geometria> cotaLinear(geo::Vec2 p1, geo::Vec2 p2, geo::Vec2 posicao, const EstiloCota& e);
/// Cota de raio ("R 5,00") ou de diâmetro ("Ø 10,00") de um círculo ou arco de centro `c` e raio `r`, na direção
/// do centro para `posicao`. Com a posição fora do círculo, a linha sai para fora e o valor fica do lado de fora;
/// dentro, o valor fica sobre a linha, no meio do raio (ou no centro, no diâmetro). Setas abertas tocam o círculo.
std::vector<Geometria> cotaRaio(geo::Vec2 c, double r, geo::Vec2 posicao, const EstiloCota& e, bool diametro = false);
/// Cota angular pelo vértice `v` e um ponto em cada lado (`a` e `b`): arco de cota com centro no vértice passando
/// por `posicao`, cobrindo o ângulo (entre os lados) em que a posição está, com setas nas pontas e o valor em graus
/// ("45,00°") no meio do arco. Linhas de chamada prolongam os lados quando o arco passa além deles.
std::vector<Geometria> cotaAngular(geo::Vec2 v, geo::Vec2 a, geo::Vec2 b, geo::Vec2 posicao, const EstiloCota& e);
/// Valor formatado com vírgula decimal (ex.: "12,50").
std::string valorCota(double v, int casas);

}  // namespace alvs::doc
