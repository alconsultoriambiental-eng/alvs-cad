#include "alvs/arquivos/projeto.hpp"

#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "alvs/texto/texto.hpp"

namespace alvs::projeto {
namespace {

template <class... Ts>
struct Visita : Ts... {
  using Ts::operator()...;
};
template <class... Ts>
Visita(Ts...) -> Visita<Ts...>;

std::string n17(double v) {
  char b[40];
  std::snprintf(b, sizeof b, "%.17g", v);
  for (char* p = b; *p; ++p)
    if (*p == ',') *p = '.';
  return b;
}

std::string escapar(std::string_view s) {
  std::string r;
  r.reserve(s.size());
  for (char c : s) {
    switch (c) {
      case '\\': r += "\\\\"; break;
      case '\t': r += "\\t"; break;
      case '\n': r += "\\n"; break;
      case '\r': r += "\\r"; break;
      default: r += c;
    }
  }
  return r;
}

std::string desescapar(std::string_view s) {
  std::string r;
  r.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] != '\\' || i + 1 == s.size()) { r += s[i]; continue; }
    const char c = s[++i];
    r += c == 't' ? '\t' : c == 'n' ? '\n' : c == 'r' ? '\r' : c;
  }
  return r;
}

std::vector<std::string_view> campos(std::string_view linha) {
  std::vector<std::string_view> c;
  size_t i = 0;
  while (true) {
    const size_t t = linha.find('\t', i);
    c.push_back(linha.substr(i, t == std::string_view::npos ? std::string_view::npos : t - i));
    if (t == std::string_view::npos) break;
    i = t + 1;
  }
  return c;
}

/// Leitura com arredondamento correto (o leitor rápido do DXF pode errar no 17º algarismo).
/// Usa strtod, trocando o ponto pelo separador decimal da localidade atual, se for outro.
bool lerExato(std::string_view t, double& v) {
  t = texto::aparar(t);
  if (t.empty() || t.size() > 64) return false;
  char b[72];
  const char sep = *std::localeconv()->decimal_point;
  size_t n = 0;
  for (char ch : t) {
    if (!((ch >= '0' && ch <= '9') || ch == '-' || ch == '+' || ch == '.' || ch == 'e' || ch == 'E')) return false;
    b[n++] = ch == '.' ? sep : ch;
  }
  b[n] = '\0';
  char* fim = nullptr;
  v = std::strtod(b, &fim);
  return fim == b + n;
}

bool comeca(const std::string& s, const std::string& prefixo) { return s.size() >= prefixo.size() && s.compare(0, prefixo.size(), prefixo) == 0; }

}  // namespace

std::string gravar(const doc::Documento& d, const Extras& x, const std::string& pasta) {
  std::string s = "ALVSCAD\t1\n";
  if (x.fuso) s += "FUSO\t" + std::to_string(*x.fuso) + "\t" + (x.hemisferio == geodesia::Hemisferio::Sul ? "S" : "N") + "\n";
  for (const auto& [nome, c] : d.camadas())
    s += "CAMADA\t" + escapar(nome) + "\t" + std::to_string(c.cor) + "\t" + (c.visivel ? "1" : "0") + "\t" + (c.travada ? "1" : "0") + "\n";
  for (const auto& im : d.imagens()) {
    std::string cam = im.caminho;
    if (!pasta.empty() && comeca(cam, pasta + "/")) cam = cam.substr(pasta.size() + 1);
    const auto& g = im.geo;
    s += "IMAGEM\t" + escapar(cam) + "\t" + std::to_string(im.largura) + "\t" + std::to_string(im.altura) + "\t" + (im.visivel ? "1" : "0");
    for (double v : {g.a, g.b, g.c, g.d, g.e, g.f}) s += "\t" + n17(v);
    s += "\t" + (g.epsg ? std::to_string(*g.epsg) : std::string("-")) + "\n";
  }
  for (const auto& e : d.entidades()) {
    const std::string cab = "\t" + escapar(e.camada) + "\t" + std::to_string(e.cor);
    std::visit(Visita{
                   [&](const doc::Ponto& p) { s += "PONTO" + cab + "\t" + n17(p.p.x) + "\t" + n17(p.p.y) + "\t" + n17(p.z); },
                   [&](const doc::Linha& l) {
                     s += "LINHA" + cab + "\t" + n17(l.a.x) + "\t" + n17(l.a.y) + "\t" + n17(l.b.x) + "\t" + n17(l.b.y) + "\t" + n17(l.za) + "\t" + n17(l.zb);
                   },
                   [&](const doc::Polilinha& p) {
                     s += "POLI" + cab + "\t" + (p.fechada ? "1" : "0") + "\t" + n17(p.elevacao) + "\t" + std::to_string(p.v.size());
                     for (size_t i = 0; i < p.v.size(); ++i)
                       s += "\t" + n17(p.v[i].x) + "\t" + n17(p.v[i].y) + "\t" + n17(i < p.bulge.size() ? p.bulge[i] : 0.0);
                   },
                   [&](const doc::Circulo& c) { s += "CIRC" + cab + "\t" + n17(c.c.x) + "\t" + n17(c.c.y) + "\t" + n17(c.r); },
                   [&](const doc::Arco& a) {
                     s += "ARCO" + cab + "\t" + n17(a.c.x) + "\t" + n17(a.c.y) + "\t" + n17(a.r) + "\t" + n17(a.anguloInicial) + "\t" + n17(a.anguloFinal);
                   },
                   [&](const doc::Texto& t) {
                     s += "TEXTO" + cab + "\t" + n17(t.p.x) + "\t" + n17(t.p.y) + "\t" + n17(t.altura) + "\t" + n17(t.rotacao) + "\t" + escapar(t.conteudo);
                   },
               },
               e.g);
    s += "\n";
    for (const auto& [k, v] : e.atributos) s += "ATR\t" + escapar(k) + "\t" + escapar(v) + "\n";
  }
  return s;
}

