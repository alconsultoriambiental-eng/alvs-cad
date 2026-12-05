// Cotas linear e alinhada: geometria gerada, valor formatado e fluxo pela linha de comando.

#include <cmath>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/cotas.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
const doc::Texto* textoDe(const std::vector<doc::Geometria>& g) {
  for (const auto& x : g)
    if (const auto* t = std::get_if<doc::Texto>(&x)) return t;
  return nullptr;
}
}  // namespace

TESTE("valorCota usa vírgula decimal e o número de casas pedido") {
  VERIFICA(doc::valorCota(12.5, 2) == "12,50");
  VERIFICA(doc::valorCota(-3.14159, 3) == "3,142");
  VERIFICA(doc::valorCota(7.6, 0) == "8");
}

TESTE("cotaLinear escolhe horizontal ou vertical pela posição") {
  doc::EstiloCota e;
  // Acima do segmento inclinado: mede a projeção em x (30).
  auto h = doc::cotaLinear({0, 0}, {30, 40}, {15, 60}, e);
  VERIFICA(textoDe(h) && textoDe(h)->conteudo == "30,00");
  // À direita: mede em y (40), texto girado 90°.
  auto v = doc::cotaLinear({0, 0}, {30, 40}, {50, 20}, e);
  VERIFICA(textoDe(v) && textoDe(v)->conteudo == "40,00");
  PERTO(textoDe(v)->rotacao, 90.0, 1e-9);
  // Alinhada: mede o comprimento real (50).
  auto a = doc::cotaAlinhada({0, 0}, {30, 40}, {-10, 10}, e);
  VERIFICA(textoDe(a) && textoDe(a)->conteudo == "50,00");
  // 2 linhas de chamada + linha de cota + 2 traços + texto.
  VERIFICA(h.size() == 6 && v.size() == 6 && a.size() == 6);
}

TESTE("Linha de cota fica na posição pedida e o texto escala com a folha") {
  doc::EstiloCota e;
  e.escala = 200;
  auto g = doc::cotaLinear({0, 0}, {100, 0}, {50, 10}, e);
  const auto* cotaL = std::get_if<doc::Linha>(&g[2]);
  VERIFICA(cotaL != nullptr);
  if (cotaL) {
    PERTO(cotaL->a.y, 10.0, 1e-9);
    PERTO(cotaL->b.y, 10.0, 1e-9);
    PERTO(std::abs(cotaL->b.x - cotaL->a.x), 100.0, 1e-9);
  }
  const auto* t = textoDe(g);
  VERIFICA(t != nullptr);
  if (t) {
    PERTO(t->altura, 0.5, 1e-12);  // 2,5 mm × 1:200
    VERIFICA(t->p.y > 10);         // acima da linha de cota
  }
  // Pontos coincidentes não geram cota.
  VERIFICA(doc::cotaAlinhada({1, 1}, {1, 1}, {5, 5}, e).empty());
}

TESTE("DLI pela linha de comando cria a cota numa só transação; U desfaz") {
  doc::Documento d;
  cmd::Sessao s(d);
  s.texto("DIMSCALE 50");
  s.texto("DIMDEC 1");
  s.texto("DLI");
  s.texto("0 0");
  s.texto("100 0");
  VERIFICA(!s.previaCota({50, 10}).empty());
  s.texto("50 10");
  VERIFICA(!s.emComando());
  VERIFICA(d.tamanho() == 6);
  const doc::Texto* t = nullptr;
  for (const auto& en : d.entidades())
    if (const auto* x = std::get_if<doc::Texto>(&en.g)) t = x;
  VERIFICA(t && t->conteudo == "100,0");
  if (t) PERTO(t->altura, 0.125, 1e-12);
  s.texto("U");
  VERIFICA(d.tamanho() == 0);
}

TESTE("DAL mede o comprimento real de um segmento inclinado") {
  doc::Documento d;
  cmd::Sessao s(d);
  s.texto("DAL");
  s.texto("0 0");
  s.texto("3 4");
  s.texto("-2 3");
  VERIFICA(d.tamanho() == 6);
  bool achou = false;
  for (const auto& en : d.entidades())
    if (const auto* x = std::get_if<doc::Texto>(&en.g)) achou = x->conteudo == "5,00";
  VERIFICA(achou);
}

