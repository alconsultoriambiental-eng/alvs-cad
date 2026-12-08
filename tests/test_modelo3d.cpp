// Modelo 3D: triangulação, extrusão das paredes e gravação em OBJ.

#include <cmath>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/modelo3d.hpp"
#include "teste.hpp"

using namespace alvs;

TESTE("3D: triangular um L côncavo dá n-2 triângulos") {
  const std::vector<geo::Vec2> l = {{0, 0}, {4, 0}, {4, 1}, {1, 1}, {1, 3}, {0, 3}};
  const auto t = doc::triangularPoligono(l);
  VERIFICA(t.size() == 4);
  double a = 0;
  for (const auto& tri : t)
    a += geo::vetorial(l[tri[1]] - l[tri[0]], l[tri[2]] - l[tri[0]]) / 2;
  PERTO(a, 6.0, 1e-9);
}

TESTE("3D: caixa extrudada tem volume = área × altura") {
  doc::Malha m;
  doc::extrudar(m, {{0, 0}, {10, 0}, {10, 0.2}, {0, 0.2}}, 0, 2.8);
  PERTO(m.volume(), 5.6, 1e-9);
  VERIFICA(m.f.size() == 12);
}

TESTE("3D: polígono em sentido horário também dá volume positivo") {
  doc::Malha m;
  doc::extrudar(m, {{0, 0}, {0, 2}, {3, 2}, {3, 0}}, 1, 2);
  PERTO(m.volume(), 6.0, 1e-9);
}

TESTE("3D: anel (parede fechada) desconta o vazio de dentro") {
  doc::Malha m;
  doc::extrudarAnel(m, {{-0.2, -0.2}, {4, -0.2}, {4, 3}, {-0.2, 3}}, {{0.2, 0.2}, {3.6, 0.2}, {3.6, 2.6}, {0.2, 2.6}}, 0, 2.8);
  PERTO(m.volume(), (4.2 * 3.2 - 3.4 * 2.4) * 2.8, 1e-9);
}

TESTE("3D: paredes da sessão viram malha e OBJ") {
  doc::Documento d;
  cmd::Sessao s(d);
  for (const char* c : {"PL", "0 0", "10 0", "10 5", "", "REC", "20 0", "24 3"}) s.texto(c);
  s.texto("PAREDE 0,2");
  s.texto("T");
  s.texto("");
  const auto m = doc::modeloDasParedes(d, 2.8);
  // L aberto: eixo 15 m × 0,2; retângulo fechado: perímetro 14 m × 0,2.
  PERTO(m.volume(), (15 * 0.2 + 14 * 0.2) * 2.8, 1e-6);
  const auto obj = doc::gravarObj(m);
  VERIFICA(obj.find("\nv ") != std::string::npos);
  VERIFICA(obj.find("\nf ") != std::string::npos);
  VERIFICA(obj.find(",", obj.find("\nv ")) == std::string::npos);  // ponto decimal, não vírgula
}
