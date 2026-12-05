// Hachura por linhas paralelas com ilhas (regra par-ímpar).

#include <cmath>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/hachura.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
doc::Polilinha quadrado(double x0, double y0, double lado) {
  doc::Polilinha p;
  p.v = {{x0, y0}, {x0 + lado, y0}, {x0 + lado, y0 + lado}, {x0, y0 + lado}};
  p.fechada = true;
  return p;
}
double comprimentoTotal(const std::vector<doc::Linha>& ls) {
  double s = 0;
  for (const auto& l : ls) s += geo::distancia(l.a, l.b);
  return s;
}
}  // namespace

TESTE("Hachura horizontal num quadrado: linhas a cada passo, de borda a borda") {
  doc::EstiloHachura e;
  e.angulo = 0;
  e.espacamento = 1;
  const auto ls = doc::hachurar({quadrado(0, 0, 10)}, e);
  VERIFICA(ls.size() == 10);  // y = 0..9: a linha sobre a borda de baixo conta, a de cima não (regra semiaberta)
  for (const auto& l : ls) PERTO(geo::distancia(l.a, l.b), 10.0, 1e-6);
  // Área ≈ soma dos comprimentos × espaçamento.
  PERTO(comprimentoTotal(ls) * e.espacamento, 100.0, 1e-5);
}

TESTE("Hachura a 45° num círculo cobre a área; ilha fica vazia") {
  doc::EstiloHachura e;
  e.espacamento = 0.05;
  const auto ls = doc::hachurar({doc::Circulo{{0, 0}, 10}}, e);
  PERTO(comprimentoTotal(ls) * e.espacamento, geo::PI * 100, 0.5);
  // Quadrado 20×20 com furo circular de raio 5.
  const auto furo = doc::hachurar({quadrado(-10, -10, 20), doc::Circulo{{0, 0}, 5}}, e);
  PERTO(comprimentoTotal(furo) * e.espacamento, 400 - geo::PI * 25, 0.5);
  for (const auto& l : furo) {
    const geo::Vec2 m = (l.a + l.b) * 0.5;
    VERIFICA(geo::norma(m) >= 5 - 1e-6);  // nenhum trecho atravessa o furo
  }
}

TESTE("Hachura cruzada dobra as linhas; contorno aberto é ignorado; limite protege") {
  doc::EstiloHachura e;
  e.angulo = 0;
  e.espacamento = 1;
  e.cruzada = true;
  VERIFICA(doc::hachurar({quadrado(0.5, 0.5, 10)}, e).size() == 20);  // longe das bordas: 10 + 10
  doc::Polilinha aberta = quadrado(0, 0, 10);
  aberta.fechada = false;
  VERIFICA(doc::hachurar({aberta, doc::Linha{{0, 0}, {5, 5}, 0, 0}}, e).empty());
  e.espacamento = 1e-6;
  VERIFICA(doc::hachurar({quadrado(0, 0, 10)}, e).empty());
}

TESTE("H pela linha de comando: estilo nos argumentos, uma transação, U desfaz") {
  doc::Documento d;
  cmd::Sessao s(d);
  d.adicionar({0, "0", 256, quadrado(0, 0, 10)});
  s.selecionarTudo();
  s.texto("H 0 2");
  VERIFICA(!s.emComando());
  VERIFICA(d.tamanho() == 1 + 5);
  PERTO(s.estiloHachura.espacamento, 2.0, 1e-12);
  s.texto("U");
  VERIFICA(d.tamanho() == 1);
  s.texto("H 0 0");  // espaçamento inválido: nada muda
  VERIFICA(!s.emComando() && d.tamanho() == 1);
}
