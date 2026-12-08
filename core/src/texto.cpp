#include "alvs/texto/texto.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>

namespace alvs::texto {
namespace {

// Windows-1252, faixa 0x80–0x9F (as demais coincidem com o Latin-1 / Unicode).
constexpr char32_t CP1252_80[32] = {
    0x20AC, 0xFFFD, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0xFFFD, 0x017D, 0xFFFD,
    0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0xFFFD, 0x017E, 0x0178};

void anexarUtf8(std::string& out, char32_t c) {
  if (c < 0x80) {
    out += char(c);
  } else if (c < 0x800) {
    out += char(0xC0 | (c >> 6));
    out += char(0x80 | (c & 0x3F));
  } else if (c < 0x10000) {
    out += char(0xE0 | (c >> 12));
    out += char(0x80 | ((c >> 6) & 0x3F));
    out += char(0x80 | (c & 0x3F));
  } else {
    out += char(0xF0 | (c >> 18));
    out += char(0x80 | ((c >> 12) & 0x3F));
    out += char(0x80 | ((c >> 6) & 0x3F));
    out += char(0x80 | (c & 0x3F));
  }
}

/// Decodifica um caractere UTF-8 a partir de i; avança i. Sequência inválida: devolve 0xFFFD e avança 1.
char32_t proximo(std::string_view s, size_t& i) {
  const auto b0 = static_cast<unsigned char>(s[i]);
  if (b0 < 0x80) { ++i; return b0; }
  const int extra = (b0 >> 5) == 6 ? 1 : (b0 >> 4) == 14 ? 2 : (b0 >> 3) == 30 ? 3 : -1;
  if (extra < 0 || i + extra >= s.size()) { ++i; return 0xFFFD; }
  char32_t c = extra == 1 ? (b0 & 0x1F) : extra == 2 ? (b0 & 0x0F) : (b0 & 0x07);
  for (int k = 1; k <= extra; ++k) {
    const auto b = static_cast<unsigned char>(s[i + k]);
    if ((b >> 6) != 2) { ++i; return 0xFFFD; }
    c = (c << 6) | (b & 0x3F);
  }
  i += extra + 1;
  return c;
}

char semAcento(char32_t c) {
  switch (c) {
    case U'á': case U'à': case U'â': case U'ã': case U'ä': case U'Á': case U'À': case U'Â': case U'Ã': case U'Ä': return 'A';
    case U'é': case U'è': case U'ê': case U'ë': case U'É': case U'È': case U'Ê': case U'Ë': return 'E';
    case U'í': case U'ì': case U'î': case U'ï': case U'Í': case U'Ì': case U'Î': case U'Ï': return 'I';
    case U'ó': case U'ò': case U'ô': case U'õ': case U'ö': case U'Ó': case U'Ò': case U'Ô': case U'Õ': case U'Ö': return 'O';
    case U'ú': case U'ù': case U'û': case U'ü': case U'Ú': case U'Ù': case U'Û': case U'Ü': return 'U';
    case U'ç': case U'Ç': return 'C';
    case U'ñ': case U'Ñ': return 'N';
    default: return 0;
  }
}

}  // namespace

std::string maiusculaSemAcento(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (size_t i = 0; i < s.size();) {
    const char32_t c = proximo(s, i);
    if (c < 0x80) {
      out += (c >= 'a' && c <= 'z') ? char(c - 32) : char(c);
    } else if (char a = semAcento(c)) {
      out += a;
    } else {
      anexarUtf8(out, c);
    }
  }
  return out;
}

bool utf8Valido(std::string_view s) {
  for (size_t i = 0; i < s.size();) {
    const auto b0 = static_cast<unsigned char>(s[i]);
    if (b0 < 0x80) { ++i; continue; }
    const int extra = (b0 >> 5) == 6 ? 1 : (b0 >> 4) == 14 ? 2 : (b0 >> 3) == 30 ? 3 : -1;
    if (extra < 0 || i + extra >= s.size()) return false;
    for (int k = 1; k <= extra; ++k)
      if ((static_cast<unsigned char>(s[i + k]) >> 6) != 2) return false;
    i += extra + 1;
  }
  return true;
}

std::string cp1252ParaUtf8(std::string_view s) {
  std::string out;
  out.reserve(s.size() + s.size() / 8);
  for (char ch : s) {
    const auto b = static_cast<unsigned char>(ch);
    if (b < 0x80) out += ch;
    else if (b < 0xA0) anexarUtf8(out, CP1252_80[b - 0x80]);
    else anexarUtf8(out, b);
  }
  return out;
}

std::string utf8ParaCp1252(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (size_t i = 0; i < s.size();) {
    const char32_t c = proximo(s, i);
    if (c < 0x80 || (c >= 0xA0 && c <= 0xFF)) { out += char(c); continue; }
    char subst = '?';
    for (int k = 0; k < 32; ++k)
      if (CP1252_80[k] == c && c != 0xFFFD) { subst = char(0x80 + k); break; }
    out += subst;
  }
  return out;
}

std::string_view aparar(std::string_view s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
  return s.substr(a, b - a);
}

bool lerDouble(std::string_view s, double& out) {
  s = aparar(s);
  if (s.empty()) return false;
  size_t i = 0;
  bool neg = false;
  if (s[i] == '+' || s[i] == '-') { neg = s[i] == '-'; ++i; }
  // Mantissa em inteiro de 64 bits (até 19 algarismos significativos) e expoente decimal.
  uint64_t mant = 0;
  int exp10 = 0, sig = 0;
  bool algum = false;
  while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
    algum = true;
    if (sig < 19) { mant = mant * 10 + uint64_t(s[i] - '0'); if (mant) ++sig; } else { ++exp10; }
    ++i;
  }
  if (i < s.size() && s[i] == '.') {
    ++i;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
      algum = true;
      if (sig < 19) { mant = mant * 10 + uint64_t(s[i] - '0'); --exp10; if (mant) ++sig; }
      ++i;
    }
  }
  if (!algum) return false;
  if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
    ++i;
    bool eneg = false;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) { eneg = s[i] == '-'; ++i; }
    int e = 0;
    bool dig = false;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') { dig = true; if (e < 10000) e = e * 10 + (s[i] - '0'); ++i; }
    if (!dig) return false;
    exp10 += eneg ? -e : e;
  }
  if (i != s.size()) return false;
  // Potências de 10 exatas até 1e22: o caso comum (coordenadas com até 15 algarismos) sai correto ao último bit.
  static const double P10[] = {1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
                               1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};
  double v = double(mant);
  if (exp10 == 0) {
  } else if (exp10 > 0 && exp10 <= 22) {
    v *= P10[exp10];
  } else if (exp10 < 0 && exp10 >= -22) {
    v /= P10[-exp10];
  } else {
    v *= std::pow(10.0, exp10);
  }
  out = neg ? -v : v;
  return true;
}

