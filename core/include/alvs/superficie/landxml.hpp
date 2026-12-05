#pragma once
// LandXML 1.2 (landxml.org), o formato de troca de pontos e superfícies do Civil 3D, do TopoGRAPH e
// dos softwares de estação total. Lê CgPoints e os vértices das superfícies TIN; grava os pontos e a TIN.
// Coordenadas no LandXML vêm em Norte, Este, Cota.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "alvs/levantamento/pontos.hpp"
#include "alvs/superficie/tin.hpp"

namespace alvs::superficie {

struct LeituraLandXml {
  std::vector<levantamento::PontoLevantado> pontos;  ///< CgPoints e vértices das superfícies, sem repetidos na mesma posição
  size_t cgPoints = 0, verticesSuperficie = 0, faces = 0, repetidos = 0, semCota = 0;
  std::vector<std::string> superficies;  ///< nomes das superfícies encontradas
  std::optional<int> epsg;               ///< do elemento CoordinateSystem, quando houver
  std::vector<std::string> avisos;
  std::string erro;                      ///< vazio quando deu certo
};

/// Lê o texto de um arquivo LandXML. Unidades em pés (Imperial) são convertidas para metros.
LeituraLandXml lerLandXml(std::string_view xml);

struct DadosLandXml {
  std::string nomeSuperficie = "Terreno";
  std::optional<int> epsg;       ///< SIRGAS 2000 / UTM do desenho, se o fuso estiver definido
  std::string data = "2026-01-01", hora = "00:00:00";  ///< carimbo exigido pelo esquema
};

/// LandXML 1.2 com os pontos (CgPoints) e, se a TIN tiver triângulos, a superfície (Pnts + Faces).
std::string gravarLandXml(const std::vector<levantamento::PontoLevantado>& pontos, const Tin& tin, const DadosLandXml& d);

}  // namespace alvs::superficie
