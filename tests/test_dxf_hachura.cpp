// HATCH do DXF (arquivo feito pelo ezdxf): contornos de polilinha e de arestas, padrões e sólida.

#include <cmath>
#include <map>

#include "alvs/arquivos/dxf.hpp"
#include "alvs/geometria/poligono.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
struct Resumo {
  size_t linhas = 0;
  double comprimento = 0;
  std::map<long, size_t> angulos;  // ângulo (graus, 0–179) → quantidade
  std::vector<doc::Linha> ls;
};
std::map<std::string, Resumo> porCamada(const doc::Documento& d) {
  std::map<std::string, Resumo> r;
  for (const auto& e : d.entidades())
    if (const auto* l = std::get_if<doc::Linha>(&e.g)) {
      auto& x = r[e.camada];
      ++x.linhas;
      x.comprimento += geo::distancia(l->a, l->b);
      double a = std::atan2(l->b.y - l->a.y, l->b.x - l->a.x) * 180 / geo::PI;
      if (a < 0) a += 180;
      x.angulos[std::lround(a) % 180]++;
      x.ls.push_back(*l);
    }
  return r;
}
}  // namespace

TESTE("DXF HATCH: padrões viram linhas dentro do contorno, com ilha; sólida vira contorno") {
  doc::Documento d;
  const auto r = dxf::lerArquivo(std::string(ALVS_DADOS_TESTE) + "/hachuras.dxf", d);
  VERIFICA(r.ok);
  VERIFICA(r.hachuras == 4);
  VERIFICA(r.ignorados.empty());
  auto c = porCamada(d);
  // 1) Quadrado 100 × 100 com furo 20 × 20, ANSI31 × 10: linhas a 45° a cada 31,75.
  //    Comprimento total ≈ área / espaçamento = 9600 / 31,75 ≈ 302 (± uma diagonal pela fase).
  const auto& h1 = c["HACH"];
  VERIFICA(h1.linhas > 0);
  VERIFICA(h1.angulos.size() == 1 && h1.angulos.count(45) == 1);
  VERIFICA(std::abs(h1.comprimento - 9600 / 31.75) < 142);
  for (const auto& l : h1.ls) {
    const geo::Vec2 m = (l.a + l.b) / 2;
    VERIFICA(m.x >= -1e-9 && m.x <= 100 + 1e-9 && m.y >= -1e-9 && m.y <= 100 + 1e-9);
    VERIFICA(!(m.x > 20 && m.x < 40 && m.y > 20 && m.y < 40));  // nada dentro do furo
  }
  // 2) Meio disco (linha + arco) com ANSI37 × 5: duas famílias, 45° e 135°, a cada 15,875; tudo dentro do disco.
  const auto& h2 = c["HACH2"];
  VERIFICA(h2.angulos.size() == 2 && h2.angulos.count(45) && h2.angulos.count(135));
  VERIFICA(std::abs(h2.comprimento - 2 * (geo::PI * 2500 / 2) / 15.875) < 2 * 100);
  for (const auto& l : h2.ls) {
    VERIFICA(geo::distancia(l.a, {200, 0}) <= 50 + 1e-6 && geo::distancia(l.b, {200, 0}) <= 50 + 1e-6);
    VERIFICA(l.a.y >= -1e-6 && l.b.y >= -1e-6);
  }
  // 3) Sólida: o contorno (círculo de raio 10 feito com dois bulges) como polilinha fechada.
  bool achouSolida = false;
  for (const auto& e : d.entidades())
    if (e.camada == "SOLIDA")
      if (const auto* pl = std::get_if<doc::Polilinha>(&e.g)) {
        achouSolida = pl->fechada && pl->v.size() == 2 && std::abs(std::abs(pl->bulge[0]) - 1) < 1e-9;
      }
  VERIFICA(achouSolida);
  // 4) Elipse 20 × 10 com ANSI31 × 2 (espaçamento 6,35): comprimento ≈ área / espaçamento = 98,9.
  const auto& h4 = c["ELIP"];
  VERIFICA(std::abs(h4.comprimento - geo::PI * 20 * 10 / 6.35) < 40);
  for (const auto& l : h4.ls) {
    const geo::Vec2 m = (l.a + l.b) / 2 - geo::Vec2{400, 0};
    VERIFICA(m.x * m.x / 400 + m.y * m.y / 100 <= 1 + 1e-6);
  }
}
