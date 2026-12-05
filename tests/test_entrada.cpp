// Mesmos casos que o ALVS Infra 0.3 conferia em tests/test_fase1.mjs para a linha de comando.

#include "alvs/comandos/entrada.hpp"
#include "alvs/geometria/poligono.hpp"
#include "teste.hpp"

using namespace alvs;
using namespace alvs::cmd;

TESTE("Comandos: apelidos, maiúsculas e acentos") {
  VERIFICA(resolverComando("l")->id == "linha");
  VERIFICA(resolverComando("  PL ")->id == "polilinha");
  VERIFICA(resolverComando("círculo")->id == "circulo");
  VERIFICA(resolverComando("Distância")->id == "distancia");
  auto z = resolverComando("z e");
  VERIFICA(z && z->id == "zoom" && z->args.size() == 1 && z->args[0] == "E");
  VERIFICA(!resolverComando("XYZ").has_value());
  VERIFICA(!resolverComando("   ").has_value());
}

TESTE("Números digitados: vírgula, ponto e milhar") {
  PERTO(numeroDigitado("241,67"), 241.67, 1e-12);
  PERTO(numeroDigitado("241.670"), 241.67, 1e-12);  // um ponto só é sempre decimal
  PERTO(numeroDigitado("9.438.711,50"), 9438711.5, 1e-9);
  PERTO(numeroDigitado("9.438.711"), 9438711, 1e-9);
  PERTO(numeroDigitado("-10"), -10, 0);
  PERTO(numeroDigitado("\xE2\x88\x92" "5,5"), -5.5, 1e-12);  // sinal de menos tipográfico
  PERTO(numeroDigitado("+3"), 3, 0);
  VERIFICA(std::isnan(numeroDigitado("1,2,3")));
  VERIFICA(std::isnan(numeroDigitado("12.34,5")));
  VERIFICA(std::isnan(numeroDigitado("abc")));
  VERIFICA(std::isnan(numeroDigitado("")));
}

TESTE("Ângulos: decimal, graus/minutos/segundos e rumos") {
  PERTO(interpretarAngulo("94,2714"), 94.2714, 1e-12);
  PERTO(interpretarAngulo("94°16'17\""), 94 + 16 / 60.0 + 17 / 3600.0, 1e-12);
  PERTO(interpretarAngulo("94d16'17\""), 94 + 16 / 60.0 + 17 / 3600.0, 1e-12);
  PERTO(interpretarAngulo("N 85°43' E"), 85 + 43 / 60.0, 1e-12);
  PERTO(interpretarAngulo("85°43' SE"), 180 - (85 + 43 / 60.0), 1e-12);
  PERTO(interpretarAngulo("S 10° O"), 190, 1e-12);
  PERTO(interpretarAngulo("N 30° W"), 330, 1e-12);
  PERTO(interpretarAngulo("N 45 L"), 45, 1e-12);
  VERIFICA(std::isnan(interpretarAngulo("94°61'")));       // minutos ≥ 60
  VERIFICA(std::isnan(interpretarAngulo("N 95° E")));      // rumo > 90°
  VERIFICA(std::isnan(interpretarAngulo("400")));
  VERIFICA(std::isnan(interpretarAngulo("xyz")));
}

TESTE("Pontos digitados: absoluto, relativo e polar") {
  auto a = interpretarPonto("543806 9438711", std::nullopt, true);
  VERIFICA(a.ok && a.forma == "absoluto");
  PERTO(a.p.x, 543806, 0);
  auto troca = interpretarPonto("9438711;543806", std::nullopt, true);  // Norte e Este trocados
  VERIFICA(troca.ok);
  PERTO(troca.p.x, 543806, 0);
  VERIFICA(!interpretarPonto("10 20", std::nullopt, true).ok);  // fora da faixa UTM
  auto xy = interpretarPonto("10,20", std::nullopt);             // desenho técnico: x,y
  VERIFICA(xy.ok);
  PERTO(xy.p.y, 20, 0);
  auto rel = interpretarPonto("@25 -10", geo::Vec2{100, 100});
  VERIFICA(rel.ok && rel.forma == "relativo");
  PERTO(rel.p.x, 125, 0);
  PERTO(rel.p.y, 90, 0);
  VERIFICA(!interpretarPonto("@25 -10", std::nullopt).ok);
  auto pol = interpretarPonto("@100<90", geo::Vec2{0, 0});
  VERIFICA(pol.ok && pol.forma == "polar");
  PERTO(pol.p.x, 100, 1e-9);
  PERTO(pol.p.y, 0, 1e-9);
  auto rumo = interpretarPonto("@241,67<N 85°43' E", geo::Vec2{0, 0});
  VERIFICA(rumo.ok);
  PERTO(geo::distancia(rumo.p, {0, 0}), 241.67, 1e-9);
  PERTO(geo::azimute({0, 0}, rumo.p), 85 + 43 / 60.0, 1e-9);
  VERIFICA(!interpretarPonto("@-5<90", geo::Vec2{0, 0}).ok);
  VERIFICA(!interpretarPonto("10", std::nullopt).ok);
}

TESTE("Poligonal digitada por memorial fecha no ponto de partida") {
  // Quadrado de 100 m descrito lado a lado por distância e azimute, como num memorial descritivo.
  geo::Vec2 p{500000, 9400000};
  const geo::Vec2 inicio = p;
  for (const char* lado : {"@100<0", "@100<90°", "@100<S 0° E", "@100<270"}) {
    auto r = interpretarPonto(lado, p);
    VERIFICA(r.ok);
    p = r.p;
  }
  PERTO(geo::distancia(p, inicio), 0, 1e-6);
}

TESTE("Medidas entre pontos e modo ortogonal") {
  auto m = medir({0, 0}, {30, 40}, 100.0, 105.0);
  PERTO(m.dist, 50, 1e-12);
  PERTO(m.azimute, geo::graus(std::atan2(30, 40)), 1e-12);
  PERTO(*m.dz, 5, 1e-12);
  PERTO(*m.declividade, 10, 1e-12);
  PERTO(*m.inclinada, std::hypot(50, 5), 1e-12);
  VERIFICA(!medir({0, 0}, {1, 1}).dz.has_value());
  auto o = ortogonal({0, 0}, {10, 3});
  PERTO(o.y, 0, 0);
  o = ortogonal({0, 0}, {2, 9});
  PERTO(o.x, 0, 0);
}
