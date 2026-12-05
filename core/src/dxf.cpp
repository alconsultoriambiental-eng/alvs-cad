#include "alvs/arquivos/dxf.hpp"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>

#include "alvs/texto/texto.hpp"

namespace alvs::dxf {
namespace {

using texto::aparar;
using texto::lerDouble;
using texto::lerInt;

struct Par {
  int codigo;
  std::string_view valor;
};

/// Divide o arquivo em pares (código de grupo, valor). Aceita fim de linha \n ou \r\n.
bool tokenizar(std::string_view s, std::vector<Par>& out, std::string& erro) {
  size_t i = 0, linha = 0;
  auto proximaLinha = [&](std::string_view& l) {
    if (i >= s.size()) return false;
    size_t f = s.find('\n', i);
    if (f == std::string_view::npos) f = s.size();
    l = s.substr(i, f - i);
    if (!l.empty() && l.back() == '\r') l.remove_suffix(1);
    i = f + 1;
    ++linha;
    return true;
  };
  out.reserve(s.size() / 12);
  std::string_view c, v;
  while (proximaLinha(c)) {
    if (!proximaLinha(v)) {
      if (aparar(c).empty()) break;
      erro = "Arquivo terminou no meio de um par código/valor (linha " + std::to_string(linha) + ").";
      return false;
    }
    long long codigo;
    if (!lerInt(c, codigo)) {
      erro = "Código de grupo inválido na linha " + std::to_string(linha - 1) + ". O arquivo pode ser DXF binário ou não ser DXF.";
      return false;
    }
    // O valor guarda os espaços à esquerda dos textos (código 1), mas não os do fim de linha.
    out.push_back({int(codigo), v});
  }
  return true;
}

double num(std::string_view v) {
  double d = 0;
  return lerDouble(v, d) ? d : 0;
}

int inteiro(std::string_view v) {
  long long n = 0;
  return lerInt(v, n) ? int(n) : 0;
}

/// Decodifica \U+XXXX (como o AutoCAD grava caracteres fora do ASCII) e, se preciso, Windows-1252.
std::string decodificar(std::string_view v, bool& usouCp1252) {
  std::string s;
  if (texto::utf8Valido(v)) {
    s = std::string(v);
  } else {
    s = texto::cp1252ParaUtf8(v);
    usouCp1252 = true;
  }
  std::string out;
  out.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '\\' && i + 6 < s.size() + 0 && (s[i + 1] == 'U' || s[i + 1] == 'u') && s[i + 2] == '+') {
      unsigned cp = 0;
      bool ok = true;
      for (int k = 3; k < 7; ++k) {
        const char h = s[i + k];
        cp <<= 4;
        if (h >= '0' && h <= '9') cp |= unsigned(h - '0');
        else if (h >= 'a' && h <= 'f') cp |= unsigned(h - 'a' + 10);
        else if (h >= 'A' && h <= 'F') cp |= unsigned(h - 'A' + 10);
        else { ok = false; break; }
      }
      if (ok) {
        std::string u;
        if (cp < 0x80) u += char(cp);
        else if (cp < 0x800) { u += char(0xC0 | (cp >> 6)); u += char(0x80 | (cp & 0x3F)); }
        else { u += char(0xE0 | (cp >> 12)); u += char(0x80 | ((cp >> 6) & 0x3F)); u += char(0x80 | (cp & 0x3F)); }
        out += u;
        i += 6;
        continue;
      }
    }
    out += s[i];
  }
  // Códigos de controle do DXF: %%d grau, %%p mais ou menos, %%c diâmetro.
  std::string r;
  for (size_t i = 0; i < out.size(); ++i) {
    if (out[i] == '%' && i + 2 < out.size() && out[i + 1] == '%') {
      const char c = char(out[i + 2] | 0x20);
      if (c == 'd') { r += "\xC2\xB0"; i += 2; continue; }
      if (c == 'p') { r += "\xC2\xB1"; i += 2; continue; }
      if (c == 'c') { r += "\xE2\x8C\x80"; i += 2; continue; }
    }
    r += out[i];
  }
  return r;
}

