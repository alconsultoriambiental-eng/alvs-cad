// Exportação para GIS e volta: o que sai em Shapefile, GeoJSON e KML entra de novo igual (ao milímetro).

#include <cmath>
#include <cstdio>

#include "alvs/gis/exportar.hpp"
#include "alvs/gis/importar.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {

doc::Documento exemplo() {
  doc::Documento d;
  doc::Entidade lote{0, "LOTES", doc::COR_DA_CAMADA, doc::Polilinha{{{500000, 9400000}, {500100, 9400000}, {500100, 9400080}, {500000, 9400080}}, {}, true, 0}};
  lote.atributos = {{"NOME", "Lote São José"}, {"area_ha", "0.8"}};
  d.adicionar(lote);
  d.adicionar({0, "EIXO", 1, doc::Linha{{500000, 9400100}, {500200, 9400150}, 805, 805}});
  d.adicionar({0, "MARCOS", doc::COR_DA_CAMADA, doc::Ponto{{500050, 9400040}, 812.25}});
  d.adicionar({0, "MARCOS", doc::COR_DA_CAMADA, doc::Texto{{500060, 9400040}, 2, 0, "M-01"}});
  d.adicionar({0, "POCOS", doc::COR_DA_CAMADA, doc::Circulo{{500150, 9400050}, 5}});
  return d;
}

gis::OpcoesExportacao fuso23() {
  gis::OpcoesExportacao o;
  o.fuso = 23;
  return o;
}

const doc::Entidade* comAtributo(const doc::Documento& d, const std::string& k, const std::string& v) {
  for (const auto& e : d.entidades())
    for (const auto& a : e.atributos)
      if (a.first == k && a.second == v) return &e;
  return nullptr;
}

}  // namespace

TESTE("GeoJSON e KML exigem o fuso; com ele, ida e volta preservam coordenadas e atributos") {
  const auto d = exemplo();
  gis::RelatorioExportacao r0;
  VERIFICA(gis::gravarGeoJson(d, {}, r0).empty() && r0.erro.find("FUSO") != std::string::npos);

  for (int formato = 0; formato < 2; ++formato) {
    gis::RelatorioExportacao r;
    const std::string s = formato == 0 ? gis::gravarGeoJson(d, fuso23(), r) : gis::gravarKml(d, fuso23(), r);
    VERIFICA(r.ok && r.gravados == 5);
    doc::Documento volta;
    const auto ri = formato == 0 ? gis::importarGeoJson(s, volta, {"X", 23, geodesia::Hemisferio::Sul})
                                 : gis::importarKml(s, volta, {"X", 23, geodesia::Hemisferio::Sul});
    VERIFICA(ri.ok && ri.criadas == 5);
    const doc::Entidade* lote = comAtributo(volta, "camada", "LOTES");
    VERIFICA(lote != nullptr);
    if (!lote) continue;
    const auto& pl = std::get<doc::Polilinha>(lote->g);
    VERIFICA(pl.fechada && pl.v.size() == 4);
    // O sentido do anel pode ter sido invertido (regra da mão direita); a área e os vértices se mantêm.
    PERTO(geo::area(pl.v), 8000.0, 0.01);
    bool achou = false;
    for (const auto& v : pl.v) achou |= std::abs(v.x - 500100) < 0.002 && std::abs(v.y - 9400080) < 0.002;
    VERIFICA(achou);
    VERIFICA(comAtributo(volta, "NOME", "Lote São José") != nullptr);
    const doc::Entidade* marco = comAtributo(volta, "camada", "MARCOS");
    VERIFICA(marco && std::holds_alternative<doc::Ponto>(marco->g));
    if (marco) PERTO(std::get<doc::Ponto>(marco->g).z, 812.25, 1e-9);
    VERIFICA(comAtributo(volta, "texto", "M-01") != nullptr);
    const doc::Entidade* poco = comAtributo(volta, "camada", "POCOS");
    VERIFICA(poco && std::get<doc::Polilinha>(poco->g).fechada);  // círculo vira polígono amostrado
  }
}

