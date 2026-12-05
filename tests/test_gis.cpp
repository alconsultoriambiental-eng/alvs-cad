// Importação de GIS: Shapefile (com .dbf, .prj e .cpg), GeoJSON e KML, e o leitor de JSON.

#include <cmath>

#include "alvs/gis/importar.hpp"
#include "alvs/texto/json.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
const std::string GIS = std::string(ALVS_DADOS_TESTE) + "/gis";

std::string valor(const doc::Entidade& e, const std::string& campo) {
  for (const auto& [k, v] : e.atributos)
    if (k == campo) return v;
  return "(sem " + campo + ")";
}
}  // namespace

TESTE("JSON: tipos, escapes, \\u com par substituto, erros com posição e limite de aninhamento") {
  const auto r = json::ler(R"({"a": [1, -2.5e2, true, null], "t": "São \"José\" 😀", "o": {}})");
  VERIFICA(r.ok);
  const auto* a = r.raiz["a"];
  VERIFICA(a && a->lista() && a->lista()->size() == 4);
  if (a && a->lista()) PERTO(*(*a->lista())[1].numero(), -250.0, 0);
  VERIFICA(r.raiz["t"] && *r.raiz["t"]->texto() == "São \"José\" \xF0\x9F\x98\x80");
  VERIFICA(r.raiz["o"]->objeto()->empty());
  VERIFICA(!json::ler("{\"a\": }").ok);
  VERIFICA(json::ler("[1,\n 2,,]").erro.find("linha 2") != std::string::npos);
  VERIFICA(!json::ler("[1] x").ok);
  VERIFICA(!json::ler(std::string(300, '[')).ok);
  VERIFICA(json::ler("\xEF\xBB\xBF{}").ok);
}

TESTE("Shapefile em graus: polígono com buraco vira dois contornos fechados em UTM, atributos em Windows-1252") {
  doc::Documento d;
  const auto r = gis::importarArquivo(GIS + "/lotes_geo.shp", d);
  VERIFICA(r.ok);
  VERIFICA(r.feicoes == 2 && r.criadas == 3);
  VERIFICA(r.geograficas && r.fuso == 23 && r.hemisferio == geodesia::Hemisferio::Sul);
  VERIFICA(r.sistema == "SIRGAS 2000");
  VERIFICA(r.camada == "lotes_geo");
  const auto& e = d.entidades()[0];
  VERIFICA(valor(e, "NOME") == "Lote São José");
  VERIFICA(valor(e, "AREA_HA") == "12.50");
  VERIFICA(valor(d.entidades()[1], "NOME") == "Lote São José");  // o buraco é da mesma feição
  VERIFICA(valor(d.entidades()[2], "NOME") == "Área verde");
  const auto& pl = std::get<doc::Polilinha>(e.g);
  VERIFICA(pl.fechada && pl.v.size() == 4);  // o ponto repetido do fechamento sai
  const auto u = geodesia::geoParaUtm(-15.80, -47.90, 23);
  PERTO(pl.v[0].x, u.e, 1e-6);
  PERTO(pl.v[0].y, u.n, 1e-6);
  d.desfazer();
  VERIFICA(d.tamanho() == 0);  // a importação inteira é uma transação
}

TESTE("Shapefile projetado com Z, várias partes, registro nulo e .cpg UTF-8") {
  doc::Documento d;
  const auto r = gis::importarArquivo(GIS + "/rede_utm.shp", d);
  VERIFICA(r.ok && !r.geograficas && !r.fuso);
  VERIFICA(r.sistema == "SIRGAS 2000 / UTM zone 23S");
  VERIFICA(r.feicoes == 3 && r.criadas == 3 && r.ignoradas == 1);
  const auto& p = std::get<doc::Polilinha>(d.entidades()[0].g);
  PERTO(p.v[1].x, 500100.0, 0);
  PERTO(p.elevacao, 812.5, 0);
  VERIFICA(!p.fechada);
  VERIFICA(valor(d.entidades()[0], "TRECHO") == "Adutora Ç");
  VERIFICA(valor(d.entidades()[2], "TRECHO") == "Ramal");
}

TESTE("Shapefile de pontos sem .prj: coordenadas grandes entram como estão, com aviso") {
  doc::Documento d;
  const auto r = gis::importarArquivo(GIS + "/marcos.shp", d);
  VERIFICA(r.ok && r.criadas == 3 && !r.geograficas);
  VERIFICA(!r.avisos.empty());
  PERTO(std::get<doc::Ponto>(d.entidades()[2].g).p.x, 500020.0, 0);
  VERIFICA(valor(d.entidades()[2], "ID") == "3");
}

TESTE("Shapefile danificado ou ausente dá erro claro") {
  doc::Documento d;
  VERIFICA(!gis::importarShapefile("nada", "", "", "", d, {}).ok);
  VERIFICA(!gis::importarArquivo(GIS + "/nao_existe.shp", d).ok);
  VERIFICA(gis::importarArquivo(GIS + "/x.kmz", d).erro.find("KMZ") != std::string::npos ||
           !gis::importarArquivo(GIS + "/x.kmz", d).ok);
}