/// Texto de MTEXT sem os códigos de formatação mais comuns (\P quebra, {\f...;}, \H...;, chaves).
std::string limparMtext(const std::string& s) {
  std::string r;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (c == '{' || c == '}') continue;
    if (c == '\\' && i + 1 < s.size()) {
      const char k = s[i + 1];
      if (k == 'P') { r += '\n'; ++i; continue; }
      if (k == '\\' || k == '{' || k == '}') { r += k; ++i; continue; }
      if (std::string_view("fFHWQTACcpL").find(k) != std::string_view::npos) {
        if (k == 'L' || k == 'l') { ++i; continue; }
        const size_t f = s.find(';', i);
        if (f != std::string::npos) { i = f; continue; }
      }
    }
    r += c;
  }
  return r;
}

struct Leitor {
  const std::vector<Par>& p;
  doc::Documento& d;
  Relatorio& rel;
  size_t i = 0;

  bool fim() const { return i >= p.size(); }

  /// Avança até o próximo par de código 0 (início da próxima entidade ou marcador).
  void pularAteZero() {
    ++i;
    while (!fim() && p[i].codigo != 0) ++i;
  }

  std::string texto(std::string_view v) { return decodificar(v, rel.cp1252); }

  void header() {
    ++i;
    while (!fim() && !(p[i].codigo == 0 && aparar(p[i].valor) == "ENDSEC")) {
      if (p[i].codigo == 9 && aparar(p[i].valor) == "$ACADVER" && i + 1 < p.size()) rel.versao = std::string(aparar(p[i + 1].valor));
      ++i;
    }
  }

  void tables() {
    ++i;
    while (!fim() && !(p[i].codigo == 0 && aparar(p[i].valor) == "ENDSEC")) {
      if (p[i].codigo == 0 && aparar(p[i].valor) == "LAYER") {
        doc::Camada c;
        int flags = 0;
        ++i;
        while (!fim() && p[i].codigo != 0) {
          if (p[i].codigo == 2) c.nome = texto(aparar(p[i].valor));
          else if (p[i].codigo == 62) c.cor = inteiro(p[i].valor);
          else if (p[i].codigo == 70) flags = inteiro(p[i].valor);
          ++i;
        }
        if (!c.nome.empty()) {
          c.visivel = c.cor >= 0;  // cor negativa = camada desligada
          c.cor = std::abs(c.cor);
          if (c.cor == 0) c.cor = 7;
          c.travada = (flags & 4) != 0;
          d.definirCamada(c);
        }
        continue;
      }
      ++i;
    }
  }

  void blocos() {
    // Blocos ainda não são interpretados (fase 2): pula a seção inteira.
    ++i;
    size_t n = 0;
    while (!fim() && !(p[i].codigo == 0 && aparar(p[i].valor) == "ENDSEC")) {
      if (p[i].codigo == 0 && aparar(p[i].valor) == "BLOCK") ++n;
      ++i;
    }
    if (n) rel.ignorados["BLOCK (definições)"] += n;
  }

  void comum(int codigo, std::string_view v, doc::Entidade& e) {
    if (codigo == 8) e.camada = texto(aparar(v));
    else if (codigo == 62) e.cor = inteiro(v);
  }

  void entidades() {
    ++i;
    while (!fim()) {
      if (p[i].codigo != 0) { ++i; continue; }
      const std::string_view tipo = aparar(p[i].valor);
      if (tipo == "ENDSEC") return;
      if (tipo == "LINE") linha();
      else if (tipo == "POINT") ponto();
      else if (tipo == "CIRCLE") circulo();
      else if (tipo == "ARC") arco();
      else if (tipo == "LWPOLYLINE") lwpolyline();
      else if (tipo == "POLYLINE") polyline();
      else if (tipo == "TEXT") textoSimples();
      else if (tipo == "MTEXT") mtext();
      else { rel.ignorados[std::string(tipo)]++; pularAteZero(); }
    }
  }

  template <class F>
  doc::Entidade lerCampos(F&& f) {
    doc::Entidade e;
    ++i;
    while (!fim() && p[i].codigo != 0) {
      comum(p[i].codigo, p[i].valor, e);
      f(p[i].codigo, p[i].valor);
      ++i;
    }
    return e;
  }

  void guardar(doc::Entidade e) {
    d.carregar(std::move(e));
    ++rel.lidas;
  }

