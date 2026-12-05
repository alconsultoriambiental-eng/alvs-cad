#pragma once
// Operações entre polígonos (interseção, união, diferença) e faixa fechada em volta de linhas e
// pontos (buffer), sobre o Clipper 6.4.2 (Boost Software License, em third_party/clipper).
// As coordenadas viram inteiros com passo de 0,1 mm a partir de uma origem local, então UTM
// (milhões de metros) não perde precisão.

#include <utility>
#include <vector>

#include "alvs/geometria/analitica.hpp"

namespace alvs::geo {

/// Conjunto de anéis. Na saída, os anéis externos ficam no sentido anti-horário (área positiva) e os
/// buracos no horário (área negativa); a soma das áreas com sinal dá a área do conjunto.
using Aneis = std::vector<std::vector<Vec2>>;

/// Regra par-ímpar na entrada: um anel dentro de outro do mesmo conjunto vira buraco.
Aneis intersecao(const Aneis& a, const Aneis& b);
Aneis uniao(const Aneis& a, const Aneis& b = {});
Aneis diferenca(const Aneis& a, const Aneis& b);

/// Faixa fechada à distância `d` em volta de linhas abertas (pontas arredondadas) e de pontos (círculo).
/// Com `fechados = true`, cada anel é um polígono que cresce `d` para fora (o miolo fica incluído).
/// Os cantos e pontas viram arcos que se afastam no máximo `erro` da circunferência verdadeira.
Aneis faixaEmVolta(const Aneis& linhas, double d, bool fechados = false, double erro = 0.001);

/// Polígonos fechados afastados `d` para fora (negativo: para dentro), com cantos vivos.
Aneis afastar(const Aneis& poligonos, double d);

/// Região fechada pelas linhas em volta do ponto `p` (como o BOUNDARY do AutoCAD): o primeiro anel é o
/// contorno externo (anti-horário) e os seguintes são as ilhas dentro dela (horários). Vazio se o ponto
/// não está cercado. Pontas que não se tocam por menos de `2 × folga` contam como fechadas; os vértices
/// do resultado que caem a menos de 3 × folga de um vértice das linhas ficam exatamente nele.
Aneis regiaoFechadaEm(const Aneis& linhas, Vec2 p, double folga = 0.002);

/// Divide o polígono por uma reta paralela a a→b de modo que o lado do ponto `lado` fique com `area`.
/// Devolve {parte com a área pedida, resto}; vazio se a área não cabe (≤ 0 ou ≥ a área do polígono).
/// `deslocamento` (opcional) recebe a distância da reta de corte à reta a→b, com sinal.
std::pair<Aneis, Aneis> dividirPorArea(const std::vector<Vec2>& poligono, Vec2 a, Vec2 b, Vec2 lado, double area,
                                       double* deslocamento = nullptr);

/// Área do conjunto (externos menos buracos).
double areaAneis(const Aneis& a);

}  // namespace alvs::geo
