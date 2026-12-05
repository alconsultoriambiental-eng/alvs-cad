// Índice espacial e operações geométricas de edição (transformar, distância, janelas, offset).

#include <cmath>
#include <set>

#include "alvs/documento/indice.hpp"
#include "alvs/documento/operacoes.hpp"
#include "teste.hpp"

using namespace alvs;
using namespace alvs::doc;

namespace {
geo::Caixa cx(double x0, double y0, double x1, double y1) {
  geo::Caixa c;
  c.incluir({x0, y0});
  c.incluir({x1, y1});
  return c;
}
}  // namespace

TESTE("Índice espacial: consulta devolve exatamente o que cruza a região, inclusive objetos grandes") {
  IndiceEspacial ind;
  std::vector<std::pair<IndiceEspacial::Id, geo::Caixa>> objs;
  // Grade de 100 × 100 quadradinhos de lado 1, a cada 2 unidades, e um objeto enorme.
  IndiceEspacial::Id id = 1;
  for (int i = 0; i < 100; ++i)
    for (int j = 0; j < 100; ++j) objs.push_back({id++, cx(i * 2, j * 2, i * 2 + 1, j * 2 + 1)});
  objs.push_back({99999, cx(-1000, -1000, 1000, 1000)});
  ind.construir(objs);
  VERIFICA(ind.tamanho() == 10001);
  VERIFICA(ind.grandes() == 1);

  std::set<IndiceEspacial::Id> achados;
  ind.consultar(cx(10.5, 10.5, 14.2, 12.5), [&](IndiceEspacial::Id i) { achados.insert(i); });
  // x ∈ [10,11],[12,13],[14,15] × y ∈ [10,11],[12,13] → 6 quadradinhos + o grande.
  VERIFICA(achados.size() == 7);
  VERIFICA(achados.count(99999));

  // Conferência contra a varredura completa numa região qualquer.
  const auto r = cx(33.3, 71.7, 58.1, 90.2);
  size_t esperado = 0;
  for (const auto& [i, c] : objs) esperado += c.cruza(r);
  size_t n = 0;
  ind.consultar(r, [&](IndiceEspacial::Id) { ++n; });
  VERIFICA(n == esperado);

  // Remover e reinserir em outro lugar.
  ind.remover(1);
  ind.inserir(2, cx(500, 500, 501, 501));
  achados.clear();
  ind.consultar(cx(0, 0, 3.5, 0.5), [&](IndiceEspacial::Id i) { achados.insert(i); });
  VERIFICA(!achados.count(1) && !achados.count(2));
  achados.clear();
  ind.consultar(cx(499, 499, 502, 502), [&](IndiceEspacial::Id i) { achados.insert(i); });
  VERIFICA(achados.count(2) && achados.count(99999) && achados.size() == 2);

  // Vista afastada (região maior que a grade): passa por todos uma vez só.
  n = 0;
  ind.consultar(cx(-1e6, -1e6, 1e6, 1e6), [&](IndiceEspacial::Id) { ++n; });
  VERIFICA(n == ind.tamanho());
}

TESTE("Documento: o índice acompanha adicionar, alterar, apagar, desfazer e carregar") {
  Documento d;
  for (int i = 0; i < 50; ++i) d.carregar(Entidade{0, "0", COR_DA_CAMADA, Linha{{double(i), 0}, {double(i), 1}}});
  auto contar = [&](geo::Caixa r) {
    size_t n = 0;
    d.naRegiao(r, [&](const Entidade&) { ++n; });
    return n;
  };
  VERIFICA(contar(cx(9.5, 0, 12.5, 1)) == 3);
  const Id nova = d.adicionar(Entidade{0, "0", COR_DA_CAMADA, Circulo{{100, 100}, 5}});
  VERIFICA(contar(cx(94, 94, 96, 96)) == 1);
  d.substituir(nova, Circulo{{-100, -100}, 5});
  VERIFICA(contar(cx(94, 94, 96, 96)) == 0);
  VERIFICA(contar(cx(-106, -101, -104, -99)) == 1);
  d.desfazer();
  VERIFICA(contar(cx(94, 94, 96, 96)) == 1);
  d.desfazer();
  VERIFICA(contar(cx(90, 90, 110, 110)) == 0);
}

TESTE("Afim: girar, escalar e espelhar pontos e objetos") {
  const auto g = Afim::rotacao({1, 1}, geo::rad(90));
  PERTO(g({2, 1}).x, 1.0, 1e-12);
  PERTO(g({2, 1}).y, 2.0, 1e-12);
  const auto e = Afim::escala({1, 1}, 3);
  PERTO(e({2, 2}).x, 4.0, 1e-12);
  const auto m = Afim::espelho({0, 0}, {1, 1});  // eixo y = x
  PERTO(m({3, 1}).x, 1.0, 1e-12);
  PERTO(m({3, 1}).y, 3.0, 1e-12);
  VERIFICA(m.inverte() && !g.inverte());

  // Arco de 0° a 90° espelhado pelo eixo vertical vira arco de 90° a 180°.
  const auto a = std::get<Arco>(transformar(Arco{{0, 0}, 2, 0, 90}, Afim::espelho({0, 0}, {0, 1})));
  PERTO(a.anguloInicial, 90.0, 1e-9);
  PERTO(a.anguloFinal, 180.0, 1e-9);
  // Círculo escalado e girado.
  const auto c = std::get<Circulo>(transformar(Circulo{{2, 0}, 1}, Afim::escala({0, 0}, 2)));
  PERTO(c.r, 2.0, 1e-12);
  PERTO(c.c.x, 4.0, 1e-12);
  // Polilinha espelhada: o sentido das curvas se inverte.
  const auto pl = std::get<Polilinha>(transformar(Polilinha{{{0, 0}, {2, 0}}, {1, 0}, false, 0}, Afim::espelho({0, 0}, {1, 0})));
  PERTO(pl.bulge[0], -1.0, 1e-12);
  // Texto espelhado pelo eixo vertical continua legível (rotação 0), só muda de lado.
  const auto t = std::get<Texto>(transformar(Texto{{0, 0}, 1, 0, "ABCDE"}, Afim::espelho({0, 0}, {0, 1})));
  PERTO(t.rotacao, 0.0, 1e-9);
  PERTO(t.p.x, -3.0, 1e-9);  // largura estimada 0,6 × 1 × 5
}

