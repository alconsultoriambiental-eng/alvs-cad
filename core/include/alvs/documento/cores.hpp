#pragma once
// Cores do índice ACI (AutoCAD Color Index), as 256 cores numeradas que o DXF usa.
// 1–9 são as cores básicas; 10–249 seguem a roda de matizes de 15 em 15 graus, com cinco níveis de brilho
// e duas saturações; 250–255 são cinzas. A 7 é branca na tela escura e preta no papel.

#include <cstdint>

namespace alvs::doc {

struct Rgb {
  std::uint8_t r = 0, g = 0, b = 0;
  bool operator==(const Rgb&) const = default;
};

/// Cor RGB de um índice ACI (1 a 255). Fora da faixa devolve a cor 7. `papel` troca a 7 (e a 255) por preto.
Rgb corAci(int indice, bool papel = false);

}  // namespace alvs::doc
