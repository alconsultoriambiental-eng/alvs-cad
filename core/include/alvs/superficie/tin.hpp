#pragma once
// Superfície TIN (rede irregular de triângulos) por triangulação de Delaunay e curvas de nível.
// A triangulação segue o algoritmo de varredura radial do Delaunator (Vladimir Agafonkin, licença ISC;
// ver docs/licencas-terceiros.md), reescrito em C++: casca convexa exata, sem triângulo envolvente.

#include <array>
#include <optional>
#include <vector>

#include "alvs/geometria/analitica.hpp"

namespace alvs::superficie {

struct Tin {
  std::vector<geo::Vec2> p;            ///< posições (E, N)
  std::vector<double> z;               ///< cotas, uma por posição
  std::vector<std::array<int, 3>> t;   ///< triângulos, vértices no sentido anti-horário
};

/// Triangulação de Delaunay dos pontos (x, y, z). Pontos repetidos na mesma posição ficam de fora.
/// arestaMaxima > 0 tira os triângulos com algum lado maior que ela (bordas côncavas, áreas sem levantamento).
Tin triangular(const std::vector<geo::Vec2>& p, const std::vector<double>& z, double arestaMaxima = 0);

/// Cota interpolada no plano do triângulo que contém o ponto; nullopt fora da superfície.
std::optional<double> cotaEm(const Tin& tin, geo::Vec2 q);

/// Arestas únicas da TIN (pares de índices de vértice).
std::vector<std::array<int, 2>> arestas(const Tin& tin);

struct Curva {
  double nivel = 0;
  bool mestra = false;
  std::vector<std::vector<geo::Vec2>> linhas;  ///< trechos encadeados (fechado quando o primeiro ponto = último)
};

/// Curvas de nível a cada `intervalo`; uma em cada `mestraCada` é mestra (nível múltiplo de intervalo × mestraCada).
std::vector<Curva> curvasDeNivel(const Tin& tin, double intervalo, int mestraCada = 5);

struct VolumePlano {
  double area = 0;    ///< área em planta da superfície (m²)
  double corte = 0;   ///< volume do terreno acima da cota de referência (m³): o que se escava
  double aterro = 0;  ///< volume entre o terreno e a cota de referência, abaixo dela (m³): o que se aterra
  double minima = 0, maxima = 0;  ///< cotas extremas da superfície
};

/// Corte e aterro para levar a superfície a um plano horizontal na cota dada. Exato para a TIN
/// (o terreno é plano em cada triângulo): cada triângulo cortado pelo plano é dividido na linha de passagem.
VolumePlano volumeAoPlano(const Tin& tin, double cota);

/// Cota do plano em que o corte iguala o aterro (compensação de volumes): a cota média ponderada pela área.
std::optional<double> cotaDeEquilibrio(const Tin& tin);

struct PontoPerfil {
  double distancia = 0;  ///< ao longo do eixo, desde o primeiro vértice (estaca)
  double cota = 0;
};

/// Perfil do terreno ao longo do eixo (vértices de uma linha ou polilinha): a cota em cada vértice do eixo e em cada
/// cruzamento com uma aresta da TIN, onde o terreno muda de inclinação, então o perfil é exato.
/// Trechos fora da superfície interrompem o perfil: cada parte contínua é um vetor.
std::vector<std::vector<PontoPerfil>> perfil(const Tin& tin, const std::vector<geo::Vec2>& eixo);

struct SecaoTransversal {
  double estaca = 0;  ///< distância ao longo do eixo
  geo::Vec2 centro;   ///< ponto do eixo
  geo::Vec2 esquerda, direita;  ///< extremos da seção em planta
  /// Terreno da seção: distancia é o afastamento do eixo, negativo à esquerda e positivo à direita.
  std::vector<std::vector<PontoPerfil>> partes;
};

/// Seções transversais ao eixo a cada `intervalo` (e no fim), perpendiculares ao segmento em que caem,
/// com `meiaLargura` para cada lado. Seções sem terreno algum ficam com `partes` vazio.
std::vector<SecaoTransversal> secoesTransversais(const Tin& tin, const std::vector<geo::Vec2>& eixo, double intervalo,
                                                 double meiaLargura);

/// Declividade de cada triângulo da TIN, em % (100 × módulo do gradiente do plano do triângulo).
std::vector<double> declividades(const Tin& tin);

struct ClasseDeclividade {
  double de = 0, ate = 0;  ///< faixa em %, [de, ate); a última vai ao infinito
  double area = 0;         ///< área em planta, m²
  std::vector<int> triangulos;
};

/// Agrupa os triângulos por faixa de declividade. `limites` crescentes, em %; o padrão são as classes de relevo
/// da Embrapa: 0–3 plano, 3–8 suave ondulado, 8–20 ondulado, 20–45 forte ondulado, 45–75 montanhoso, > 75 escarpado.
std::vector<ClasseDeclividade> classificarDeclividade(const Tin& tin, const std::vector<double>& limites = {3, 8, 20, 45, 75});

}  // namespace alvs::superficie
