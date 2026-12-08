#pragma once
// Edificações em planta: paredes com espessura a partir do eixo (linha de centro).

#include <vector>

#include "alvs/geometria/analitica.hpp"

namespace alvs::doc {

/// Contorno da parede de espessura `espessura` em volta do eixo, com cantos em meia-esquadria.
/// Eixo aberto: um polígono fechado. Eixo fechado: dois (face externa e face interna).
/// Devolve vazio se o eixo tiver menos de 2 pontos ou a espessura não for positiva.
std::vector<std::vector<geo::Vec2>> contornoDeParede(const std::vector<geo::Vec2>& eixo, bool fechado, double espessura);

}  // namespace alvs::doc