Relatorio ler(std::string_view conteudo, doc::Documento& d, Extras& x, const std::string& pasta) {
  Relatorio r;
  d.limpar();
  x = {};
  size_t pos = 0, numero = 0;
  bool temUltimo = false, cabecalho = false;
  std::vector<std::pair<std::string, std::string>> atrPendentes;
  doc::Entidade pendente;
  auto descarregar = [&] {
    if (!temUltimo) return;
    pendente.atributos = std::move(atrPendentes);
    atrPendentes = {};
    d.carregar(std::move(pendente));
    pendente = {};
    ++r.objetos;
    temUltimo = false;
  };
  auto falha = [&](const std::string& m) {
    r.ok = false;
    r.erro = m + " (linha " + std::to_string(numero) + ")";
    d.limpar();
    return r;
  };

  while (pos <= conteudo.size()) {
    size_t fim = conteudo.find('\n', pos);
    if (fim == std::string_view::npos) fim = conteudo.size();
    std::string_view linha = conteudo.substr(pos, fim - pos);
    pos = fim + 1;
    ++numero;
    if (!linha.empty() && linha.back() == '\r') linha.remove_suffix(1);
    if (linha.empty()) continue;
    const auto c = campos(linha);
    const std::string_view tipo = c[0];
    auto num = [&](size_t i, double& v) { return i < c.size() && lerExato(c[i], v) && std::isfinite(v); };
    auto inteiro = [&](size_t i, long long& v) { return i < c.size() && texto::lerInt(c[i], v); };

    if (!cabecalho) {
      if (tipo != "ALVSCAD") return falha("Não é um projeto do ALVS CAD");
      cabecalho = true;
      long long versao = 0;
      if (!inteiro(1, versao) || versao < 1) return falha("Versão do projeto inválida");
      if (versao > 1) r.avisos.push_back("Projeto de uma versão mais nova do ALVS CAD: partes podem ter ficado de fora.");
      continue;
    }
    if (tipo == "ATR") {
      if (!temUltimo || c.size() < 3) return falha("Atributo sem objeto");
      atrPendentes.emplace_back(desescapar(c[1]), desescapar(c[2]));
      continue;
    }
    descarregar();
    if (tipo == "FUSO") {
      long long f = 0;
      if (!inteiro(1, f) || f < 1 || f > 60) return falha("Fuso inválido");
      x.fuso = int(f);
      x.hemisferio = c.size() > 2 && c[2] == "N" ? geodesia::Hemisferio::Norte : geodesia::Hemisferio::Sul;
    } else if (tipo == "CAMADA") {
      long long cor = 7;
      if (c.size() < 5 || !inteiro(2, cor)) return falha("Camada incompleta");
      d.definirCamada({desescapar(c[1]), int(cor), c[3] == "1", c[4] == "1"});
    } else if (tipo == "IMAGEM") {
      doc::ImagemFundo im;
      long long w = 0, h = 0;
      double g[6];
      if (c.size() < 12 || !inteiro(2, w) || !inteiro(3, h)) return falha("Imagem incompleta");
      for (int k = 0; k < 6; ++k)
        if (!num(5 + size_t(k), g[k])) return falha("Georreferência da imagem inválida");
      im.caminho = desescapar(c[1]);
      // Caminho relativo: a partir da pasta do projeto.
      const bool absoluto = !im.caminho.empty() && (im.caminho[0] == '/' || im.caminho[0] == '\\' || (im.caminho.size() > 1 && im.caminho[1] == ':'));
      if (!absoluto && !pasta.empty()) im.caminho = pasta + "/" + im.caminho;
      im.largura = int(w);
      im.altura = int(h);
      im.visivel = c[4] == "1";
      im.geo = {g[0], g[1], g[2], g[3], g[4], g[5], std::nullopt};
      long long epsg = 0;
      if (inteiro(11, epsg)) im.geo.epsg = int(epsg);
      d.adicionarImagem(im);
      ++r.imagens;
    } else if (tipo == "PONTO" || tipo == "LINHA" || tipo == "POLI" || tipo == "CIRC" || tipo == "ARCO" || tipo == "TEXTO") {
      long long cor = doc::COR_DA_CAMADA;
      if (c.size() < 3 || !inteiro(2, cor)) return falha("Objeto incompleto");
      pendente.camada = desescapar(c[1]);
      pendente.cor = int(cor);
      double v[8];
      auto nums = [&](size_t de, int n) {
        for (int k = 0; k < n; ++k)
          if (!num(de + size_t(k), v[k])) return false;
        return true;
      };
      if (tipo == "PONTO") {
        if (!nums(3, 3)) return falha("Ponto incompleto");
        pendente.g = doc::Ponto{{v[0], v[1]}, v[2]};
      } else if (tipo == "LINHA") {
        if (!nums(3, 6)) return falha("Linha incompleta");
        pendente.g = doc::Linha{{v[0], v[1]}, {v[2], v[3]}, v[4], v[5]};
      } else if (tipo == "CIRC") {
        if (!nums(3, 3)) return falha("Círculo incompleto");
        pendente.g = doc::Circulo{{v[0], v[1]}, v[2]};
      } else if (tipo == "ARCO") {
        if (!nums(3, 5)) return falha("Arco incompleto");
        pendente.g = doc::Arco{{v[0], v[1]}, v[2], v[3], v[4]};
      } else if (tipo == "TEXTO") {
        if (!nums(3, 4) || c.size() < 8) return falha("Texto incompleto");
        pendente.g = doc::Texto{{v[0], v[1]}, v[2], v[3], desescapar(c[7])};
      } else {
        long long n = 0;
        double elev = 0;
        if (c.size() < 6 || !num(4, elev) || !inteiro(5, n) || n < 0 || c.size() < 6 + size_t(n) * 3) return falha("Polilinha incompleta");
        doc::Polilinha p;
        p.fechada = c[3] == "1";
        p.elevacao = elev;
        for (long long k = 0; k < n; ++k) {
          if (!nums(6 + size_t(k) * 3, 3)) return falha("Vértice inválido");
          p.v.push_back({v[0], v[1]});
          p.bulge.push_back(v[2]);
        }
        pendente.g = std::move(p);
      }
      temUltimo = true;
    } else {
      r.avisos.push_back("Linha " + std::to_string(numero) + ": registro \"" + std::string(tipo) + "\" desconhecido, pulado.");
    }
  }
  descarregar();
  if (!cabecalho) return falha("Projeto vazio");
  r.ok = true;
  return r;
}

