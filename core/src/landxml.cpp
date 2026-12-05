#include "alvs/superficie/landxml.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

#include "alvs/texto/texto.hpp"

namespace alvs::superficie {

namespace {

std::string desescapar(std::string_view s) {
  std::string r(texto::aparar(s));
  const std::pair<const char*, const char*> trocas[] = {{"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&amp;", "&"}};
  for (auto [de, para] : trocas)
    for (size_t p = r.find(de); p != std::string::npos; p = r.find(de, p + std::strlen(para))) r.replace(p, std::strlen(de), para);
  return r;
}

std::string escapar(std::string_view s) {
  std::string r;
  for (char c : s) {
    switch (c) {
      case '&': r += "&amp;"; break;
      case '<': r += "&lt;"; break;
      case '>': r += "&gt;"; break;
      case '"': r += "&quot;"; break;
      default: r += c;
    }
  }
  return r;
}

/// Valor de um atributo dentro do texto da tag de abertura (aspas duplas ou simples).
std::string atributo(std::string_view abertura, std::string_view nome) {
  size_t de = 0;
  while (true) {
    const size_t a = abertura.find(nome, de);
    if (a == std::string_view::npos) return {};
    de = a + nome.size();
    const bool inicio = a > 0 && (abertura[a - 1] == ' ' || abertura[a - 1] == '\t' || abertura[a - 1] == '\n' || abertura[a - 1] == '\r');
    size_t i = de;
    while (i < abertura.size() && abertura[i] == ' ') ++i;
    if (!inicio || i >= abertura.size() || abertura[i] != '=') continue;
    ++i;
    while (i < abertura.size() && abertura[i] == ' ') ++i;
    if (i >= abertura.size() || (abertura[i] != '"' && abertura[i] != '\'')) return {};
    const char q = abertura[i];
    const size_t f = abertura.find(q, i + 1);
    if (f == std::string_view::npos) return {};
    return desescapar(abertura.substr(i + 1, f - i - 1));
  }
}

struct Tag {
  std::string_view abertura;  ///< de '<' até '>' da abertura
  std::string_view conteudo;  ///< entre a abertura e o fechamento (vazio em <tag/>)
  size_t fim = 0;             ///< posição depois do fechamento
};

/// Próxima ocorrência de <nome ...>...</nome> a partir de `de` (ignora tags que só começam igual, como <Pnts> × <P>).
std::optional<Tag> proxima(std::string_view s, std::string_view nome, size_t de) {
  const std::string abre = "<" + std::string(nome);
  while (true) {
    const size_t a = s.find(abre, de);
    if (a == std::string_view::npos) return std::nullopt;
    const size_t d = a + abre.size();
    if (d >= s.size()) return std::nullopt;
    const char c = s[d];
    if (c != '>' && c != ' ' && c != '/' && c != '\t' && c != '\n' && c != '\r') { de = d; continue; }
    const size_t fa = s.find('>', d);
    if (fa == std::string_view::npos) return std::nullopt;
    Tag t;
    t.abertura = s.substr(a, fa - a + 1);
    if (s[fa - 1] == '/') { t.fim = fa + 1; return t; }
    const std::string fecha = "</" + std::string(nome) + ">";
    const size_t b = s.find(fecha, fa);
    if (b == std::string_view::npos) return std::nullopt;
    t.conteudo = s.substr(fa + 1, b - fa - 1);
    t.fim = b + fecha.size();
    return t;
  }
}

/// Lista de números separados por espaços (LandXML usa ponto decimal).
std::vector<double> numeros(std::string_view s) {
  std::vector<double> v;
  size_t i = 0;
  while (i < s.size()) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r' || s[i] == ',')) ++i;
    size_t j = i;
    while (j < s.size() && !(s[j] == ' ' || s[j] == '\t' || s[j] == '\n' || s[j] == '\r' || s[j] == ',')) ++j;
    if (j > i) {
      double x = 0;
      if (!texto::lerDouble(s.substr(i, j - i), x)) return {};
      v.push_back(x);
    }
    i = j;
  }
  return v;
}

std::string num(double v, int casas) {
  char b[64];
  std::snprintf(b, sizeof b, "%.*f", casas, v);
  return b;
}

}  // namespace

