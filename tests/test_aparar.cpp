// Aparar, estender, concordar e chanfrar: geometria pura.

#include <cmath>

#include "alvs/documento/aparar.hpp"
#include "alvs/documento/operacoes.hpp"
#include "teste.hpp"

using namespace alvs;
using geo::Vec2;

namespace {
bool perto(Vec2 a, Vec2 b, double tol = 1e-9) { return geo::distancia(a, b) <= tol; }
std::vector<const doc::Geometria*> ptrs(const std::vector<doc::Geometria>& v) {
  std::vector<const doc::Geometria*> out;
  for (const auto& g : v) out.push_back(&g);
  return out;
}
}  // namespace

TESTE("Aparar linha: tira o trecho do clique entre os cortes vizinhos; sem corte, sai inteira") {
  const doc::Geometria alvo = doc::Linha{{0, 0}, {10, 0}, 1, 11};
  const std::vector<doc::Geometria> arestas = {doc::Linha{{3, -1}, {3, 1}}, doc::Linha{{7, -1}, {7, 1}}};

  auto r = doc::aparar(alvo, {5, 0.1}, ptrs(arestas));  // meio: sobram dois pedaços
  VERIFICA(r.mudou && r.pedacos.size() == 2);
  const auto& p0 = std::get<doc::Linha>(r.pedacos[0]);
  const auto& p1 = std::get<doc::Linha>(r.pedacos[1]);
  VERIFICA(perto(p0.a, {0, 0}) && perto(p0.b, {3, 0}) && perto(p1.a, {7, 0}) && perto(p1.b, {10, 0}));
  PERTO(p0.zb, 4.0, 1e-9);  // cota interpolada no corte
  PERTO(p1.za, 8.0, 1e-9);

  r = doc::aparar(alvo, {9, 0}, ptrs(arestas));  // ponta: sobra um pedaço
  VERIFICA(r.mudou && r.pedacos.size() == 1);
  VERIFICA(perto(std::get<doc::Linha>(r.pedacos[0]).b, {7, 0}));

  r = doc::aparar(alvo, {5, 0}, {});  // nenhuma aresta: sai inteira
  VERIFICA(r.mudou && r.pedacos.empty());

  // Aresta que não alcança o alvo não corta (só a reta suporte cruzaria).
  const std::vector<doc::Geometria> curta = {doc::Linha{{5, 1}, {5, 3}}};
  r = doc::aparar(alvo, {2, 0}, ptrs(curta));
  VERIFICA(r.mudou && r.pedacos.empty());
}

TESTE("Aparar círculo vira arco; arco e polilinha com trecho curvo mantêm a curva") {
  const doc::Geometria c = doc::Circulo{{0, 0}, 5};
  const std::vector<doc::Geometria> eixo = {doc::Linha{{-10, 0}, {10, 0}}};
  auto r = doc::aparar(c, {0, 5}, ptrs(eixo));  // clique na metade de cima: fica a de baixo
  VERIFICA(r.mudou && r.pedacos.size() == 1);
  const auto& a = std::get<doc::Arco>(r.pedacos[0]);
  PERTO(a.anguloInicial, 180.0, 1e-9);
  PERTO(a.anguloFinal, 360.0, 1e-9);
  PERTO(doc::distancia({0, -5}, r.pedacos[0]), 0.0, 1e-9);

  // Círculo com um corte só (tangente) não se apara.
  const std::vector<doc::Geometria> tangente = {doc::Linha{{-10, 5}, {10, 5}}};
  VERIFICA(!doc::aparar(c, {0, -5}, ptrs(tangente)).mudou);

  // Arco de 0° a 180° cortado pela vertical x = 0: clique à esquerda deixa de 0° a 90°.
  const doc::Geometria arco = doc::Arco{{0, 0}, 5, 0, 180};
  const std::vector<doc::Geometria> vertical = {doc::Linha{{0, 0}, {0, 10}}};
  r = doc::aparar(arco, {-4, 3}, ptrs(vertical));
  VERIFICA(r.mudou && r.pedacos.size() == 1);
  PERTO(std::get<doc::Arco>(r.pedacos[0]).anguloFinal, 90.0, 1e-9);

  // Polilinha: reta de (0,0) a (10,0) e meia volta (bulge 1) até (10,10); aparar o fim da curva.
  doc::Polilinha pl{{{0, 0}, {10, 0}, {10, 10}}, {0, 1, 0}, false, 0};
  const std::vector<doc::Geometria> corte = {doc::Linha{{0, 5}, {20, 5}}};  // corta a curva no ponto mais à direita (15,5)
  r = doc::aparar(pl, {12, 9}, ptrs(corte));
  VERIFICA(r.mudou && r.pedacos.size() == 1);
  const auto& q = std::get<doc::Polilinha>(r.pedacos[0]);
  VERIFICA(q.v.size() == 3 && perto(q.v[2], {15, 5}, 1e-9));
  PERTO(q.bulge[1], std::tan(geo::PI / 8), 1e-12);  // um quarto de volta
}

