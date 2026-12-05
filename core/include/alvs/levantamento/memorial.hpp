#pragma once
// Poligonal de um imóvel ou área: grandezas no plano UTM (área, perímetro, azimutes e distâncias),
// fatores de escala e de elevação, memorial descritivo e quadro de vértices.
// Portado de poligonais.js do ALVS Infra 0.3, com o mesmo texto de memorial.

#include <string>
#include <vector>

#include "alvs/geodesia/utm.hpp"
#include "alvs/geometria/analitica.hpp"

namespace alvs::levantamento {

struct VerticeCalc {
  std::string rotulo;  ///< V01, V02...
  geo::Vec2 p;         ///< E, N
  double lat = 0, lon = 0;
};

struct Lado {
  std::string de, para;
  double azimute = 0;    ///< graus, horário a partir do norte da quadrícula
  double distancia = 0;  ///< metros no plano UTM
};

struct Poligonal {
  double area = 0, ha = 0, perimetro = 0;
  bool horario = false;
  std::vector<VerticeCalc> vertices;
  std::vector<Lado> lados;
  geo::Vec2 centro;
  double k = 0, convergencia = 0, fatorElevacao = 1, fatorCombinado = 1;
  double areaLocal = 0, perimetroLocal = 0;  ///< no plano topográfico local (UTM ÷ fator combinado)
  size_t autoIntersecoes = 0;
};

/// Tira vértices repetidos em sequência e o fechamento duplicado (último = primeiro).
std::vector<geo::Vec2> limparVertices(const std::vector<geo::Vec2>& v);
/// Sentido horário, começando pelo vértice mais ao norte (convenção usual do memorial).
std::vector<geo::Vec2> ordenarHorario(std::vector<geo::Vec2> v);

/// altitude: altitude média do terreno (m), para o fator de elevação.
Poligonal calcular(const std::vector<geo::Vec2>& v, int fuso, geodesia::Hemisferio h, double altitude = 0,
                   const std::string& prefixo = "V");

struct DadosMemorial {
  std::string denominacao = "Poligonal";
  std::string projeto;  ///< opcional
  int fuso = 23;
  geodesia::Hemisferio hemisferio = geodesia::Hemisferio::Sul;
};

/// Memorial descritivo do perímetro (UTF-8, linhas com CRLF).
std::string memorialDescritivo(const Poligonal& c, const DadosMemorial& d);
/// Quadro de vértices em CSV (separador ;, vírgula decimal, com BOM para o Excel abrir os acentos).
std::string quadroVerticesCsv(const Poligonal& c);

}  // namespace alvs::levantamento
