#pragma once
// Folha de papel e enquadramento do desenho nela: a base comum de toda saída impressa (PDF, SVG, PNG).
// Formatos da série A conforme a ABNT NBR 10068. O desenho é considerado em metros; a escala 1:N
// põe N metros do desenho em 1 metro de papel (1:500 → 2 mm de papel por metro).

#include <optional>
#include <string>

#include "alvs/documento/documento.hpp"

namespace alvs::folha {

struct Folha {
  std::string nome;
  double largura = 0, altura = 0;  ///< mm, já na orientação escolhida
};

/// "A0" a "A4" em paisagem (ou retrato). Nome desconhecido → A3.
Folha formatoA(const std::string& nome, bool retrato = false);

/// Como o desenho cabe na folha: ponto do papel (mm, origem embaixo à esquerda) = origem + (p − base) × mmPorUnidade.
struct Enquadramento {
  Folha folha;
  double margem = 10;        ///< mm
  double mmPorUnidade = 1;   ///< escala efetiva
  geo::Vec2 base;            ///< ponto do desenho que vai para `origem`
  geo::Vec2 origem;          ///< mm na folha
  double escalaN() const { return 1000.0 / mmPorUnidade; }  ///< N de 1:N, com o desenho em metros
  geo::Vec2 papel(geo::Vec2 p) const { return origem + (p - base) * mmPorUnidade; }
};

/// Centraliza a região na folha. Sem escala, ajusta à área útil (folha menos margens);
/// com escala 1:N, usa essa escala mesmo que o desenho não caiba (o que sobra fica fora da folha).
Enquadramento enquadrar(const geo::Caixa& regiao, const Folha& f, std::optional<double> escalaN = std::nullopt,
                        double margem = 10);

/// Orientação que aproveita melhor a folha para a região (paisagem se ela for mais larga que alta).
bool melhorRetrato(const geo::Caixa& regiao);

}  // namespace alvs::folha
