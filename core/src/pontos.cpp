#include "alvs/levantamento/pontos.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>
#include <utility>

#include "alvs/texto/texto.hpp"

namespace alvs::levantamento {

const char* nomeFormato(FormatoPontos f) {
  switch (f) {
    case FormatoPontos::PNEZD: return "PNEZD";
    case FormatoPontos::PENZD: return "PENZD";
    case FormatoPontos::NEZD: return "NEZD";
    case FormatoPontos::ENZD: return "ENZD";
    default: return "automático";
  }
}

namespace {

std::vector<std::string> linhasDe(std::string_view t) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : t) {
    if (c == '\r') continue;
    if (c == '\n') {
      if (!texto::aparar(cur).empty()) out.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  if (!texto::aparar(cur).empty()) out.push_back(cur);
  return out;
}

size_t contar(const std::string& s, char c) {
  size_t n = 0;
  for (char x : s) n += x == c;
  return n;
}

char detectarSeparador(const std::vector<std::string>& ls) {
  const size_t m = std::min<size_t>(30, ls.size());
  size_t pv = 0, tab = 0;
  bool virgulas = m > 0;
  for (size_t i = 0; i < m; ++i) {
    pv += contar(ls[i], ';');
    tab += contar(ls[i], '\t');
    virgulas = virgulas && contar(ls[i], ',') >= 2;
  }
  if (pv >= m) return ';';
  if (tab >= m) return '\t';
  if (virgulas) return ',';
  return ' ';
}

/// Número de uma célula; com vírgula decimal, pontos são separadores de milhar.
double numero(std::string_view c, bool virgulaDecimal) {
  std::string s(texto::aparar(c));
  if (s.empty()) return NAN;
  if (virgulaDecimal) {
    std::string t;
    bool trocou = false;
    for (char ch : s) {
      if (ch == '.') continue;
      if (ch == ',' && !trocou) { t += '.'; trocou = true; continue; }
      t += ch;
    }
    s = t;
  }
  // Só número puro: sinal, dígitos, um ponto e expoente opcional.
  size_t i = 0;
  if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
  bool digito = false, ponto = false;
  for (; i < s.size(); ++i) {
    if (s[i] >= '0' && s[i] <= '9') digito = true;
    else if (s[i] == '.' && !ponto) ponto = true;
    else break;
  }
  if (!digito) return NAN;
  if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
    ++i;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
    bool exp = false;
    for (; i < s.size() && s[i] >= '0' && s[i] <= '9'; ++i) exp = true;
    if (!exp) return NAN;
  }
  if (i != s.size()) return NAN;
  double v = 0;
  return texto::lerDouble(s, v) ? v : NAN;
}

std::vector<std::string> dividir(const std::string& l, char sep) {
  std::vector<std::string> out;
  if (sep == ' ') {
    std::string cur;
    for (char c : l) {
      if (c == ' ' || c == '\t') {
        if (!cur.empty()) out.push_back(cur);
        cur.clear();
      } else {
        cur += c;
      }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
  }
  std::string cur;
  auto fechar = [&] {
    std::string c(texto::aparar(cur));
    if (c.size() >= 2 && c.front() == '"' && c.back() == '"') c = c.substr(1, c.size() - 2);
    out.push_back(c);
    cur.clear();
  };
  for (char c : l) {
    if (c == sep) fechar();
    else cur += c;
  }
  fechar();
  return out;
}

FormatoPontos detectarFormato(const std::vector<std::vector<std::string>>& ls, bool vd) {
  for (size_t k = 0; k < std::min<size_t>(40, ls.size()); ++k) {
    const auto& c = ls[k];
    auto num = [&](size_t i) { return i < c.size() ? numero(c[i], vd) : NAN; };
    const bool temId = !std::isfinite(num(0)) || (c.size() >= 4 && std::isfinite(num(3)));
    const size_t b = temId ? 1 : 0;
    const double a = num(b), bb = num(b + 1), cc = num(b + 2);
    if (!std::isfinite(a) || !std::isfinite(bb) || !std::isfinite(cc)) continue;
    const bool aNorte = a > 1000000 && bb < 1000000;
    if (temId) return aNorte ? FormatoPontos::PNEZD : FormatoPontos::PENZD;
    return aNorte ? FormatoPontos::NEZD : FormatoPontos::ENZD;
  }
  return FormatoPontos::PNEZD;
}

bool interpretar(const std::vector<std::string>& c, FormatoPontos f, bool vd, PontoLevantado& p) {
  auto num = [&](size_t i) { return i < c.size() ? numero(c[i], vd) : NAN; };
  auto resto = [&](size_t de) {
    std::string s;
    for (size_t i = de; i < c.size(); ++i) s += (s.empty() ? "" : " ") + c[i];
    return std::string(texto::aparar(s));
  };
  switch (f) {
    case FormatoPontos::PNEZD: p.id = c.empty() ? "" : c[0]; p.n = num(1); p.e = num(2); p.z = num(3); p.descricao = resto(4); break;
    case FormatoPontos::PENZD: p.id = c.empty() ? "" : c[0]; p.e = num(1); p.n = num(2); p.z = num(3); p.descricao = resto(4); break;
    case FormatoPontos::NEZD: p.n = num(0); p.e = num(1); p.z = num(2); p.descricao = resto(3); break;
    case FormatoPontos::ENZD: p.e = num(0); p.n = num(1); p.z = num(2); p.descricao = resto(3); break;
    default: return false;
  }
  p.id = std::string(texto::aparar(p.id));
  return std::isfinite(p.e) && std::isfinite(p.n) && std::isfinite(p.z);
}

bool temDigitoVirgulaDigito(const std::vector<std::string>& ls) {
  for (size_t k = 0; k < std::min<size_t>(50, ls.size()); ++k) {
    const auto& s = ls[k];
    for (size_t i = 1; i + 1 < s.size(); ++i)
      if (s[i] == ',' && std::isdigit(static_cast<unsigned char>(s[i - 1])) && std::isdigit(static_cast<unsigned char>(s[i + 1]))) return true;
  }
  return false;
}

}  // namespace

LeituraPontos lerPontos(std::string_view t, FormatoPontos formato) {
  LeituraPontos r;
  const auto ls = linhasDe(t);
  if (ls.empty()) {
    r.avisos.push_back("O arquivo está vazio.");
    return r;
  }
  const char sep = detectarSeparador(ls);
  r.separador = sep == ';' ? ";" : sep == ',' ? "," : sep == '\t' ? "tab" : "espaço";
  const bool vd = sep != ',' && temDigitoVirgulaDigito(ls);
  std::vector<std::vector<std::string>> campos;
  for (const auto& l : ls) campos.push_back(dividir(l, sep));
  r.formato = formato == FormatoPontos::Auto ? detectarFormato(campos, vd) : formato;

  std::vector<PontoLevantado> todos;
  size_t seq = 1;
  for (const auto& c : campos) {
    PontoLevantado p;
    if (!interpretar(c, r.formato, vd, p)) { ++r.ignoradas; continue; }
    if (p.id.empty()) p.id = std::to_string(seq);
    ++seq;
    todos.push_back(std::move(p));
  }
  r.lidos = todos.size();
  if (r.ignoradas) r.avisos.push_back(std::to_string(r.ignoradas) + " linha(s) sem coordenadas válidas foram ignoradas (cabeçalho ou texto).");
  // Repetidos na mesma posição (ao milímetro): fica o primeiro.
  std::map<std::pair<long long, long long>, size_t> vistos;
  for (auto& p : todos) {
    const auto k = std::make_pair(std::llround(p.e * 1000), std::llround(p.n * 1000));
    const auto it = vistos.find(k);
    if (it != vistos.end()) {
      ++r.repetidos;
      if (std::abs(r.pontos[it->second].z - p.z) > 0.005) ++r.conflitos;
      continue;
    }
    vistos[k] = r.pontos.size();
    r.pontos.push_back(std::move(p));
  }
  if (r.repetidos) r.avisos.push_back(std::to_string(r.repetidos) + " ponto(s) com a mesma posição de outro foram descartados.");
  if (r.conflitos) r.avisos.push_back(std::to_string(r.conflitos) + " deles tinham cota diferente da do ponto mantido.");
  return r;
}

std::string pontosParaCsv(const std::vector<PontoLevantado>& pontos) {
  std::string out = "# Ponto,Norte,Este,Cota,Descricao\r\n";
  char b[128];
  for (const auto& p : pontos) {
    std::string d = p.descricao;
    for (auto& c : d)
      if (c == ',') c = ' ';
    std::snprintf(b, sizeof b, ",%.3f,%.3f,%.3f,", p.n, p.e, p.z);
    out += p.id + b + d + "\r\n";
  }
  return out;
}

size_t inserirPontos(doc::Documento& d, const std::vector<PontoLevantado>& pontos, const std::string& camada) {
  if (pontos.empty()) return 0;
  d.iniciar("Importar pontos");
  if (!d.camada(camada)) d.definirCamada(doc::Camada{camada, 1});
  for (const auto& p : pontos) {
    doc::Entidade e;
    e.camada = camada;
    e.g = doc::Ponto{{p.e, p.n}, p.z};
    e.atributos = {{"PONTO", p.id}, {"DESCRICAO", p.descricao}};
    d.adicionar(std::move(e));
  }
  d.confirmar();
  return pontos.size();
}

std::vector<PontoLevantado> pontosDoDesenho(const doc::Documento& d, const std::vector<doc::Id>& ids) {
  std::vector<PontoLevantado> r;
  auto um = [&](const doc::Entidade& e) {
    const auto* q = std::get_if<doc::Ponto>(&e.g);
    if (!q) return;
    PontoLevantado p;
    p.e = q->p.x;
    p.n = q->p.y;
    p.z = q->z;
    for (const auto& [k, v] : e.atributos) {
      if (k == "PONTO") p.id = v;
      else if (k == "DESCRICAO") p.descricao = v;
    }
    if (p.id.empty()) p.id = std::to_string(r.size() + 1);
    r.push_back(std::move(p));
  };
  if (ids.empty()) {
    for (const auto& e : d.entidades()) um(e);
  } else {
    for (doc::Id id : ids)
      if (const auto* e = d.procurar(id)) um(*e);
  }
  return r;
}

}  // namespace alvs::levantamento
