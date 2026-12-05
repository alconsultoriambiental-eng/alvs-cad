// Saída impressa: cores ACI, folha e enquadramento, e exportação SVG.

#include <regex>

#include "alvs/arquivos/svg.hpp"
#include "alvs/documento/cores.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
size_t contar(const std::string& s, const std::string& trecho) {
  size_t n = 0;
  for (size_t p = s.find(trecho); p != std::string::npos; p = s.find(trecho, p + 1)) ++n;
  return n;
}
}  // namespace

TESTE("Cores ACI: básicas, roda de matizes, cinzas e a cor 7 no papel") {
  VERIFICA((doc::corAci(1) == doc::Rgb{255, 0, 0}));
  VERIFICA((doc::corAci(5) == doc::Rgb{0, 0, 255}));
  VERIFICA((doc::corAci(7) == doc::Rgb{255, 255, 255}));
  VERIFICA((doc::corAci(7, true) == doc::Rgb{0, 0, 0}));
  VERIFICA((doc::corAci(10) == doc::Rgb{255, 0, 0}));     // matiz 0°, brilho e saturação plenos
  VERIFICA((doc::corAci(11) == doc::Rgb{255, 128, 128})); // mesma matiz, meia saturação
  VERIFICA((doc::corAci(30) == doc::Rgb{255, 128, 0}));   // 30°: laranja
  VERIFICA((doc::corAci(90) == doc::Rgb{0, 255, 0}));     // 120°: verde
  VERIFICA((doc::corAci(250) == doc::Rgb{51, 51, 51}));
  VERIFICA((doc::corAci(0) == doc::corAci(7)));
}

TESTE("Folha A (NBR 10068) e enquadramento ajustado ou em escala 1:N") {
  const auto a3 = folha::formatoA("A3");
  PERTO(a3.largura, 420.0, 0);
  PERTO(a3.altura, 297.0, 0);
  PERTO(folha::formatoA("A4", true).altura, 297.0, 0);
  PERTO(folha::formatoA("A0").largura, 1189.0, 0);

  geo::Caixa r;
  r.incluir({500000, 9400000});
  r.incluir({500400, 9400100});  // 400 × 100 m
  const auto aj = folha::enquadrar(r, a3);
  PERTO(aj.mmPorUnidade, 1.0, 1e-12);  // 400 m em 400 mm úteis (420 − 2 × 10)
  PERTO(aj.escalaN(), 1000.0, 1e-9);
  PERTO(aj.papel({500000, 9400050}).x, 10.0, 1e-9);
  PERTO(aj.papel({500200, 9400050}).y, 148.5, 1e-9);

  const auto e500 = folha::enquadrar(r, a3, 500.0);
  PERTO(e500.mmPorUnidade, 2.0, 1e-12);  // 1:500 → 2 mm por metro
  VERIFICA(!folha::melhorRetrato(r));
}

TESTE("SVG: tamanho em mm, um grupo por camada, cores, texto escapado e linhas na escala") {
  doc::Documento d;
  d.definirCamada({"EIXO", 1, true, false});
  d.definirCamada({"OCULTA", 3, false, false});
  d.adicionar({0, "EIXO", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {100, 0}}});
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Circulo{{50, 20}, 10}});
  d.adicionar({0, "0", 5, doc::Arco{{0, 0}, 10, 0, 90}});
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Texto{{0, 30}, 2.5, 90, "Área <A&B> \"ç\""}});
  d.adicionar({0, "OCULTA", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {1, 1}}});

  geo::Caixa r;
  r.incluir({0, 0});
  r.incluir({100, 40});
  const auto e = folha::enquadrar(r, folha::formatoA("A4"), 500.0);  // 2 mm por metro
  const std::string s = svg::gravar(d, e);

  VERIFICA(s.find("width=\"297mm\" height=\"210mm\" viewBox=\"0 0 297 210\"") != std::string::npos);
  VERIFICA(s.find("escala 1:500") != std::string::npos);
  VERIFICA(contar(s, "<g id=\"camada-") == 2);  // a camada oculta fica de fora
  VERIFICA(s.find("camada-OCULTA") == std::string::npos);
  VERIFICA(s.find("stroke=\"#ff0000\"") != std::string::npos);  // linha vermelha da camada EIXO
  VERIFICA(s.find("stroke=\"#0000ff\"") != std::string::npos);  // arco azul pela cor própria
  VERIFICA(s.find("stroke=\"#000000\"") != std::string::npos);  // cor 7 preta no papel
  VERIFICA(s.find("Área &lt;A&amp;B&gt; &quot;ç&quot;") != std::string::npos);
  VERIFICA(s.find("rotate(-90 ") != std::string::npos);
  VERIFICA(s.find("r=\"20\"") != std::string::npos);  // raio 10 m a 2 mm/m

  // A linha de 100 m vira 200 mm de papel, centrada: de 48,5 a 248,5 mm.
  std::smatch m;
  VERIFICA(std::regex_search(s, m, std::regex("<polyline points=\"([0-9.]+),([0-9.]+) ([0-9.]+),([0-9.]+)\" stroke=\"#ff0000\"")));
  if (!m.empty()) {
    PERTO(std::stod(m[1]), 48.5, 1e-6);
    PERTO(std::stod(m[3]), 248.5, 1e-6);
  }
}
