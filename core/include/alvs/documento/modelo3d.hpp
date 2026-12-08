#pragma once
// Modelo 3D simples das edificações: paredes (camada PAREDES) levantadas até o pé-direito,
// em malha de triângulos, e gravação em OBJ (Wavefront), que abre em SketchUp, Blender e outros.

#include <array>
#include <string>
#include <vector>

#include "alvs/documento/documento.hpp"

namespace alvs::doc {

struct Vec3 {
  double x = 0, y = 0, z = 0;
};

struct Malha {
  std::vector<Vec3> v;
  std::vector<std::array<int, 3>> f;  ///< índices em v, sentido anti-horário visto de fora
  std::vector<int> grupo;             ///< por face, quando preenchido: 0 parede, 1 laje, 2 telhado (para colorir)
  double volume() const;              ///< volume fechado (teorema da divergência)
};

/// Triângulos de um polígono simples (sem furos), por corte de orelhas. Índices em `p`.
std::vector<std::array<int, 3>> triangularPoligono(const std::vector<geo::Vec2>& p);

/// Junta à malha o prisma do polígono `p` (sem furos) entre z0 e z1.
void extrudar(Malha& m, const std::vector<geo::Vec2>& p, double z0, double z1);
/// Junta o prisma entre dois anéis de mesmo número de vértices (parede de eixo fechado: face externa e interna).
void extrudarAnel(Malha& m, const std::vector<geo::Vec2>& fora, const std::vector<geo::Vec2>& dentro, double z0, double z1);

/// Paredes da camada PAREDES levantadas de 0 até `peDireito`. Pares de contornos em que um envolve o outro
/// (parede de eixo fechado) viram um anel; os demais, prismas cheios.
Malha modeloDasParedes(const Documento& doc, double peDireito);

/// Telhado sobre o contorno (base na cota z), com a inclinação dada (0,30 = 30 %). Retângulo vira telhado de
/// quatro águas com cumeeira no sentido do lado maior; outro polígono vira pirâmide (as águas se encontram
/// no centroide, com a altura pela menor distância do centro a um lado).
void telhado(Malha& m, const std::vector<geo::Vec2>& contorno, double z, double inclinacao);

/// Edifício inteiro: paredes (camada PAREDES, de 0 ao pé-direito), lajes (camada LAJES, acima do pé-direito,
/// com a espessura do atributo "espessura", 0,10 se faltar) e telhados (camada TELHADOS, sobre as lajes, com a
/// inclinação do atributo "inclinacao", 0,30 se faltar).
/// Com pavimentos (atributo "pavimento", 1 = térreo), cada andar começa no topo da laje do de baixo (pé-direito +
/// espessura da laje, ou + 0,10 se o andar não tiver laje). Sem cobertura, só as paredes (o mesmo que modeloDasParedes).
Malha modeloDoEdificio(const Documento& doc, double peDireito, bool comCobertura = true);

/// Texto do arquivo OBJ (vértices e faces, índices a partir de 1).
std::string gravarObj(const Malha& m);

/// Triângulo já projetado na tela de uma vista 3D (ortográfica).
struct TrianguloVisto {
  std::array<geo::Vec2, 3> p;  ///< na tela: x para a direita, y para cima (unidades do desenho)
  std::array<double, 3> z{};   ///< profundidade de cada vértice (maior = mais longe), para o z-buffer
  int grupo = 0;               ///< o mesmo de Malha::grupo (0 se a malha não tiver)
  double profundidade = 0;     ///< maior = mais longe do observador
  double luz = 1;              ///< 0 a 1, para sombrear a face
};

/// Vista orbital: o observador olha para o centro do modelo vindo do azimute (graus, do norte no sentido
/// horário) e da elevação (graus acima do horizonte, de -89 a 89). Faces de costas são descartadas e as
/// demais vêm da mais distante para a mais próxima (algoritmo do pintor), prontas para desenhar em ordem.
std::vector<TrianguloVisto> vistaOrbital(const Malha& m, double azimuteGraus, double elevacaoGraus);

}  // namespace alvs::doc