TESTE("Aparar polilinha fechada: dois cortes deixam a parte do outro lado, aberta") {
  doc::Polilinha quadrado{{{0, 0}, {10, 0}, {10, 10}, {0, 10}}, {}, true, 0};
  const std::vector<doc::Geometria> faca = {doc::Linha{{5, -1}, {5, 11}}};
  auto r = doc::aparar(quadrado, {10, 5}, ptrs(faca));  // tira a metade direita
  VERIFICA(r.mudou && r.pedacos.size() == 1);
  const auto& p = std::get<doc::Polilinha>(r.pedacos[0]);
  VERIFICA(!p.fechada && p.v.size() == 4);
  VERIFICA(perto(p.v.front(), {5, 10}) && perto(p.v[1], {0, 10}) && perto(p.v[2], {0, 0}) && perto(p.v.back(), {5, 0}));
}

TESTE("Estender linha, arco e polilinha até o primeiro limite alcançado") {
  const std::vector<doc::Geometria> limites = {doc::Linha{{20, -10}, {20, 10}}, doc::Linha{{15, -10}, {15, 10}},
                                              doc::Linha{{-5, -10}, {-5, 10}}};
  auto g = doc::estender(doc::Linha{{0, 0}, {10, 0}}, {9, 0}, ptrs(limites));
  VERIFICA(g && perto(std::get<doc::Linha>(*g).b, {15, 0}) && perto(std::get<doc::Linha>(*g).a, {0, 0}));
  g = doc::estender(doc::Linha{{0, 0}, {10, 0}}, {1, 0}, ptrs(limites));
  VERIFICA(g && perto(std::get<doc::Linha>(*g).a, {-5, 0}));
  VERIFICA(!doc::estender(doc::Linha{{0, 0}, {0, 10}}, {0, 9}, ptrs(limites)));  // paralela: nada a alcançar

  // Arco de 90° a 180°, raio 10: o fim (180°) avança até a reta y = -5 (210°).
  const std::vector<doc::Geometria> chao = {doc::Linha{{-20, -5}, {20, -5}}};
  g = doc::estender(doc::Arco{{0, 0}, 10, 90, 180}, {-10, 0.5}, ptrs(chao));
  VERIFICA(g.has_value());
  if (g) PERTO(std::get<doc::Arco>(*g).anguloFinal, 210.0, 1e-9);

  // Polilinha: o último trecho (reto) se alonga.
  g = doc::estender(doc::Polilinha{{{0, 0}, {5, 5}, {10, 5}}, {}, false, 0}, {9, 5}, ptrs(limites));
  VERIFICA(g && perto(std::get<doc::Polilinha>(*g).v.back(), {15, 5}));
  VERIFICA(!doc::estender(doc::Circulo{{0, 0}, 1}, {1, 0}, ptrs(limites)));
}

TESTE("Concordar e chanfrar duas linhas, do lado dos cliques") {
  const doc::Linha h{{0, 0}, {10, 0}}, v{{12, 2}, {12, 10}};  // não se tocam: o vértice é (12, 0)
  auto k = doc::concordarLinhas(h, {2, 0}, v, {12, 8}, 0);
  VERIFICA(k && perto(k->a.b, {12, 0}) && perto(k->b.a, {12, 0}) && !k->ligacao);

  k = doc::concordarLinhas(h, {2, 0}, v, {12, 8}, 2);
  VERIFICA(k.has_value());
  if (k) {
    VERIFICA(perto(k->a.a, {0, 0}) && perto(k->a.b, {10, 0}, 1e-9));
    VERIFICA(perto(k->b.a, {12, 2}, 1e-9) && perto(k->b.b, {12, 10}));
    const auto& arc = std::get<doc::Arco>(*k->ligacao);
    VERIFICA(perto(arc.c, {10, 2}, 1e-9));
    PERTO(arc.r, 2.0, 1e-12);
    PERTO(arc.anguloInicial, -90.0, 1e-9);
    PERTO(arc.anguloFinal, 0.0, 1e-9);
  }
  VERIFICA(!doc::concordarLinhas(h, {2, 0}, v, {12, 8}, 50));  // raio grande demais
  VERIFICA(!doc::concordarLinhas(h, {2, 0}, doc::Linha{{0, 5}, {10, 5}}, {3, 5}, 1));  // paralelas

  // Linhas que se cruzam: o clique escolhe o lado que fica.
  const doc::Linha x1{{-5, 0}, {5, 0}}, x2{{0, -5}, {0, 5}};
  k = doc::concordarLinhas(x1, {-4, 0}, x2, {0, 4}, 0);
  VERIFICA(k && perto(k->a.a, {-5, 0}) && perto(k->a.b, {0, 0}) && perto(k->b.a, {0, 0}) && perto(k->b.b, {0, 5}));

  auto c = doc::chanfrarLinhas(h, {2, 0}, v, {12, 8}, 3, 4);
  VERIFICA(c && perto(c->a.b, {9, 0}) && perto(c->b.a, {12, 4}));
  if (c) {
    const auto& l = std::get<doc::Linha>(*c->ligacao);
    VERIFICA(perto(l.a, {9, 0}) && perto(l.b, {12, 4}));
  }
  VERIFICA(!doc::chanfrarLinhas(h, {2, 0}, v, {12, 8}, 30, 1));
}

