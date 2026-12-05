#pragma once
// Aparar (TRIM), estender (EXTEND), concordar (FILLET) e chanfrar (CHAMFER).
// Tudo sobre a geometria pura, sem documento nem interface: o comando escolhe o objeto e as arestas,
// e estas funções dizem o que fica no lugar.

#include <optional>
#include <vector>

#include "alvs/documento/documento.hpp"

namespace alvs::doc {

/// Resultado de aparar: os pedaços que ficam no lugar do objeto.
/// `mudou` falso = não havia o que aparar; verdadeiro com `pedacos` vazio = o objeto inteiro sai.
struct ResultadoAparar {
  bool mudou = false;
  std::vector<Geometria> pedacos;
};

/// Apara o trecho do objeto onde está o clique, entre as interseções mais próximas com as arestas
/// (como o modo rápido do AutoCAD: qualquer objeto serve de aresta). Sem nenhuma interseção, o objeto sai
/// inteiro. Círculo e polilinha fechada precisam de dois cortes e viram arco e polilinha aberta.
/// Linha, arco, círculo e polilinha (com trechos curvos); ponto e texto não se aparam.
ResultadoAparar aparar(const Geometria& alvo, geo::Vec2 clique, const std::vector<const Geometria*>& arestas);

/// Estende a ponta do objeto mais próxima do clique até o primeiro limite que ela alcança.
/// Linha, arco e polilinha aberta (o último trecho continua reto ou curvo). nullopt se nenhum limite é alcançado.
std::optional<Geometria> estender(const Geometria& alvo, geo::Vec2 clique, const std::vector<const Geometria*>& limites);

/// Duas linhas ajustadas e, se for o caso, o objeto que as liga (arco da concordância ou linha do chanfro).
struct Canto {
  Linha a, b;
  std::optional<Geometria> ligacao;
};

/// Concordância (FILLET) entre duas linhas, mantendo o lado de cada uma onde foi o clique.
/// Raio 0 = só apara ou estende as duas até o vértice. nullopt se forem paralelas ou o raio não couber.
std::optional<Canto> concordarLinhas(const Linha& a, geo::Vec2 cliqueA, const Linha& b, geo::Vec2 cliqueB, double raio);

/// Chanfro (CHAMFER) entre duas linhas: recua d1 na primeira e d2 na segunda a partir do vértice e liga os pontos.
std::optional<Canto> chanfrarLinhas(const Linha& a, geo::Vec2 cliqueA, const Linha& b, geo::Vec2 cliqueB, double d1, double d2);

/// Concordância ou chanfro em todos os vértices de uma polilinha (opção Polilinha do FILLET e do CHAMFER).
/// Só nos vértices entre dois trechos retos que não sejam colineares; onde não cabe, o vértice fica como está.
struct CantosPolilinha {
  Polilinha p;
  int feitos = 0;      ///< vértices concordados ou chanfrados
  int semEspaco = 0;   ///< vértices onde o raio ou as distâncias não couberam
};
/// raio > 0: arco tangente em cada vértice.
CantosPolilinha concordarPolilinha(const Polilinha& p, double raio);
/// d1 recua no trecho que chega ao vértice e d2 no que sai.
CantosPolilinha chanfrarPolilinha(const Polilinha& p, double d1, double d2);

// ------------------------------------------------------------------ quebrar e unir

/// Quebra (BREAK): tira o trecho entre os pontos do objeto mais próximos de p1 e p2.
/// p1 = p2 quebra no ponto (dois pedaços; não vale para o círculo). No círculo sai o trecho anti-horário de p1 a p2;
/// na polilinha fechada, o trecho de p1 a p2 no sentido dos vértices, e ela vira aberta.
/// `mudou` falso = nada a quebrar (objeto sem traçado, ou pontos que caem na mesma ponta).
ResultadoAparar quebrar(const Geometria& alvo, geo::Vec2 p1, geo::Vec2 p2);

/// Resultado de unir: o objeto novo e os índices (na lista dada) dos objetos que entraram nele.
struct ResultadoUnir {
  Geometria g;
  std::vector<size_t> usados;
};

/// Une (JOIN) linhas, arcos e polilinhas abertas que se tocam pelas pontas (folga `tol`), a partir do primeiro.
/// Linhas todas colineares e encostadas viram uma linha só; o resto vira uma polilinha (fechada se a cadeia fechar).
/// nullopt se nada se liga ao primeiro objeto.
std::optional<ResultadoUnir> unir(const std::vector<Geometria>& objetos, double tol = 1e-6);

// ------------------------------------------------------------------ geometria exata (base da aderência)

/// Pontos em que os traçados de dois objetos se cruzam (curvas exatas, não amostradas).
std::vector<geo::Vec2> intersecoes(const Geometria& a, const Geometria& b);
/// Ponto do traçado do objeto mais próximo de p (linha, arco, círculo e polilinha; ponto e texto: o próprio ponto).
std::optional<geo::Vec2> maisProximo(const Geometria& g, geo::Vec2 p);

}  // namespace alvs::doc
