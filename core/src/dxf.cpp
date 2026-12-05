#include "alvs/arquivos/dxf.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

#include "alvs/documento/hachura.hpp"
#include "alvs/documento/operacoes.hpp"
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

/// INSERT: um bloco posto no desenho (ou dentro de outro bloco), com escala, giro e, no MINSERT, linhas e colunas.
struct Insercao {
  std::string bloco, camada = "0";
  int cor = doc::COR_DA_CAMADA;
  geo::Vec2 p;
  double sx = 1, sy = 1, rotacao = 0;
  int colunas = 1, linhas = 1;
  double dColunas = 0, dLinhas = 0;
};

struct Bloco {
  geo::Vec2 base;
  std::vector<doc::Entidade> entidades;
  std::vector<Insercao> insercoes;
};

doc::Afim compor(const doc::Afim& A, const doc::Afim& B) {  // A depois de B
  doc::Afim r;
  r.a = A.a * B.a + A.b * B.c;
  r.b = A.a * B.b + A.b * B.d;
  r.c = A.c * B.a + A.d * B.c;
  r.d = A.c * B.b + A.d * B.d;
  r.tx = A.a * B.tx + A.b * B.ty + A.tx;
  r.ty = A.c * B.tx + A.d * B.ty + A.ty;
  return r;
}

/// Pontos de uma NURBS (de Boor em coordenadas homogêneas), (n − grau) × 64 amostras, até 8000.
/// Requer nos.size() == ctrl.size() + grau + 1; pesos ausentes valem 1.
std::vector<geo::Vec2> avaliarNurbs(size_t p, const std::vector<double>& nos, std::vector<double> pesos, const std::vector<geo::Vec2>& ctrl) {
  std::vector<geo::Vec2> r;
  const size_t n = ctrl.size();
  if (p < 1 || n <= p || nos.size() != n + p + 1) return r;
  if (pesos.size() != n) pesos.assign(n, 1.0);
  const double u0 = nos[p], u1 = nos[n];
  const int amostras = int(std::min<size_t>(8000, std::max<size_t>(64, (n - p) * 64)));
  for (int k = 0; k <= amostras; ++k) {
    const double u = k == amostras ? u1 : u0 + (u1 - u0) * k / amostras;
    // Intervalo do nó: nos[s] <= u < nos[s+1] (no fim, o último intervalo não vazio).
    size_t sIdx = p;
    while (sIdx + 1 < n && nos[sIdx + 1] <= u) ++sIdx;
    std::vector<double> X(p + 1), Y(p + 1), W(p + 1);
    for (size_t j = 0; j <= p; ++j) {
      const size_t i2 = sIdx - p + j;
      W[j] = pesos[i2];
      X[j] = ctrl[i2].x * W[j];
      Y[j] = ctrl[i2].y * W[j];
    }
    for (size_t q = 1; q <= p; ++q)
      for (size_t j = p; j >= q; --j) {
        const size_t i2 = sIdx - p + j;
        const double den = nos[i2 + p + 1 - q] - nos[i2];
        const double alfa = den > 0 ? (u - nos[i2]) / den : 0;
        X[j] = (1 - alfa) * X[j - 1] + alfa * X[j];
        Y[j] = (1 - alfa) * Y[j - 1] + alfa * Y[j];
        W[j] = (1 - alfa) * W[j - 1] + alfa * W[j];
      }
    if (W[p] == 0) continue;
    const geo::Vec2 q{X[p] / W[p], Y[p] / W[p]};
    if (r.empty() || !geo::quase(r.back(), q, 1e-12)) r.push_back(q);
  }
  return r;
}

struct Leitor {
  Leitor(const std::vector<Par>& pares, doc::Documento& doc, Relatorio& r) : p(pares), d(doc), rel(r) {}
  const std::vector<Par>& p;
  doc::Documento& d;
  Relatorio& rel;
  size_t i = 0;

