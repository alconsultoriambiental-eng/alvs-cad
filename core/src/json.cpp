#include "alvs/texto/json.hpp"

#include <cmath>
#include <cstdlib>

#include "alvs/texto/texto.hpp"

namespace alvs::json {

const Lista* Valor::lista() const {
  auto p = std::get_if<std::shared_ptr<Lista>>(&v);
  return p ? p->get() : nullptr;
}
const Objeto* Valor::objeto() const {
  auto p = std::get_if<std::shared_ptr<Objeto>>(&v);
  return p ? p->get() : nullptr;
}
const Valor* Valor::operator[](std::string_view chave) const {
  const Objeto* o = objeto();
  if (!o) return nullptr;
  for (const auto& [k, val] : *o)
    if (k == chave) return &val;
  return nullptr;
}
std::string Valor::comoTexto() const {
  if (auto s = texto()) return *s;
  if (auto n = numero()) return texto::formatar(*n, 10);
  if (auto b = logico()) return *b ? "true" : "false";
  return "";
}

namespace {

constexpr int PROFUNDIDADE_MAXIMA = 256;

struct Leitor {
  std::string_view s;
  size_t i = 0;
  std::string erro;

  bool falhar(const char* m) {
    if (erro.empty()) {
      size_t linha = 1, col = 1;
      for (size_t k = 0; k < i && k < s.size(); ++k) {
        if (s[k] == '\n') { ++linha; col = 1; } else ++col;
      }
      erro = std::string(m) + " (linha " + std::to_string(linha) + ", coluna " + std::to_string(col) + ")";
    }
    return false;
  }
  void espacos() {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i;
  }
  bool literal(std::string_view w) {
    if (s.substr(i, w.size()) != w) return falhar("Valor inválido");
    i += w.size();
    return true;
  }
  static void utf8(std::string& o, unsigned cp) {
    if (cp < 0x80) o += char(cp);
    else if (cp < 0x800) { o += char(0xC0 | (cp >> 6)); o += char(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { o += char(0xE0 | (cp >> 12)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
    else { o += char(0xF0 | (cp >> 18)); o += char(0x80 | ((cp >> 12) & 0x3F)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
  }
  bool hex4(unsigned& cp) {
    if (i + 4 > s.size()) return falhar("Escape \\u incompleto");
    cp = 0;
    for (int k = 0; k < 4; ++k) {
      const char c = s[i++];
      cp <<= 4;
      if (c >= '0' && c <= '9') cp |= unsigned(c - '0');
      else if (c >= 'a' && c <= 'f') cp |= unsigned(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F') cp |= unsigned(c - 'A' + 10);
      else return falhar("Escape \\u inválido");
    }
    return true;
  }
  bool texto(std::string& o) {
    ++i;  // aspas
    while (true) {
      if (i >= s.size()) return falhar("Texto sem aspas de fechamento");
      const char c = s[i++];
      if (c == '"') return true;
      if (c != '\\') { o += c; continue; }
      if (i >= s.size()) return falhar("Escape incompleto");
      const char e = s[i++];
      switch (e) {
        case '"': o += '"'; break;
        case '\\': o += '\\'; break;
        case '/': o += '/'; break;
        case 'b': o += '\b'; break;
        case 'f': o += '\f'; break;
        case 'n': o += '\n'; break;
        case 'r': o += '\r'; break;
        case 't': o += '\t'; break;
        case 'u': {
          unsigned cp = 0;
          if (!hex4(cp)) return false;
          if (cp >= 0xD800 && cp <= 0xDBFF && s.substr(i, 2) == "\\u") {
            i += 2;
            unsigned baixo = 0;
            if (!hex4(baixo)) return false;
            if (baixo >= 0xDC00 && baixo <= 0xDFFF) cp = 0x10000 + ((cp - 0xD800) << 10) + (baixo - 0xDC00);
          }
          utf8(o, cp);
          break;
        }
        default: return falhar("Escape desconhecido");
      }
    }
  }
  bool numero(double& d) {
    const size_t ini = i;
    if (i < s.size() && s[i] == '-') ++i;
    while (i < s.size() && ((s[i] >= '0' && s[i] <= '9') || s[i] == '.' || s[i] == 'e' || s[i] == 'E' || s[i] == '+' || s[i] == '-')) ++i;
    if (!texto::lerDouble(s.substr(ini, i - ini), d)) return falhar("Número inválido");
    return true;
  }
  bool valor(Valor& v, int prof) {
    if (prof > PROFUNDIDADE_MAXIMA) return falhar("Aninhamento profundo demais");
    espacos();
    if (i >= s.size()) return falhar("Fim inesperado");
    const char c = s[i];
    if (c == '{') {
      auto o = std::make_shared<Objeto>();
      ++i;
      espacos();
      if (i < s.size() && s[i] == '}') { ++i; v.v = o; return true; }
      while (true) {
        espacos();
        if (i >= s.size() || s[i] != '"') return falhar("Esperava o nome de um membro");
        std::string k;
        if (!texto(k)) return false;
        espacos();
        if (i >= s.size() || s[i] != ':') return falhar("Esperava ':'");
        ++i;
        Valor m;
        if (!valor(m, prof + 1)) return false;
        o->emplace_back(std::move(k), std::move(m));
        espacos();
        if (i < s.size() && s[i] == ',') { ++i; continue; }
        if (i < s.size() && s[i] == '}') { ++i; break; }
        return falhar("Esperava ',' ou '}'");
      }
      v.v = o;
      return true;
    }
    if (c == '[') {
      auto l = std::make_shared<Lista>();
      ++i;
      espacos();
      if (i < s.size() && s[i] == ']') { ++i; v.v = l; return true; }
      while (true) {
        Valor m;
        if (!valor(m, prof + 1)) return false;
        l->push_back(std::move(m));
        espacos();
        if (i < s.size() && s[i] == ',') { ++i; continue; }
        if (i < s.size() && s[i] == ']') { ++i; break; }
        return falhar("Esperava ',' ou ']'");
      }
      v.v = l;
      return true;
    }
    if (c == '"') {
      std::string t;
      if (!texto(t)) return false;
      v.v = std::move(t);
      return true;
    }
    if (c == 't') { v.v = true; return literal("true"); }
    if (c == 'f') { v.v = false; return literal("false"); }
    if (c == 'n') { v.v = nullptr; return literal("null"); }
    double d;
    if (!numero(d)) return false;
    v.v = d;
    return true;
  }
};

}  // namespace

Resultado ler(std::string_view texto) {
  Resultado r;
  Leitor L{texto, 0, {}};
  if (L.s.substr(0, 3) == "\xEF\xBB\xBF") L.i = 3;  // marca de ordem de bytes do UTF-8
  if (!L.valor(r.raiz, 0)) { r.erro = L.erro; return r; }
  L.espacos();
  if (L.i != L.s.size()) { L.falhar("Conteúdo sobrando depois do fim"); r.erro = L.erro; return r; }
  r.ok = true;
  return r;
}

}  // namespace alvs::json
