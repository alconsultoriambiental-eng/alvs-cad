// GeoPackage (OGC 12-128r18, versão 1.4): leitura e gravação de camadas de feições.
// O arquivo é um banco SQLite; a geometria de cada linha é um cabeçalho "GP" seguido de WKB (ISO 13249).
// Cada tabela de feições vira uma camada do desenho, e cada camada do desenho vira uma tabela.

#include <sqlite3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>

#include "alvs/geometria/poligono.hpp"
#include "alvs/raster/georef.hpp"
#include "alvs/texto/texto.hpp"
#include "gis_interno.hpp"

namespace alvs::gis {
namespace {

using namespace interno;

// ------------------------------------------------------------------ SQLite com limpeza automática

struct Banco {
  sqlite3* db = nullptr;
  ~Banco() {
    if (db) sqlite3_close(db);
  }
  std::string erro() const { return db ? sqlite3_errmsg(db) : "sem memória"; }
  bool executar(const char* sql) { return sqlite3_exec(db, sql, nullptr, nullptr, nullptr) == SQLITE_OK; }
};

struct Consulta {
  sqlite3_stmt* st = nullptr;
  Consulta(sqlite3* db, const std::string& sql) { sqlite3_prepare_v2(db, sql.c_str(), int(sql.size()), &st, nullptr); }
  ~Consulta() { sqlite3_finalize(st); }
  Consulta(const Consulta&) = delete;
  Consulta& operator=(const Consulta&) = delete;
  bool ok() const { return st != nullptr; }
  bool linha() { return sqlite3_step(st) == SQLITE_ROW; }
  std::string texto(int i) const {
    const auto* t = sqlite3_column_text(st, i);
    return t ? std::string(reinterpret_cast<const char*>(t), size_t(sqlite3_column_bytes(st, i))) : std::string();
  }
  long long inteiro(int i) const { return sqlite3_column_int64(st, i); }
};

std::string identificador(const std::string& nome) {
  std::string s = "\"";
  for (char c : nome) s += c == '"' ? std::string("\"\"") : std::string(1, c);
  return s + "\"";
}

// ------------------------------------------------------------------ leitura de WKB

struct LeitorWkb {
  const unsigned char* p;
  size_t n, pos = 0;
  bool le = true;
  bool falhou = false;

