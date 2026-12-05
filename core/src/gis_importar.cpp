#include "alvs/gis/importar.hpp"

#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <functional>
#include <memory>
#include <sstream>

#include "alvs/compressao/zip.hpp"
#include "alvs/texto/json.hpp"
#include "alvs/texto/texto.hpp"

namespace alvs::gis {
namespace {

// ------------------------------------------------------------------ feições brutas, antes da conversão

struct Feicao {
  enum Tipo { Ponto, Linha, Anel } tipo = Linha;  // Anel = contorno fechado de polígono
  std::vector<geo::Vec2> pts;
  double z = 0;
  const doc::Atributos* atributos = nullptr;  // compartilhado pelas partes de uma mesma feição
};

struct Coleta {
  std::vector<Feicao> partes;
  std::vector<std::unique_ptr<doc::Atributos>> atributos;
  size_t feicoes = 0, ignoradas = 0;
  const doc::Atributos* novos(doc::Atributos a) {
    atributos.push_back(std::make_unique<doc::Atributos>(std::move(a)));
    return atributos.back().get();
  }
};

enum class Sistema { Geografico, Projetado, Desconhecido };

bool pareceGeografico(const Coleta& c) {
  size_t n = 0;
  for (const auto& p : c.partes)
    for (const auto& q : p.pts) {
      if (std::abs(q.x) > 180 || std::abs(q.y) > 90) return false;
      ++n;
    }
  return n > 0;
}

std::string base(const std::string& caminho) {
  const auto barra = caminho.find_last_of("/\\");
  std::string nome = barra == std::string::npos ? caminho : caminho.substr(barra + 1);
  const auto ponto = nome.find_last_of('.');
  return ponto == std::string::npos ? nome : nome.substr(0, ponto);
}

/// Converte (se for o caso) e grava no documento numa transação só.
void gravar(Coleta& c, Sistema s, doc::Documento& d, const Opcoes& o, Relatorio& r) {
  r.feicoes = c.feicoes;
  r.ignoradas = c.ignoradas;
  r.camada = o.camada.empty() ? "GIS" : o.camada;
  const bool geo = s == Sistema::Geografico || (s == Sistema::Desconhecido && pareceGeografico(c));
  r.geograficas = geo;
  if (s == Sistema::Desconhecido)
    r.avisos.push_back(geo ? "Sem sistema de coordenadas declarado: os valores parecem latitude e longitude."
                           : "Sem sistema de coordenadas declarado: as coordenadas entraram como estão.");
  if (geo) {
    double somaLon = 0, somaLat = 0;
    size_t n = 0;
    for (const auto& p : c.partes)
      for (const auto& q : p.pts) { somaLon += q.x; somaLat += q.y; ++n; }
    if (n == 0) { r.ok = true; return; }
    const int fuso = o.fuso.value_or(geodesia::fusoDe(somaLon / double(n)));
    const auto h = o.hemisferio.value_or(somaLat / double(n) < 0 ? geodesia::Hemisferio::Sul : geodesia::Hemisferio::Norte);
    r.fuso = fuso;
    r.hemisferio = h;
    for (auto& p : c.partes)
      for (auto& q : p.pts) {
        const auto u = geodesia::geoParaUtm(q.y, q.x, fuso, h);
        q = {u.e, u.n};
      }
  }
  d.iniciar("Importar " + r.formato);
  for (const auto& p : c.partes) {
    doc::Entidade e;
    e.camada = r.camada;
    if (p.atributos) e.atributos = *p.atributos;
    if (p.tipo == Feicao::Ponto) {
      if (p.pts.empty()) continue;
      e.g = doc::Ponto{p.pts[0], p.z};
    } else {
      std::vector<geo::Vec2> v = p.pts;
      if (p.tipo == Feicao::Anel && v.size() > 1 && geo::quase(v.front(), v.back(), 1e-9)) v.pop_back();
      if (v.size() < 2) continue;
      e.g = doc::Polilinha{v, std::vector<double>(v.size(), 0.0), p.tipo == Feicao::Anel, p.z};
    }
    d.adicionar(std::move(e));
    ++r.criadas;
  }
  d.confirmar();
  r.ok = true;
}

// ------------------------------------------------------------------ Shapefile

std::uint32_t be32(const unsigned char* p) { return std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 | std::uint32_t(p[2]) << 8 | p[3]; }
std::uint32_t le32(const unsigned char* p) { return std::uint32_t(p[3]) << 24 | std::uint32_t(p[2]) << 16 | std::uint32_t(p[1]) << 8 | p[0]; }
std::uint16_t le16(const unsigned char* p) { return std::uint16_t(p[1] << 8 | p[0]); }
double led(const unsigned char* p) {
  std::uint64_t v = 0;
  for (int i = 7; i >= 0; --i) v = v << 8 | p[i];
  double d;
  std::memcpy(&d, &v, 8);
  return d;
}

struct Dbf {
  std::vector<std::string> nomes;
  std::vector<std::pair<size_t, size_t>> campos;  // deslocamento no registro, tamanho
  size_t registros = 0, inicio = 0, tamanho = 0;
  bool ok = false;
};

Dbf lerCabecalhoDbf(std::string_view b, const std::function<std::string(std::string_view)>& decodificar) {
  Dbf f;
  if (b.size() < 32) return f;
  const auto* u = reinterpret_cast<const unsigned char*>(b.data());
  f.registros = le32(u + 4);
  f.inicio = le16(u + 8);
  f.tamanho = le16(u + 10);
  size_t desloc = 1;  // byte 0 de cada registro: marca de apagado
  for (size_t p = 32; p + 32 <= b.size() && p < f.inicio && u[p] != 0x0D; p += 32) {
    std::string nome(reinterpret_cast<const char*>(u + p), strnlen(reinterpret_cast<const char*>(u + p), 11));
    const size_t tam = u[p + 16];
    f.nomes.push_back(decodificar(nome));
    f.campos.push_back({desloc, tam});
    desloc += tam;
  }
  f.ok = f.tamanho > 0 && desloc <= f.tamanho;
  return f;
}

}  // namespace

Relatorio importarShapefile(std::string_view shp, std::string_view dbf, std::string_view prj, std::string_view cpg,
                            doc::Documento& d, const Opcoes& o) {
  Relatorio r;
  r.formato = "Shapefile";
  const auto* u = reinterpret_cast<const unsigned char*>(shp.data());
  if (shp.size() < 100 || be32(u) != 9994) { r.erro = "O arquivo .shp não é um Shapefile válido."; return r; }

  // Atributos: UTF-8 quando o .cpg diz ou quando o texto é UTF-8 válido; senão, Windows-1252 (o mais comum no Brasil).
  const std::string cp = texto::maiusculaSemAcento(texto::aparar(cpg));
  const bool cpgUtf8 = cp.find("UTF") != std::string::npos && cp.find('8') != std::string::npos;
  auto decodificar = [&](std::string_view s) {
    std::string t(texto::aparar(s));
    return (cpgUtf8 || texto::utf8Valido(t)) ? t : texto::cp1252ParaUtf8(t);
  };
  const Dbf tabela = lerCabecalhoDbf(dbf, decodificar);
  if (!dbf.empty() && !tabela.ok) r.avisos.push_back("O arquivo .dbf está danificado: as feições entram sem atributos.");

  Coleta c;
  size_t p = 100, indice = 0;
  while (p + 8 <= shp.size()) {
    const size_t conteudo = size_t(be32(u + p + 4)) * 2;
    const size_t ini = p + 8;
    p = ini + conteudo;
    const size_t registro = indice++;
    if (conteudo < 4 || ini + conteudo > shp.size()) { r.avisos.push_back("Registro cortado no fim do .shp."); break; }
    const unsigned char* q = u + ini;
    const std::uint32_t tipo = le32(q);
    ++c.feicoes;

    doc::Atributos atr;
    if (tabela.ok && registro < tabela.registros) {
      const size_t reg = tabela.inicio + registro * tabela.tamanho;
      if (reg + tabela.tamanho <= dbf.size() && dbf[reg] != '*') {
        for (size_t k = 0; k < tabela.campos.size(); ++k) {
          const auto [desl, tam] = tabela.campos[k];
          const std::string valor = decodificar(dbf.substr(reg + desl, tam));
          atr.emplace_back(tabela.nomes[k], valor);
        }
      }
    }
    const doc::Atributos* a = c.novos(std::move(atr));

    const bool comZ = tipo == 11 || tipo == 13 || tipo == 15 || tipo == 18;
    if (tipo == 0) { ++c.ignoradas; continue; }
    if (tipo == 1 || tipo == 11 || tipo == 21) {
      if (conteudo < 20) { ++c.ignoradas; continue; }
      Feicao f{Feicao::Ponto, {{led(q + 4), led(q + 12)}}, comZ && conteudo >= 28 ? led(q + 20) : 0.0, a};
      c.partes.push_back(std::move(f));
      continue;
    }
    if (tipo == 8 || tipo == 18 || tipo == 28) {
      if (conteudo < 40) { ++c.ignoradas; continue; }
      const std::uint32_t n = le32(q + 36);
      if (40 + size_t(n) * 16 > conteudo) { ++c.ignoradas; continue; }
      for (std::uint32_t k = 0; k < n; ++k) c.partes.push_back({Feicao::Ponto, {{led(q + 40 + k * 16), led(q + 48 + k * 16)}}, 0.0, a});
      continue;
    }
    if (tipo == 3 || tipo == 13 || tipo == 23 || tipo == 5 || tipo == 15 || tipo == 25) {
      if (conteudo < 44) { ++c.ignoradas; continue; }
      const std::uint32_t np = le32(q + 36), n = le32(q + 40);
      const size_t pontos = 44 + size_t(np) * 4;
      if (np == 0 || n == 0 || pontos + size_t(n) * 16 > conteudo) { ++c.ignoradas; continue; }
      double z = 0;
      const size_t zs = pontos + size_t(n) * 16 + 16;  // depois da faixa de Z
      if (comZ && zs + 8 <= conteudo) z = led(q + zs);
      const bool poligono = tipo == 5 || tipo == 15 || tipo == 25;
      for (std::uint32_t k = 0; k < np; ++k) {
        const std::uint32_t i0 = le32(q + 44 + k * 4), i1 = k + 1 < np ? le32(q + 44 + (k + 1) * 4) : n;
        if (i0 >= i1 || i1 > n) continue;
        Feicao f{poligono ? Feicao::Anel : Feicao::Linha, {}, z, a};
        for (std::uint32_t j = i0; j < i1; ++j) f.pts.push_back({led(q + pontos + j * 16), led(q + pontos + j * 16 + 8)});
        c.partes.push_back(std::move(f));
      }
      continue;
    }
    ++c.ignoradas;  // MultiPatch e tipos desconhecidos
  }

  Sistema s = Sistema::Desconhecido;
  const std::string wkt(texto::aparar(prj));
  if (!wkt.empty()) {
    s = wkt.rfind("PROJCS", 0) == 0 || wkt.rfind("PROJCRS", 0) == 0 ? Sistema::Projetado : Sistema::Geografico;
    const auto a1 = wkt.find('"'), a2 = a1 == std::string::npos ? a1 : wkt.find('"', a1 + 1);
    r.sistema = a2 == std::string::npos ? "" : wkt.substr(a1 + 1, a2 - a1 - 1);
  }
  gravar(c, s, d, o, r);
  return r;
}

// ------------------------------------------------------------------ GeoJSON

namespace {

bool posicao(const json::Valor& v, geo::Vec2& p, double* z = nullptr) {
  const json::Lista* l = v.lista();
  if (!l || l->size() < 2 || !(*l)[0].numero() || !(*l)[1].numero()) return false;
  p = {*(*l)[0].numero(), *(*l)[1].numero()};
  if (z && l->size() >= 3 && (*l)[2].numero()) *z = *(*l)[2].numero();
  return true;
}

bool sequencia(const json::Valor& v, std::vector<geo::Vec2>& pts) {
  const json::Lista* l = v.lista();
  if (!l) return false;
  for (const auto& e : *l) {
    geo::Vec2 p;
    if (!posicao(e, p)) return false;
    pts.push_back(p);
  }
  return true;
}

void geometria(const json::Valor* g, const doc::Atributos* a, Coleta& c, int prof = 0) {
  const json::Valor* tipoV = g ? (*g)["type"] : nullptr;
  const json::Valor* coords = g ? (*g)["coordinates"] : nullptr;
  if (!tipoV || !tipoV->texto() || prof > 8) { ++c.ignoradas; return; }
  const std::string& t = *tipoV->texto();
  auto falhou = [&] { ++c.ignoradas; };
  if (t == "GeometryCollection") {
    const json::Valor* gs = (*g)["geometries"];
    if (gs && gs->lista())
      for (const auto& x : *gs->lista()) geometria(&x, a, c, prof + 1);
    return;
  }
  if (!coords) return falhou();
  if (t == "Point") {
    Feicao f{Feicao::Ponto, {{}}, 0.0, a};
    if (!posicao(*coords, f.pts[0], &f.z)) return falhou();
    c.partes.push_back(std::move(f));
  } else if (t == "MultiPoint" || t == "LineString") {
    std::vector<geo::Vec2> pts;
    if (!sequencia(*coords, pts)) return falhou();
    if (t == "LineString") c.partes.push_back({Feicao::Linha, pts, 0.0, a});
    else
      for (auto& p : pts) c.partes.push_back({Feicao::Ponto, {p}, 0.0, a});
  } else if (t == "MultiLineString" || t == "Polygon") {
    if (!coords->lista()) return falhou();
    for (const auto& l : *coords->lista()) {
      std::vector<geo::Vec2> pts;
      if (!sequencia(l, pts)) return falhou();
      c.partes.push_back({t == "Polygon" ? Feicao::Anel : Feicao::Linha, pts, 0.0, a});
    }
  } else if (t == "MultiPolygon") {
    if (!coords->lista()) return falhou();
    for (const auto& pol : *coords->lista()) {
      if (!pol.lista()) return falhou();
      for (const auto& l : *pol.lista()) {
        std::vector<geo::Vec2> pts;
        if (!sequencia(l, pts)) return falhou();
        c.partes.push_back({Feicao::Anel, pts, 0.0, a});
      }
    }
  } else {
    falhou();
  }
}

}  // namespace

Relatorio importarGeoJson(std::string_view texto, doc::Documento& d, const Opcoes& o) {
  Relatorio r;
  r.formato = "GeoJSON";
  const auto j = json::ler(texto);
  if (!j.ok) { r.erro = "GeoJSON inválido: " + j.erro; return r; }
  Coleta c;
  auto feicao = [&](const json::Valor& f) {
    ++c.feicoes;
    doc::Atributos atr;
    if (const json::Valor* id = f["id"]) atr.emplace_back("id", id->comoTexto());
    if (const json::Valor* props = f["properties"]; props && props->objeto())
      for (const auto& [k, v] : *props->objeto()) atr.emplace_back(k, v.comoTexto());
    geometria(f["geometry"], c.novos(std::move(atr)), c);
  };
  const json::Valor& raiz = j.raiz;
  const json::Valor* tipo = raiz["type"];
  if (!tipo || !tipo->texto()) { r.erro = "GeoJSON sem \"type\" na raiz."; return r; }
  if (*tipo->texto() == "FeatureCollection") {
    const json::Valor* fs = raiz["features"];
    if (fs && fs->lista())
      for (const auto& f : *fs->lista()) feicao(f);
  } else if (*tipo->texto() == "Feature") {
    feicao(raiz);
  } else {
    ++c.feicoes;
    geometria(&raiz, c.novos({}), c);
  }

  // RFC 7946: sempre WGS 84 em graus. Arquivos antigos podem declarar outro sistema em "crs".
  Sistema s = Sistema::Geografico;
  r.sistema = "WGS 84 (RFC 7946)";
  if (const json::Valor* crs = raiz["crs"]) {
    const json::Valor* props = (*crs)["properties"];
    const json::Valor* nome = props ? (*props)["name"] : nullptr;
    if (nome && nome->texto()) {
      r.sistema = *nome->texto();
      const bool wgs = r.sistema.find("4326") != std::string::npos || r.sistema.find("CRS84") != std::string::npos ||
                       r.sistema.find("4674") != std::string::npos;
      s = wgs ? Sistema::Geografico : Sistema::Projetado;
    }
  }
  gravar(c, s, d, o, r);
  return r;
}

// ------------------------------------------------------------------ KML

namespace {

/// Trecho entre <tag ...> e </tag>, a partir de `de`; devolve o conteúdo e avança `de` para depois do fechamento.
std::optional<std::string_view> elemento(std::string_view s, std::string_view tag, size_t& de) {
  const std::string abre = "<" + std::string(tag), fecha = "</" + std::string(tag) + ">";
  while (true) {
    size_t a = s.find(abre, de);
    if (a == std::string_view::npos) return std::nullopt;
    const size_t depois = a + abre.size();
    if (depois < s.size() && s[depois] != '>' && s[depois] != ' ' && s[depois] != '\t' && s[depois] != '\n' && s[depois] != '\r' &&
        s[depois] != '/') {
      de = depois;  // outra tag que só começa igual (<Point> × <PointStyle>)
      continue;
    }
    const size_t fimAbre = s.find('>', depois);
    if (fimAbre == std::string_view::npos) return std::nullopt;
    if (s[fimAbre - 1] == '/') { de = fimAbre + 1; return std::string_view{}; }
    const size_t b = s.find(fecha, fimAbre);
    if (b == std::string_view::npos) return std::nullopt;
    de = b + fecha.size();
    return s.substr(fimAbre + 1, b - fimAbre - 1);
  }
}

std::string atributo(std::string_view abertura, std::string_view nome) {
  const std::string chave = std::string(nome) + "=\"";
  const size_t a = abertura.find(chave);
  if (a == std::string_view::npos) return {};
  const size_t b = abertura.find('"', a + chave.size());
  return std::string(abertura.substr(a + chave.size(), b - a - chave.size()));
}

std::string desescapar(std::string_view s) {
  s = texto::aparar(s);
  if (s.substr(0, 9) == "<![CDATA[" && s.size() >= 12) return std::string(s.substr(9, s.size() - 12));
  std::string r(s);
  const std::pair<const char*, const char*> trocas[] = {{"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&amp;", "&"}};
  for (auto [de, para] : trocas) {
    for (size_t p = r.find(de); p != std::string::npos; p = r.find(de, p + std::strlen(para))) r.replace(p, std::strlen(de), para);
  }
  return r;
}

bool coordenadas(std::string_view s, std::vector<geo::Vec2>& pts, double& z) {
  // "lon,lat[,alt] lon,lat[,alt] ..." separados por espaços ou quebras de linha.
  size_t i = 0;
  while (i < s.size()) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) ++i;
    if (i >= s.size()) break;
    size_t j = i;
    while (j < s.size() && s[j] != ' ' && s[j] != '\n' && s[j] != '\r' && s[j] != '\t') ++j;
    const std::string_view tupla = s.substr(i, j - i);
    i = j;
    double v[3] = {0, 0, 0};
    int n = 0;
    size_t k = 0;
    while (k <= tupla.size() && n < 3) {
      size_t f = tupla.find(',', k);
      if (f == std::string_view::npos) f = tupla.size();
      if (!texto::lerDouble(tupla.substr(k, f - k), v[n])) return false;
      ++n;
      k = f + 1;
      if (f == tupla.size()) break;
    }
    if (n < 2) return false;
    pts.push_back({v[0], v[1]});
    if (n == 3) z = v[2];
  }
  return !pts.empty();
}

}  // namespace

