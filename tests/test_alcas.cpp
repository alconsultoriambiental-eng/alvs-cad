// Alças (grips): pontos certos em cada tipo, esticar sem degenerar, e o fluxo de clique na sessão.

#include <algorithm>
#include <cmath>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/alcas.hpp"
#include "alvs/documento/hachura.hpp"
#include "alvs/documento/operacoes.hpp"
#include "teste.hpp"

using namespace alvs;
using geo::Vec2;

TESTE("Alças: linha estica a ponta ou move pelo meio; círculo muda raio; polilinha move o vértice") {
  const doc::Geometria l = doc::Linha{{0, 0}, {10, 0}, 3, 4};
  VERIFICA(doc::alcas(l).size() == 3);
  auto g = doc::moverAlca(l, 1, {10, 5});
  VERIFICA(g && geo::quase(std::get<doc::Linha>(*g).b, {10, 5}) && std::get<doc::Linha>(*g).zb == 4);
  g = doc::moverAlca(l, 2, {5, 7});  // meio: move tudo
  VERIFICA(g && geo::quase(std::get<doc::Linha>(*g).a, {0, 7}) && geo::quase(std::get<doc::Linha>(*g).b, {10, 7}));
  VERIFICA(!doc::moverAlca(l, 1, {0, 0}));  // comprimento zero
  VERIFICA(!doc::moverAlca(l, 9, {1, 1}));  // alça inexistente

  const doc::Geometria c = doc::Circulo{{0, 0}, 5};
  g = doc::moverAlca(c, 2, {0, 8});
  VERIFICA(g && std::get<doc::Circulo>(*g).r == 8);
  g = doc::moverAlca(c, 0, {3, 3});
  VERIFICA(g && geo::quase(std::get<doc::Circulo>(*g).c, {3, 3}) && std::get<doc::Circulo>(*g).r == 5);

  const doc::Geometria pl = doc::Polilinha{{{0, 0}, {10, 0}, {10, 10}}, {0, 0.5, 0}, false, 0};
  g = doc::moverAlca(pl, 1, {12, -2});
  VERIFICA(g && geo::quase(std::get<doc::Polilinha>(*g).v[1], {12, -2}) && std::get<doc::Polilinha>(*g).bulge[1] == 0.5);
  VERIFICA(!doc::moverAlca(pl, 1, {10, 10}));  // cairia sobre o vizinho
}

TESTE("Alças do arco: início, meio e fim refazem o arco pelos três pontos, sempre passando pelo meio") {
  const doc::Geometria a = doc::Arco{{0, 0}, 10, 0, 90};
  const auto pts = doc::alcas(a);
  VERIFICA(pts.size() == 4);
  VERIFICA(geo::quase(pts[1], {10 * std::cos(geo::PI / 4), 10 * std::sin(geo::PI / 4)}, 1e-9));
  // Puxar o meio para fora deixa o arco mais "aberto", ainda de (10,0) a (0,10) no sentido anti-horário.
  auto g = doc::moverAlca(a, 1, {9, 9});
  VERIFICA(g.has_value());
  if (g) {
    PERTO(doc::distancia({10, 0}, *g), 0.0, 1e-9);
    PERTO(doc::distancia({0, 10}, *g), 0.0, 1e-9);
    PERTO(doc::distancia({9, 9}, *g), 0.0, 1e-9);
  }
  // Meio do outro lado da corda: o arco passa a girar ao contrário, ainda pelos três pontos.
  g = doc::moverAlca(a, 1, {2, 2});
  VERIFICA(g.has_value());
  if (g) PERTO(doc::distancia({2, 2}, *g), 0.0, 1e-9);
  VERIFICA(!doc::moverAlca(a, 1, {5, 5}));  // três pontos alinhados
  g = doc::moverAlca(a, 3, {1, 1});  // centro: move
  VERIFICA(g && geo::quase(std::get<doc::Arco>(*g).c, {1, 1}) && std::get<doc::Arco>(*g).anguloFinal == 90);
}