  bool resta(size_t k) {
    if (pos + k > n) falhou = true;
    return !falhou;
  }
  std::uint32_t u32() {
    if (!resta(4)) return 0;
    const unsigned char* q = p + pos;
    pos += 4;
    return le ? std::uint32_t(q[0]) | std::uint32_t(q[1]) << 8 | std::uint32_t(q[2]) << 16 | std::uint32_t(q[3]) << 24
              : std::uint32_t(q[3]) | std::uint32_t(q[2]) << 8 | std::uint32_t(q[1]) << 16 | std::uint32_t(q[0]) << 24;
  }
  double f64() {
    if (!resta(8)) return 0;
    unsigned char b[8];
    for (int i = 0; i < 8; ++i) b[i] = le ? p[pos + i] : p[pos + 7 - i];
    pos += 8;
    double d;
    std::memcpy(&d, b, 8);  // WKB é IEEE 754; as plataformas suportadas são little-endian
    return d;
  }
};

/// Lê uma geometria WKB (com Z/M no estilo ISO ou EWKB) e acrescenta as partes à coleta.
/// Devolve falso se o tipo não é suportado (curvas do SQL/MM, superfícies) ou se os bytes acabam antes.
bool lerWkb(LeitorWkb& w, const doc::Atributos* a, Coleta& c, std::vector<Feicao>& partes, int prof = 0) {
  if (prof > 32 || !w.resta(1)) return false;
  w.le = w.p[w.pos++] == 1;
  std::uint32_t tipo = w.u32();
  bool z = false, m = false;
  if (tipo & 0x80000000u) z = true;  // EWKB (PostGIS)
  if (tipo & 0x40000000u) m = true;
  if (tipo & 0x20000000u) w.u32();  // SRID embutido
  tipo &= 0x0FFFFFFFu;
  const std::uint32_t dim = tipo / 1000, base = tipo % 1000;
  if (dim == 1 || dim == 3) z = true;
  if (dim == 2 || dim == 3) m = true;
  const size_t coords = 2 + (z ? 1 : 0) + (m ? 1 : 0);
  auto ponto = [&](double& zz) {
    geo::Vec2 q{w.f64(), w.f64()};
    zz = z ? w.f64() : 0.0;
    if (m) w.f64();
    return q;
  };
  auto sequencia = [&](Feicao::Tipo t) {
    const std::uint32_t k = w.u32();
    if (w.falhou || !w.resta(size_t(k) * coords * 8)) return false;
    Feicao f{t, {}, 0.0, a, {}};
    f.pts.reserve(k);
    for (std::uint32_t i = 0; i < k; ++i) {
      double zz;
      f.pts.push_back(ponto(zz));
      if (i == 0) f.z = zz;
    }
    if (!f.pts.empty()) partes.push_back(std::move(f));
    return true;
  };
  switch (base) {
    case 1: {
      double zz;
      const geo::Vec2 q = ponto(zz);
      if (w.falhou) return false;
      if (!std::isnan(q.x) && !std::isnan(q.y)) partes.push_back({Feicao::Ponto, {q}, zz, a, {}});  // NaN = ponto vazio
      return true;
    }
    case 2:
      return sequencia(Feicao::Linha);
    case 3: {
      const std::uint32_t aneis = w.u32();
      for (std::uint32_t i = 0; i < aneis && !w.falhou; ++i)
        if (!sequencia(Feicao::Anel)) return false;
      return !w.falhou;
    }
    case 4:
    case 5:
    case 6:
    case 7: {
      const std::uint32_t k = w.u32();
      for (std::uint32_t i = 0; i < k && !w.falhou; ++i)
        if (!lerWkb(w, a, c, partes, prof + 1)) return false;
      return !w.falhou;
    }
    default:
      return false;
  }
}

/// Geometria do GeoPackage: "GP", versão, sinalizadores, srs_id, envelope opcional e o WKB.
bool lerGeometria(const unsigned char* p, size_t n, const doc::Atributos* a, Coleta& c, bool& vazia) {
  vazia = false;
  if (n < 8 || p[0] != 'G' || p[1] != 'P') return false;
  const unsigned flags = p[3];
  static const size_t envelopes[] = {0, 32, 48, 48, 64};
  const unsigned env = (flags >> 1) & 7;
  if (env > 4) return false;
  if (flags & 0x10) { vazia = true; return true; }
  const size_t ini = 8 + envelopes[env];
  if (ini >= n) return false;
  LeitorWkb w{p + ini, n - ini};
  std::vector<Feicao> partes;
  if (!lerWkb(w, a, c, partes) || w.falhou) return false;
  if (partes.empty()) vazia = true;
  for (auto& f : partes) c.partes.push_back(std::move(f));
  return true;
}

/// Fuso e hemisfério de um código EPSG de UTM (SIRGAS 2000 ou WGS 84).
bool fusoDoEpsg(long long epsg, int& fuso, geodesia::Hemisferio& h) {
  for (int f = 1; f <= 60; ++f) {
    for (auto hh : {geodesia::Hemisferio::Sul, geodesia::Hemisferio::Norte}) {
      const auto e = geodesia::epsgSirgas(f, hh);
      const int wgs = (hh == geodesia::Hemisferio::Sul ? 32700 : 32600) + f;
      if ((e && *e == epsg) || wgs == epsg) {
        fuso = f;
        h = hh;
        return true;
      }
    }
  }
  return false;
}

}  // namespace

Relatorio importarGeoPackage(const std::string& caminho, doc::Documento& d, const Opcoes& opcoes) {
  Relatorio r;
  r.formato = "GeoPackage";
  Banco b;
  if (sqlite3_open_v2(caminho.c_str(), &b.db, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
    r.erro = "Não foi possível abrir " + caminho + ": " + b.erro();
    return r;
  }
  Consulta tabelas(b.db,
                   "SELECT c.table_name, g.column_name, g.srs_id FROM gpkg_contents c "
                   "JOIN gpkg_geometry_columns g ON g.table_name = c.table_name "
                   "WHERE c.data_type = 'features' ORDER BY c.table_name");
  if (!tabelas.ok()) {
    r.erro = "O arquivo não é um GeoPackage (faltam as tabelas gpkg_contents e gpkg_geometry_columns).";
    return r;
  }
  struct Tabela {
    std::string nome, coluna;
    long long srs;
  };
  std::vector<Tabela> lista;
  while (tabelas.linha()) lista.push_back({tabelas.texto(0), tabelas.texto(1), tabelas.inteiro(2)});
  if (lista.empty()) {
    r.erro = "O GeoPackage não tem camadas de feições (só raster ou tabelas sem geometria).";
    return r;
  }

  Opcoes o = opcoes;
  Coleta total;
  std::string nomes, sistemas;
  for (const auto& t : lista) {
    // Sistema de coordenadas da tabela.
    Sistema s = Sistema::Desconhecido;
    std::string nomeSrs;
    if (t.srs == 0) {
      s = Sistema::Geografico;
    } else if (t.srs != -1) {
      Consulta q(b.db, "SELECT srs_name, organization, organization_coordsys_id, definition FROM gpkg_spatial_ref_sys WHERE srs_id = " +
                           std::to_string(t.srs));
      if (q.ok() && q.linha()) {
        nomeSrs = q.texto(0);
        const std::string org = texto::maiusculaSemAcento(q.texto(1));
        const long long cod = q.inteiro(2);
        const std::string def = texto::maiusculaSemAcento(std::string(texto::aparar(q.texto(3))));
        const bool epsg = org == "EPSG";
        if ((epsg && raster::epsgGeografico(int(cod))) || def.rfind("GEOGCS", 0) == 0 || def.rfind("GEOGCRS", 0) == 0 ||
            def.rfind("GEODCRS", 0) == 0)
          s = Sistema::Geografico;
        else if (def.rfind("PROJCS", 0) == 0 || def.rfind("PROJCRS", 0) == 0 || epsg)
          s = Sistema::Projetado;
        int f = 0;
        geodesia::Hemisferio h{};
        if (epsg && s == Sistema::Projetado && fusoDoEpsg(cod, f, h)) {
          r.fuso = f;
          r.hemisferio = h;
        }
      }
    }
    if (!nomeSrs.empty() && sistemas.find(nomeSrs) == std::string::npos) sistemas += (sistemas.empty() ? "" : "; ") + nomeSrs;

    // Feições: a coluna de geometria e as demais como atributos (menos a chave fid).
    Consulta q(b.db, "SELECT * FROM " + identificador(t.nome));
    if (!q.ok()) {
      r.avisos.push_back("A tabela " + t.nome + " não pôde ser lida: " + b.erro());
      continue;
    }
    const int ncol = sqlite3_column_count(q.st);
    int gcol = -1;
    std::vector<std::string> cols(static_cast<size_t>(ncol));
    for (int i = 0; i < ncol; ++i) {
      cols[size_t(i)] = sqlite3_column_name(q.st, i);
      if (texto::maiusculaSemAcento(cols[size_t(i)]) == texto::maiusculaSemAcento(t.coluna)) gcol = i;
    }
    if (gcol < 0) {
      r.avisos.push_back("A tabela " + t.nome + " não tem a coluna de geometria " + t.coluna + ".");
      continue;
    }
    Coleta c;
    while (q.linha()) {
      ++c.feicoes;
      doc::Atributos atr;
      for (int i = 0; i < ncol; ++i) {
        if (i == gcol || texto::maiusculaSemAcento(cols[size_t(i)]) == "FID") continue;
        if (sqlite3_column_type(q.st, i) == SQLITE_BLOB) continue;
        atr.emplace_back(cols[size_t(i)], q.texto(i));
      }
      const doc::Atributos* a = c.novos(std::move(atr));
      const auto* blob = static_cast<const unsigned char*>(sqlite3_column_blob(q.st, gcol));
      const size_t n = size_t(sqlite3_column_bytes(q.st, gcol));
      bool vazia = false;
      if (!blob || !lerGeometria(blob, n, a, c, vazia) || vazia) ++c.ignoradas;
    }
    for (auto& f : c.partes) f.camada = t.nome;
    if (r.camada.empty()) r.camada = t.nome;
    converter(c, s, o, r);
    if (r.geograficas && !o.fuso) {  // as próximas tabelas em graus vão para o mesmo fuso
      o.fuso = r.fuso;
      o.hemisferio = r.hemisferio;
    }
    for (auto& f : c.partes) total.partes.push_back(std::move(f));
    for (auto& a : c.atributos) total.atributos.push_back(std::move(a));
    nomes += (nomes.empty() ? "" : ", ") + t.nome;
  }
  r.sistema = sistemas;
  r.camada = nomes;
  inserir(total, d, r);
  return r;
}

// ------------------------------------------------------------------ gravação

namespace {

void le32(std::string& s, std::uint32_t v) {
  for (int i = 0; i < 4; ++i) s += char((v >> (8 * i)) & 0xFF);
}
void led(std::string& s, double d) {
  unsigned char b[8];
  std::memcpy(b, &d, 8);
  s.append(reinterpret_cast<const char*>(b), 8);
}

/// Cabeçalho GP (little-endian, envelope XY) + WKB ISO.
std::string geometria(const Saida& f, int srs) {
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const auto& q : f.pts) {
    x0 = std::min(x0, q.x); x1 = std::max(x1, q.x);
    y0 = std::min(y0, q.y); y1 = std::max(y1, q.y);
  }
  std::string s = "GP";
  s += char(0);             // versão 1
  s += char(0x01 | 0x02);   // little-endian, envelope [minx, maxx, miny, maxy]
  le32(s, std::uint32_t(srs));
  led(s, x0); led(s, x1); led(s, y0); led(s, y1);
  s += char(1);
  if (f.tipo == Saida::Ponto) {
    le32(s, 1001);  // Point Z
    led(s, f.pts[0].x); led(s, f.pts[0].y); led(s, f.z);
  } else if (f.tipo == Saida::Linha) {
    le32(s, 2);
    le32(s, std::uint32_t(f.pts.size()));
    for (const auto& q : f.pts) { led(s, q.x); led(s, q.y); }
  } else {
    // Anel externo anti-horário (recomendação da OGC Simple Features).
    std::vector<geo::Vec2> v = f.pts;
    if (geo::areaAssinada(v) < 0) std::reverse(v.begin(), v.end());
    le32(s, 3);
    le32(s, 1);
    le32(s, std::uint32_t(v.size()));
    for (const auto& q : v) { led(s, q.x); led(s, q.y); }
  }
  return s;
}

std::string wktUtmWgs84(int fuso, geodesia::Hemisferio h) {
  const bool sul = h == geodesia::Hemisferio::Sul;
  return "PROJCS[\"WGS 84 / UTM zone " + std::to_string(fuso) + (sul ? "S" : "N") +
         "\",GEOGCS[\"WGS 84\",DATUM[\"WGS_1984\",SPHEROID[\"WGS 84\",6378137,298.257223563]],PRIMEM[\"Greenwich\",0],"
         "UNIT[\"degree\",0.0174532925199433]],PROJECTION[\"Transverse_Mercator\"],PARAMETER[\"latitude_of_origin\",0],"
         "PARAMETER[\"central_meridian\"," +
         texto::formatar(geodesia::meridianoCentral(fuso), 1) +
         "],PARAMETER[\"scale_factor\",0.9996],PARAMETER[\"false_easting\",500000],PARAMETER[\"false_northing\"," +
         (sul ? "10000000" : "0") + "],UNIT[\"metre\",1]]";
}

const char* ESQUEMA =
    "PRAGMA application_id = 1196444487;"  // 'GPKG'
    "PRAGMA user_version = 10400;"
    "CREATE TABLE gpkg_spatial_ref_sys (srs_name TEXT NOT NULL, srs_id INTEGER PRIMARY KEY, organization TEXT NOT NULL,"
    " organization_coordsys_id INTEGER NOT NULL, definition TEXT NOT NULL, description TEXT);"
    "CREATE TABLE gpkg_contents (table_name TEXT NOT NULL PRIMARY KEY, data_type TEXT NOT NULL, identifier TEXT UNIQUE,"
    " description TEXT DEFAULT '', last_change DATETIME NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now')),"
    " min_x DOUBLE, min_y DOUBLE, max_x DOUBLE, max_y DOUBLE, srs_id INTEGER,"
    " CONSTRAINT fk_gc_r_srs_id FOREIGN KEY (srs_id) REFERENCES gpkg_spatial_ref_sys(srs_id));"
    "CREATE TABLE gpkg_geometry_columns (table_name TEXT NOT NULL, column_name TEXT NOT NULL, geometry_type_name TEXT NOT NULL,"
    " srs_id INTEGER NOT NULL, z TINYINT NOT NULL, m TINYINT NOT NULL,"
    " CONSTRAINT pk_geom_cols PRIMARY KEY (table_name, column_name), CONSTRAINT uk_gc_table_name UNIQUE (table_name),"
    " CONSTRAINT fk_gc_tn FOREIGN KEY (table_name) REFERENCES gpkg_contents(table_name),"
    " CONSTRAINT fk_gc_srs FOREIGN KEY (srs_id) REFERENCES gpkg_spatial_ref_sys (srs_id));"
    "INSERT INTO gpkg_spatial_ref_sys VALUES ('Undefined cartesian SRS', -1, 'NONE', -1, 'undefined',"
    " 'undefined cartesian coordinate reference system');"
    "INSERT INTO gpkg_spatial_ref_sys VALUES ('Undefined geographic SRS', 0, 'NONE', 0, 'undefined',"
    " 'undefined geographic coordinate reference system');"
    "INSERT INTO gpkg_spatial_ref_sys VALUES ('WGS 84 geodetic', 4326, 'EPSG', 4326, 'GEOGCS[\"WGS 84\",DATUM[\"WGS_1984\","
    "SPHEROID[\"WGS 84\",6378137,298.257223563,AUTHORITY[\"EPSG\",\"7030\"]],AUTHORITY[\"EPSG\",\"6326\"]],PRIMEM[\"Greenwich\",0,"
    "AUTHORITY[\"EPSG\",\"8901\"]],UNIT[\"degree\",0.0174532925199433,AUTHORITY[\"EPSG\",\"9122\"]],AUTHORITY[\"EPSG\",\"4326\"]]',"
    " 'longitude/latitude coordinates in decimal degrees on the WGS 84 spheroid');";

}  // namespace

RelatorioExportacao gravarGeoPackage(const std::string& caminho, const doc::Documento& d, const OpcoesExportacao& o) {
  RelatorioExportacao r;
  const auto saidas = coletar(d, o, r);
  if (saidas.empty()) {
    r.erro = "Nada para exportar.";
    return r;
  }
  // Grava ao lado e só troca no fim: um erro no meio não estraga o arquivo que já existia.
  const std::string temp = caminho + ".gravando";
  std::remove(temp.c_str());
  const bool gravou = [&] {
    Banco b;
    if (sqlite3_open_v2(temp.c_str(), &b.db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK) {
      r.erro = "Não foi possível criar " + caminho + ": " + b.erro();
      return false;
    }
    auto falha = [&](const std::string& oque) {
      r.erro = oque + ": " + b.erro();
      return false;
    };
    if (!b.executar("BEGIN") || !b.executar(ESQUEMA)) return falha("Erro ao criar o GeoPackage");

    int srs = -1;
    if (o.fuso) {
      const auto e = geodesia::epsgSirgas(*o.fuso, o.hemisferio);
      const bool sul = o.hemisferio == geodesia::Hemisferio::Sul;
      srs = e ? *e : (sul ? 32700 : 32600) + *o.fuso;
      const std::string nome = std::string(e ? "SIRGAS 2000" : "WGS 84") + " / UTM zone " + std::to_string(*o.fuso) + (sul ? "S" : "N");
      Consulta q(b.db, "INSERT INTO gpkg_spatial_ref_sys VALUES (?, ?, 'EPSG', ?, ?, NULL)");
      const std::string def = e ? wktUtm(*o.fuso, o.hemisferio) : wktUtmWgs84(*o.fuso, o.hemisferio);
      sqlite3_bind_text(q.st, 1, nome.c_str(), -1, SQLITE_TRANSIENT);
      sqlite3_bind_int(q.st, 2, srs);
      sqlite3_bind_int(q.st, 3, srs);
      sqlite3_bind_text(q.st, 4, def.c_str(), -1, SQLITE_TRANSIENT);
      if (sqlite3_step(q.st) != SQLITE_DONE) return falha("Erro ao gravar o sistema de coordenadas");
    } else {
      r.avisos.push_back("O desenho não tem fuso UTM (comando FUSO): o GeoPackage sai sem sistema de coordenadas.");
    }

    // Uma tabela por camada, com uma coluna de texto para cada atributo que aparece nela.
    std::map<std::string, std::vector<const Saida*>> porCamada;
    for (const auto& s : saidas) porCamada[s.atr.empty() ? std::string("camada") : s.atr[0].second].push_back(&s);
    std::set<std::string> usados;
    for (const auto& [camada, lista] : porCamada) {
      std::string tabela = camada.empty() ? "camada" : camada;
      if (texto::maiusculaSemAcento(tabela).rfind("GPKG_", 0) == 0 || texto::maiusculaSemAcento(tabela).rfind("RTREE_", 0) == 0)
        tabela = "c_" + tabela;
      for (int k = 2; usados.count(texto::maiusculaSemAcento(tabela)); ++k) tabela = (camada.empty() ? "camada" : camada) + "_" + std::to_string(k);
      usados.insert(texto::maiusculaSemAcento(tabela));

      std::vector<std::string> campos;
      std::set<std::string> vistos{"FID", "GEOM"};
      for (const Saida* s : lista)
        for (size_t i = 1; i < s->atr.size(); ++i)
          if (vistos.insert(texto::maiusculaSemAcento(s->atr[i].first)).second) campos.push_back(s->atr[i].first);

      std::string sql = "CREATE TABLE " + identificador(tabela) + " (fid INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL, geom GEOMETRY";
      for (const auto& c : campos) sql += ", " + identificador(c) + " TEXT";
      sql += ")";
      if (!b.executar(sql.c_str())) return falha("Erro ao criar a tabela " + tabela);

      double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
      for (const Saida* s : lista)
        for (const auto& q : s->pts) {
          x0 = std::min(x0, q.x); x1 = std::max(x1, q.x);
          y0 = std::min(y0, q.y); y1 = std::max(y1, q.y);
        }
      {
        Consulta q(b.db, "INSERT INTO gpkg_contents (table_name, data_type, identifier, min_x, min_y, max_x, max_y, srs_id) "
                         "VALUES (?, 'features', ?, ?, ?, ?, ?, ?)");
        sqlite3_bind_text(q.st, 1, tabela.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(q.st, 2, tabela.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_double(q.st, 3, x0);
        sqlite3_bind_double(q.st, 4, y0);
        sqlite3_bind_double(q.st, 5, x1);
        sqlite3_bind_double(q.st, 6, y1);
        sqlite3_bind_int(q.st, 7, srs);
        if (sqlite3_step(q.st) != SQLITE_DONE) return falha("Erro ao registrar a tabela " + tabela);
        Consulta g(b.db, "INSERT INTO gpkg_geometry_columns VALUES (?, 'geom', 'GEOMETRY', ?, 2, 0)");
        sqlite3_bind_text(g.st, 1, tabela.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(g.st, 2, srs);
        if (sqlite3_step(g.st) != SQLITE_DONE) return falha("Erro ao registrar a geometria de " + tabela);
      }

      std::string ins = "INSERT INTO " + identificador(tabela) + " (geom";
      for (const auto& c : campos) ins += ", " + identificador(c);
      ins += ") VALUES (?";
      for (size_t i = 0; i < campos.size(); ++i) ins += ", ?";
      ins += ")";
      Consulta q(b.db, ins);
      if (!q.ok()) return falha("Erro ao preparar a gravação de " + tabela);
      for (const Saida* s : lista) {
        sqlite3_reset(q.st);
        sqlite3_clear_bindings(q.st);
        const std::string blob = geometria(*s, srs);
        sqlite3_bind_blob(q.st, 1, blob.data(), int(blob.size()), SQLITE_TRANSIENT);
        for (size_t i = 1; i < s->atr.size(); ++i) {
          const std::string k = texto::maiusculaSemAcento(s->atr[i].first);
          for (size_t c = 0; c < campos.size(); ++c)
            if (texto::maiusculaSemAcento(campos[c]) == k) {
              sqlite3_bind_text(q.st, int(c) + 2, s->atr[i].second.c_str(), -1, SQLITE_TRANSIENT);
              break;
            }
        }
        if (sqlite3_step(q.st) != SQLITE_DONE) return falha("Erro ao gravar em " + tabela);
        ++r.gravados;
      }
    }
    if (!b.executar("COMMIT")) return falha("Erro ao concluir o GeoPackage");
    return true;
  }();
  if (!gravou) {
    std::remove(temp.c_str());
    r.gravados = 0;
    return r;
  }
  std::remove(caminho.c_str());
  if (std::rename(temp.c_str(), caminho.c_str()) != 0) {
    r.erro = "Não foi possível substituir " + caminho;
    return r;
  }
  r.arquivos.push_back(caminho);
  r.ok = true;
  return r;
}

}  // namespace alvs::gis