bool gravarArquivo(const std::string& caminho, const doc::Documento& d, const Extras& x, std::string* erro) {
  const auto barra = caminho.find_last_of("/\\");
  const std::string pasta = barra == std::string::npos ? "" : caminho.substr(0, barra);
  const std::string s = gravar(d, x, pasta);
  // Grava num temporário e renomeia: uma falha no meio não destrói o projeto anterior.
  const std::string tmp = caminho + ".gravando";
  {
    std::ofstream f(tmp, std::ios::binary);
    f.write(s.data(), std::streamsize(s.size()));
    if (!f) {
      if (erro) *erro = "Não foi possível gravar " + caminho;
      std::remove(tmp.c_str());
      return false;
    }
  }
  std::remove(caminho.c_str());
  if (std::rename(tmp.c_str(), caminho.c_str()) != 0) {
    if (erro) *erro = "Não foi possível substituir " + caminho;
    return false;
  }
  return true;
}

Relatorio lerArquivo(const std::string& caminho, doc::Documento& d, Extras& x) {
  std::ifstream f(caminho, std::ios::binary);
  if (!f) {
    Relatorio r;
    r.erro = "Não foi possível abrir " + caminho;
    return r;
  }
  std::ostringstream s;
  s << f.rdbuf();
  const auto barra = caminho.find_last_of("/\\");
  return ler(s.str(), d, x, barra == std::string::npos ? "" : caminho.substr(0, barra));
}

}  // namespace alvs::projeto
