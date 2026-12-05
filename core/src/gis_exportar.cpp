#include "alvs/gis/exportar.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <set>
#include <tuple>

#include "alvs/documento/operacoes.hpp"
#include "alvs/texto/texto.hpp"

namespace alvs::gis {
namespace {

/// Uma feição pronta para sair: tipo, partes (em UTM) e atributos (camada primeiro).
struct Saida {
  enum Tipo { Ponto, Linha, Poligono } tipo;
  std::vector<geo::Vec2> pts;
  double z = 0;
  doc::Atributos atr;
  std::string nome;
};

std::vector<Saida> coletar(const doc::Documento& d, const OpcoesExportacao& o, RelatorioExportacao& r) {
  std::vector<const doc::Entidade*> ents;
  if (o.ids.empty()) {
    for (const auto& e : d.entidades()) {
      const doc::Camada* c = d.camada(e.camada);
      if (!c || c->visivel) ents.push_back(&e);
    }
  } else {
    for (doc::Id id : o.ids)
      if (const doc::Entidade* e = d.procurar(id)) ents.push_back(e);
  }
  std::vector<Saida> out;
  for (const doc::Entidade* e : ents) {
    Saida s;
    s.atr.emplace_back("camada", e->camada);
    for (const auto& a : e->atributos) s.atr.push_back(a);
    s.nome = doc::nomeTipo(e->g);
    for (const auto& [k, v] : e->atributos) {
      const std::string K = texto::maiusculaSemAcento(k);
      if ((K == "NAME" || K == "NOME") && !v.empty()) { s.nome = v; break; }
    }
    if (const auto* p = std::get_if<doc::Ponto>(&e->g)) {
      s.tipo = Saida::Ponto;
      s.pts = {p->p};
      s.z = p->z;
    } else if (const auto* t = std::get_if<doc::Texto>(&e->g)) {
      s.tipo = Saida::Ponto;
      s.pts = {t->p};
      s.atr.emplace_back("texto", t->conteudo);
      s.nome = t->conteudo;
    } else {
      const auto tr = doc::tracado(e->g);
      if (tr.empty() || tr[0].size() < 2) { ++r.ignorados; continue; }
      s.pts = tr[0];
      const bool fechado = std::holds_alternative<doc::Circulo>(e->g) ||
                           (std::holds_alternative<doc::Polilinha>(e->g) && std::get<doc::Polilinha>(e->g).fechada);
      s.tipo = fechado ? Saida::Poligono : Saida::Linha;
      if (const auto* pl = std::get_if<doc::Polilinha>(&e->g)) s.z = pl->elevacao;
      if (const auto* l = std::get_if<doc::Linha>(&e->g)) s.z = l->za;
      if (fechado) {
        if (!geo::quase(s.pts.front(), s.pts.back())) s.pts.push_back(s.pts.front());
        if (s.pts.size() < 4) { ++r.ignorados; continue; }
      }
    }
    out.push_back(std::move(s));
  }
  return out;
}

std::string num(double v, int casas) { return texto::formatar(v, casas); }

std::string escaparJson(const std::string& s) {
  std::string r;
  for (unsigned char c : s) {
    switch (c) {
      case '"': r += "\\\""; break;
      case '\\': r += "\\\\"; break;
      case '\n': r += "\\n"; break;
      case '\r': r += "\\r"; break;
      case '\t': r += "\\t"; break;
      default:
        if (c < 0x20) {
          char b[8];
          std::snprintf(b, sizeof b, "\\u%04x", c);
          r += b;
        } else {
          r += char(c);
        }
    }
  }
  return r;
}

std::string escaparXml(const std::string& s) {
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

/// Converte para longitude/latitude e acerta o sentido dos anéis (anti-horário, regra da mão direita).
std::vector<geo::Vec2> emGraus(const Saida& s, const OpcoesExportacao& o) {
  std::vector<geo::Vec2> g;
  for (const auto& p : s.pts) {
    const auto q = geodesia::utmParaGeo(p.x, p.y, *o.fuso, o.hemisferio);
    g.push_back({q.lon, q.lat});
  }
  if (s.tipo == Saida::Poligono && geo::areaAssinada(g) < 0) std::reverse(g.begin(), g.end());
  return g;
}

bool exigirFuso(const OpcoesExportacao& o, RelatorioExportacao& r, const char* formato) {
  if (o.fuso) return true;
  r.erro = std::string(formato) + " é em latitude e longitude: defina antes o fuso UTM do desenho (comando FUSO, por exemplo FUSO 23S).";
  return false;
}

}  // namespace

std::string gravarGeoJson(const doc::Documento& d, const OpcoesExportacao& o, RelatorioExportacao& r) {
  if (!exigirFuso(o, r, "GeoJSON")) return {};
  const auto feicoes = coletar(d, o, r);
  std::string s = "{\n\"type\": \"FeatureCollection\",\n\"features\": [\n";
  bool primeira = true;
  for (const auto& f : feicoes) {
    const auto g = emGraus(f, o);
    auto pos = [&](geo::Vec2 p) { return "[" + num(p.x, 8) + ", " + num(p.y, 8) + "]"; };
    std::string geom;
    if (f.tipo == Saida::Ponto) {
      geom = "{\"type\": \"Point\", \"coordinates\": [" + num(g[0].x, 8) + ", " + num(g[0].y, 8) + (f.z != 0 ? ", " + num(f.z, 3) : "") + "]}";
    } else {
      std::string lista;
      for (size_t i = 0; i < g.size(); ++i) lista += (i ? ", " : "") + pos(g[i]);
      geom = f.tipo == Saida::Linha ? "{\"type\": \"LineString\", \"coordinates\": [" + lista + "]}"
                                    : "{\"type\": \"Polygon\", \"coordinates\": [[" + lista + "]]}";
    }
    std::string props;
    for (size_t i = 0; i < f.atr.size(); ++i)
      props += (i ? ", " : "") + std::string("\"") + escaparJson(f.atr[i].first) + "\": \"" + escaparJson(f.atr[i].second) + "\"";
    s += std::string(primeira ? "" : ",\n") + "{\"type\": \"Feature\", \"properties\": {" + props + "}, \"geometry\": " + geom + "}";
    primeira = false;
    ++r.gravados;
  }
  s += "\n]\n}\n";
  r.ok = true;
  return s;
}

std::string gravarKml(const doc::Documento& d, const OpcoesExportacao& o, RelatorioExportacao& r) {
  if (!exigirFuso(o, r, "KML")) return {};
  const auto feicoes = coletar(d, o, r);
  std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<kml xmlns=\"http://www.opengis.net/kml/2.2\">\n<Document>\n";
  s += "<name>ALVS CAD</name>\n";
  for (const auto& f : feicoes) {
    const auto g = emGraus(f, o);
    std::string coords;
    for (size_t i = 0; i < g.size(); ++i) coords += (i ? " " : "") + num(g[i].x, 8) + "," + num(g[i].y, 8) + (f.z != 0 ? "," + num(f.z, 3) : "");
    s += "<Placemark><name>" + escaparXml(f.nome) + "</name>\n<ExtendedData>";
    for (const auto& [k, v] : f.atr) s += "<Data name=\"" + escaparXml(k) + "\"><value>" + escaparXml(v) + "</value></Data>";
    s += "</ExtendedData>\n";
    if (f.tipo == Saida::Ponto) s += "<Point><coordinates>" + coords + "</coordinates></Point>";
    else if (f.tipo == Saida::Linha) s += "<LineString><coordinates>" + coords + "</coordinates></LineString>";
    else s += "<Polygon><outerBoundaryIs><LinearRing><coordinates>" + coords + "</coordinates></LinearRing></outerBoundaryIs></Polygon>";
    s += "\n</Placemark>\n";
    ++r.gravados;
  }
  s += "</Document>\n</kml>\n";
  r.ok = true;
  return s;
}

// ------------------------------------------------------------------ Shapefile

namespace {

void be32(std::string& s, std::uint32_t v) {
  for (int i = 3; i >= 0; --i) s += char((v >> (8 * i)) & 0xFF);
}
void le32(std::string& s, std::uint32_t v) {
  for (int i = 0; i < 4; ++i) s += char((v >> (8 * i)) & 0xFF);
}
void le16(std::string& s, std::uint16_t v) {
  s += char(v & 0xFF);
  s += char(v >> 8);
}
void led(std::string& s, double d) {
  std::uint64_t v;
  std::memcpy(&v, &d, 8);
  for (int i = 0; i < 8; ++i) s += char((v >> (8 * i)) & 0xFF);
}

/// Corta um texto UTF-8 em até n bytes sem partir um caractere.
std::string cortarUtf8(const std::string& s, size_t n) {
  if (s.size() <= n) return s;
  size_t k = n;
  while (k > 0 && (static_cast<unsigned char>(s[k]) & 0xC0) == 0x80) --k;
  return s.substr(0, k);
}

std::string wktUtm(int fuso, geodesia::Hemisferio h) {
  const bool sul = h == geodesia::Hemisferio::Sul;
  const std::string nome = "SIRGAS 2000 / UTM zone " + std::to_string(fuso) + (sul ? "S" : "N");
  return "PROJCS[\"" + nome +
         "\",GEOGCS[\"SIRGAS 2000\",DATUM[\"Sistema_de_Referencia_Geocentrico_para_las_AmericaS_2000\","
         "SPHEROID[\"GRS 1980\",6378137,298.257222101]],PRIMEM[\"Greenwich\",0],UNIT[\"Degree\",0.0174532925199433]],"
         "PROJECTION[\"Transverse_Mercator\"],PARAMETER[\"latitude_of_origin\",0],PARAMETER[\"central_meridian\"," +
         texto::formatar(geodesia::meridianoCentral(fuso), 1) +
         "],PARAMETER[\"scale_factor\",0.9996],PARAMETER[\"false_easting\",500000],PARAMETER[\"false_northing\"," +
         (sul ? "10000000" : "0") + "],UNIT[\"Meter\",1]]";
}

}  // namespace

std::map<std::string, std::string> gravarShapefile(const doc::Documento& d, const OpcoesExportacao& o, RelatorioExportacao& r) {
  std::map<std::string, std::string> arqs;
  const auto feicoes = coletar(d, o, r);
  if (!o.fuso) r.avisos.push_back("Sem fuso definido: o Shapefile sai sem o arquivo .prj (sistema de coordenadas).");

  for (auto [tipo, sufixo, codigo] : {std::tuple{Saida::Ponto, "_pontos", 1u}, {Saida::Linha, "_linhas", 3u}, {Saida::Poligono, "_poligonos", 5u}}) {
    std::vector<const Saida*> fs;
    for (const auto& f : feicoes)
      if (f.tipo == tipo) fs.push_back(&f);
    if (fs.empty()) continue;

    // Campos: união dos nomes de atributo, até 10 caracteres e sem repetir.
    std::vector<std::string> chaves, nomes;
    std::set<std::string> usados;
    for (const Saida* f : fs)
      for (const auto& [k, v] : f->atr)
        if (std::find(chaves.begin(), chaves.end(), k) == chaves.end()) chaves.push_back(k);
    for (const auto& k : chaves) {
      std::string n = texto::maiusculaSemAcento(k);
      for (auto& ch : n)
        if (!std::isalnum(static_cast<unsigned char>(ch))) ch = '_';
      n = n.substr(0, 10);
      for (int i = 1; usados.count(n); ++i) n = n.substr(0, 10 - std::to_string(i).size()) + std::to_string(i);
      usados.insert(n);
      nomes.push_back(n.empty() ? "CAMPO" : n);
    }
    std::vector<size_t> largura(chaves.size(), 1);
    auto valorDe = [&](const Saida* f, const std::string& k) -> std::string {
      for (const auto& [kk, v] : f->atr)
        if (kk == k) return v;
      return "";
    };
    for (size_t c = 0; c < chaves.size(); ++c)
      for (const Saida* f : fs) largura[c] = std::min<size_t>(254, std::max(largura[c], valorDe(f, chaves[c]).size()));

    std::string shp, shx, dbf;
    geo::Caixa total;
    for (const Saida* f : fs)
      for (const auto& p : f->pts) total.incluir(p);
    auto cabecalho = [&](std::string& s, size_t bytes) {
      be32(s, 9994);
      for (int i = 0; i < 5; ++i) be32(s, 0);
      be32(s, std::uint32_t(bytes / 2));
      le32(s, 1000);
      le32(s, codigo);
      led(s, total.min.x); led(s, total.min.y); led(s, total.max.x); led(s, total.max.y);
      for (int i = 0; i < 4; ++i) led(s, 0);
    };
    std::string registros, indices;
    size_t desloc = 100;
    std::uint32_t numero = 1;
    for (const Saida* f : fs) {
      std::string c;
      le32(c, codigo);
      if (tipo == Saida::Ponto) {
        led(c, f->pts[0].x);
        led(c, f->pts[0].y);
      } else {
        std::vector<geo::Vec2> v = f->pts;
        // Shapefile: contorno externo no sentido horário.
        if (tipo == Saida::Poligono && geo::areaAssinada(v) > 0) std::reverse(v.begin(), v.end());
        geo::Caixa cx;
        for (const auto& p : v) cx.incluir(p);
        led(c, cx.min.x); led(c, cx.min.y); led(c, cx.max.x); led(c, cx.max.y);
        le32(c, 1);
        le32(c, std::uint32_t(v.size()));
        le32(c, 0);
        for (const auto& p : v) { led(c, p.x); led(c, p.y); }
      }
      be32(registros, numero++);
      be32(registros, std::uint32_t(c.size() / 2));
      registros += c;
      be32(indices, std::uint32_t(desloc / 2));
      be32(indices, std::uint32_t(c.size() / 2));
      desloc += 8 + c.size();
    }
    cabecalho(shp, 100 + registros.size());
    shp += registros;
    cabecalho(shx, 100 + indices.size());
    shx += indices;

    // .dbf (dBase III), textos em UTF-8 (declarado no .cpg).
    const std::time_t agora = std::time(nullptr);
    const std::tm* t = std::gmtime(&agora);
    size_t tamRegistro = 1;
    for (size_t w : largura) tamRegistro += w;
    dbf += char(0x03);
    dbf += char(t ? t->tm_year % 100 : 26);
    dbf += char(t ? t->tm_mon + 1 : 1);
    dbf += char(t ? t->tm_mday : 1);
    le32(dbf, std::uint32_t(fs.size()));
    le16(dbf, std::uint16_t(32 + 32 * chaves.size() + 1));
    le16(dbf, std::uint16_t(tamRegistro));
    dbf += std::string(20, '\0');
    for (size_t c = 0; c < chaves.size(); ++c) {
      std::string campo(32, '\0');
      std::memcpy(campo.data(), nomes[c].data(), std::min<size_t>(nomes[c].size(), 10));
      campo[11] = 'C';
      campo[16] = char(largura[c]);
      dbf += campo;
    }
    dbf += char(0x0D);
    for (const Saida* f : fs) {
      dbf += ' ';
      for (size_t c = 0; c < chaves.size(); ++c) {
        std::string v = cortarUtf8(valorDe(f, chaves[c]), largura[c]);
        v.resize(largura[c], ' ');
        dbf += v;
      }
    }
    dbf += char(0x1A);

    const std::string s = sufixo;
    arqs[s + ".shp"] = shp;
    arqs[s + ".shx"] = shx;
    arqs[s + ".dbf"] = dbf;
    arqs[s + ".cpg"] = "UTF-8";
    if (o.fuso) arqs[s + ".prj"] = wktUtm(*o.fuso, o.hemisferio);
    r.gravados += fs.size();
  }
  r.ok = true;
  return arqs;
}

RelatorioExportacao exportarArquivo(const std::string& caminho, const doc::Documento& d, const OpcoesExportacao& o) {
  RelatorioExportacao r;
  const auto ponto = caminho.find_last_of('.');
  std::string ext = ponto == std::string::npos ? "" : caminho.substr(ponto + 1);
  for (auto& ch : ext) ch = char(std::tolower(static_cast<unsigned char>(ch)));
  const std::string base = ponto == std::string::npos ? caminho : caminho.substr(0, ponto);
  auto gravarTexto = [&](const std::string& c, const std::string& conteudo) {
    std::ofstream f(c, std::ios::binary);
    f.write(conteudo.data(), std::streamsize(conteudo.size()));
    if (!f) { r.ok = false; r.erro = "Não foi possível gravar " + c; return false; }
    r.arquivos.push_back(c);
    return true;
  };
  if (ext == "geojson" || ext == "json") {
    const std::string s = gravarGeoJson(d, o, r);
    if (r.ok) gravarTexto(caminho, s);
    return r;
  }
  if (ext == "kml") {
    const std::string s = gravarKml(d, o, r);
    if (r.ok) gravarTexto(caminho, s);
    return r;
  }
  if (ext == "shp") {
    const auto arqs = gravarShapefile(d, o, r);
    if (arqs.empty() && r.ok) { r.ok = false; r.erro = "Nada para exportar."; return r; }
    for (const auto& [sufixo, conteudo] : arqs)
      if (!gravarTexto(base + sufixo, conteudo)) return r;
    return r;
  }
  r.erro = "Formato não reconhecido: ." + ext + " (aceitos: .shp, .geojson, .kml).";
  return r;
}

}  // namespace alvs::gis