TESTE("Distância de um ponto aos objetos: segmento, curva e trecho curvo de polilinha") {
  PERTO(distancia({5, 3}, Geometria{Linha{{0, 0}, {10, 0}}}), 3.0, 1e-12);
  PERTO(distancia({13, 4}, Geometria{Linha{{0, 0}, {10, 0}}}), 5.0, 1e-12);
  PERTO(distancia({0, 0}, Geometria{Circulo{{0, 0}, 5}}), 5.0, 1e-12);  // centro: longe da curva
  PERTO(distancia({0, 7}, Geometria{Arco{{0, 0}, 5, 0, 180}}), 2.0, 1e-12);
  PERTO(distancia({0, -7}, Geometria{Arco{{0, 0}, 5, 0, 180}}), std::hypot(5, 7), 1e-12);
  // Semicírculo de (0,0) a (2,0) com bulge 1: passa por (1,-1) (anti-horário de a para b, por baixo).
  const Geometria semi = Polilinha{{{0, 0}, {2, 0}}, {1, 0}, false, 0};
  PERTO(distancia({1, -1}, semi), 0.0, 1e-12);
  PERTO(distancia({1, -3}, semi), 2.0, 1e-12);
}

TESTE("Janela e cruzamento") {
  const Geometria l = Linha{{0, 0}, {10, 0}};
  VERIFICA(dentroDaJanela(l, cx(-1, -1, 11, 1)));
  VERIFICA(!dentroDaJanela(l, cx(-1, -1, 5, 1)));
  VERIFICA(tocaJanela(l, cx(4, -1, 5, 1)));       // atravessa a janela sem extremos dentro
  VERIFICA(!tocaJanela(l, cx(4, 0.5, 5, 1)));
  const Geometria c = Circulo{{0, 0}, 10};
  VERIFICA(!tocaJanela(c, cx(-1, -1, 1, 1)));      // janela dentro do disco, longe da curva
  VERIFICA(tocaJanela(c, cx(9, -1, 11, 1)));
  VERIFICA(dentroDaJanela(Geometria{Arco{{0, 0}, 1, 0, 90}}, cx(-0.01, -0.01, 1.01, 1.01)));
}

TESTE("Deslocar (offset): linha, círculo, arco e polilinha com canto e trecho curvo") {
  const auto l = std::get<Linha>(*deslocar(Linha{{0, 0}, {10, 0}}, 2, {5, -1}));
  PERTO(l.a.y, -2.0, 1e-12);
  PERTO(l.b.x, 10.0, 1e-12);
  PERTO(std::get<Circulo>(*deslocar(Circulo{{0, 0}, 5}, 2, {0, 1})).r, 3.0, 1e-12);
  PERTO(std::get<Circulo>(*deslocar(Circulo{{0, 0}, 5}, 2, {0, 9})).r, 7.0, 1e-12);
  VERIFICA(!deslocar(Circulo{{0, 0}, 1}, 2, {0, 0.5}));  // não cabe por dentro
  PERTO(std::get<Arco>(*deslocar(Arco{{0, 0}, 5, 0, 90}, 1, {10, 10})).r, 6.0, 1e-12);
  VERIFICA(!deslocar(Texto{{0, 0}, 1, 0, "x"}, 1, {1, 1}));

  // Quadrado fechado 10 × 10, deslocado 1 para dentro: quadrado 8 × 8 com cantos vivos.
  const Polilinha q{{{0, 0}, {10, 0}, {10, 10}, {0, 10}}, {0, 0, 0, 0}, true, 0};
  const auto d = std::get<Polilinha>(*deslocar(q, 1, {5, 5}));
  VERIFICA(d.v.size() == 4 && d.fechada);
  PERTO(d.v[0].x, 1.0, 1e-12);
  PERTO(d.v[0].y, 1.0, 1e-12);
  PERTO(d.v[2].x, 9.0, 1e-12);
  PERTO(geo::area(d.v), 64.0, 1e-9);
  // Para fora: 12 × 12.
  PERTO(geo::area(std::get<Polilinha>(*deslocar(q, 1, {20, 5})).v), 144.0, 1e-9);

  // Polilinha aberta: reta, semicírculo tangente (bulge −1, para baixo... horário) e reta de volta.
  // (0,0)→(10,0), arco de (10,0) a (10,4) passando por (12,2), depois (10,4)→(0,4): um "U" deitado.
  const Polilinha u{{{0, 0}, {10, 0}, {10, 4}, {0, 4}}, {0, 1, 0, 0}, false, 0};
  const auto du = std::get<Polilinha>(*deslocar(u, 1, {5, 2}));  // para dentro do U
  VERIFICA(du.v.size() == 4);
  PERTO(du.v[0].y, 1.0, 1e-12);
  PERTO(du.v[1].x, 10.0, 1e-9);
  PERTO(du.v[1].y, 1.0, 1e-9);
  PERTO(du.v[2].y, 3.0, 1e-9);
  PERTO(du.bulge[1], 1.0, 1e-12);  // mesma curvatura (mesmo ângulo central), raio 1 em vez de 2
  PERTO(distancia({11, 2}, Geometria{du}), 0.0, 1e-9);
}
