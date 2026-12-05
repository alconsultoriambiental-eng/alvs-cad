#pragma once
// Operações geométricas sobre os objetos do desenho: transformar (mover, girar, escalar, espelhar),
// medir a distância de um ponto a um objeto (para selecionar com um clique), testar contra uma janela
// e deslocar paralelamente (offset). Tudo sem interface, para ser testado e reaproveitado por qualquer comando.

#include <optional>
#include <vector>

#include "alvs/documento/documento.hpp"

namespace alvs::doc {

/// Transformação afim do plano: x' = a·x + b·y + tx;  y' = c·x + d·y + ty.
/// Os comandos de edição só usam movimentos rígidos, escala uniforme e espelhamento.
struct Afim {
  double a = 1, b = 0, c = 0, d = 1, tx = 0, ty = 0;

  static Afim translacao(geo::Vec2 delta);
  /// Giro anti-horário de `rad` radianos em torno de `centro`.
  static Afim rotacao(geo::Vec2 centro, double rad);
  static Afim escala(geo::Vec2 centro, double fator);
  /// Reflexão pela reta que passa por p1 e p2.
  static Afim espelho(geo::Vec2 p1, geo::Vec2 p2);

  geo::Vec2 operator()(geo::Vec2 p) const { return {a * p.x + b * p.y + tx, c * p.x + d * p.y + ty}; }
  /// Só a parte linear (para direções).
  geo::Vec2 linear(geo::Vec2 v) const { return {a * v.x + b * v.y, c * v.x + d * v.y}; }
  double determinante() const { return a * d - b * c; }
  double fator() const;
  bool inverte() const { return determinante() < 0; }
};

/// Objeto transformado. No espelhamento o texto continua legível (como MIRRTEXT = 0 no AutoCAD):
/// a caixa do texto é refletida, mas as letras não.
Geometria transformar(const Geometria& g, const Afim& t);

/// Menor distância do ponto ao traçado do objeto (círculo e arco pela curva, não pelo disco).
double distancia(geo::Vec2 p, const Geometria& g);

/// Traçado aproximado por segmentos (curvas a cada 5° no máximo): base dos testes de janela.
std::vector<std::vector<geo::Vec2>> tracado(const Geometria& g);

/// Seleção por janela (da esquerda para a direita): o objeto está inteiro dentro?
bool dentroDaJanela(const Geometria& g, const geo::Caixa& janela);
/// Seleção por cruzamento (da direita para a esquerda): alguma parte do objeto toca a janela?
bool tocaJanela(const Geometria& g, const geo::Caixa& janela);

/// Cópia paralela à distância `dist`, do lado em que está o ponto `lado`.
/// Linha, polilinha (inclusive com trechos curvos), círculo e arco; nada para ponto e texto,
/// nem quando a curva some (raio do lado de dentro menor que a distância).
std::optional<Geometria> deslocar(const Geometria& g, double dist, geo::Vec2 lado);

/// Trecho curvo de polilinha (bulge ≠ 0): centro, raio, ângulo inicial e variação (radianos, com sinal).
struct TrechoCurvo {
  geo::Vec2 c;
  double r = 0, a0 = 0, varia = 0;
};
TrechoCurvo trechoCurvo(geo::Vec2 a, geo::Vec2 b, double bulge);

/// Comprimento de linha, polilinha (com trechos curvos e o de fechamento), arco e círculo; 0 para os demais.
double comprimento(const Geometria& g);
/// Ponto à distância `d` do início, ao longo do objeto (arco e círculo no sentido anti-horário, círculo a partir de 0°).
/// nullopt fora de [0, comprimento] ou para objetos sem comprimento.
std::optional<geo::Vec2> pontoNaDistancia(const Geometria& g, double d);

/// Explode a polilinha nos seus trechos: linhas para os retos e arcos (anti-horários) para os curvos,
/// com o trecho de fechamento se for fechada. Trechos de comprimento zero ficam de fora.
/// Outros tipos de objeto não se explodem: vetor vazio.
std::vector<Geometria> explodir(const Geometria& g);

/// Inverte o sentido de linha e polilinha (o fim vira o início, curvas preservadas). Útil antes de PERFIL,
/// DIVIDIR ou MEDIR, que contam a partir do início. Outros tipos: nullopt (arco e círculo são sempre anti-horários).
std::optional<Geometria> inverter(const Geometria& g);

/// Alonga (delta > 0) ou encurta (delta < 0) a ponta mais próxima de `perto` de uma linha, de um arco (ao longo
/// da curva) ou de uma polilinha aberta cujo trecho da ponta seja reto. nullopt se o objeto não serve, se o
/// trecho sumiria (comprimento ≤ 0) ou se o arco passaria de uma volta.
std::optional<Geometria> alongar(const Geometria& g, geo::Vec2 perto, double delta);

}  // namespace alvs::doc
