// Matriz (ARRAY) retangular e polar pela linha de comando.

#include <cmath>

#include "alvs/comandos/sessao.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
size_t circulosEm(const doc::Documento& d, geo::Vec2 c) {
  size_t n = 0;
  for (const auto& e : d.entidades())
    if (const auto* ci = std::get_if<doc::Circulo>(&e.g)) n += geo::quase(ci->c, c, 1e-9);
  return n;
}
}  // namespace

TESTE("Matriz retangular: 3 linhas × 4 colunas a partir de um círculo; U desfaz tudo") {
  doc::Documento d;
  cmd::Sessao s(d);
  d.adicionar({0, "POSTES", 2, doc::Circulo{{0, 0}, 1}});
  s.selecionarTudo();
  s.texto("AR");
  VERIFICA(s.aviso().find("Retangular") != std::string::npos);
  s.texto("R");
  s.texto("3");
  s.texto("4");
  s.texto("10");
  s.texto("-20");  // colunas para a esquerda
  VERIFICA(!s.emComando());
  VERIFICA(d.tamanho() == 12);
  VERIFICA(circulosEm(d, {-60, 20}) == 1 && circulosEm(d, {-20, 10}) == 1);
  VERIFICA(d.entidades().back().camada == "POSTES" && d.entidades().back().cor == 2);
  s.texto("U");
  VERIFICA(d.tamanho() == 1);
}

TESTE("Matriz polar: 6 itens na volta inteira ou 4 itens em 90°; centro clicado ou digitado") {
  doc::Documento d;
  cmd::Sessao s(d);
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Circulo{{10, 0}, 1}});
  s.selecionarTudo();
  s.texto("ARRAY");
  s.texto("P");
  s.ponto({0, 0});
  s.texto("6");
  s.texto("");  // 360 (padrão)
  VERIFICA(d.tamanho() == 6);
  VERIFICA(circulosEm(d, {10 * std::cos(geo::rad(60)), 10 * std::sin(geo::rad(60))}) == 1);
  VERIFICA(circulosEm(d, {-10, 0}) == 1);

  doc::Documento d2;
  cmd::Sessao s2(d2);
  d2.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{10, 0}, {12, 0}}});
  s2.selecionarTudo();
  s2.texto("MATRIZ");
  s2.texto("P");
  s2.texto("0 0");
  s2.texto("4");
  s2.texto("90");
  VERIFICA(d2.tamanho() == 4);
  bool topo = false;  // o último item fica a 90°, em pé
  for (const auto& e : d2.entidades()) {
    const auto& l = std::get<doc::Linha>(e.g);
    topo |= geo::quase(l.a, {0, 10}, 1e-9) && geo::quase(l.b, {0, 12}, 1e-9);
  }
  VERIFICA(topo);
}

TESTE("Matriz: respostas inválidas são recusadas sem sair do comando") {
  doc::Documento d;
  cmd::Sessao s(d);
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Ponto{{0, 0}, 0}});
  s.selecionarTudo();
  s.texto("AR");
  s.texto("X");
  VERIFICA(s.emComando());
  s.texto("R");
  s.texto("0");
  VERIFICA(s.aviso().find("linhas") != std::string::npos);
  s.texto("1");
  s.texto("1");  // 1 × 1: nada a copiar, volta às linhas
  VERIFICA(s.aviso().find("linhas") != std::string::npos);
  s.texto("1");
  s.texto("5");
  s.texto("0");  // distância zero
  VERIFICA(s.emComando());
  s.texto("2,5");
  VERIFICA(!s.emComando() && d.tamanho() == 5);
}