  void linha() {
    doc::Linha l;
    auto e = lerCampos([&](int c, std::string_view v) {
      switch (c) {
        case 10: l.a.x = num(v); break;
        case 20: l.a.y = num(v); break;
        case 30: l.za = num(v); break;
        case 11: l.b.x = num(v); break;
        case 21: l.b.y = num(v); break;
        case 31: l.zb = num(v); break;
      }
    });
    e.g = l;
    guardar(std::move(e));
  }

  void ponto() {
    doc::Ponto q;
    auto e = lerCampos([&](int c, std::string_view v) {
      if (c == 10) q.p.x = num(v);
      else if (c == 20) q.p.y = num(v);
      else if (c == 30) q.z = num(v);
    });
    e.g = q;
    guardar(std::move(e));
  }

  void circulo() {
    doc::Circulo ci;
    auto e = lerCampos([&](int c, std::string_view v) {
      if (c == 10) ci.c.x = num(v);
      else if (c == 20) ci.c.y = num(v);
      else if (c == 40) ci.r = num(v);
    });
    e.g = ci;
    guardar(std::move(e));
  }

  void arco() {
    doc::Arco a;
    auto e = lerCampos([&](int c, std::string_view v) {
      if (c == 10) a.c.x = num(v);
      else if (c == 20) a.c.y = num(v);
      else if (c == 40) a.r = num(v);
      else if (c == 50) a.anguloInicial = num(v);
      else if (c == 51) a.anguloFinal = num(v);
    });
    e.g = a;
    guardar(std::move(e));
  }

  void lwpolyline() {
    doc::Polilinha pl;
    auto e = lerCampos([&](int c, std::string_view v) {
      if (c == 70) pl.fechada = (inteiro(v) & 1) != 0;
      else if (c == 38) pl.elevacao = num(v);
      else if (c == 10) { pl.v.push_back({num(v), 0}); pl.bulge.push_back(0); }
      else if (c == 20 && !pl.v.empty()) pl.v.back().y = num(v);
      else if (c == 42 && !pl.bulge.empty()) pl.bulge.back() = num(v);
    });
    e.g = std::move(pl);
    guardar(std::move(e));
  }

  void polyline() {
    doc::Polilinha pl;
    int flags = 0;
    auto e = lerCampos([&](int c, std::string_view v) {
      if (c == 70) flags = inteiro(v);
      else if (c == 30) pl.elevacao = num(v);
    });
    pl.fechada = (flags & 1) != 0;
    if (flags & (16 | 64)) {  // malha poligonal ou face: ainda não suportadas
      rel.ignorados["POLYLINE (malha/face)"]++;
      while (!fim() && !(p[i].codigo == 0 && aparar(p[i].valor) == "SEQEND")) ++i;
      if (!fim()) pularAteZero();
      return;
    }
    while (!fim() && p[i].codigo == 0 && aparar(p[i].valor) == "VERTEX") {
      geo::Vec2 q;
      double b = 0;
      double z = 0;
      ++i;
      while (!fim() && p[i].codigo != 0) {
        const int c = p[i].codigo;
        if (c == 10) q.x = num(p[i].valor);
        else if (c == 20) q.y = num(p[i].valor);
        else if (c == 30) z = num(p[i].valor);
        else if (c == 42) b = num(p[i].valor);
        ++i;
      }
      if (pl.v.empty() && (flags & 8)) pl.elevacao = z;  // polilinha 3D: guarda a cota do primeiro vértice
      pl.v.push_back(q);
      pl.bulge.push_back(b);
    }
    if (!fim() && p[i].codigo == 0 && aparar(p[i].valor) == "SEQEND") pularAteZero();
    e.g = std::move(pl);
    guardar(std::move(e));
  }

  void textoSimples() {
    doc::Texto t;
    auto e = lerCampos([&](int c, std::string_view v) {
      if (c == 10) t.p.x = num(v);
      else if (c == 20) t.p.y = num(v);
      else if (c == 40) t.altura = num(v);
      else if (c == 50) t.rotacao = num(v);
      else if (c == 1) t.conteudo = texto(v);
    });
    e.g = std::move(t);
    guardar(std::move(e));
  }