bool lerInt(std::string_view s, long long& out) {
  s = aparar(s);
  if (s.empty()) return false;
  size_t i = 0;
  bool neg = false;
  if (s[i] == '+' || s[i] == '-') { neg = s[i] == '-'; ++i; }
  if (i >= s.size()) return false;
  long long v = 0;
  for (; i < s.size(); ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
    v = v * 10 + (s[i] - '0');
  }
  out = neg ? -v : v;
  return true;
}

std::string formatar(double v, int casas) {
  if (!std::isfinite(v)) return "0";
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.*f", casas, v);
  std::string s(buf);
  for (auto& c : s) if (c == ',') c = '.';  // a localidade do sistema pode trocar o separador
  if (s.find('.') != std::string::npos) {
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
  }
  if (s == "-0") s = "0";
  return s;
}

std::string numeroBR(double v, int casas) {
  if (!std::isfinite(v)) return "–";
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.*f", casas, std::abs(v));
  std::string s(buf);
  for (auto& c : s) if (c == ',') c = '.';
  const size_t ponto = s.find('.');
  std::string inteiro = s.substr(0, ponto), frac = ponto == std::string::npos ? "" : s.substr(ponto + 1);
  std::string agrupado;
  for (size_t i = 0; i < inteiro.size(); ++i) {
    if (i && (inteiro.size() - i) % 3 == 0) agrupado += '.';
    agrupado += inteiro[i];
  }
  std::string r = (v < 0 && std::abs(v) >= 0.5 * std::pow(10.0, -casas) ? "-" : "") + agrupado;
  if (!frac.empty()) r += "," + frac;
  return r;
}

