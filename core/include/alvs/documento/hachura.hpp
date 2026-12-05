#pragma once
// Hachura (HATCH) por linhas paralelas recortadas pelos contornos, com a regra par-ímpar:
// um contorno dentro de outro vira ilha (fica sem hachura), como no modo normal do AutoCAD.
// Nesta versão a hachura é gravada como linhas soltas (ainda não associativa ao contorno).

#include <vector>

#include "alvs/documento/documento.hpp"

namespace alvs::doc {

struct EstiloHachura {
  double angulo = 45;       ///< graus, anti-horário a partir do eixo x
  double espacamento = 1;   ///< distância entre as linhas, em unidades do desenho
  bool cruzada = false;     ///< acrescenta a família perpendicular (padrão em xadrez)
};

/// Contornos fechados aceitos: círculo e polilinha fechada (com trechos curvos).
bool contornoFechado(const Geometria& g);

/// Linhas da hachura dentro dos contornos (os que não são fechados são ignorados).
/// `limite` protege contra espaçamentos pequenos demais: passando dele, devolve vazio.
std::vector<Linha> hachurar(const std::vector<Geometria>& contornos, const EstiloHachura& e, size_t limite = 50000);

}  // namespace alvs::doc