TESTE("GeoJSON: FeatureCollection com todos os tipos de geometria e propriedades") {
  const char* gj = R"({
    "type": "FeatureCollection",
    "features": [
      {"type": "Feature", "id": 7, "properties": {"nome": "Poço", "vazao": 12.5, "ativo": true},
       "geometry": {"type": "Point", "coordinates": [-43.2, -22.9, 15]}},
      {"type": "Feature", "properties": null,
       "geometry": {"type": "MultiLineString", "coordinates": [[[-43.2,-22.9],[-43.19,-22.9]], [[-43.2,-22.91],[-43.19,-22.91]]]}},
      {"type": "Feature", "properties": {},
       "geometry": {"type": "MultiPolygon", "coordinates": [[[[-43.2,-22.9],[-43.19,-22.9],[-43.19,-22.89],[-43.2,-22.9]]]]}},
      {"type": "Feature", "properties": {}, "geometry": null},
      {"type": "Feature", "properties": {}, "geometry": {"type": "GeometryCollection", "geometries": [
        {"type": "MultiPoint", "coordinates": [[-43.2,-22.9],[-43.21,-22.9]]}]}}
    ]})";
  doc::Documento d;
  const auto r = gis::importarGeoJson(gj, d, {"RIO", std::nullopt, std::nullopt});
  VERIFICA(r.ok);
  VERIFICA(r.feicoes == 5 && r.ignoradas == 1 && r.criadas == 6);
  VERIFICA(r.fuso == 23 && r.camada == "RIO");
  const auto& poco = d.entidades()[0];
  VERIFICA(valor(poco, "id") == "7" && valor(poco, "nome") == "Poço" && valor(poco, "vazao") == "12.5" && valor(poco, "ativo") == "true");
  PERTO(std::get<doc::Ponto>(poco.g).z, 15.0, 0);
  VERIFICA(std::get<doc::Polilinha>(d.entidades()[3].g).fechada);

  // "crs" antigo declarando UTM: as coordenadas não são convertidas.
  doc::Documento d2;
  const auto r2 = gis::importarGeoJson(R"({"type":"Feature","crs":{"type":"name","properties":{"name":"urn:ogc:def:crs:EPSG::31983"}},
    "properties":{},"geometry":{"type":"LineString","coordinates":[[500000,9400000],[500010,9400000]]}})", d2, {});
  VERIFICA(r2.ok && !r2.geograficas);
  PERTO(std::get<doc::Polilinha>(d2.entidades()[0].g).v[1].x, 500010.0, 0);
  VERIFICA(!gis::importarGeoJson("{\"type\": ", d2, {}).ok);
}

TESTE("KML: Placemark com nome, ExtendedData, ponto, linha e polígono com buraco em MultiGeometry") {
  const char* kml = R"(<?xml version="1.0" encoding="UTF-8"?>
<kml xmlns="http://www.opengis.net/kml/2.2"><Document>
  <Style id="s"><PointStyle/></Style>
  <Placemark><name>Nascente &amp; mata</name>
    <ExtendedData><Data name="APP"><value>30 m</value></Data>
      <SchemaData><SimpleData name="codigo">N-01</SimpleData></SchemaData></ExtendedData>
    <Point><coordinates>-47.9,-15.8,1000</coordinates></Point></Placemark>
  <Placemark><name><![CDATA[Córrego <sem nome>]]></name>
    <LineString><tessellate>1</tessellate><coordinates>
      -47.9,-15.8,0 -47.89,-15.79,0
      -47.88,-15.79,0
    </coordinates></LineString></Placemark>
  <Placemark><name>Reserva</name><MultiGeometry>
    <Polygon><outerBoundaryIs><LinearRing><coordinates>-47.9,-15.8 -47.89,-15.8 -47.89,-15.79 -47.9,-15.8</coordinates></LinearRing></outerBoundaryIs>
      <innerBoundaryIs><LinearRing><coordinates>-47.897,-15.797 -47.895,-15.797 -47.895,-15.795 -47.897,-15.797</coordinates></LinearRing></innerBoundaryIs></Polygon>
    <Point><coordinates>-47.895,-15.795</coordinates></Point></MultiGeometry></Placemark>
  <Placemark><name>Sem geometria</name></Placemark>
</Document></kml>)";
  doc::Documento d;
  const auto r = gis::importarKml(kml, d, {});
  VERIFICA(r.ok);
  VERIFICA(r.feicoes == 4 && r.ignoradas == 1 && r.criadas == 5);
  const auto& n = d.entidades()[0];
  VERIFICA(valor(n, "name") == "Nascente & mata");
  VERIFICA(valor(n, "APP") == "30 m" && valor(n, "codigo") == "N-01");
  PERTO(std::get<doc::Ponto>(n.g).z, 1000.0, 0);
  VERIFICA(valor(d.entidades()[1], "name") == "Córrego <sem nome>");
  VERIFICA(std::get<doc::Polilinha>(d.entidades()[1].g).v.size() == 3);
  size_t aneis = 0;
  for (const auto& e : d.entidades())
    if (auto p = std::get_if<doc::Polilinha>(&e.g); p && p->fechada) ++aneis;
  VERIFICA(aneis == 2);
  VERIFICA(!gis::importarKml("<html></html>", d, {}).ok);
}