namespace {
std::string trocarCaixa(std::string_view s, bool paraMaiuscula) {
  std::string r(s);
  for (size_t i = 0; i < r.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(r[i]);
    if (c < 0x80) {
      if (paraMaiuscula && c >= 'a' && c <= 'z') r[i] = char(c - 32);
      if (!paraMaiuscula && c >= 'A' && c <= 'Z') r[i] = char(c + 32);
    } else if (c == 0xC3 && i + 1 < r.size()) {
      // Latin-1 em UTF-8: C3 80..9E são maiúsculas, C3 A0..BE minúsculas (menos × C3 97 e ÷ C3 B7).
      const unsigned char d = static_cast<unsigned char>(r[i + 1]);
      if (paraMaiuscula && d >= 0xA0 && d <= 0xBE && d != 0xB7) r[i + 1] = char(d - 0x20);
      if (!paraMaiuscula && d >= 0x80 && d <= 0x9E && d != 0x97) r[i + 1] = char(d + 0x20);
      ++i;
    }
  }
  return r;
}
}  // namespace

std::string maiuscula(std::string_view s) { return trocarCaixa(s, true); }
std::string minuscula(std::string_view s) { return trocarCaixa(s, false); }

bool ultimoNumero(std::string_view s, double& out) {
  auto digito = [](char c) { return c >= '0' && c <= '9'; };
  auto letra = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
  size_t fim = s.size();
  while (true) {
    // O próximo trecho (de trás para a frente) feito de algarismos, pontos e vírgulas com ao menos um algarismo.
    while (fim > 0 && !digito(s[fim - 1])) --fim;
    if (fim == 0) return false;
    size_t ini = fim;
    while (ini > 0 && (digito(s[ini - 1]) || s[ini - 1] == '.' || s[ini - 1] == ',')) --ini;
    while (ini < fim && (s[ini] == '.' || s[ini] == ',')) ++ini;  // pontuação solta antes do número
    // Algarismo colado numa letra é parte de unidade ou código ("m2", "P3"): não conta.
    if (ini > 0 && letra(s[ini - 1])) { fim = ini; continue; }
    std::string n(s.substr(ini, fim - ini));
    if (n.find(',') != std::string::npos) {
      std::string r;
      for (char c : n)
        if (c == ',') r += '.';
        else if (c != '.') r += c;
      n = r;
    }
    // Menos só quando não está colado em letra ou algarismo ("Cota -3,2" sim; "L-1" não).
    if (ini > 0 && s[ini - 1] == '-' && (ini == 1 || !(letra(s[ini - 2]) || digito(s[ini - 2])))) n = "-" + n;
    return lerDouble(n, out);
  }
}

bool somarAoUltimoInteiro(std::string& s, long long n) {
  auto digito = [](char c) { return c >= '0' && c <= '9'; };
  auto letra = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
  size_t fim = s.size();
  while (true) {
    while (fim > 0 && !digito(s[fim - 1])) --fim;
    if (fim == 0) return false;
    size_t ini = fim;
    while (ini > 0 && digito(s[ini - 1])) --ini;
    if ((ini > 0 && letra(s[ini - 1])) || fim - ini > 15) { fim = ini; continue; }
    long long v = 0;
    if (!lerInt(s.substr(ini, fim - ini), v)) return false;
    v += n;
    if (v < 0) return false;  // não escreve número negativo no lugar de um código
    std::string novo = std::to_string(v);
    if (novo.size() < fim - ini) novo = std::string(fim - ini - novo.size(), '0') + novo;
    s.replace(ini, fim - ini, novo);
    return true;
  }
}

}  // namespace alvs::texto