  void mtext() {
    doc::Texto t;
    std::string partes, final;
    auto e = lerCampos([&](int c, std::string_view v) {
      if (c == 10) t.p.x = num(v);
      else if (c == 20) t.p.y = num(v);
      else if (c == 40) t.altura = num(v);
      else if (c == 50) t.rotacao = num(v);
      else if (c == 3) partes += texto(v);
      else if (c == 1) final = texto(v);
    });
    t.conteudo = limparMtext(partes + final);
    e.g = std::move(t);
    guardar(std::move(e));
  }
};

// ------------------------------------------------------------------ gravação
class Escritor {
 public:
  void par(int codigo, std::string_view valor) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "%3d", codigo);
    s_ += buf;
    s_ += '\n';
    s_ += valor;
    s_ += '\n';
  }
  void par(int codigo, double v) { par(codigo, std::string_view(texto::formatar(v, 10))); }
  void par(int codigo, int v) { par(codigo, std::string_view(std::to_string(v))); }
  std::string& str() { return s_; }

 private:
  std::string s_;
};

std::string paraDxf(const std::string& utf8) {
  // DXF R12 em Windows-1252; quebras de linha não existem em TEXT.
  std::string s = texto::utf8ParaCp1252(utf8);
  for (auto& c : s) if (c == '\n' || c == '\r') c = ' ';
  return s.substr(0, 250);
}

template <class... Ts>
struct Visita : Ts... {
  using Ts::operator()...;
};
template <class... Ts>
Visita(Ts...) -> Visita<Ts...>;

}  // namespace

Relatorio ler(std::string_view conteudo, doc::Documento& d) {
  Relatorio rel;
  d.limpar();
  if (conteudo.substr(0, 22) == "AutoCAD Binary DXF\r\n\x1a") {
    rel.erro = "DXF binário ainda não é suportado. Salve como DXF ASCII.";
    return rel;
  }
  std::vector<Par> pares;
  if (!tokenizar(conteudo, pares, rel.erro)) return rel;
  Leitor l{pares, d, rel};
  while (!l.fim()) {
    if (pares[l.i].codigo == 0 && aparar(pares[l.i].valor) == "SECTION" && l.i + 1 < pares.size() && pares[l.i + 1].codigo == 2) {
      const auto nome = aparar(pares[l.i + 1].valor);
      l.i += 1;
      if (nome == "HEADER") l.header();
      else if (nome == "TABLES") l.tables();
      else if (nome == "BLOCKS") l.blocos();
      else if (nome == "ENTITIES") l.entidades();
      continue;
    }
    if (pares[l.i].codigo == 0 && aparar(pares[l.i].valor) == "EOF") break;
    ++l.i;
  }
  rel.ok = true;
  return rel;
}

Relatorio lerArquivo(const std::string& caminho, doc::Documento& d) {
  std::ifstream f(caminho, std::ios::binary);
  if (!f) {
    Relatorio r;
    r.erro = "Não foi possível abrir o arquivo: " + caminho;
    return r;
  }
  std::ostringstream ss;
  ss << f.rdbuf();
  const std::string conteudo = ss.str();
  return ler(conteudo, d);
}