TESTE("Cota de raio: linha do centro, seta no círculo, valor fora quando a posição está fora") {
  doc::EstiloCota e;  // 1:100, texto de 2,5 mm = 0,25 m
  const auto g = doc::cotaRaio({0, 0}, 5, {10, 0}, e);
  VERIFICA(g.size() == 4);  // linha, dois traços da seta, texto
  const auto* l = std::get_if<doc::Linha>(&g[0]);
  VERIFICA(l && l->a == geo::Vec2(0, 0));
  if (l) VERIFICA(l->b.x > 5 && l->b.y == 0);
  const auto* s1 = std::get_if<doc::Linha>(&g[1]);
  VERIFICA(s1 && s1->a == geo::Vec2(5, 0) && s1->b.x > 5);  // seta de fora, apontando para o círculo
  const auto* t = std::get_if<doc::Texto>(&g.back());
  VERIFICA(t && t->conteudo == "R 5,00");
  if (t) { VERIFICA(t->p.x > 5); PERTO(t->rotacao, 0.0, 1e-9); }
  // Valor dentro e à esquerda: a linha vai do centro ao círculo e o texto não fica de cabeça para baixo.
  const auto d = doc::cotaRaio({0, 0}, 5, {-2, 0}, e);
  const auto* ld = std::get_if<doc::Linha>(&d[0]);
  VERIFICA(ld && ld->b == geo::Vec2(-5, 0));
  const auto* td = std::get_if<doc::Texto>(&d.back());
  if (td) { PERTO(td->rotacao, 0.0, 1e-9); VERIFICA(td->p.x < 0 && td->p.x > -5); }
}

TESTE("Cota de diâmetro: atravessa o círculo, duas setas e o símbolo Ø") {
  doc::EstiloCota e;
  e.casas = 1;
  const auto g = doc::cotaRaio({10, 10}, 2, {10, 11}, e, true);
  VERIFICA(g.size() == 6);  // linha, duas setas de dois traços, texto
  const auto* l = std::get_if<doc::Linha>(&g[0]);
  VERIFICA(l && l->a == geo::Vec2(10, 8) && l->b == geo::Vec2(10, 12));
  const auto* t = std::get_if<doc::Texto>(&g.back());
  VERIFICA(t && t->conteudo == "\xC3\x98 4,0");
  if (t) PERTO(t->rotacao, 90.0, 1e-9);
  VERIFICA(doc::cotaRaio({0, 0}, 0, {1, 1}, e).empty());
}

TESTE("Cota angular: escolhe o ângulo em que a posição está, com valor em graus") {
  doc::EstiloCota e;
  // Lados no eixo x e a 45°: posição entre eles cota 45°; posição do outro lado cota 315°.
  auto g = doc::cotaAngular({0, 0}, {10, 0}, {10, 10}, {5, 1}, e);
  VERIFICA(!g.empty());
  const auto* arco = std::get_if<doc::Arco>(&g[0]);
  VERIFICA(arco != nullptr);
  if (arco) {
    PERTO(arco->r, std::hypot(5.0, 1.0), 1e-12);
    PERTO(arco->anguloInicial, 0.0, 1e-9);
    PERTO(arco->anguloFinal, 45.0, 1e-9);
  }
  const auto* t = std::get_if<doc::Texto>(&g.back());
  VERIFICA(t && t->conteudo == "45,00\xC2\xB0");
  g = doc::cotaAngular({0, 0}, {10, 0}, {10, 10}, {-5, 0}, e);
  t = std::get_if<doc::Texto>(&g.back());
  VERIFICA(t && t->conteudo == "315,00\xC2\xB0");
  arco = std::get_if<doc::Arco>(&g[0]);
  if (arco) { PERTO(arco->anguloInicial, 45.0, 1e-9); PERTO(arco->anguloFinal, 360.0, 1e-9); }
  // Arco além dos lados ganha linhas de chamada (1 arco + 2 chamadas + 4 traços de seta + texto).
  g = doc::cotaAngular({0, 0}, {1, 0}, {0, 1}, {20, 20}, e);
  VERIFICA(g.size() == 8);
  // Lados na mesma direção: nada.
  VERIFICA(doc::cotaAngular({0, 0}, {1, 0}, {5, 0}, {3, 3}, e).empty());
}