  // Blocos: lidos na seção BLOCKS e explodidos no fim, quando todos (inclusive os aninhados) são conhecidos.
  std::map<std::string, Bloco> blocosLidos;
  std::vector<Insercao> insercoes;      ///< INSERT do desenho
  Bloco* blocoAtual = nullptr;          ///< bloco sendo lido (as entidades vão para ele)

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
    ++i;
    while (!fim() && !(p[i].codigo == 0 && aparar(p[i].valor) == "ENDSEC")) {
      if (!(p[i].codigo == 0 && aparar(p[i].valor) == "BLOCK")) { ++i; continue; }
      std::string nome;
      geo::Vec2 base;
      ++i;
      while (!fim() && p[i].codigo != 0) {
        if (p[i].codigo == 2) nome = texto(aparar(p[i].valor));
        else if (p[i].codigo == 10) base.x = num(p[i].valor);
        else if (p[i].codigo == 20) base.y = num(p[i].valor);
        ++i;
      }
      // *Model_Space e *Paper_Space são os espaços do desenho (vazios num DXF 2000+), não blocos de verdade.
      const std::string chave = texto::maiusculaSemAcento(nome);
      Bloco b;
      b.base = base;
      blocoAtual = &b;
      entidades("ENDBLK");
      blocoAtual = nullptr;
      if (!fim() && aparar(p[i].valor) == "ENDBLK") pularAteZero();
      if (chave.rfind("*MODEL_SPACE", 0) != 0 && chave.rfind("*PAPER_SPACE", 0) != 0) blocosLidos[nome] = std::move(b);
    }
  }

  void insert() {
    Insercao n;
    lerCampos([&](int c, std::string_view v) {
      switch (c) {
        case 2: n.bloco = texto(aparar(v)); break;
        case 8: n.camada = texto(aparar(v)); break;
        case 62: n.cor = inteiro(v); break;
        case 10: n.p.x = num(v); break;
        case 20: n.p.y = num(v); break;
        case 41: n.sx = num(v); break;
        case 42: n.sy = num(v); break;
        case 50: n.rotacao = num(v); break;
        case 70: n.colunas = std::max(1, inteiro(v)); break;
        case 71: n.linhas = std::max(1, inteiro(v)); break;
        case 44: n.dColunas = num(v); break;
        case 45: n.dLinhas = num(v); break;
      }
    });
    if (blocoAtual) blocoAtual->insercoes.push_back(std::move(n));
    else insercoes.push_back(std::move(n));
  }

  /// Põe as entidades do bloco no desenho, transformadas; as da camada "0" ficam na camada do INSERT,
  /// e as de cor DOBLOCO (0) ficam com a cor dele, como no AutoCAD.
  void explodir(const Insercao& n, const doc::Afim& pai, int nivel, size_t& total) {
    const auto it = blocosLidos.find(n.bloco);
    if (it == blocosLidos.end()) { rel.ignorados["INSERT (bloco não definido)"]++; return; }
    if (nivel > 16) { rel.ignorados["INSERT (aninhamento demais)"]++; return; }
    const Bloco& b = it->second;
    const double rot = geo::rad(n.rotacao);
    const double sx = n.sx == 0 ? 1 : n.sx, sy = n.sy == 0 ? 1 : n.sy;
    for (int lin = 0; lin < n.linhas; ++lin) {
      for (int col = 0; col < n.colunas; ++col) {
        doc::Afim esc;
        esc.a = sx;
        esc.d = sy;
        esc.tx = -b.base.x * sx;
        esc.ty = -b.base.y * sy;
        const doc::Afim desloc = doc::Afim::translacao({col * n.dColunas, lin * n.dLinhas});
        const doc::Afim gira = doc::Afim::rotacao({0, 0}, rot);
        const doc::Afim poe = doc::Afim::translacao(n.p);
        const doc::Afim t = compor(pai, compor(poe, compor(gira, compor(desloc, esc))));
        // Escala diferente em x e y deforma círculos e arcos: esses viram polilinhas pelo traçado.
        const bool uniforme = std::abs(t.a * t.b + t.c * t.d) < 1e-9 * (std::abs(t.a) + std::abs(t.b) + std::abs(t.c) + std::abs(t.d)) &&
                              std::abs((t.a * t.a + t.c * t.c) - (t.b * t.b + t.d * t.d)) < 1e-9 * (t.a * t.a + t.b * t.b + t.c * t.c + t.d * t.d);
        for (const doc::Entidade& e : b.entidades) {
          if (++total > 5000000) { rel.ignorados["INSERT (objetos demais)"]++; return; }
          doc::Entidade x = e;
          if (x.camada == "0") x.camada = n.camada;
          if (x.cor == 0) x.cor = n.cor;
          const bool curvo = std::holds_alternative<doc::Circulo>(e.g) || std::holds_alternative<doc::Arco>(e.g) ||
                             (std::holds_alternative<doc::Polilinha>(e.g) &&
                              std::any_of(std::get<doc::Polilinha>(e.g).bulge.begin(), std::get<doc::Polilinha>(e.g).bulge.end(),
                                          [](double v) { return v != 0; }));
          if (!uniforme && curvo) {
            for (const auto& tr : doc::tracado(e.g)) {
              doc::Polilinha pl;
              for (const auto& q : tr) pl.v.push_back(t(q));
              pl.bulge.assign(pl.v.size(), 0.0);
              pl.fechada = std::holds_alternative<doc::Circulo>(e.g);
              if (pl.fechada && pl.v.size() > 1 && geo::quase(pl.v.front(), pl.v.back())) { pl.v.pop_back(); pl.bulge.pop_back(); }
              x.g = std::move(pl);
              d.carregar(x);
              ++rel.lidas;
            }
            continue;
          }
          x.g = doc::transformar(e.g, t);
          d.carregar(std::move(x));
          ++rel.lidas;
        }
        for (const Insercao& filho : b.insercoes) {
          Insercao f = filho;
          if (f.camada == "0") f.camada = n.camada;
          if (f.cor == 0) f.cor = n.cor;
          explodir(f, t, nivel + 1, total);
        }
      }
    }
  }

  void concluirBlocos() {
    size_t total = 0;
    for (const Insercao& n : insercoes) {
      explodir(n, doc::Afim{}, 0, total);
      ++rel.insercoes;
    }
  }

  void comum(int codigo, std::string_view v, doc::Entidade& e) {
    if (codigo == 8) e.camada = texto(aparar(v));
    else if (codigo == 62) e.cor = inteiro(v);
  }

  /// Lê entidades até o marcador `ate` (ENDSEC na seção ENTITIES, ENDBLK dentro de um bloco), sem consumi-lo.
  void entidades(std::string_view ate = "ENDSEC") {
    while (!fim()) {
      if (p[i].codigo != 0) { ++i; continue; }
      const std::string_view tipo = aparar(p[i].valor);
      if (tipo == ate || tipo == "ENDSEC") return;
      if (tipo == "LINE") linha();
      else if (tipo == "POINT") ponto();
      else if (tipo == "CIRCLE") circulo();
      else if (tipo == "ARC") arco();
      else if (tipo == "LWPOLYLINE") lwpolyline();
      else if (tipo == "POLYLINE") polyline();
      else if (tipo == "TEXT") textoSimples();
      else if (tipo == "MTEXT") mtext();
      else if (tipo == "IMAGE") imagem();
      else if (tipo == "INSERT") insert();
      else if (tipo == "ELLIPSE") elipse();
      else if (tipo == "SPLINE") spline();
      else if (tipo == "HATCH") hachura();
      else if (tipo == "ATTRIB") atributo();
      else if (tipo == "ATTDEF" || tipo == "SEQEND") pularAteZero();  // ATTDEF é só o molde do atributo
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
    if (blocoAtual) { blocoAtual->entidades.push_back(std::move(e)); return; }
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

  // IMAGE: posição pelo canto de baixo à esquerda e pelos vetores de um pixel; o arquivo vem do IMAGEDEF (em OBJECTS).
  struct ImagemPendente {
    std::string def;
    doc::ImagemFundo im;
  };
  std::vector<ImagemPendente> imagens;
  std::map<std::string, std::string> arquivosDef;

  void imagem() {
    geo::Vec2 p0, u, v;
    double w = 0, h = 0;
    int flags = 1;
    std::string def;
    lerCampos([&](int c, std::string_view x) {
      switch (c) {
        case 10: p0.x = num(x); break;
        case 20: p0.y = num(x); break;
        case 11: u.x = num(x); break;
        case 21: u.y = num(x); break;
        case 12: v.x = num(x); break;
        case 22: v.y = num(x); break;
        case 13: w = num(x); break;
        case 23: h = num(x); break;
        case 70: flags = inteiro(x); break;
        case 340: def = std::string(aparar(x)); break;
      }
    });
    if (w < 1 || h < 1 || def.empty() || std::abs(geo::vetorial(u, v)) < 1e-30) { rel.ignorados["IMAGE (incompleta)"]++; return; }
    doc::ImagemFundo im;
    im.largura = int(std::lround(w));
    im.altura = int(std::lround(h));
    // terreno(col, lin) = p0 + u·col + v·(altura − lin)
    im.geo.a = u.x;
    im.geo.d = u.y;
    im.geo.b = -v.x;
    im.geo.e = -v.y;
    im.geo.c = p0.x + v.x * im.altura;
    im.geo.f = p0.y + v.y * im.altura;
    im.visivel = (flags & 1) != 0;
    imagens.push_back({def, im});
  }

  void objetos() {
    ++i;
    while (!fim() && !(p[i].codigo == 0 && aparar(p[i].valor) == "ENDSEC")) {
      if (p[i].codigo == 0 && aparar(p[i].valor) == "IMAGEDEF") {
        std::string h, arq;
        ++i;
        while (!fim() && p[i].codigo != 0) {
          if (p[i].codigo == 5) h = std::string(aparar(p[i].valor));
          else if (p[i].codigo == 1) arq = texto(aparar(p[i].valor));
          ++i;
        }
        if (!h.empty()) arquivosDef[h] = arq;
        continue;
      }
      ++i;
    }
  }

  void concluirImagens() {
    for (auto& [def, im] : imagens) {
      const auto it = arquivosDef.find(def);
      if (it == arquivosDef.end() || it->second.empty()) { rel.ignorados["IMAGE (sem arquivo)"]++; continue; }
      im.caminho = it->second;
      d.adicionarImagem(std::move(im));
      ++rel.imagens;
    }
  }

  /// ELLIPSE vira polilinha (o documento ainda não tem elipse): 128 lados na volta inteira, proporcional no arco.
  void elipse() {
    geo::Vec2 c, eixo;
    double razao = 1, t0 = 0, t1 = 2 * geo::PI, nz = 1;
    auto e = lerCampos([&](int k, std::string_view v) {
      switch (k) {
        case 10: c.x = num(v); break;
        case 20: c.y = num(v); break;
        case 11: eixo.x = num(v); break;
        case 21: eixo.y = num(v); break;
        case 40: razao = num(v); break;
        case 41: t0 = num(v); break;
        case 42: t1 = num(v); break;
        case 230: nz = num(v); break;
      }
    });
    const double a = geo::norma(eixo);
    if (a < 1e-12 || !(razao > 0)) { rel.ignorados["ELLIPSE (degenerada)"]++; return; }
    // Centro e eixo vêm no sistema do mundo; a extrusão (0,0,-1) só inverte o sentido do eixo menor.
    const geo::Vec2 u = eixo, w = geo::perpendicular(eixo) * (razao * (nz < 0 ? -1.0 : 1.0));
    double varre = t1 - t0;
    while (varre <= 1e-12) varre += 2 * geo::PI;
    const bool inteira = std::abs(varre - 2 * geo::PI) < 1e-9;
    const int n = std::max(8, int(std::ceil(128 * varre / (2 * geo::PI))));
    doc::Polilinha pl;
    for (int k = 0; k <= (inteira ? n - 1 : n); ++k) {
      const double t = t0 + varre * k / n;
      pl.v.push_back(c + u * std::cos(t) + w * std::sin(t));
    }
    pl.bulge.assign(pl.v.size(), 0.0);
    pl.fechada = inteira;
    e.g = std::move(pl);
    guardar(std::move(e));
  }

  /// HATCH: os contornos (polilinha, ou arestas de linha, arco, elipse e spline) e as famílias de linhas do padrão
  /// (ângulo e afastamento de cada linha de definição) viram linhas soltas recortadas pelos contornos, com ilhas.
  /// Traços e pontos do padrão saem contínuos. Hachura sólida vira o contorno (polilinhas fechadas).
  void hachura() {
    std::vector<std::pair<int, std::string_view>> c;
    auto base = lerCampos([&](int k, std::string_view v) { c.emplace_back(k, v); });
    size_t j = 0;
    auto proximo = [&](int k) {  // avança até o próximo código k; devolve o valor
      while (j < c.size() && c[j].first != k) ++j;
      return j < c.size() ? c[j++].second : std::string_view{};
    };
    auto le = [&](int k) { return num(proximo(k)); };
    bool solida = false;
    std::vector<doc::Geometria> contornos;
    // Cabeçalho até o número de contornos (91).
    for (; j < c.size() && c[j].first != 91; ++j)
      if (c[j].first == 70) solida = inteiro(c[j].second) == 1;
    const int nContornos = j < c.size() ? inteiro(c[j++].second) : 0;
    auto anguloArco = [](double graus) { return graus * geo::PI / 180; };
    for (int b = 0; b < nContornos && j < c.size(); ++b) {
      const int tipoCaminho = inteiro(proximo(92));
      doc::Polilinha pl;
      pl.fechada = true;
      if (tipoCaminho & 2) {  // polilinha
        const bool comBulge = inteiro(proximo(72)) != 0;
        proximo(73);
        const int nv = inteiro(proximo(93));
        for (int k = 0; k < nv && j < c.size(); ++k) {
          const double x = le(10), y = le(20);
          pl.v.push_back({x, y});
          pl.bulge.push_back(comBulge && j < c.size() && c[j].first == 42 ? num(c[j++].second) : 0.0);
        }
      } else {
        const int na = inteiro(proximo(93));
        for (int a = 0; a < na && j < c.size(); ++a) {
          const int tipoAresta = inteiro(proximo(72));
          if (tipoAresta == 1) {  // linha
            const double x0 = le(10), y0 = le(20);
            le(11);
            le(21);
            pl.v.push_back({x0, y0});
            pl.bulge.push_back(0);
          } else if (tipoAresta == 2) {  // arco: ângulos em graus; no sentido horário (73 = 0) vêm espelhados
            const geo::Vec2 cc{le(10), le(20)};
            const double r = le(40), a0 = le(50), a1 = le(51);
            const bool anti = inteiro(proximo(73)) != 0;
            double varre = std::fmod(a1 - a0, 360.0);
            if (varre <= 1e-9) varre += 360;
            const double ini = anti ? a0 : -a0;
            const double sinal = anti ? 1 : -1;
            // Arco inteiro (círculo) vai em duas metades, porque um bulge só cobre menos de uma volta.
            const int partes = varre > 359.999 ? 2 : 1;
            for (int q = 0; q < partes; ++q) {
              const double t = anguloArco(ini + sinal * varre * q / partes);
              pl.v.push_back(cc + geo::Vec2{std::cos(t), std::sin(t)} * r);
              pl.bulge.push_back(sinal * std::tan(anguloArco(varre / partes) / 4));
            }
          } else if (tipoAresta == 3) {  // elipse: parâmetros em graus
            const geo::Vec2 cc{le(10), le(20)}, eixo{le(11), le(21)};
            const double razao = le(40), t0 = le(50), t1 = le(51);
            const bool anti = inteiro(proximo(73)) != 0;
            double varre = std::fmod(t1 - t0, 360.0);
            if (varre <= 1e-9) varre += 360;
            const geo::Vec2 w = geo::perpendicular(eixo) * razao;
            const int n = std::max(4, int(std::ceil(128 * varre / 360)));
            for (int k = 0; k < n; ++k) {
              const double t = anguloArco(anti ? t0 + varre * k / n : -(t0 + varre * k / n));
              pl.v.push_back(cc + eixo * std::cos(t) + w * std::sin(t));
              pl.bulge.push_back(0);
            }
          } else if (tipoAresta == 4) {  // spline
            const size_t grau = size_t(std::max(1, inteiro(proximo(94))));
            proximo(73);
            proximo(74);
            const int nNos = inteiro(proximo(95)), nCtrl = inteiro(proximo(96));
            std::vector<double> nos, pesos;
            std::vector<geo::Vec2> ctrl;
            for (int k = 0; k < nNos; ++k) nos.push_back(le(40));
            for (int k = 0; k < nCtrl && j < c.size(); ++k) {
              const double x = le(10), y = le(20);
              ctrl.push_back({x, y});
              if (j < c.size() && c[j].first == 42) pesos.push_back(num(c[j++].second));
            }
            auto pts = avaliarNurbs(grau, nos, pesos, ctrl);
            if (!pts.empty()) pts.pop_back();  // o fim é o começo da próxima aresta
            for (const auto& q : pts) { pl.v.push_back(q); pl.bulge.push_back(0); }
          } else {
            break;
          }
        }
      }
      if (pl.v.size() >= 2) contornos.push_back(std::move(pl));
    }
    if (contornos.empty()) { rel.ignorados["HATCH (sem contorno)"]++; return; }
    // Padrão: ângulo (52) e escala (41) e as linhas de definição (53 ângulo, 45/46 afastamento).
    std::vector<doc::EstiloHachura> familias;
    if (!solida) {
      for (; j < c.size(); ++j) {
        if (c[j].first != 53) continue;
        doc::EstiloHachura e;
        e.angulo = num(c[j].second);
        double dx = 0, dy = 0;
        for (size_t k = j + 1; k < c.size() && c[k].first != 53; ++k) {
          if (c[k].first == 45) dx = num(c[k].second);
          else if (c[k].first == 46) dy = num(c[k].second);
        }
        // O afastamento vem no sistema do desenho; a distância entre as linhas é a componente perpendicular.
        const double t = anguloArco(e.angulo);
        e.espacamento = std::abs(-dx * std::sin(t) + dy * std::cos(t));
        if (e.espacamento > 1e-9) familias.push_back(e);
      }
    }
    std::vector<doc::Linha> linhas;
    for (const auto& f : familias) {
      auto ls = doc::hachurar(contornos, f, 200000);
      if (ls.empty() && !contornos.empty()) { linhas.clear(); familias.clear(); break; }  // densa demais: fica o contorno
      linhas.insert(linhas.end(), ls.begin(), ls.end());
    }
    if (linhas.empty()) {
      for (auto& g : contornos) {
        doc::Entidade e = base;
        e.g = std::move(g);
        guardar(std::move(e));
      }
      if (!solida) rel.ignorados["HATCH (padrão denso ou sem definição: só o contorno)"]++;
    } else {
      for (const auto& l : linhas) {
        doc::Entidade e = base;
        e.g = l;
        guardar(std::move(e));
      }
    }
    ++rel.hachuras;
  }

  /// SPLINE vira polilinha: NURBS avaliada pelos pontos de controle, nós e pesos (de Boor);
  /// sem pontos de controle, liga os pontos de ajuste.
  void spline() {
    int grau = 3, flags = 0;
    std::vector<double> nos, pesos;
    std::vector<geo::Vec2> ctrl, ajuste;
    auto e = lerCampos([&](int k, std::string_view v) {
      switch (k) {
        case 70: flags = inteiro(v); break;
        case 71: grau = inteiro(v); break;
        case 40: nos.push_back(num(v)); break;
        case 41: pesos.push_back(num(v)); break;
        case 10: ctrl.push_back({num(v), 0}); break;
        case 20: if (!ctrl.empty()) ctrl.back().y = num(v); break;
        case 11: ajuste.push_back({num(v), 0}); break;
        case 21: if (!ajuste.empty()) ajuste.back().y = num(v); break;
      }
    });
    doc::Polilinha pl;
    const size_t n = ctrl.size();
    if (grau >= 1 && n > size_t(grau) && nos.size() == n + size_t(grau) + 1) {
      pl.v = avaliarNurbs(size_t(grau), nos, pesos, ctrl);
    } else if (ajuste.size() >= 2) {
      // Só pontos de ajuste: curva de Catmull-Rom centrípeta passando por eles (aproxima a interpolação do CAD).
      const size_t m = ajuste.size();
      auto P = [&](long k) { return ajuste[size_t(std::clamp<long>(k, 0, long(m) - 1))]; };
      pl.v.push_back(ajuste[0]);
      for (size_t k = 0; k + 1 < m; ++k) {
        const geo::Vec2 p0 = P(long(k) - 1), p1 = P(long(k)), p2 = P(long(k) + 1), p3 = P(long(k) + 2);
        auto passo = [](geo::Vec2 a, geo::Vec2 b) { return std::max(1e-12, std::sqrt(geo::distancia(a, b))); };
        const double t0 = 0, t1 = t0 + passo(p0, p1), t2 = t1 + passo(p1, p2), t3 = t2 + passo(p2, p3);
        for (int j = 1; j <= 16; ++j) {
          const double t = t1 + (t2 - t1) * j / 16.0;
          const geo::Vec2 a1 = p0 * ((t1 - t) / (t1 - t0)) + p1 * ((t - t0) / (t1 - t0));
          const geo::Vec2 a2 = p1 * ((t2 - t) / (t2 - t1)) + p2 * ((t - t1) / (t2 - t1));
          const geo::Vec2 a3 = p2 * ((t3 - t) / (t3 - t2)) + p3 * ((t - t2) / (t3 - t2));
          const geo::Vec2 b1 = a1 * ((t2 - t) / (t2 - t0)) + a2 * ((t - t0) / (t2 - t0));
          const geo::Vec2 b2 = a2 * ((t3 - t) / (t3 - t1)) + a3 * ((t - t1) / (t3 - t1));
          pl.v.push_back(b1 * ((t2 - t) / (t2 - t1)) + b2 * ((t - t1) / (t2 - t1)));
        }
      }
    } else {
      rel.ignorados["SPLINE (sem pontos)"]++;
      return;
    }
    if ((flags & 1) && pl.v.size() > 2 && geo::quase(pl.v.front(), pl.v.back(), 1e-9)) {
      pl.v.pop_back();
      pl.fechada = true;
    }
    pl.bulge.assign(pl.v.size(), 0.0);
    e.g = std::move(pl);
    guardar(std::move(e));
  }

  /// ATTRIB: o valor de um atributo de bloco, já na posição final; os invisíveis (70 & 1) ficam de fora.
  void atributo() {
    doc::Texto t;
    int flags = 0;
    auto e = lerCampos([&](int c, std::string_view v) {
      if (c == 10) t.p.x = num(v);
      else if (c == 20) t.p.y = num(v);
      else if (c == 40) t.altura = num(v);
      else if (c == 50) t.rotacao = num(v);
      else if (c == 1) t.conteudo = texto(v);
      else if (c == 70) flags = inteiro(v);
    });
    if ((flags & 1) || t.conteudo.empty()) return;
    e.g = std::move(t);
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
  Leitor l(pares, d, rel);
  while (!l.fim()) {
    if (pares[l.i].codigo == 0 && aparar(pares[l.i].valor) == "SECTION" && l.i + 1 < pares.size() && pares[l.i + 1].codigo == 2) {
      const auto nome = aparar(pares[l.i + 1].valor);
      l.i += 1;
      if (nome == "HEADER") l.header();
      else if (nome == "TABLES") l.tables();
      else if (nome == "BLOCKS") l.blocos();
      else if (nome == "ENTITIES") { ++l.i; l.entidades(); }
      else if (nome == "OBJECTS") l.objetos();
      continue;
    }
    if (pares[l.i].codigo == 0 && aparar(pares[l.i].valor) == "EOF") break;
    ++l.i;
  }
  l.concluirBlocos();
  l.concluirImagens();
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
  auto r = ler(conteudo, d);
  // Caminhos de imagem relativos são relativos à pasta do DXF (como no AutoCAD).
  if (r.ok && !d.imagens().empty()) {
    namespace fs = std::filesystem;
    std::vector<doc::ImagemFundo> ims = d.imagens();
    while (!d.imagens().empty()) d.removerImagem(0);
    for (auto& im : ims) {
      fs::path pth = fs::path(im.caminho);
      if (pth.is_relative()) im.caminho = (fs::path(caminho).parent_path() / pth).lexically_normal().string();
      d.adicionarImagem(std::move(im));
    }
  }
  return r;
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

namespace {

/// Handles em hexadecimal, como o DXF pede.
std::string hx(unsigned h) {
  char b[16];
  std::snprintf(b, sizeof b, "%X", h);
  return b;
}

// Handles fixos da estrutura do arquivo; os objetos do desenho começam em H_LIVRE.
enum : unsigned {
  H_T_VPORT = 1, H_T_LTYPE, H_T_LAYER, H_T_STYLE, H_T_VIEW, H_T_UCS, H_T_APPID, H_T_DIMSTYLE, H_T_BLOCKREC,
  H_DIC_RAIZ, H_DIC_GRUPOS, H_DIC_LAYOUTS, H_BR_MODELO, H_BR_PAPEL, H_BL_MODELO, H_FB_MODELO, H_BL_PAPEL, H_FB_PAPEL,
  H_LAYOUT_MODELO, H_LAYOUT_PAPEL, H_VPORT_ATIVO, H_LT_BYBLOCK, H_LT_BYLAYER, H_LT_CONTINUOUS, H_STYLE_PADRAO, H_APPID_ACAD,
  H_DIMSTYLE_PADRAO, H_VARS_IMAGEM, H_DIC_IMAGENS, H_DIC_PLOTSTYLE, H_PLOTSTYLE_NORMAL, H_DIC_MLINE, H_MLINE_PADRAO,
  H_LIVRE = 0x100
};

void layout(Escritor& w, unsigned h, const char* nome, int ordem, unsigned blocoRec, bool modelo) {
  w.par(0, "LAYOUT"); w.par(5, hx(h)); w.par(330, hx(H_DIC_LAYOUTS));
  w.par(100, "AcDbPlotSettings");
  w.par(1, ""); w.par(4, "A3"); w.par(6, "");
  w.par(40, 7.5); w.par(41, 20.0); w.par(42, 7.5); w.par(43, 20.0); w.par(44, 420.0); w.par(45, 297.0);
  w.par(46, 0.0); w.par(47, 0.0); w.par(48, 0.0); w.par(49, 0.0); w.par(140, 0.0); w.par(141, 0.0); w.par(142, 1.0); w.par(143, 1.0);
  w.par(70, modelo ? 1024 : 0); w.par(72, 1); w.par(73, 0); w.par(74, 5); w.par(7, ""); w.par(75, 16); w.par(76, 0); w.par(77, 2); w.par(78, 300);
  w.par(147, 1.0); w.par(148, 0.0); w.par(149, 0.0);
  w.par(100, "AcDbLayout");
  w.par(1, nome); w.par(70, 1); w.par(71, ordem);
  w.par(10, 0.0); w.par(20, 0.0); w.par(11, 420.0); w.par(21, 297.0);
  w.par(12, 0.0); w.par(22, 0.0); w.par(32, 0.0);
  w.par(14, 1e20); w.par(24, 1e20); w.par(34, 1e20); w.par(15, -1e20); w.par(25, -1e20); w.par(35, -1e20);
  w.par(146, 0.0); w.par(13, 0.0); w.par(23, 0.0); w.par(33, 0.0);
  w.par(16, 1.0); w.par(26, 0.0); w.par(36, 0.0); w.par(17, 0.0); w.par(27, 1.0); w.par(37, 0.0);
  w.par(76, 1); w.par(330, hx(blocoRec));
}

void tabela(Escritor& w, const char* nome, unsigned h, int n) {
  w.par(0, "TABLE"); w.par(2, nome); w.par(5, hx(h)); w.par(330, "0"); w.par(100, "AcDbSymbolTable"); w.par(70, n);
}
void registro(Escritor& w, const char* tipo, unsigned h, unsigned dono, const char* subclasse) {
  w.par(0, tipo); w.par(5, hx(h)); w.par(330, hx(dono)); w.par(100, "AcDbSymbolTableRecord"); w.par(100, subclasse);
}

std::string caminhoImagem(const std::string& caminho, const std::string& pasta) {
  namespace fs = std::filesystem;
  if (pasta.empty()) return caminho;
  std::error_code ec;
  const fs::path rel = fs::relative(fs::path(caminho), fs::path(pasta), ec);
  if (ec || rel.empty()) return caminho;
  const std::string r = rel.generic_string();
  if (r.rfind("..", 0) == 0) return caminho;  // fora da pasta do DXF: fica o caminho completo
  return r;
}

}  // namespace

std::string gravar2000(const doc::Documento& d, const std::string& pasta) {
  unsigned prox = H_LIVRE;
  auto novo = [&] { return prox++; };

  // Corpo primeiro (TABLES em diante): o $HANDSEED do cabeçalho precisa do maior handle usado.
  Escritor w;
  w.par(0, "SECTION"); w.par(2, "CLASSES");
  auto classe = [&](const char* dxf, const char* cpp, int proxy, int ent) {
    w.par(0, "CLASS"); w.par(1, dxf); w.par(2, cpp); w.par(3, "ISM"); w.par(90, proxy); w.par(280, 0); w.par(281, ent);
  };
  if (!d.imagens().empty()) {
    classe("RASTERVARIABLES", "AcDbRasterVariables", 0, 0);
    classe("IMAGE", "AcDbRasterImage", 2175, 1);
    classe("IMAGEDEF", "AcDbRasterImageDef", 0, 0);
    classe("IMAGEDEF_REACTOR", "AcDbRasterImageDefReactor", 1, 0);
  }
  w.par(0, "ENDSEC");

  w.par(0, "SECTION"); w.par(2, "TABLES");
  tabela(w, "VPORT", H_T_VPORT, 1);
  {
    geo::Caixa ext = d.extensao();
    if (ext.vazia()) { ext.incluir({0, 0}); ext.incluir({1, 1}); }
    const geo::Vec2 c = (ext.min + ext.max) * 0.5;
    const double alt = std::max(ext.max.y - ext.min.y, (ext.max.x - ext.min.x) / 1.5) * 1.1;
    registro(w, "VPORT", H_VPORT_ATIVO, H_T_VPORT, "AcDbViewportTableRecord");
    w.par(2, "*Active"); w.par(70, 0);
    w.par(10, 0.0); w.par(20, 0.0); w.par(11, 1.0); w.par(21, 1.0); w.par(12, c.x); w.par(22, c.y);
    w.par(13, 0.0); w.par(23, 0.0); w.par(14, 0.5); w.par(24, 0.5); w.par(15, 0.5); w.par(25, 0.5);
    w.par(16, 0.0); w.par(26, 0.0); w.par(36, 1.0); w.par(17, 0.0); w.par(27, 0.0); w.par(37, 0.0);
    w.par(40, alt > 0 ? alt : 1.0); w.par(41, 1.5); w.par(42, 50.0); w.par(43, 0.0); w.par(44, 0.0); w.par(50, 0.0); w.par(51, 0.0);
    w.par(71, 0); w.par(72, 1000); w.par(73, 1); w.par(74, 3); w.par(75, 0); w.par(76, 0); w.par(77, 0); w.par(78, 0);
    w.par(281, 0); w.par(65, 1); w.par(146, 0.0);
  }
  w.par(0, "ENDTAB");

  tabela(w, "LTYPE", H_T_LTYPE, 3);
  for (auto [h, nome, desc] : {std::tuple{H_LT_BYBLOCK, "ByBlock", ""}, std::tuple{H_LT_BYLAYER, "ByLayer", ""},
                               std::tuple{H_LT_CONTINUOUS, "Continuous", "Solid line"}}) {
    registro(w, "LTYPE", h, H_T_LTYPE, "AcDbLinetypeTableRecord");
    w.par(2, nome); w.par(70, 0); w.par(3, desc); w.par(72, 65); w.par(73, 0); w.par(40, 0.0);
  }
  w.par(0, "ENDTAB");

  // Camadas: a "0" sempre existe no DXF.
  std::vector<std::pair<std::string, doc::Camada>> camadas(d.camadas().begin(), d.camadas().end());
  if (!d.camada("0")) camadas.insert(camadas.begin(), {"0", doc::Camada{}});
  tabela(w, "LAYER", H_T_LAYER, int(camadas.size()));
  for (const auto& [nome, c] : camadas) {
    registro(w, "LAYER", novo(), H_T_LAYER, "AcDbLayerTableRecord");
    w.par(2, paraDxf(nome)); w.par(70, c.travada ? 4 : 0);
    w.par(62, c.visivel ? c.cor : -c.cor); w.par(6, "Continuous"); w.par(370, -3); w.par(390, hx(H_PLOTSTYLE_NORMAL));
  }
  w.par(0, "ENDTAB");

  tabela(w, "STYLE", H_T_STYLE, 1);
  registro(w, "STYLE", H_STYLE_PADRAO, H_T_STYLE, "AcDbTextStyleTableRecord");
  w.par(2, "Standard"); w.par(70, 0); w.par(40, 0.0); w.par(41, 1.0); w.par(50, 0.0); w.par(71, 0); w.par(42, 2.5);
  w.par(3, "txt"); w.par(4, "");
  w.par(0, "ENDTAB");
  tabela(w, "VIEW", H_T_VIEW, 0); w.par(0, "ENDTAB");
  tabela(w, "UCS", H_T_UCS, 0); w.par(0, "ENDTAB");
  tabela(w, "APPID", H_T_APPID, 1);
  registro(w, "APPID", H_APPID_ACAD, H_T_APPID, "AcDbRegAppTableRecord");
  w.par(2, "ACAD"); w.par(70, 0);
  w.par(0, "ENDTAB");

  tabela(w, "DIMSTYLE", H_T_DIMSTYLE, 1);
  w.par(100, "AcDbDimStyleTable");
  w.par(0, "DIMSTYLE"); w.par(105, hx(H_DIMSTYLE_PADRAO)); w.par(330, hx(H_T_DIMSTYLE));
  w.par(100, "AcDbSymbolTableRecord"); w.par(100, "AcDbDimStyleTableRecord");
  w.par(2, "Standard"); w.par(70, 0);
  w.par(40, 1.0); w.par(41, 2.5); w.par(42, 0.625); w.par(43, 3.75); w.par(44, 1.25); w.par(140, 2.5); w.par(141, 2.5); w.par(147, 0.625);
  w.par(77, 1); w.par(78, 8); w.par(271, 2); w.par(272, 2); w.par(340, hx(H_STYLE_PADRAO));
  w.par(0, "ENDTAB");

  tabela(w, "BLOCK_RECORD", H_T_BLOCKREC, 2);
  registro(w, "BLOCK_RECORD", H_BR_MODELO, H_T_BLOCKREC, "AcDbBlockTableRecord");
  w.par(2, "*Model_Space"); w.par(340, hx(H_LAYOUT_MODELO));
  registro(w, "BLOCK_RECORD", H_BR_PAPEL, H_T_BLOCKREC, "AcDbBlockTableRecord");
  w.par(2, "*Paper_Space"); w.par(340, hx(H_LAYOUT_PAPEL));
  w.par(0, "ENDTAB");
  w.par(0, "ENDSEC");

  w.par(0, "SECTION"); w.par(2, "BLOCKS");
  for (auto [hb, hf, dono, nome] : {std::tuple{H_BL_MODELO, H_FB_MODELO, H_BR_MODELO, "*Model_Space"},
                                    std::tuple{H_BL_PAPEL, H_FB_PAPEL, H_BR_PAPEL, "*Paper_Space"}}) {
    w.par(0, "BLOCK"); w.par(5, hx(hb)); w.par(330, hx(dono)); w.par(100, "AcDbEntity"); w.par(8, "0");
    w.par(100, "AcDbBlockBegin"); w.par(2, nome); w.par(70, 0); w.par(10, 0.0); w.par(20, 0.0); w.par(30, 0.0); w.par(3, nome); w.par(1, "");
    w.par(0, "ENDBLK"); w.par(5, hx(hf)); w.par(330, hx(dono)); w.par(100, "AcDbEntity"); w.par(8, "0"); w.par(100, "AcDbBlockEnd");
  }
  w.par(0, "ENDSEC");

  // Imagens: cada uma tem IMAGE (entidade), IMAGEDEF (no dicionário de imagens) e o reator que liga as duas.
  struct Img { unsigned ent, def, reator; std::string nome; };
  std::vector<Img> imgs;
  for (size_t i = 0; i < d.imagens().size(); ++i) {
    Img m{novo(), novo(), novo(), {}};
    namespace fs = std::filesystem;
    std::string base = fs::path(d.imagens()[i].caminho).stem().string();
    if (base.empty()) base = "imagem";
    m.nome = base + (i ? "_" + std::to_string(i + 1) : "");
    imgs.push_back(m);
  }

  w.par(0, "SECTION"); w.par(2, "ENTITIES");
  for (size_t i = 0; i < d.imagens().size(); ++i) {
    const auto& im = d.imagens()[i];
    const auto& g = im.geo;
    // Ponto de inserção: canto de baixo à esquerda (coluna 0, linha = altura); U = um pixel ao longo das colunas,
    // V = um pixel para cima (contra o sentido das linhas).
    const geo::Vec2 p0 = g.terreno(0, im.altura);
    w.par(0, "IMAGE"); w.par(5, hx(imgs[i].ent)); w.par(330, hx(H_BR_MODELO)); w.par(100, "AcDbEntity"); w.par(8, "0");
    w.par(100, "AcDbRasterImage"); w.par(90, 0);
    w.par(10, p0.x); w.par(20, p0.y); w.par(30, 0.0);
    w.par(11, g.a); w.par(21, g.d); w.par(31, 0.0);
    w.par(12, -g.b); w.par(22, -g.e); w.par(32, 0.0);
    w.par(13, double(im.largura)); w.par(23, double(im.altura));
    w.par(340, hx(imgs[i].def)); w.par(70, im.visivel ? 3 : 2); w.par(280, 0); w.par(281, 50); w.par(282, 50); w.par(283, 0);
    w.par(360, hx(imgs[i].reator)); w.par(71, 1); w.par(91, 2);
    w.par(14, -0.5); w.par(24, -0.5); w.par(14, im.largura - 0.5); w.par(24, im.altura - 0.5);
  }
  for (const auto& e : d.entidades()) {
    auto cabecalho = [&](const char* tipo, const char* subclasse) {
      w.par(0, tipo); w.par(5, hx(novo())); w.par(330, hx(H_BR_MODELO));
      w.par(100, "AcDbEntity"); w.par(8, paraDxf(e.camada));
      if (e.cor != doc::COR_DA_CAMADA) w.par(62, e.cor);
      w.par(100, subclasse);
    };
    std::visit(Visita{
                   [&](const doc::Ponto& p) { cabecalho("POINT", "AcDbPoint"); w.par(10, p.p.x); w.par(20, p.p.y); w.par(30, p.z); },
                   [&](const doc::Linha& l) {
                     cabecalho("LINE", "AcDbLine");
                     w.par(10, l.a.x); w.par(20, l.a.y); w.par(30, l.za);
                     w.par(11, l.b.x); w.par(21, l.b.y); w.par(31, l.zb);
                   },
                   [&](const doc::Polilinha& pl) {
                     cabecalho("LWPOLYLINE", "AcDbPolyline");
                     w.par(90, int(pl.v.size())); w.par(70, pl.fechada ? 1 : 0);
                     if (pl.elevacao != 0) w.par(38, pl.elevacao);
                     for (size_t k = 0; k < pl.v.size(); ++k) {
                       w.par(10, pl.v[k].x); w.par(20, pl.v[k].y);
                       if (k < pl.bulge.size() && pl.bulge[k] != 0) w.par(42, pl.bulge[k]);
                     }
                   },
                   [&](const doc::Circulo& c) { cabecalho("CIRCLE", "AcDbCircle"); w.par(10, c.c.x); w.par(20, c.c.y); w.par(30, 0.0); w.par(40, c.r); },
                   [&](const doc::Arco& a) {
                     cabecalho("ARC", "AcDbCircle");
                     w.par(10, a.c.x); w.par(20, a.c.y); w.par(30, 0.0); w.par(40, a.r);
                     w.par(100, "AcDbArc"); w.par(50, a.anguloInicial); w.par(51, a.anguloFinal);
                   },
                   [&](const doc::Texto& t) {
                     cabecalho("TEXT", "AcDbText");
                     w.par(10, t.p.x); w.par(20, t.p.y); w.par(30, 0.0); w.par(40, t.altura);
                     w.par(1, paraDxf(t.conteudo));
                     if (t.rotacao != 0) w.par(50, t.rotacao);
                     w.par(100, "AcDbText");
                   },
               },
               e.g);
  }
  w.par(0, "ENDSEC");

  w.par(0, "SECTION"); w.par(2, "OBJECTS");
  auto dicionario = [&](unsigned h, unsigned dono, const std::vector<std::pair<std::string, unsigned>>& itens) {
    w.par(0, "DICTIONARY"); w.par(5, hx(h)); w.par(330, dono ? hx(dono) : "0"); w.par(100, "AcDbDictionary"); w.par(281, 1);
    for (const auto& [nome, alvo] : itens) { w.par(3, nome); w.par(350, hx(alvo)); }
  };
  std::vector<std::pair<std::string, unsigned>> raiz = {{"ACAD_GROUP", H_DIC_GRUPOS},
                                                        {"ACAD_LAYOUT", H_DIC_LAYOUTS},
                                                        {"ACAD_MLINESTYLE", H_DIC_MLINE},
                                                        {"ACAD_PLOTSTYLENAME", H_DIC_PLOTSTYLE}};
  if (!imgs.empty()) {
    raiz.push_back({"ACAD_IMAGE_DICT", H_DIC_IMAGENS});
    raiz.push_back({"ACAD_IMAGE_VARS", H_VARS_IMAGEM});
  }
  dicionario(H_DIC_RAIZ, 0, raiz);
  dicionario(H_DIC_GRUPOS, H_DIC_RAIZ, {});
  dicionario(H_DIC_LAYOUTS, H_DIC_RAIZ, {{"Model", H_LAYOUT_MODELO}, {"Layout1", H_LAYOUT_PAPEL}});
  dicionario(H_DIC_MLINE, H_DIC_RAIZ, {{"Standard", H_MLINE_PADRAO}});
  w.par(0, "ACDBDICTIONARYWDFLT"); w.par(5, hx(H_DIC_PLOTSTYLE)); w.par(330, hx(H_DIC_RAIZ)); w.par(100, "AcDbDictionary"); w.par(281, 1);
  w.par(3, "Normal"); w.par(350, hx(H_PLOTSTYLE_NORMAL)); w.par(100, "AcDbDictionaryWithDefault"); w.par(340, hx(H_PLOTSTYLE_NORMAL));
  w.par(0, "ACDBPLACEHOLDER"); w.par(5, hx(H_PLOTSTYLE_NORMAL)); w.par(330, hx(H_DIC_PLOTSTYLE));
  w.par(0, "MLINESTYLE"); w.par(5, hx(H_MLINE_PADRAO)); w.par(330, hx(H_DIC_MLINE)); w.par(100, "AcDbMlineStyle");
  w.par(2, "Standard"); w.par(70, 0); w.par(3, ""); w.par(62, 256); w.par(51, 90.0); w.par(52, 90.0); w.par(71, 2);
  w.par(49, 0.5); w.par(62, 256); w.par(6, "BYLAYER"); w.par(49, -0.5); w.par(62, 256); w.par(6, "BYLAYER");
  layout(w, H_LAYOUT_MODELO, "Model", 0, H_BR_MODELO, true);
  layout(w, H_LAYOUT_PAPEL, "Layout1", 1, H_BR_PAPEL, false);
  if (!imgs.empty()) {
    w.par(0, "RASTERVARIABLES"); w.par(5, hx(H_VARS_IMAGEM));
    w.par(102, "{ACAD_REACTORS"); w.par(330, hx(H_DIC_RAIZ)); w.par(102, "}");
    w.par(330, hx(H_DIC_RAIZ)); w.par(100, "AcDbRasterVariables"); w.par(90, 0); w.par(70, 0); w.par(71, 1); w.par(72, 0);
    std::vector<std::pair<std::string, unsigned>> defs;
    for (const auto& m : imgs) defs.push_back({paraDxf(m.nome), m.def});
    dicionario(H_DIC_IMAGENS, H_DIC_RAIZ, defs);
    for (size_t i = 0; i < imgs.size(); ++i) {
      const auto& im = d.imagens()[i];
      w.par(0, "IMAGEDEF"); w.par(5, hx(imgs[i].def));
      w.par(102, "{ACAD_REACTORS"); w.par(330, hx(H_DIC_IMAGENS)); w.par(330, hx(imgs[i].reator)); w.par(102, "}");
      w.par(330, hx(H_DIC_IMAGENS)); w.par(100, "AcDbRasterImageDef"); w.par(90, 0);
      w.par(1, paraDxf(caminhoImagem(im.caminho, pasta)));
      w.par(10, double(im.largura)); w.par(20, double(im.altura)); w.par(11, 1.0); w.par(21, 1.0); w.par(280, 1); w.par(281, 0);
      w.par(0, "IMAGEDEF_REACTOR"); w.par(5, hx(imgs[i].reator)); w.par(330, hx(imgs[i].ent));
      w.par(100, "AcDbRasterImageDefReactor"); w.par(90, 2); w.par(330, hx(imgs[i].ent));
    }
  }
  w.par(0, "ENDSEC");
  w.par(0, "EOF");

  // Cabeçalho, agora que o maior handle é conhecido.
  Escritor h;
  geo::Caixa ext = d.extensao();
  for (const auto& im : d.imagens()) ext.incluir(im.extensao());
  if (ext.vazia()) { ext.incluir({0, 0}); ext.incluir({1, 1}); }
  h.par(0, "SECTION"); h.par(2, "HEADER");
  h.par(9, "$ACADVER"); h.par(1, "AC1015");
  h.par(9, "$DWGCODEPAGE"); h.par(3, "ANSI_1252");
  h.par(9, "$INSBASE"); h.par(10, 0.0); h.par(20, 0.0); h.par(30, 0.0);
  h.par(9, "$EXTMIN"); h.par(10, ext.min.x); h.par(20, ext.min.y); h.par(30, 0.0);
  h.par(9, "$EXTMAX"); h.par(10, ext.max.x); h.par(20, ext.max.y); h.par(30, 0.0);
  h.par(9, "$LIMMIN"); h.par(10, 0.0); h.par(20, 0.0);
  h.par(9, "$LIMMAX"); h.par(10, 420.0); h.par(20, 297.0);
  h.par(9, "$CLAYER"); h.par(8, "0");
  h.par(9, "$TEXTSTYLE"); h.par(7, "Standard");
  h.par(9, "$CELTYPE"); h.par(6, "ByLayer");
  h.par(9, "$DIMSTYLE"); h.par(2, "Standard");
  h.par(9, "$CMLSTYLE"); h.par(2, "Standard");
  h.par(9, "$HANDSEED"); h.par(5, hx(prox));
  h.par(9, "$MEASUREMENT"); h.par(70, 1);
  h.par(9, "$INSUNITS"); h.par(70, 6);  // metros
  h.par(0, "ENDSEC");
  std::string out = std::move(h.str());
  out += w.str();
  return out;
}

bool gravarArquivo(const std::string& caminho, const doc::Documento& d, std::string* erro, Versao v) {
  std::ofstream f(caminho, std::ios::binary);
  if (!f) {
    if (erro) *erro = "Não foi possível gravar em: " + caminho;
    return false;
  }
  const std::string s = v == Versao::R12 ? gravarR12(d) : gravar2000(d, std::filesystem::path(caminho).parent_path().string());
  f.write(s.data(), std::streamsize(s.size()));
  if (!f) {
    if (erro) *erro = "Falha ao gravar o arquivo.";
    return false;
  }
  return true;
}

}  // namespace alvs::dxf
