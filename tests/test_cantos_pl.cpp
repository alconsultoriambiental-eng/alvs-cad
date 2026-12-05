// Concordar e chanfrar todos os vértices de uma polilinha.

#include <cmath>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/aparar.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
doc::Polilinha retangulo() {
  doc::Polilinha p;
  p.v = {{0, 0}, {20, 0}, {20, 10}, {0, 10}};
  p.fechada = true;
  return p;
}
}  // namespace

TESTE("Concordar polilinha fechada: 4 arcos de 90°, área = retângulo menos os cantos") {
  const auto r = doc::concordarPolilinha(retangulo(), 2);
  VERIFICA(r.feitos == 4 && r.semEspaco == 0);
  VERIFICA(r.p.fechada && r.p.v.size() == 8);
  int arcos = 0;
  for (double b : r.p.bulge)
    if (b != 0) { ++arcos; PERTO(b, std::tan(geo::PI / 8), 1e-12); }  // 90° anti-horário
  VERIFICA(arcos == 4);
  // Os pontos de tangência ficam a 2 dos cantos, sobre os lados do retângulo.
  VERIFICA(geo::quase(r.p.v[0], {0, 2}) && geo::quase(r.p.v[1], {2, 0}));
  VERIFICA(geo::quase(r.p.v[2], {18, 0}) && geo::quase(r.p.v[3], {20, 2}));
}

TESTE("Concordar polilinha aberta: pontas ficam; raio grande demais deixa o vértice") {
  doc::Polilinha p;
  p.v = {{0, 0}, {10, 0}, {10, 3}, {20, 3}};
  const auto r = doc::concordarPolilinha(p, 1);
  VERIFICA(r.feitos == 2 && r.semEspaco == 0);
  VERIFICA(geo::quase(r.p.v.front(), {0, 0}) && geo::quase(r.p.v.back(), {20, 3}));
  // Raio 2: cada canto come 2 do trecho do meio (3 de comprimento): não cabem os dois.
  const auto g = doc::concordarPolilinha(p, 2);
  VERIFICA(g.feitos == 0 && g.semEspaco == 2);
  VERIFICA(g.p.v.size() == 4);
  // Giro à direita dá bulge negativo.
  bool negativo = false, positivo = false;
  for (double b : r.p.bulge) { negativo |= b < 0; positivo |= b > 0; }
  VERIFICA(negativo && positivo);
}

TESTE("Chanfrar polilinha com duas distâncias") {
  const auto r = doc::chanfrarPolilinha(retangulo(), 1, 3);
  VERIFICA(r.feitos == 4 && r.p.v.size() == 8);
  for (double b : r.p.bulge) VERIFICA(b == 0);
  // Canto (20,0): chega pela base (recua 1) e sai subindo (avança 3).
  bool achou = false;
  for (size_t i = 0; i + 1 < r.p.v.size(); ++i)
    achou |= geo::quase(r.p.v[i], {19, 0}) && geo::quase(r.p.v[i + 1], {20, 3});
  VERIFICA(achou);
}

TESTE("F com raio e clique na polilinha concorda tudo; U desfaz") {
  doc::Documento d;
  cmd::Sessao s(d);
  d.adicionar({0, "0", 256, retangulo()});
  s.texto("F");
  s.texto("R");
  s.texto("2");
  s.texto("10 0");
  VERIFICA(!s.emComando());
  const auto* pl = std::get_if<doc::Polilinha>(&d.entidades().front().g);
  VERIFICA(pl && pl->v.size() == 8);
  s.texto("U");
  pl = std::get_if<doc::Polilinha>(&d.entidades().front().g);
  VERIFICA(pl && pl->v.size() == 4);
  s.texto("CHA 1");
  s.texto("10 0");
  pl = std::get_if<doc::Polilinha>(&d.entidades().front().g);
  VERIFICA(pl && pl->v.size() == 8);
}
