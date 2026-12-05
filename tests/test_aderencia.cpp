// Aderência (OSNAP): o ponto e o tipo certos perto do cursor.

#include <cmath>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/aderencia.hpp"
#include "alvs/documento/aparar.hpp"
#include "teste.hpp"

using namespace alvs;
using geo::Vec2;
using T = doc::TipoAderencia;

namespace {
bool em(const std::optional<doc::Aderencia>& a, Vec2 p, T t, double tol = 1e-9) {
  return a && a->tipo == t && geo::distancia(a->p, p) <= tol;
}
}  // namespace

TESTE("Aderência: extremo, meio, centro, quadrante e interseção") {
  doc::Documento d;
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {10, 0}}});
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{3, -5}, {7, 5}}});  // cruza a primeira em (5, 0)
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Circulo{{20, 0}, 4}});
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Arco{{40, 0}, 5, 0, 90}});
  const doc::ModosAderencia m;

  VERIFICA(em(doc::aderir(d, {0.2, 0.1}, 0.5, std::nullopt, m), {0, 0}, T::Extremo));
  VERIFICA(em(doc::aderir(d, {5.3, 0.2}, 0.5, std::nullopt, m), {5, 0}, T::Intersecao));  // empate com o meio: a interseção ganha
  VERIFICA(em(doc::aderir(d, {20.1, 0.1}, 0.5, std::nullopt, m), {20, 0}, T::Centro));
  VERIFICA(em(doc::aderir(d, {20.1, 3.8}, 0.5, std::nullopt, m), {20, 4}, T::Quadrante));
  // Arco de 0° a 90°: o quadrante de 180° não existe; o meio fica a 45°.
  VERIFICA(!doc::aderir(d, {35, 0}, 0.5, std::nullopt, m));
  VERIFICA(em(doc::aderir(d, {43.6, 3.6}, 0.5, std::nullopt, m), {40 + 5 * std::cos(geo::PI / 4), 5 * std::sin(geo::PI / 4)}, T::Meio));
  VERIFICA(!doc::aderir(d, {2.5, 3}, 0.5, std::nullopt, m));  // longe de tudo

  // Desligando a interseção, sobra o meio da primeira linha (que também está em (5, 0)).
  doc::ModosAderencia semInt;
  semInt.intersecao = false;
  VERIFICA(em(doc::aderir(d, {5.3, 0.2}, 0.5, std::nullopt, semInt), {5, 0}, T::Meio));
}

TESTE("Aderência: perpendicular, tangente e mais próximo dependem do ponto anterior e dos modos") {
  doc::Documento d;
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {10, 0}}});
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Circulo{{0, 20}, 5}});
  doc::ModosAderencia m;
  // Do ponto (3, 7), a perpendicular à linha cai em (3, 0).
  VERIFICA(em(doc::aderir(d, {3.2, 0.3}, 0.5, Vec2{3, 7}, m), {3, 0}, T::Perpendicular));
  VERIFICA(!doc::aderir(d, {3.2, 0.3}, 0.5, std::nullopt, m));  // sem ponto anterior, nada aqui
  // Tangente ao círculo a partir de (10, 20): pontos de tangência em x = 2,5.
  m.tangente = true;
  const double y = 5 * std::sqrt(3.0) / 2;
  VERIFICA(em(doc::aderir(d, {2.4, 20 + y + 0.1}, 0.5, Vec2{10, 20}, m), {2.5, 20 + y}, T::Tangente, 1e-9));
  // Mais próximo: só quando nada melhor está no raio.
  m.proximo = true;
  VERIFICA(em(doc::aderir(d, {7.3, 0.2}, 0.5, std::nullopt, m), {7.3, 0}, T::Proximo));
  VERIFICA(em(doc::aderir(d, {9.8, 0.2}, 0.5, std::nullopt, m), {10, 0}, T::Extremo));
}

TESTE("Interseções exatas entre linha, arco, círculo e polilinha com trecho curvo") {
  const auto x = doc::intersecoes(doc::Linha{{-10, 0}, {10, 0}}, doc::Circulo{{0, 0}, 5});
  VERIFICA(x.size() == 2);
  VERIFICA(doc::intersecoes(doc::Linha{{-10, 0}, {10, 0}}, doc::Arco{{0, 0}, 5, 0, 90}).size() == 1);
  doc::Polilinha meia{{{0, -5}, {0, 5}}, {1, 0}, false, 0};  // meia volta anti-horária: passa por (5, 0)
  const auto y = doc::intersecoes(doc::Linha{{-10, 0}, {10, 0}}, meia);
  VERIFICA(y.size() == 1 && geo::quase(y[0], {5, 0}, 1e-9));
  const auto p = doc::maisProximo(doc::Circulo{{0, 0}, 5}, {10, 0});
  VERIFICA(p && geo::quase(*p, {5, 0}, 1e-9));
}

TESTE("Comando OS: sem nada alterna a aderência; com nomes liga e desliga modos") {
  doc::Documento d;
  cmd::Sessao s(d);
  VERIFICA(s.aderencia && !s.modos.tangente);
  s.texto("OS");
  VERIFICA(!s.aderencia);
  s.texto("OS TAN PRO");
  VERIFICA(s.aderencia && s.modos.tangente && s.modos.proximo);
  s.texto("OSNAP PER");
  VERIFICA(!s.modos.perpendicular);
  s.texto("OS XYZ");
  const auto msgs = s.consumirMensagens();
  VERIFICA(!msgs.empty() && msgs.back().find("desconhecido") != std::string::npos);
}
