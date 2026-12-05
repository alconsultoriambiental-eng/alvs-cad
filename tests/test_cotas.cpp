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