LeituraLandXml lerLandXml(std::string_view s) {
  LeituraLandXml r;
  if (s.find("<LandXML") == std::string_view::npos) {
    r.erro = "O arquivo não é LandXML (falta o elemento <LandXML>).";
    return r;
  }
  // Unidades: metro por padrão; pés (internacional ou US survey) viram metros.
  double fator = 1;
  if (auto u = proxima(s, "Imperial", 0)) {
    const std::string lin = atributo(u->abertura, "linearUnit");
    fator = lin == "USSurveyFoot" ? 1200.0 / 3937.0 : 0.3048;
    r.avisos.push_back("Unidades em pés (" + (lin.empty() ? std::string("foot") : lin) + ") convertidas para metros.");
  }
  if (auto cs = proxima(s, "CoordinateSystem", 0)) {
    const std::string e = atributo(cs->abertura, "epsgCode");
    double v = 0;
    if (!e.empty() && texto::lerDouble(e, v) && v > 0) r.epsg = int(v);
  }
  std::map<std::pair<long long, long long>, size_t> vistos;
  auto incluir = [&](levantamento::PontoLevantado p) {
    const auto k = std::make_pair(std::llround(p.e * 1e4), std::llround(p.n * 1e4));
    if (vistos.count(k)) { ++r.repetidos; return; }
    vistos[k] = r.pontos.size();
    r.pontos.push_back(std::move(p));
  };
  // CgPoints: <CgPoint name="P1" code="TN" desc="...">N E Z</CgPoint>
  for (size_t de = 0;;) {
    const auto t = proxima(s, "CgPoint", de);
    if (!t) break;
    de = t->fim;
    const auto v = numeros(t->conteudo);
    if (v.size() < 3) { if (!t->conteudo.empty() || atributo(t->abertura, "pntRef").empty()) ++r.semCota; continue; }
    levantamento::PontoLevantado p;
    p.n = v[0] * fator;
    p.e = v[1] * fator;
    p.z = v[2] * fator;
    p.id = atributo(t->abertura, "name");
    if (p.id.empty()) p.id = atributo(t->abertura, "oID");
    p.descricao = atributo(t->abertura, "code");
    if (p.descricao.empty()) p.descricao = atributo(t->abertura, "desc");
    ++r.cgPoints;
    incluir(std::move(p));
  }
  // Superfícies: <Surface name="..."><Definition surfType="TIN"><Pnts><P id="1">N E Z</P>...</Pnts><Faces><F>1 2 3</F>...
  for (size_t de = 0;;) {
    const auto sf = proxima(s, "Surface", de);
    if (!sf) break;
    de = sf->fim;
    std::string nome = atributo(sf->abertura, "name");
    if (nome.empty()) nome = "Superfície " + std::to_string(r.superficies.size() + 1);
    r.superficies.push_back(nome);
    auto pnts = proxima(sf->conteudo, "Pnts", 0);
    if (!pnts) continue;
    for (size_t k = 0;;) {
      const auto p = proxima(pnts->conteudo, "P", k);
      if (!p) break;
      k = p->fim;
      const auto v = numeros(p->conteudo);
      if (v.size() < 3) { ++r.semCota; continue; }
      levantamento::PontoLevantado q;
      q.n = v[0] * fator;
      q.e = v[1] * fator;
      q.z = v[2] * fator;
      q.id = atributo(p->abertura, "id");
      q.descricao = nome;
      ++r.verticesSuperficie;
      incluir(std::move(q));
    }
    if (auto fs = proxima(sf->conteudo, "Faces", 0))
      for (size_t k = 0;;) {
        const auto f = proxima(fs->conteudo, "F", k);
        if (!f) break;
        k = f->fim;
        ++r.faces;
      }
  }
  if (r.pontos.empty()) r.erro = "Nenhum ponto com Norte, Este e cota (CgPoint ou vértice de superfície) no LandXML.";
  if (r.faces) r.avisos.push_back("A superfície foi lida pelos vértices e é refeita por Delaunay (TIN, CURVAS); linhas de quebra do original não são mantidas.");
  if (r.semCota) r.avisos.push_back(std::to_string(r.semCota) + " pontos sem cota ficaram de fora.");
  if (r.repetidos) r.avisos.push_back(std::to_string(r.repetidos) + " pontos repetidos na mesma posição ficaram de fora.");
  return r;
}

std::string gravarLandXml(const std::vector<levantamento::PontoLevantado>& pontos, const Tin& tin, const DadosLandXml& d) {
  std::string x;
  x += "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
  x += "<LandXML xmlns=\"http://www.landxml.org/schema/LandXML-1.2\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
       "xsi:schemaLocation=\"http://www.landxml.org/schema/LandXML-1.2 http://www.landxml.org/schema/LandXML-1.2/LandXML-1.2.xsd\" "
       "version=\"1.2\" date=\"" + escapar(d.data) + "\" time=\"" + escapar(d.hora) + "\" language=\"Portuguese\" readOnly=\"false\">\n";
  x += "  <Units><Metric areaUnit=\"squareMeter\" linearUnit=\"meter\" volumeUnit=\"cubicMeter\" temperatureUnit=\"celsius\" "
       "pressureUnit=\"milliBars\" angularUnit=\"decimal degrees\" directionUnit=\"decimal degrees\"/></Units>\n";
  if (d.epsg) x += "  <CoordinateSystem epsgCode=\"" + std::to_string(*d.epsg) + "\"/>\n";
  x += "  <Application name=\"ALVS CAD\" manufacturer=\"ALVS\" version=\"0.1\"/>\n";
  if (!pontos.empty()) {
    x += "  <CgPoints>\n";
    size_t seq = 0;
    std::map<std::string, int> usados;
    for (const auto& p : pontos) {
      ++seq;
      std::string nome = p.id.empty() ? std::to_string(seq) : p.id;
      if (usados[nome]++) nome += "_" + std::to_string(usados[nome]);  // nomes repetidos não são aceitos pelo esquema
      x += "    <CgPoint name=\"" + escapar(nome) + "\"";
      if (!p.descricao.empty()) x += " code=\"" + escapar(p.descricao) + "\"";
      x += ">" + num(p.n, 4) + " " + num(p.e, 4) + " " + num(p.z, 4) + "</CgPoint>\n";
    }
    x += "  </CgPoints>\n";
  }
  if (!tin.t.empty()) {
    x += "  <Surfaces>\n    <Surface name=\"" + escapar(d.nomeSuperficie) + "\">\n      <Definition surfType=\"TIN\">\n        <Pnts>\n";
    for (size_t i = 0; i < tin.p.size(); ++i)
      x += "          <P id=\"" + std::to_string(i + 1) + "\">" + num(tin.p[i].y, 4) + " " + num(tin.p[i].x, 4) + " " + num(tin.z[i], 4) + "</P>\n";
    x += "        </Pnts>\n        <Faces>\n";
    for (const auto& t : tin.t)
      x += "          <F>" + std::to_string(t[0] + 1) + " " + std::to_string(t[1] + 1) + " " + std::to_string(t[2] + 1) + "</F>\n";
    x += "        </Faces>\n      </Definition>\n    </Surface>\n  </Surfaces>\n";
  }
  x += "</LandXML>\n";
  return x;
}

}  // namespace alvs::superficie