TESTE("Shapefile: um conjunto por tipo, .prj do SIRGAS 2000 UTM, campos de até 10 letras; ida e volta exata") {
  const auto d = exemplo();
  gis::RelatorioExportacao r;
  const auto arqs = gis::gravarShapefile(d, fuso23(), r);
  VERIFICA(r.ok && r.gravados == 5);
  VERIFICA(arqs.count("_pontos.shp") && arqs.count("_linhas.shp") && arqs.count("_poligonos.shp"));
  VERIFICA(arqs.at("_poligonos.prj").find("SIRGAS 2000 / UTM zone 23S") != std::string::npos);
  VERIFICA(arqs.at("_poligonos.prj").find("\"central_meridian\",-45") != std::string::npos);
  // .shx: 100 bytes de cabeçalho + 8 por registro.
  VERIFICA(arqs.at("_poligonos.shx").size() == 100 + 8 * 2);

  doc::Documento volta;
  const auto ri = gis::importarShapefile(arqs.at("_poligonos.shp"), arqs.at("_poligonos.dbf"), arqs.at("_poligonos.prj"),
                                         arqs.at("_poligonos.cpg"), volta, {"P", std::nullopt, std::nullopt});
  VERIFICA(ri.ok && !ri.geograficas && ri.criadas == 2);
  const doc::Entidade* lote = comAtributo(volta, "NOME", "Lote São José");
  VERIFICA(lote != nullptr);
  if (lote) {
    VERIFICA(comAtributo(volta, "CAMADA", "LOTES") == lote);
    VERIFICA(comAtributo(volta, "AREA_HA", "0.8") == lote);
    PERTO(geo::area(std::get<doc::Polilinha>(lote->g).v), 8000.0, 1e-6);
    VERIFICA(geo::areaAssinada(std::get<doc::Polilinha>(lote->g).v) < 0);  // horário, como pede o formato
  }
  doc::Documento linhas;
  VERIFICA(gis::importarShapefile(arqs.at("_linhas.shp"), arqs.at("_linhas.dbf"), "", "", linhas, {}).criadas == 1);
  PERTO(std::get<doc::Polilinha>(linhas.entidades()[0].g).v[1].x, 500200.0, 0);

  // Arquivos de verdade no disco.
  const std::string base = "alvs_teste_exportar";
  const auto rf = gis::exportarArquivo(base + ".shp", d, fuso23());
  VERIFICA(rf.ok && rf.arquivos.size() == 15);
  for (const auto& a : rf.arquivos) std::remove(a.c_str());
  gis::OpcoesExportacao so;
  so.ids = {d.entidades()[2].id};
  gis::RelatorioExportacao rs;
  const auto um = gis::gravarShapefile(d, so, rs);
  VERIFICA(rs.gravados == 1 && um.count("_pontos.shp") && !um.count("_pontos.prj") && !rs.avisos.empty());
}

#include "alvs/comandos/sessao.hpp"

TESTE("Comando FUSO: define, mostra e recusa valores inválidos") {
  doc::Documento d;
  cmd::Sessao s(d);
  s.texto("FUSO");
  VERIFICA(s.consumirMensagens()[0].find("ainda não tem fuso") != std::string::npos);
  s.texto("FUSO 24S");
  VERIFICA(s.fuso == 24 && s.hemisferio == geodesia::Hemisferio::Sul);
  VERIFICA(s.consumirMensagens()[0].find("EPSG 31984") != std::string::npos);
  s.texto("fuso 18 n");
  VERIFICA(s.fuso == 18 && s.hemisferio == geodesia::Hemisferio::Norte);
  s.texto("FUSO 61");
  VERIFICA(s.fuso == 18);
  s.consumirMensagens();
  s.texto("EXPGIS");
  VERIFICA(s.consumirPedidos().size() == 1);
}