// ------------------------------------------------------------------ pela linha de comando

#include "alvs/comandos/sessao.hpp"

TESTE("Comandos TR, EX, F e CHA pela linha de comando; U desfaz cada um") {
  doc::Documento d;
  cmd::Sessao s(d);
  s.tolerancia = 0.3;
  const auto alvo = d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {10, 0}}});
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{4, -2}, {4, 2}}});
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{6, -2}, {6, 2}}});

  // TRIM no meio: a linha vira duas (a original fica com o primeiro pedaço).
  s.texto("TR");
  VERIFICA(s.aviso().find("aparar") != std::string::npos);
  s.ponto({5, 0.1});
  VERIFICA(d.tamanho() == 4);
  VERIFICA(perto(std::get<doc::Linha>(d.procurar(alvo)->g).b, {4, 0}));
  s.texto("");  // Enter conclui
  VERIFICA(!s.emComando());
  s.texto("U");
  VERIFICA(d.tamanho() == 3 && perto(std::get<doc::Linha>(d.procurar(alvo)->g).b, {10, 0}));

  // EXTEND: a vertical de x = 4 sobe até a linha nova y = 5.
  const auto teto = d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 5}, {10, 5}}});
  s.texto("EX");
  s.ponto({4, 1.9});
  s.texto("");
  const auto* v = d.procurar(alvo + 1);
  VERIFICA(v && perto(std::get<doc::Linha>(v->g).b, {4, 5}));
  d.remover(teto);

  // FILLET com raio digitado como opção: duas linhas que se cruzam viram canto arredondado.
  doc::Documento d2;
  cmd::Sessao s2(d2);
  s2.tolerancia = 0.3;
  const auto h = d2.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {10, 0}}});
  const auto w = d2.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{8, -3}, {8, 10}}});
  s2.texto("F");
  s2.texto("R");
  s2.texto("2");
  VERIFICA(s2.aviso().find("raio 2,000") != std::string::npos);
  s2.ponto({1, 0});
  s2.ponto({8, 9});
  VERIFICA(!s2.emComando() && d2.tamanho() == 3);
  VERIFICA(perto(std::get<doc::Linha>(d2.procurar(h)->g).b, {6, 0}, 1e-9));
  VERIFICA(perto(std::get<doc::Linha>(d2.procurar(w)->g).a, {8, 2}, 1e-9));
  s2.texto("U");
  VERIFICA(d2.tamanho() == 2);

  // CHAMFER com distâncias nos argumentos.
  s2.texto("CHA 1 2");
  s2.ponto({1, 0});
  s2.ponto({8, 9});
  VERIFICA(d2.tamanho() == 3);
  VERIFICA(perto(std::get<doc::Linha>(d2.procurar(h)->g).b, {7, 0}, 1e-9));
  VERIFICA(perto(std::get<doc::Linha>(d2.procurar(w)->g).a, {8, 2}, 1e-9));

  // Círculo não entra no FILLET (por enquanto) e a mensagem diz por quê.
  d2.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Circulo{{30, 0}, 1}});
  s2.texto("F");
  s2.ponto({31, 0});
  const auto msgs = s2.consumirMensagens();
  bool achou = false;
  for (const auto& m : msgs) achou |= m.find("duas linhas, ou uma polilinha") != std::string::npos;
  VERIFICA(achou);
  s2.cancelar();
}
