// LandXML: leitura de CgPoints e superfícies, gravação e ida e volta.

#include <cmath>

#include "alvs/superficie/landxml.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
bool tem(const std::string& s, const std::string& t) { return s.find(t) != std::string::npos; }
}  // namespace

TESTE("LandXML: CgPoints com nome e código, superfície pelos vértices, repetidos de fora") {
  const std::string xml = R"(<?xml version="1.0"?>
<LandXML xmlns="http://www.landxml.org/schema/LandXML-1.2" version="1.2">
  <Units><Metric linearUnit="meter"/></Units>
  <CoordinateSystem epsgCode="31984" name="SIRGAS 2000 / UTM zone 24S"/>
  <CgPoints>
    <CgPoint name="M1" code="MARCO">9438807.467 541699.292 77.214</CgPoint>
    <CgPoint name='SPT &amp; 2' desc="furo">9438792.495 541617.478 69.691</CgPoint>
    <CgPoint name="ref" pntRef="M1"/>
  </CgPoints>
  <Surfaces>
    <Surface name="TN">
      <Definition surfType="TIN">
        <Pnts>
          <P id="1">9438807.467 541699.292 77.214</P>
          <P id="2">9438700 541600 60</P>
          <P id="3">9438700 541700 61.5</P>
        </Pnts>
        <Faces><F>1 2 3</F></Faces>
      </Definition>
    </Surface>
  </Surfaces>
</LandXML>)";
  const auto r = superficie::lerLandXml(xml);
  VERIFICA(r.erro.empty());
  VERIFICA(r.cgPoints == 2);
  VERIFICA(r.verticesSuperficie == 3);
  VERIFICA(r.faces == 1);
  VERIFICA(r.repetidos == 1);  // o vértice 1 da superfície é o marco M1
  VERIFICA(r.semCota == 0);    // pntRef é só referência
  VERIFICA(r.pontos.size() == 4);
  VERIFICA(r.epsg && *r.epsg == 31984);
  VERIFICA(r.superficies.size() == 1 && r.superficies[0] == "TN");
  VERIFICA(r.pontos[0].id == "M1" && r.pontos[0].descricao == "MARCO");
  PERTO(r.pontos[0].e, 541699.292, 1e-9);  // Norte vem primeiro no LandXML
  PERTO(r.pontos[0].n, 9438807.467, 1e-9);
  PERTO(r.pontos[0].z, 77.214, 1e-9);
  VERIFICA(r.pontos[1].id == "SPT & 2" && r.pontos[1].descricao == "furo");
  VERIFICA(r.pontos[3].id == "3" && r.pontos[3].descricao == "TN");
}

TESTE("LandXML: pés US survey viram metros; arquivo que não é LandXML dá erro") {
  const auto r = superficie::lerLandXml(R"(<LandXML><Units><Imperial linearUnit="USSurveyFoot"/></Units>
<CgPoints><CgPoint name="1">3937 3937 39.37</CgPoint><CgPoint name="2">1 2</CgPoint></CgPoints></LandXML>)");
  VERIFICA(r.pontos.size() == 1);
  PERTO(r.pontos[0].n, 1200.0, 1e-9);
  PERTO(r.pontos[0].z, 12.0, 1e-9);
  VERIFICA(r.semCota == 1);
  VERIFICA(!r.avisos.empty());
  VERIFICA(!superficie::lerLandXml("<kml></kml>").erro.empty());
}

TESTE("LandXML: grava pontos e TIN e lê de volta igual") {
  std::vector<levantamento::PontoLevantado> pts;
  std::vector<geo::Vec2> p;
  std::vector<double> z;
  for (int i = 0; i < 5; ++i)
    for (int j = 0; j < 4; ++j) {
      pts.push_back({"P" + std::to_string(i * 4 + j), 541000.0 + i * 10.123, 9438000.0 + j * 9.877 + i * 0.5, 50 + i * 0.25 + j * 0.125, j == 0 ? "BORDO<1>" : "TN"});
      p.push_back({pts.back().e, pts.back().n});
      z.push_back(pts.back().z);
    }
  pts.push_back({"P0", 541100, 9438100, 70, ""});  // nome repetido ganha sufixo
  const auto tin = superficie::triangular(p, z);
  superficie::DadosLandXml d;
  d.nomeSuperficie = "Terreno \"natural\"";
  d.epsg = 31983;
  const std::string xml = superficie::gravarLandXml(pts, tin, d);
  VERIFICA(tem(xml, "<CoordinateSystem epsgCode=\"31983\"/>"));
  VERIFICA(tem(xml, "code=\"BORDO&lt;1&gt;\""));
  VERIFICA(tem(xml, "name=\"P0_2\""));
  VERIFICA(tem(xml, "<Surface name=\"Terreno &quot;natural&quot;\">"));
  const auto r = superficie::lerLandXml(xml);
  VERIFICA(r.erro.empty());
  VERIFICA(r.cgPoints == pts.size());
  VERIFICA(r.faces == tin.t.size());
  VERIFICA(r.verticesSuperficie == tin.p.size());
  VERIFICA(r.pontos.size() == pts.size());  // vértices da superfície coincidem com os CgPoints
  VERIFICA(r.pontos[0].descricao == "BORDO<1>");
  for (size_t i = 0; i < pts.size(); ++i) {
    PERTO(r.pontos[i].e, pts[i].e, 1e-4);
    PERTO(r.pontos[i].n, pts[i].n, 1e-4);
    PERTO(r.pontos[i].z, pts[i].z, 1e-4);
  }
}

TESTE("Pontos do desenho: nome e descrição dos atributos, só os selecionados quando pedido") {
  doc::Documento d;
  levantamento::inserirPontos(d, {{"A", 1, 2, 3, "X"}, {"B", 4, 5, 6, "Y"}});
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {1, 1}}});
  auto v = levantamento::pontosDoDesenho(d);
  VERIFICA(v.size() == 2);
  VERIFICA(v[1].id == "B" && v[1].descricao == "Y");
  PERTO(v[1].z, 6.0, 0);
  v = levantamento::pontosDoDesenho(d, {d.entidades()[0].id});
  VERIFICA(v.size() == 1 && v[0].id == "A");
}
