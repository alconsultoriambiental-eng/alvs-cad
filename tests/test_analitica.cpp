#include "alvs/geometria/analitica.hpp"
#include "teste.hpp"

using namespace alvs::geo;

TESTE("Analítica: interseção de retas e de segmentos") {
  auto p = intersecao(Reta::porDoisPontos({0, 0}, {10, 10}), Reta::porDoisPontos({0, 10}, {10, 0}));
  VERIFICA(p.has_value());
  PERTO(p->x, 5, 1e-12);
  PERTO(p->y, 5, 1e-12);
  VERIFICA(!intersecao(Reta::porDoisPontos({0, 0}, {1, 0}), Reta::porDoisPontos({0, 1}, {5, 1})).has_value());  // paralelas
  VERIFICA(intersecao(Segmento{{0, 0}, {2, 0}}, Segmento{{1, -1}, {1, 1}}).has_value());
  VERIFICA(!intersecao(Segmento{{0, 0}, {2, 0}}, Segmento{{3, -1}, {3, 1}}).has_value());  // a reta cruza, o segmento não
  VERIFICA(intersecao(Segmento{{0, 0}, {2, 0}}, Segmento{{2, 0}, {2, 5}}).has_value());     // toca no extremo
}

TESTE("Analítica: reta × circunferência e circunferência × circunferência") {
  auto r = intersecao(Reta::porDoisPontos({-10, 3}, {10, 3}), Circulo{{0, 0}, 5});
  VERIFICA(r.size() == 2);
  PERTO(r[0].x, -4, 1e-12);
  PERTO(r[1].x, 4, 1e-12);
  VERIFICA(intersecao(Reta::porDoisPontos({-10, 5}, {10, 5}), Circulo{{0, 0}, 5}).size() == 1);  // tangente
  VERIFICA(intersecao(Reta::porDoisPontos({-10, 6}, {10, 6}), Circulo{{0, 0}, 5}).empty());
  auto c = intersecao(Circulo{{0, 0}, 5}, Circulo{{8, 0}, 5});
  VERIFICA(c.size() == 2);
  PERTO(c[0].x, 4, 1e-12);
  PERTO(std::abs(c[0].y), 3, 1e-12);
  VERIFICA(intersecao(Circulo{{0, 0}, 5}, Circulo{{10, 0}, 5}).size() == 1);  // tangentes externas
  VERIFICA(intersecao(Circulo{{0, 0}, 5}, Circulo{{20, 0}, 5}).empty());
  VERIFICA(intersecao(Circulo{{0, 0}, 5}, Circulo{{0, 0}, 3}).empty());       // concêntricas
}

TESTE("Analítica: circunferência por 3 pontos, mediatriz e bissetriz") {
  auto c = circuloPor3Pontos({0, 0}, {6, 0}, {0, 8});
  VERIFICA(c.has_value());
  PERTO(c->c.x, 3, 1e-12);
  PERTO(c->c.y, 4, 1e-12);
  PERTO(c->r, 5, 1e-12);
  VERIFICA(!circuloPor3Pontos({0, 0}, {1, 1}, {2, 2}).has_value());
  const Reta m = mediatriz({0, 0}, {4, 0});
  PERTO(m.p.x, 2, 1e-12);
  PERTO(escalar(m.d, Vec2{1, 0}), 0, 1e-12);
  const Reta b = bissetriz({10, 0}, {0, 0}, {0, 10});
  PERTO(graus(std::atan2(b.d.y, b.d.x)), 45, 1e-12);
}

TESTE("Analítica: tangentes por um ponto externo") {
  // Ponto a 10 do centro, raio 6: o comprimento da tangente é 8 (triângulo 6-8-10).
  auto t = tangentesPorPonto({10, 0}, Circulo{{0, 0}, 6});
  VERIFICA(t.size() == 2);
  for (auto q : t) {
    PERTO(distancia(q, {0, 0}), 6, 1e-9);
    PERTO(distancia(q, {10, 0}), 8, 1e-9);
    PERTO(escalar(q - Vec2{0, 0}, q - Vec2{10, 0}), 0, 1e-9);  // raio perpendicular à tangente
  }
  VERIFICA(tangentesPorPonto({1, 0}, Circulo{{0, 0}, 6}).empty());
}

TESTE("Analítica: tangentes comuns a duas circunferências") {
  const Circulo a{{0, 0}, 2}, b{{10, 0}, 3};
  for (bool internas : {false, true}) {
    auto ts = tangentesComuns(a, b, internas);
    VERIFICA(ts.size() == 2);
    for (auto& t : ts) {
      PERTO(distancia(t.emA, a.c), a.r, 1e-9);
      PERTO(distancia(t.emB, b.c), b.r, 1e-9);
      const Reta r = Reta::porDoisPontos(t.emA, t.emB);
      PERTO(distancia(a.c, r), a.r, 1e-9);  // a reta encosta nas duas circunferências
      PERTO(distancia(b.c, r), b.r, 1e-9);
      const bool ladosOpostos = lado(a.c, r) != lado(b.c, r);
      VERIFICA(ladosOpostos == internas);
    }
  }
  VERIFICA(tangentesComuns({{0, 0}, 5}, {{1, 0}, 1}, false).empty());  // uma dentro da outra
}

TESTE("Analítica: concordância (FILLET) entre duas retas em ângulo reto") {
  auto f = concordar({0, 10}, {0, 0}, {10, 0}, 2);
  VERIFICA(f.has_value());
  PERTO(f->centro.x, 2, 1e-12);
  PERTO(f->centro.y, 2, 1e-12);
  PERTO(f->t1.y, 2, 1e-12);
  PERTO(f->t2.x, 2, 1e-12);
  VERIFICA(!concordar({0, 1}, {0, 0}, {1, 0}, 5).has_value());  // raio não cabe
  VERIFICA(!concordar({-1, 0}, {0, 0}, {1, 0}, 1).has_value());  // retas alinhadas
}

TESTE("Desenho geométrico: dividir segmento e polígonos regulares") {
  auto d = dividir({0, 0}, {10, 0}, 4);
  VERIFICA(d.size() == 3);
  PERTO(d[1].x, 5, 1e-12);
  auto h = poligonoRegular({0, 0}, 10, 6);
  VERIFICA(h.size() == 6);
  PERTO(distancia(h[0], h[1]), 10, 1e-9);  // hexágono inscrito: lado = raio
  auto q = poligonoRegular({0, 0}, 5, 4, false, PI / 4);
  PERTO(distancia(q[0], q[1]), 10, 1e-9);  // quadrado circunscrito: apótema 5, lado 10
}

TESTE("Cônicas: elipse e parábola por foco e diretriz") {
  Elipse e{{0, 0}, 5, 3, 0};
  PERTO(e.ponto(0).x, 5, 1e-12);
  PERTO(e.ponto(PI / 2).y, 3, 1e-12);
  PERTO(e.area(), PI * 15, 1e-12);
  PERTO(Elipse({{0, 0}, 4, 4, 0}).perimetro(), 2 * PI * 4, 1e-9);
  PERTO(e.perimetro(), 25.526998863398, 1e-6);  // valor de referência da integral elíptica
  // Parábola y = x²/4: foco (0,1), diretriz y = −1.
  Parabola p{{0, 1}, Reta::porDoisPontos({-1, -1}, {1, -1})};
  PERTO(p.p(), 1, 1e-12);
  PERTO(p.vertice().y, 0, 1e-12);
  const Vec2 q = p.ponto(4);
  PERTO(q.y, 4, 1e-12);
  PERTO(distancia(q, p.foco), distancia(q, p.diretriz), 1e-12);  // definição da parábola
}