Relatorio importarKml(std::string_view s, doc::Documento& d, const Opcoes& o) {
  Relatorio r;
  r.formato = "KML";
  r.sistema = "WGS 84 (KML)";
  if (s.find("<kml") == std::string_view::npos) { r.erro = "O arquivo não é KML (falta o elemento <kml>)."; return r; }
  Coleta c;
  size_t pos = 0;
  while (auto pm = elemento(s, "Placemark", pos)) {
    ++c.feicoes;
    doc::Atributos atr;
    size_t k = 0;
    if (auto n = elemento(*pm, "name", k)) atr.emplace_back("name", desescapar(*n));
    k = 0;
    if (auto ds = elemento(*pm, "description", k)) atr.emplace_back("description", desescapar(*ds));
    // <Data name="x"><value>v</value></Data> e <SimpleData name="x">v</SimpleData>
    for (const char* tag : {"Data", "SimpleData"}) {
      const std::string abre = std::string("<") + tag + " ";
      for (size_t p = pm->find(abre); p != std::string_view::npos; p = pm->find(abre, p + 1)) {
        const size_t fimAbre = pm->find('>', p);
        if (fimAbre == std::string_view::npos) break;
        const std::string nome = atributo(pm->substr(p, fimAbre - p), "name");
        size_t q = p;
        auto conteudo = elemento(*pm, tag, q);
        if (!conteudo || nome.empty()) continue;
        if (std::string_view(tag) == "Data") {
          size_t w = 0;
          auto val = elemento(*conteudo, "value", w);
          atr.emplace_back(nome, val ? desescapar(*val) : "");
        } else {
          atr.emplace_back(nome, desescapar(*conteudo));
        }
      }
    }
    const doc::Atributos* a = c.novos(std::move(atr));
    const size_t antes = c.partes.size();
    // Geometrias na ordem em que aparecem (MultiGeometry inclusive).
    for (auto [tag, tipo] : {std::pair{"Point", Feicao::Ponto}, {"LineString", Feicao::Linha}, {"LinearRing", Feicao::Anel}}) {
      size_t g = 0;
      while (auto geom = elemento(*pm, tag, g)) {
        size_t w = 0;
        auto cs = elemento(*geom, "coordinates", w);
        Feicao f{tipo, {}, 0.0, a};
        if (!cs || !coordenadas(*cs, f.pts, f.z)) continue;
        if (tipo == Feicao::Ponto) f.pts.resize(1);
        c.partes.push_back(std::move(f));
      }
    }
    if (c.partes.size() == antes) ++c.ignoradas;
  }
  gravar(c, Sistema::Geografico, d, o, r);
  return r;
}