std::string gravarR12(const doc::Documento& d) {
  Escritor w;
  geo::Caixa ext = d.extensao();
  if (ext.vazia()) { ext.incluir({0, 0}); ext.incluir({1, 1}); }

  w.par(0, "SECTION"); w.par(2, "HEADER");
  w.par(9, "$ACADVER"); w.par(1, "AC1009");
  w.par(9, "$DWGCODEPAGE"); w.par(3, "ANSI_1252");
  w.par(9, "$INSBASE"); w.par(10, 0.0); w.par(20, 0.0); w.par(30, 0.0);
  w.par(9, "$EXTMIN"); w.par(10, ext.min.x); w.par(20, ext.min.y); w.par(30, 0.0);
  w.par(9, "$EXTMAX"); w.par(10, ext.max.x); w.par(20, ext.max.y); w.par(30, 0.0);
  w.par(0, "ENDSEC");

  w.par(0, "SECTION"); w.par(2, "TABLES");
  w.par(0, "TABLE"); w.par(2, "LTYPE"); w.par(70, 1);
  w.par(0, "LTYPE"); w.par(2, "CONTINUOUS"); w.par(70, 0); w.par(3, "Solid line"); w.par(72, 65); w.par(73, 0); w.par(40, 0.0);
  w.par(0, "ENDTAB");
  w.par(0, "TABLE"); w.par(2, "LAYER"); w.par(70, int(d.camadas().size()));
  for (const auto& [nome, c] : d.camadas()) {
    w.par(0, "LAYER"); w.par(2, paraDxf(nome)); w.par(70, c.travada ? 4 : 0);
    w.par(62, c.visivel ? c.cor : -c.cor); w.par(6, "CONTINUOUS");
  }
  w.par(0, "ENDTAB");
  w.par(0, "TABLE"); w.par(2, "STYLE"); w.par(70, 1);
  w.par(0, "STYLE"); w.par(2, "STANDARD"); w.par(70, 0); w.par(40, 0.0); w.par(41, 1.0); w.par(50, 0.0); w.par(71, 0); w.par(42, 2.5);
  w.par(3, "txt"); w.par(4, "");
  w.par(0, "ENDTAB");
  w.par(0, "ENDSEC");

  w.par(0, "SECTION"); w.par(2, "BLOCKS"); w.par(0, "ENDSEC");

  w.par(0, "SECTION"); w.par(2, "ENTITIES");
  for (const auto& e : d.entidades()) {
    auto cabecalho = [&](const char* tipo) {
      w.par(0, tipo);
      w.par(8, paraDxf(e.camada));
      if (e.cor != doc::COR_DA_CAMADA) w.par(62, e.cor);
    };
    std::visit(Visita{
                   [&](const doc::Ponto& p) { cabecalho("POINT"); w.par(10, p.p.x); w.par(20, p.p.y); w.par(30, p.z); },
                   [&](const doc::Linha& l) {
                     cabecalho("LINE");
                     w.par(10, l.a.x); w.par(20, l.a.y); w.par(30, l.za);
                     w.par(11, l.b.x); w.par(21, l.b.y); w.par(31, l.zb);
                   },
                   [&](const doc::Polilinha& pl) {
                     cabecalho("POLYLINE");
                     w.par(66, 1); w.par(10, 0.0); w.par(20, 0.0); w.par(30, pl.elevacao); w.par(70, pl.fechada ? 1 : 0);
                     for (size_t k = 0; k < pl.v.size(); ++k) {
                       w.par(0, "VERTEX"); w.par(8, paraDxf(e.camada));
                       w.par(10, pl.v[k].x); w.par(20, pl.v[k].y); w.par(30, pl.elevacao);
                       if (k < pl.bulge.size() && pl.bulge[k] != 0) w.par(42, pl.bulge[k]);
                     }
                     w.par(0, "SEQEND"); w.par(8, paraDxf(e.camada));
                   },
                   [&](const doc::Circulo& c) { cabecalho("CIRCLE"); w.par(10, c.c.x); w.par(20, c.c.y); w.par(30, 0.0); w.par(40, c.r); },
                   [&](const doc::Arco& a) {
                     cabecalho("ARC");
                     w.par(10, a.c.x); w.par(20, a.c.y); w.par(30, 0.0); w.par(40, a.r);
                     w.par(50, a.anguloInicial); w.par(51, a.anguloFinal);
                   },
                   [&](const doc::Texto& t) {
                     cabecalho("TEXT");
                     w.par(10, t.p.x); w.par(20, t.p.y); w.par(30, 0.0); w.par(40, t.altura);
                     w.par(1, paraDxf(t.conteudo));
                     if (t.rotacao != 0) w.par(50, t.rotacao);
                   },
               },
               e.g);
  }
  w.par(0, "ENDSEC");
  w.par(0, "EOF");
  return std::move(w.str());
}

bool gravarArquivo(const std::string& caminho, const doc::Documento& d, std::string* erro) {
  std::ofstream f(caminho, std::ios::binary);
  if (!f) {
    if (erro) *erro = "Não foi possível gravar em: " + caminho;
    return false;
  }
  const std::string s = gravarR12(d);
  f.write(s.data(), std::streamsize(s.size()));
  if (!f) {
    if (erro) *erro = "Falha ao gravar o arquivo.";
    return false;
  }
  return true;
}

}  // namespace alvs::dxf
