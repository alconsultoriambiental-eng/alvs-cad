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
/// Valor formatado com vírgula decimal (ex.: "12,50").
std::string valorCota(double v, int casas);

}  // namespace alvs::doc
