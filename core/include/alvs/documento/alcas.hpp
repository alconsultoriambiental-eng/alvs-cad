#pragma once
// Alças (grips): os quadradinhos azuis que aparecem no objeto selecionado. Arrastar uma alça estica o objeto
// (move um vértice, muda o raio, refaz o arco) ou, na alça central, move o objeto inteiro.

#include <optional>
#include <vector>

#include "alvs/documento/documento.hpp"

namespace alvs::doc {

/// Pontos das alças do objeto, na ordem que `moverAlca` entende.
/// Linha: a, b, meio. Polilinha: vértices. Círculo: centro e quadrantes (0°, 90°, 180°, 270°).
/// Arco: início, meio, fim e centro. Ponto e texto: o ponto de inserção.
std::vector<geo::Vec2> alcas(const Geometria& g);

/// O objeto com a alça `indice` levada até `destino`. nullopt se o resultado seria degenerado
/// (linha de comprimento zero, raio zero, arco com três pontos alinhados).
std::optional<Geometria> moverAlca(const Geometria& g, size_t indice, geo::Vec2 destino);

/// Esticar (STRETCH): o que estiver inteiro na janela anda `delta`; nos demais, só os vértices e pontas
/// dentro da janela andam (o resto fica no lugar). Círculo, ponto e texto andam se o centro ou a inserção
/// estiver na janela. nullopt se nada muda ou se o resultado seria degenerado.
std::optional<Geometria> esticarNaJanela(const Geometria& g, const geo::Caixa& janela, geo::Vec2 delta);

/// Inclui um vértice na polilinha, no trecho reto mais perto de `p` (no pé da perpendicular).
/// nullopt se o trecho mais perto é curvo ou se o ponto cai em cima de um vértice que já existe.
std::optional<Polilinha> incluirVertice(const Polilinha& pl, geo::Vec2 p);

/// Tira o vértice `i`; o trecho que junta os vizinhos fica reto. nullopt se sobrariam menos de 2 vértices
/// (3 na polilinha fechada).
std::optional<Polilinha> tirarVertice(const Polilinha& pl, size_t i);

}  // namespace alvs::doc
