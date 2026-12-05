#include "alvs/geometria/poligono.hpp"
#include "teste.hpp"

using namespace alvs::geo;

TESTE("Polígono: área, perímetro e centroide") {
  const std::vector<Vec2> q{{0, 0}, {10, 0}, {10, 10}, {0, 10}};
  PERTO(areaAssinada(q), 100, 1e-12);
  const std::vector<Vec2> horario(q.rbegin(), q.rend());
  PERTO(areaAssinada(horario), -100, 1e-12);
  PERTO(perimetro(q), 40, 1e-12);
  PERTO(perimetro(q, false), 30, 1e-12);
  PERTO(centroide(q).x, 5, 1e-12);
  PERTO(centroide(q).y, 5, 1e-12);
}

TESTE("Polígono: área exata com coordenadas UTM grandes") {
  // O mesmo quadrado deslocado para o Norte de 9.438.000 m: a origem local evita perda de precisão.
  std::vector<Vec2> q{{543800, 9438700}, {543900, 9438700}, {543900, 9438800}, {543800, 9438800}};
  PERTO(area(q), 10000, 1e-6);
  PERTO(centroide(q).y, 9438750, 1e-6);
}

TESTE("Polígono: ponto interno e lados que se cruzam") {
  const std::vector<Vec2> q{{0, 0}, {10, 0}, {10, 10}, {0, 10}};
  VERIFICA(dentro(q, {5, 5}));
  VERIFICA(!dentro(q, {15, 5}));
  const std::vector<Vec2> laco{{0, 0}, {10, 10}, {10, 0}, {0, 10}};  // gravata-borboleta
  VERIFICA(autoIntersecoes(laco).size() == 1);
  VERIFICA(autoIntersecoes(q).empty());
}

TESTE("Azimute, rumo e graus/minutos/segundos") {
  PERTO(azimute({0, 0}, {0, 10}), 0, 1e-12);
  PERTO(azimute({0, 0}, {10, 0}), 90, 1e-12);
  PERTO(azimute({0, 0}, {0, -10}), 180, 1e-12);
  PERTO(azimute({0, 0}, {-10, 0}), 270, 1e-12);
  auto r = rumoDe(94.2714);
  PERTO(r.angulo, 85.7286, 1e-9);
  VERIFICA(r.quadrante == "SE");
  VERIFICA(rumoDe(315).quadrante == "NO");
  VERIFICA(gms(94.27138889) == "94°16'17\"");
  VERIFICA(gms(10.5, 2) == "10°30'00,00\"");
}
