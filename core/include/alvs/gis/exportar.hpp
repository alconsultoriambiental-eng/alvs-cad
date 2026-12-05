#pragma once
// Exportação do desenho para formatos de GIS: Shapefile (um conjunto de arquivos por tipo de geometria,
// em UTM, com .prj do SIRGAS 2000), GeoJSON (RFC 7946, em longitude e latitude) e KML 2.2.
// Os atributos de cada objeto vão junto, mais a camada. Curvas saem amostradas a cada 5°.

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "alvs/documento/documento.hpp"
#include "alvs/geodesia/utm.hpp"

namespace alvs::gis {

struct OpcoesExportacao {
  /// Fuso UTM do desenho: obrigatório para GeoJSON e KML (que são em graus) e para o .prj do Shapefile.
  std::optional<int> fuso;
  geodesia::Hemisferio hemisferio = geodesia::Hemisferio::Sul;
  /// Só estes objetos (vazio = todos os das camadas visíveis).
  std::vector<doc::Id> ids;
};

struct RelatorioExportacao {
  bool ok = false;
  std::string erro;
  size_t gravados = 0, ignorados = 0;
  std::vector<std::string> arquivos;  ///< arquivos criados (o Shapefile cria vários)
  std::vector<std::string> avisos;
};

/// Conteúdos em memória (para testes); os caminhos do Shapefile são relativos ao nome-base.
std::string gravarGeoJson(const doc::Documento& d, const OpcoesExportacao& o, RelatorioExportacao& r);
std::string gravarKml(const doc::Documento& d, const OpcoesExportacao& o, RelatorioExportacao& r);
/// Arquivos do Shapefile por sufixo: "_pontos.shp", "_pontos.shx", "_pontos.dbf", "_linhas.shp"...
std::map<std::string, std::string> gravarShapefile(const doc::Documento& d, const OpcoesExportacao& o, RelatorioExportacao& r);

/// GeoPackage (.gpkg): uma tabela por camada, em UTM SIRGAS 2000 (EPSG do fuso), atributos como texto.
RelatorioExportacao gravarGeoPackage(const std::string& caminho, const doc::Documento& d, const OpcoesExportacao& o);
/// Pelo tipo do arquivo (.shp, .geojson, .json, .kml, .gpkg).
RelatorioExportacao exportarArquivo(const std::string& caminho, const doc::Documento& d, const OpcoesExportacao& o);

}  // namespace alvs::gis
