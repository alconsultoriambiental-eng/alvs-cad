// GeoPackage: leitura de um arquivo feito pelo GDAL e ida e volta do que o ALVS grava.

#include <cmath>
#include <cstdio>
#include <filesystem>

#include "alvs/gis/exportar.hpp"
#include "alvs/gis/importar.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
const std::string GPKG = std::string(ALVS_DADOS_TESTE) + "/gis/exemplo.gpkg";

std::vector<const doc::Entidade*> daCamada(const doc::Documento& d, const std::string& c) {
  std::vector<const doc::Entidade*> v;
  for (const auto& e : d.entidades())
    if (e.camada == c) v.push_back(&e);
  return v;
}
std::string atributo(const doc::Entidade& e, const std::string& k) {
  for (const auto& [a, b] : e.atributos)
    if (a == k) return b;
  return "?";
}
}  // namespace

TESTE("GeoPackage do GDAL: cada tabela vira camada; graus viram UTM; Z, buracos e atributos") {
  doc::Documento d;
  const auto r = gis::importarArquivo(GPKG, d);
  VERIFICA(r.ok);
  VERIFICA(r.formato == "GeoPackage");
  VERIFICA(r.feicoes == 5 && r.ignoradas == 0);
  VERIFICA(r.criadas == 6);  // o lote com buraco vira dois contornos
  VERIFICA(r.fuso == 23 && r.hemisferio == geodesia::Hemisferio::Sul);
  VERIFICA(r.camada == "lotes, marcos, rede");

  const auto lotes = daCamada(d, "lotes");
  VERIFICA(lotes.size() == 3);
  if (lotes.size() == 3) {
    const auto& pl = std::get<doc::Polilinha>(lotes[0]->g);
    VERIFICA(pl.fechada && pl.v.size() == 4);
    // Mesmo ponto (-47,9; -15,8) do Shapefile de exemplo, convertido para UTM 23S.
    PERTO(pl.v[0].x, 189303.91561314603, 1e-6);
    PERTO(pl.v[0].y, 8251045.0768144233, 1e-6);
    VERIFICA(atributo(*lotes[0], "NOME") == "Lote São José");
    VERIFICA(atributo(*lotes[1], "NOME") == "Lote São José");  // o buraco leva os atributos do lote
    VERIFICA(atributo(*lotes[2], "AREA_HA") == "3.25");
  }
  const auto rede = daCamada(d, "rede");
  VERIFICA(rede.size() == 2);
  if (rede.size() == 2) {
    const auto& pl = std::get<doc::Polilinha>(rede[0]->g);
    VERIFICA(!pl.fechada && pl.v.size() == 2);
    PERTO(pl.v[1].x, 190100.0, 1e-9);  // já em UTM: entra como está
    PERTO(pl.elevacao, 800.0, 1e-9);
    VERIFICA(atributo(*rede[1], "TRECHO") == "R2");
  }
  const auto marcos = daCamada(d, "marcos");
  VERIFICA(marcos.size() == 1 && std::holds_alternative<doc::Ponto>(marcos[0]->g));
  if (marcos.size() == 1) PERTO(std::get<doc::Ponto>(marcos[0]->g).z, 812.25, 1e-12);
  VERIFICA(d.desfazer() == "Importar GeoPackage" && d.tamanho() == 0);  // tudo numa transação
}

TESTE("GeoPackage gravado pelo ALVS: uma tabela por camada, coordenadas exatas e atributos de volta") {
  doc::Documento d;
  doc::Entidade lote{0, "LOTES", doc::COR_DA_CAMADA, doc::Polilinha{{{500000, 9400000}, {500000, 9400080}, {500100, 9400080}, {500100, 9400000}}, {}, true, 0}};
  lote.atributos = {{"NOME", "Lote \"A\"; São José"}, {"area_ha", "0.8"}};
  d.adicionar(lote);
  d.adicionar({0, "EIXO", 1, doc::Linha{{500000.123456789, 9400100}, {500200, 9400150}, 805, 805}});
  d.adicionar({0, "MARCOS", doc::COR_DA_CAMADA, doc::Ponto{{500050, 9400040}, 812.25}});
  d.adicionar({0, "gpkg_x", doc::COR_DA_CAMADA, doc::Circulo{{500150, 9400050}, 5}});  // nome reservado

  const auto caminho = (std::filesystem::temp_directory_path() / "alvs_teste.gpkg").string();
  gis::OpcoesExportacao o;
  o.fuso = 23;
  const auto r = gis::exportarArquivo(caminho, d, o);
  VERIFICA(r.ok && r.gravados == 4);

  doc::Documento volta;
  const auto ri = gis::importarArquivo(caminho, volta);
  VERIFICA(ri.ok && ri.criadas == 4 && ri.fuso == 23 && !ri.geograficas);
  VERIFICA(ri.sistema == "SIRGAS 2000 / UTM zone 23S");
  const auto l = daCamada(volta, "LOTES");
  VERIFICA(l.size() == 1);
  if (!l.empty()) {
    VERIFICA(atributo(*l[0], "NOME") == "Lote \"A\"; São José" && atributo(*l[0], "area_ha") == "0.8");
    VERIFICA(geo::area(std::get<doc::Polilinha>(l[0]->g).v) == 8000.0);
  }
  const auto e = daCamada(volta, "EIXO");
  VERIFICA(e.size() == 1 && std::get<doc::Polilinha>(e[0]->g).v[0].x == 500000.123456789);  // sem perda nenhuma
  VERIFICA(daCamada(volta, "c_gpkg_x").size() == 1);
  const auto m = daCamada(volta, "MARCOS");
  VERIFICA(m.size() == 1 && std::get<doc::Ponto>(m[0]->g).z == 812.25);

  // Sem fuso: grava com sistema indefinido e avisa.
  const auto r2 = gis::exportarArquivo(caminho, d, {});
  VERIFICA(r2.ok && !r2.avisos.empty());
  std::remove(caminho.c_str());

  // Arquivo que não é GeoPackage.
  doc::Documento x;
  const auto rx = gis::importarArquivo(std::string(ALVS_DADOS_TESTE) + "/gis/marcos.gpkg", x);
  VERIFICA(!rx.ok && !rx.erro.empty());
  const auto ry = gis::importarGeoPackage(std::string(ALVS_DADOS_TESTE) + "/gis/marcos.shp", x, {});
  VERIFICA(!ry.ok && ry.erro.find("GeoPackage") != std::string::npos && x.tamanho() == 0);
}
