// Quebrar (BREAK) e unir (JOIN): geometria e comandos.

#include <cmath>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/aparar.hpp"
#include "teste.hpp"

using namespace alvs;

TESTE("Quebrar linha entre dois pontos e num ponto só") {
  const doc::Geometria l = doc::Linha{{0, 0}, {10, 0}, 0, 0};
  auto r = doc::quebrar(l, {7, 1}, {3, -1});
  VERIFICA(r.mudou && r.pedacos.size() == 2);
  const auto& a = std::get<doc::Linha>(r.pedacos[0]);
  const auto& b = std::get<doc::Linha>(r.pedacos[1]);
  VERIFICA(geo::quase(a.a, {0, 0}) && geo::quase(a.b, {3, 0}));
  VERIFICA(geo::quase(b.a, {7, 0}) && geo::quase(b.b, {10, 0}));
  auto p = doc::quebrar(l, {4, 0}, {4, 0});
  VERIFICA(p.mudou && p.pedacos.size() == 2);
  VERIFICA(geo::quase(std::get<doc::Linha>(p.pedacos[0]).b, {4, 0}) && geo::quase(std::get<doc::Linha>(p.pedacos[1]).a, {4, 0}));
  // Na ponta não há o que quebrar; do meio até além da ponta, sobra um pedaço.
  VERIFICA(!doc::quebrar(l, {0, 0}, {0, 0}).mudou);
  auto c = doc::quebrar(l, {6, 0}, {20, 0});
  VERIFICA(c.mudou && c.pedacos.size() == 1 && geo::quase(std::get<doc::Linha>(c.pedacos[0]).b, {6, 0}));
}

TESTE("Quebrar círculo tira o trecho anti-horário; polilinha fechada vira aberta") {
  const doc::Geometria ci = doc::Circulo{{0, 0}, 5};
  auto r = doc::quebrar(ci, {5, 0}, {0, 5});  // tira de 0° a 90°
  VERIFICA(r.mudou && r.pedacos.size() == 1);
  const auto& a = std::get<doc::Arco>(r.pedacos[0]);
  PERTO(a.anguloInicial, 90.0, 1e-9);
  PERTO(a.anguloFinal, 360.0, 1e-9);
  VERIFICA(!doc::quebrar(ci, {5, 0}, {5, 0}).mudou);

  doc::Polilinha q;
  q.v = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
  q.fechada = true;
  auto pq = doc::quebrar(q, {5, 0}, {5, 0});
  VERIFICA(pq.mudou && pq.pedacos.size() == 1);
  const auto& aberta = std::get<doc::Polilinha>(pq.pedacos[0]);
  VERIFICA(!aberta.fechada && aberta.v.size() == 6);
  VERIFICA(geo::quase(aberta.v.front(), {5, 0}) && geo::quase(aberta.v.back(), {5, 0}));
}

TESTE("Unir linhas colineares numa linha; cadeia de linha e arco numa polilinha") {
  auto r = doc::unir({doc::Linha{{0, 0}, {4, 0}, 0, 0}, doc::Linha{{10, 0}, {4, 0}, 0, 0}, doc::Linha{{2, 0}, {6, 0}, 0, 0}});
  VERIFICA(r && r->usados.size() == 3);
  if (r) {
    const auto& l = std::get<doc::Linha>(r->g);
    VERIFICA(geo::quase(l.a, {0, 0}) && geo::quase(l.b, {10, 0}));
  }
  // Linha (0,0)-(10,0), arco de 10,0 a 10,10 (semicírculo à direita) e linha de volta ao início invertida.
  const doc::Arco arco{{10, 5}, 5, -90, 90};
  auto c = doc::unir({doc::Linha{{0, 0}, {10, 0}, 0, 0}, doc::Linha{{0, 10}, {10, 10}, 0, 0}, arco, doc::Linha{{0, 10}, {0, 0}, 0, 0}});
  VERIFICA(c && c->usados.size() == 4);
  if (c) {
    const auto& p = std::get<doc::Polilinha>(c->g);
    VERIFICA(p.fechada && p.v.size() == 4);
    // O trecho do arco tem bulge de semicírculo (tan 45° = 1) no sentido anti-horário.
    double somaBulge = 0;
    for (double b : p.bulge) somaBulge += std::abs(b);
    PERTO(somaBulge, 1.0, 1e-9);
    PERTO(geo::area(p.v), 100.0, 1e-9);
  }
  // Nada se liga.
  VERIFICA(!doc::unir({doc::Linha{{0, 0}, {1, 0}, 0, 0}, doc::Linha{{5, 5}, {6, 5}, 0, 0}}));
}

TESTE("BR, QP e J pela linha de comando; U desfaz") {
  doc::Documento d;
  cmd::Sessao s(d);
  d.adicionar({0, "MURO", 3, doc::Linha{{0, 0}, {100, 0}, 0, 0}});
  s.texto("BR");
  s.texto("30 0");
  s.texto("60 0");
  VERIFICA(!s.emComando());
  VERIFICA(d.tamanho() == 2);
  VERIFICA(d.entidades().back().camada == "MURO");
  s.texto("QP");
  s.texto("10 0");
  VERIFICA(d.tamanho() == 3);
  // Junta tudo de novo: 0-10, 10-30 e 60-100 não fecham o vão, então fica de fora o último.
  s.selecionarTudo();
  s.texto("J");
  VERIFICA(d.tamanho() == 2);
  s.texto("U");
  VERIFICA(d.tamanho() == 3);
  s.texto("U");
  s.texto("U");
  VERIFICA(d.tamanho() == 1);
  // BR com @ quebra no ponto.
  s.texto("BR");
  s.texto("50 0");
  s.texto("@");
  VERIFICA(d.tamanho() == 2);
}

TESTE("Unir duas linhas em sequência e na mesma direção dá uma linha, mesmo com outro objeto solto") {
  doc::Documento d;
  cmd::Sessao s(d);
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {5, 0}, 0, 0}});
  d.adicionar({0, "0", 256, doc::Linha{{5, 0}, {9, 0}, 0, 0}});
  d.adicionar({0, "0", 256, doc::Circulo{{50, 50}, 1}});
  s.selecionarTudo();
  s.texto("J");
  VERIFICA(d.tamanho() == 2);
  bool linha = false;
  for (const auto& e : d.entidades())
    if (const auto* l = std::get_if<doc::Linha>(&e.g)) linha = geo::quase(l->a, {0, 0}) && geo::quase(l->b, {9, 0});
  VERIFICA(linha);
  // Linhas em L viram polilinha de 3 vértices.
  auto r = doc::unir({doc::Linha{{0, 0}, {5, 0}, 0, 0}, doc::Linha{{5, 0}, {5, 5}, 0, 0}});
  VERIFICA(r && std::holds_alternative<doc::Polilinha>(r->g) && std::get<doc::Polilinha>(r->g).v.size() == 3);
}
