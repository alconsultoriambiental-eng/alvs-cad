#pragma once
// Aderência a objetos (OSNAP): o ponto notável mais perto do cursor, com o tipo dele, para a interface
// mostrar o marcador certo (quadrado no extremo, triângulo no meio, círculo no centro, X na interseção...).

#include <optional>
#include <string>
#include <vector>

#include "alvs/documento/documento.hpp"

namespace alvs::doc {

enum class TipoAderencia { Extremo, Meio, Centro, Quadrante, Intersecao, Perpendicular, Tangente, Proximo, No, Insercao };

/// Quais aderências estão ligadas. Tangente e "mais próximo" começam desligadas, como no AutoCAD.
struct ModosAderencia {
  bool extremo = true, meio = true, centro = true, quadrante = true, intersecao = true, perpendicular = true;
  bool tangente = false, proximo = false;
};

struct Aderencia {
  geo::Vec2 p;
  TipoAderencia tipo = TipoAderencia::Extremo;
};

/// Melhor aderência a até `raio` (unidades do desenho) do cursor. `anterior` é o último ponto do comando,
/// para perpendicular e tangente; `extras` são pontos já marcados no comando (contam como extremos).
/// O "mais próximo" só vale quando não há outra aderência dentro do raio.
std::optional<Aderencia> aderir(const Documento& d, geo::Vec2 cursor, double raio, std::optional<geo::Vec2> anterior,
                                const ModosAderencia& modos, const std::vector<geo::Vec2>& extras = {});

/// "Extremo", "Meio", "Centro"...
const char* nomeAderencia(TipoAderencia t);

}  // namespace alvs::doc
