// Memorial descritivo e quadro de vértices (mesmos casos do ALVS Infra 0.3).

#include <cmath>

#include "alvs/comandos/entrada.hpp"
#include "alvs/comandos/sessao.hpp"
#include "alvs/geometria/poligono.hpp"
#include "alvs/levantamento/memorial.hpp"
#include "teste.hpp"

using namespace alvs;
using geodesia::Hemisferio;

namespace {
const std::vector<geo::Vec2> ret = {{500000, 9400000}, {500350, 9400000}, {500350, 9401000}, {500000, 9401000}};
bool tem(const std::string& s, const std::string& x) { return s.find(x) != std::string::npos; }
}  // namespace

TESTE("Poligonal: fecha sem repetir o primeiro, 35 ha, 2.700 m, fatores") {
  auto v = ret;
  v.push_back(ret[0]);
  v = levantamento::limparVertices(v);
  VERIFICA(v.size() == 4);
  const auto c = levantamento::calcular(v, 23, Hemisferio::Sul, 120);
  PERTO(c.ha, 35, 1e-9);
  PERTO(c.perimetro, 2700, 1e-9);
  VERIFICA(!c.horario);
  VERIFICA(c.k > 0.9996 && c.k < 0.99961 && c.fatorElevacao < 1);
  PERTO(c.areaLocal, c.area / (c.fatorCombinado * c.fatorCombinado), 1e-6);
  VERIFICA(c.vertices[0].rotulo == "V01" && c.lados[3].para == "V01");
  VERIFICA(c.autoIntersecoes == 0);
}

TESTE("Ordena no sentido horário a partir do vértice mais ao norte") {
  const auto h = levantamento::ordenarHorario(ret);
  VERIFICA(geo::areaAssinada(h) < 0);
  VERIFICA(h[0].y == 9401000 && h[0].x == 500000 && h[1].x == 500350 && h[1].y == 9401000);
}

TESTE("Memorial descritivo: área, azimutes, distâncias, fechamento, meridiano e EPSG") {
  const auto c = levantamento::calcular(ret, 23, Hemisferio::Sul, 120);
  levantamento::DadosMemorial d;
  d.denominacao = "Gleba São José";
  d.projeto = "Teste";
  const std::string m = levantamento::memorialDescritivo(c, d);
  VERIFICA(tem(m, "35,0000 ha"));
  VERIFICA(tem(m, "(350.000,00 m²)"));
  VERIFICA(tem(m, "azimute de 90°00'00\""));
  VERIFICA(tem(m, "distância de 350,00 m"));
  VERIFICA(tem(m, "distância de 1.000,00 m"));
  VERIFICA(tem(m, "ponto inicial da descrição"));
  VERIFICA(tem(m, "meridiano central 45° W"));
  VERIFICA(tem(m, "EPSG 31983"));
  VERIFICA(tem(m, "Denominação: Gleba São José"));
  VERIFICA(tem(m, "N 9.400.000,000 m e E 500.000,000 m"));
  VERIFICA(tem(m, "\r\n"));
}

TESTE("Quadro de vértices em CSV") {
  const auto c = levantamento::calcular(ret, 23, Hemisferio::Sul);
  const std::string q = levantamento::quadroVerticesCsv(c);
  size_t linhas = 0;
  for (size_t i = q.find("\r\n"); i != std::string::npos; i = q.find("\r\n", i + 2)) ++linhas;
  VERIFICA(linhas >= 9);
  VERIFICA(tem(q, "V02;500350,000;9400000,000;"));
  VERIFICA(tem(q, "Área (ha);35,0000"));
}

TESTE("Memorial digitado de volta (distância<azimute) refaz a poligonal e fecha") {
  // Polígono irregular: cada lado do memorial, digitado como @distância<azimute, chega ao vértice seguinte.
  const std::vector<geo::Vec2> v = {{543806.12, 9438711.5}, {544047.79, 9438693.6}, {544120.3, 9438450.2}, {543900.0, 9438380.9},
                                    {543750.4, 9438500.0}};
  const auto c = levantamento::calcular(levantamento::ordenarHorario(v), 24, Hemisferio::Sul);
  geo::Vec2 cur = c.vertices[0].p;
  double maior = 0;
  for (size_t i = 0; i < c.lados.size(); ++i) {
    char dist[32];
    std::snprintf(dist, sizeof dist, "%.3f", c.lados[i].distancia);
    std::string d(dist);
    for (auto& ch : d)
      if (ch == '.') ch = ',';
    const auto p = cmd::interpretarPonto("@" + d + "<" + geo::gms(c.lados[i].azimute), cur);
    VERIFICA(p.ok);
    cur = p.p;
    maior = std::max(maior, geo::distancia(cur, c.vertices[(i + 1) % c.vertices.size()].p));
  }
  VERIFICA(maior < 0.005);  // segundos inteiros no azimute: alguns milímetros
}

TESTE("MEMORIAL pela linha de comando: pede o fuso, usa o nome digitado e pede para salvar") {
  doc::Documento d;
  cmd::Sessao s(d);
  doc::Polilinha p;
  p.v = ret;
  p.fechada = true;
  d.adicionar({0, "GLEBA", 256, p});
  s.selecionarTudo();
  s.texto("MEMORIAL");
  VERIFICA(s.memorialTexto.empty());  // sem fuso, recusa
  s.consumirPedidos();
  s.texto("FUSO 23S");
  s.selecionarTudo();
  s.texto("MEMORIAL Fazenda Boa Água");
  VERIFICA(s.memorialNome == "Fazenda Boa Água");
  VERIFICA(tem(s.memorialTexto, "Denominação: Fazenda Boa Água"));
  VERIFICA(tem(s.memorialTexto, "35,0000 ha"));
  // Ordenado no sentido horário a partir do vértice mais ao norte (500000; 9401000).
  VERIFICA(tem(s.memorialTexto, "no vértice V01, de coordenadas N 9.401.000,000 m e E 500.000,000 m"));
  VERIFICA(tem(s.memorialQuadro, "V01;500000,000;9401000,000;"));
  bool pediu = false;
  for (auto x : s.consumirPedidos()) pediu |= x == cmd::Pedido::SalvarMemorial;
  VERIFICA(pediu);
  // Sem nome digitado: usa a camada.
  s.selecionarTudo();
  s.texto("MD");
  VERIFICA(s.memorialNome == "GLEBA");
}
