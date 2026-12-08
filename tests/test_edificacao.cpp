// Edificações em planta: paredes com espessura a partir do eixo.

#include <cmath>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/edificacao.hpp"
#include "alvs/documento/hachura.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
double areaAnel(const std::vector<geo::Vec2>& p) {
  double a = 0;
  for (size_t i = 0; i < p.size(); ++i) a += geo::vetorial(p[i], p[(i + 1) % p.size()]);
  return std::abs(a) / 2;
}
}  // namespace

TESTE("parede: eixo reto vira retângulo com a espessura") {
  const auto c = doc::contornoDeParede({{0, 0}, {10, 0}}, false, 0.2);
  VERIFICA(c.size() == 1);
  VERIFICA(c[0].size() == 4);
  PERTO(areaAnel(c[0]), 2.0, 1e-9);
  PERTO(c[0][0].y, 0.1, 1e-12);
  PERTO(c[0][3].y, -0.1, 1e-12);
}

TESTE("parede: canto em L com meia-esquadria (área = comprimento do eixo × espessura)") {
  const auto c = doc::contornoDeParede({{0, 0}, {10, 0}, {10, 5}}, false, 0.2);
  VERIFICA(c.size() == 1);
  PERTO(areaAnel(c[0]), 3.0, 1e-9);
  // canto de dentro e de fora no vértice (10, 0)
  PERTO(c[0][1].x, 9.9, 1e-9);
  PERTO(c[0][1].y, 0.1, 1e-9);
  PERTO(c[0][4].x, 10.1, 1e-9);
  PERTO(c[0][4].y, -0.1, 1e-9);
}

TESTE("parede: eixo fechado dá a face externa e a interna") {
  const auto c = doc::contornoDeParede({{0, 0}, {4, 0}, {4, 3}, {0, 3}}, true, 0.2);
  VERIFICA(c.size() == 2);
  // um lado 4,2 × 3,2 e o outro 3,8 × 2,8
  const double a1 = areaAnel(c[0]), a2 = areaAnel(c[1]);
  PERTO(std::max(a1, a2), 4.2 * 3.2, 1e-9);
  PERTO(std::min(a1, a2), 3.8 * 2.8, 1e-9);
}

TESTE("parede: espessura inválida ou eixo curto não faz nada") {
  VERIFICA(doc::contornoDeParede({{0, 0}, {10, 0}}, false, 0).empty());
  VERIFICA(doc::contornoDeParede({{0, 0}}, false, 0.2).empty());
  VERIFICA(doc::contornoDeParede({{0, 0}, {0, 0}}, false, 0.2).empty());
}

TESTE("Sess\xC3\xA3o: PAREDE transforma os eixos selecionados em paredes na camada PAREDES") {
  doc::Documento d;
  cmd::Sessao s(d);
  for (const char* c : {"PL", "0 0", "10 0", "10 5", "", "L", "20 0", "20 4", ""}) s.texto(c);
  s.consumirMensagens();
  s.texto("PAREDE 0,2");
  s.texto("T");
  s.texto("");
  const auto m = s.consumirMensagens();
  bool achou = false;
  for (const auto& x : m) achou |= x.find("2 paredes de espessura 0,20 na camada PAREDES") != std::string::npos;
  VERIFICA(achou);
  VERIFICA(d.camada("PAREDES") != nullptr);
  double area = 0;
  size_t n = 0;
  for (const auto& e : d.entidades())
    if (e.camada == "PAREDES") {
      ++n;
      area += std::abs(doc::areaDe(e.g));
    }
  VERIFICA(n == 2);
  PERTO(area, 3.0 + 0.8, 1e-9);
  VERIFICA(d.entidades().size() == 4);  // os eixos ficam
  s.texto("U");
  VERIFICA(d.entidades().size() == 2);
}

TESTE("Sess\xC3\xA3o: PAREDE com espessura inv\xC3\xA1lida s\xC3\xB3 explica") {
  doc::Documento d;
  cmd::Sessao s(d);
  s.texto("PAREDE abc");
  const auto m = s.consumirMensagens();
  bool achou = false;
  for (const auto& x : m) achou |= x.find("Use PAREDE") != std::string::npos;
  VERIFICA(achou);
  VERIFICA(!s.emComando());
}
