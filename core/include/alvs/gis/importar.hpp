#pragma once
// Importação de formatos de GIS para o desenho, escrita a partir das especificações públicas:
// Shapefile (ESRI Shapefile Technical Description, 1998) com atributos do .dbf e sistema do .prj,
// GeoJSON (RFC 7946), KML 2.2 e KMZ (OGC) e GeoPackage 1.4 (OGC, sobre o SQLite embutido).
//
// Coordenadas em latitude e longitude são convertidas para UTM SIRGAS 2000 (WGS 84 e SIRGAS 2000
// coincidem no nível do centímetro); coordenadas já projetadas entram como estão.
// Cada arquivo vira uma camada; cada feição leva os seus atributos.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "alvs/documento/documento.hpp"
#include "alvs/geodesia/utm.hpp"

namespace alvs::gis {

struct Opcoes {
  std::string camada;            ///< vazio = nome do arquivo
  std::optional<int> fuso;       ///< vazio = escolhido pela longitude média dos dados
  std::optional<geodesia::Hemisferio> hemisferio;  ///< vazio = pela latitude média
};

struct Relatorio {
  bool ok = false;
  std::string erro;
  std::string formato;                 ///< "Shapefile", "GeoJSON", "KML"
  size_t feicoes = 0;                  ///< feições lidas do arquivo
  size_t criadas = 0;                  ///< objetos criados no desenho
  size_t ignoradas = 0;                ///< feições vazias ou de tipo não suportado
  bool geograficas = false;            ///< as coordenadas vieram em graus e foram convertidas
  std::optional<int> fuso;             ///< fuso UTM usado na conversão
  geodesia::Hemisferio hemisferio = geodesia::Hemisferio::Sul;
  std::string sistema;                 ///< descrição do sistema de coordenadas de origem
  std::string camada;
  std::vector<std::string> avisos;
};

/// Pelo tipo do arquivo (.shp, .geojson, .json, .kml, .kmz, .gpkg). Os objetos entram numa única transação (U desfaz).
Relatorio importarArquivo(const std::string& caminho, doc::Documento& d, const Opcoes& o = {});

// Formatos individuais, a partir do conteúdo (para testes e para quem já tem os bytes).
Relatorio importarShapefile(std::string_view shp, std::string_view dbf, std::string_view prj, std::string_view cpg,
                            doc::Documento& d, const Opcoes& o);
Relatorio importarGeoJson(std::string_view texto, doc::Documento& d, const Opcoes& o);
Relatorio importarKml(std::string_view texto, doc::Documento& d, const Opcoes& o);
/// GeoPackage (.gpkg): cada tabela de feições vira uma camada com o nome da tabela.
Relatorio importarGeoPackage(const std::string& caminho, doc::Documento& d, const Opcoes& o);

}  // namespace alvs::gis