TESTE("Sessão: clicar numa alça do selecionado estica; Esc cancela; a seleção continua; U desfaz") {
  doc::Documento d;
  cmd::Sessao s(d);
  s.tolerancia = 0.5;
  const auto id = d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {10, 0}}});
  VERIFICA(!s.mostraAlcas());
  s.ponto({5, 0.2});  // seleciona
  VERIFICA(s.mostraAlcas() && s.selecao().size() == 1);
  s.ponto({10.1, 0.1});  // alça da ponta b
  VERIFICA(s.alcaAtiva() && s.alcaAtiva()->second == 1 && s.comandoAtual() == "esticar");
  VERIFICA(s.previaAlca({10, 4}).has_value());
  s.texto("@0 4");  // relativo à alça
  VERIFICA(!s.emComando() && s.selecao().size() == 1);
  VERIFICA(geo::quase(std::get<doc::Linha>(d.procurar(id)->g).b, {10, 4}));
  s.ponto({0.1, 0});  // alça da ponta a
  s.cancelar();
  VERIFICA(!s.emComando() && geo::quase(std::get<doc::Linha>(d.procurar(id)->g).a, {0, 0}));
  s.texto("");  // Enter sem comando não repete o arraste
  VERIFICA(!s.emComando());
  s.texto("U");
  VERIFICA(geo::quase(std::get<doc::Linha>(d.procurar(id)->g).b, {10, 0}));
}

TESTE("Esticar na janela: pontas dentro andam, arco é refeito, inteiro dentro anda junto") {
  geo::Caixa j;
  j.incluir({8, -1});
  j.incluir({12, 6});
  const Vec2 d{5, 0};
  // Linha com uma ponta dentro: só ela anda.
  const auto l = doc::esticarNaJanela(doc::Linha{{0, 0}, {10, 0}, 0, 0}, j, d);
  VERIFICA(l && std::get<doc::Linha>(*l).b.x == 15 && std::get<doc::Linha>(*l).a.x == 0);
  // Linha sem ponta dentro (só atravessa): fica.
  VERIFICA(!doc::esticarNaJanela(doc::Linha{{0, 2}, {20, 2}, 0, 0}, j, d));
  // Arco com a ponta (10, 0) dentro: ela vai a (15, 0); a outra fica e ele continua passando pelo meio.
  const auto a = doc::esticarNaJanela(doc::Arco{{5, 0}, 5, 0, 180}, j, d);
  VERIFICA(a.has_value());
  const auto pa = doc::alcas(*a);
  PERTO(std::min(pa[0].x, pa[2].x), 0.0, 1e-9);
  PERTO(std::max(pa[0].x, pa[2].x), 15.0, 1e-9);
  PERTO(pa[0].y + pa[2].y, 0.0, 1e-9);
  VERIFICA(doc::distancia({5, 5}, *a) < 1e-9);
  // Círculo cruzando a janela com o centro fora: fica. Com o centro dentro: anda.
  VERIFICA(!doc::esticarNaJanela(doc::Circulo{{13, 2}, 2}, j, d));
  const auto c = doc::esticarNaJanela(doc::Circulo{{11, 2}, 3}, j, d);
  VERIFICA(c && std::get<doc::Circulo>(*c).c.x == 16 && std::get<doc::Circulo>(*c).r == 3);
  // Polilinha cujos vértices se juntariam: degenerada.
  VERIFICA(!doc::esticarNaJanela(doc::Polilinha{{{5, 0}, {9, 0}}, {}, false, 0}, j, {-4, 0}));
}

TESTE("Incluir e tirar vértice de polilinha: pé da perpendicular, trecho curvo recusado, mínimo de vértices") {
  const doc::Polilinha q{{{0, 0}, {10, 0}, {10, 10}, {0, 10}}, {0, 0, 0.5, 0}, true, 0};
  const auto a = doc::incluirVertice(q, {4, 0.3});
  VERIFICA(a && a->v.size() == 5 && a->bulge.size() == 5);
  if (!a) return;
  VERIFICA(a->v[1].x == 4 && a->v[1].y == 0 && a->bulge[3] == 0.5);  // o arco continua no lugar
  VERIFICA(!doc::incluirVertice(q, {5, 10.5}));  // trecho curvo (10,10) → (0,10)
  VERIFICA(!doc::incluirVertice(q, {10.2, 0}));   // em cima de um vértice
  // Fechamento (0,10) → (0,0) também é trecho.
  const auto f = doc::incluirVertice(q, {-0.1, 5});
  VERIFICA(f && f->v.back().x == 0 && f->v.back().y == 5);
  if (!f) return;
  // Tirar o vértice 3 (0,10): o arco que chegava nele vira reto.
  const auto t = doc::tirarVertice(q, 3);
  VERIFICA(t && t->v.size() == 3 && t->bulge[2] == 0);
  if (!t) return;
  PERTO(std::abs(doc::areaDe(*t)), 50.0, 1e-9);
  VERIFICA(!doc::tirarVertice(*t, 0));  // fechada com 3
  const doc::Polilinha aberta{{{0, 0}, {5, 0}}, {}, false, 0};
  VERIFICA(!doc::tirarVertice(aberta, 1));
}