// ------------------------------------------------------------------ arquivo

namespace {
std::optional<std::string> lerTudo(const std::string& caminho) {
  std::ifstream f(caminho, std::ios::binary);
  if (!f) return std::nullopt;
  std::ostringstream s;
  s << f.rdbuf();
  return s.str();
}
std::string trocarExtensao(const std::string& caminho, const std::string& ext) {
  const auto ponto = caminho.find_last_of('.');
  return (ponto == std::string::npos ? caminho : caminho.substr(0, ponto)) + ext;
}
std::optional<std::string> lerIrmao(const std::string& caminho, const std::string& ext) {
  std::string maius = ext;
  for (auto& ch : maius) ch = char(std::toupper(static_cast<unsigned char>(ch)));
  if (auto s = lerTudo(trocarExtensao(caminho, ext))) return s;
  return lerTudo(trocarExtensao(caminho, maius));
}
}  // namespace

Relatorio importarArquivo(const std::string& caminho, doc::Documento& d, const Opcoes& opcoes) {
  Opcoes o = opcoes;
  if (o.camada.empty()) o.camada = base(caminho);
  const auto ponto = caminho.find_last_of('.');
  std::string ext = ponto == std::string::npos ? "" : caminho.substr(ponto + 1);
  for (auto& ch : ext) ch = char(std::tolower(static_cast<unsigned char>(ch)));
  const auto conteudo = lerTudo(caminho);
  Relatorio r;
  if (!conteudo) { r.erro = "Não foi possível abrir " + caminho; return r; }
  if (ext == "shp") {
    const auto dbf = lerIrmao(caminho, ".dbf");
    auto rel = importarShapefile(*conteudo, dbf.value_or(""), lerIrmao(caminho, ".prj").value_or(""),
                                 lerIrmao(caminho, ".cpg").value_or(""), d, o);
    if (!dbf && rel.ok) rel.avisos.push_back("Sem o arquivo .dbf: as feições entraram sem atributos.");
    return rel;
  }
  if (ext == "geojson" || ext == "json") return importarGeoJson(*conteudo, d, o);
  if (ext == "kml") return importarKml(*conteudo, d, o);
  if (ext == "kmz") {
    // KMZ = ZIP com um KML principal (doc.kml, ou o primeiro .kml da raiz).
    zip::Arquivo z(*conteudo);
    if (!z.ok()) { r.erro = "KMZ inválido: " + z.erro(); return r; }
    const zip::Entrada* principal = nullptr;
    for (const auto& e : z.entradas()) {
      const bool kml = e.nome.size() > 4 && texto::maiusculaSemAcento(e.nome.substr(e.nome.size() - 4)) == ".KML";
      if (!kml) continue;
      if (e.nome == "doc.kml") { principal = &e; break; }
      if (!principal || (principal->nome.find('/') != std::string::npos && e.nome.find('/') == std::string::npos)) principal = &e;
    }
    if (!principal) { r.erro = "O KMZ não tem nenhum arquivo .kml dentro."; return r; }
    const auto kml = z.extrair(*principal);
    if (!kml) { r.erro = "Não foi possível descompactar " + principal->nome + " do KMZ (arquivo danificado)."; return r; }
    auto rel = importarKml(*kml, d, o);
    rel.formato = "KMZ";
    return rel;
  }
  r.erro = "Formato não reconhecido: ." + ext + " (aceitos: .shp, .geojson, .json, .kml, .kmz).";
  return r;
}

}  // namespace alvs::gis
