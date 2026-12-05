#include "alvs/raster/georef.hpp"

#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>

#include "alvs/texto/texto.hpp"

namespace alvs::raster {

geo::Caixa Georreferencia::extensao(int w, int h) const {
  geo::Caixa cx;
  for (auto [col, lin] : {std::pair{0.0, 0.0}, {double(w), 0.0}, {0.0, double(h)}, {double(w), double(h)}})
    cx.incluir(terreno(col, lin));
  return cx;
}

double Georreferencia::tamanhoPixel() const { return 0.5 * (std::hypot(a, d) + std::hypot(b, e)); }

Georreferencia semGeorreferencia(int altura) { return {1, 0, 0, 0, -1, double(altura), std::nullopt}; }

bool epsgGeografico(int epsg) {
  // Os mais comuns no Brasil e no mundo; a faixa 4000–4999 do EPSG é de sistemas geográficos.
  return epsg >= 4000 && epsg <= 4999;
}

// ------------------------------------------------------------------ TIFF

namespace {

struct Leitor {
  const LeitorBytes& ler;
  bool mm = false;  // big-endian ("MM")

  bool bytes(std::uint64_t pos, std::size_t n, unsigned char* d) const { return ler(pos, n, d); }
  std::optional<std::uint64_t> u(std::uint64_t pos, int tam) const {
    unsigned char b[8];
    if (!bytes(pos, std::size_t(tam), b)) return std::nullopt;
    std::uint64_t v = 0;
    for (int i = 0; i < tam; ++i) v |= std::uint64_t(b[mm ? tam - 1 - i : i]) << (8 * i);
    return v;
  }
  std::optional<double> real(std::uint64_t pos) const {
    auto v = u(pos, 8);
    if (!v) return std::nullopt;
    double d;
    std::memcpy(&d, &*v, 8);
    return d;
  }
};

struct Entrada {
  std::uint16_t tag = 0, tipo = 0;
  std::uint64_t qtd = 0;
  std::uint64_t posValor = 0;  // onde estão os valores (no próprio registro ou no deslocamento)
};

int tamanhoTipo(std::uint16_t tipo) {
  switch (tipo) {
    case 1: case 2: case 6: case 7: return 1;   // BYTE, ASCII, SBYTE, UNDEFINED
    case 3: case 8: return 2;                   // SHORT, SSHORT
    case 4: case 9: case 11: return 4;          // LONG, SLONG, FLOAT
    case 5: case 10: case 12: return 8;         // RATIONAL, SRATIONAL, DOUBLE
    case 16: case 17: case 18: return 8;        // LONG8, SLONG8, IFD8 (BigTIFF)
    default: return 0;
  }
}

}  // namespace

CabecalhoTiff lerCabecalhoTiff(const LeitorBytes& ler) {
  CabecalhoTiff r;
  unsigned char h[4];
  if (!ler(0, 4, h)) { r.erro = "Arquivo curto demais para ser TIFF."; return r; }
  Leitor L{ler};
  if (h[0] == 'I' && h[1] == 'I') L.mm = false;
  else if (h[0] == 'M' && h[1] == 'M') L.mm = true;
  else { r.erro = "Não é um arquivo TIFF."; return r; }
  // TIFF clássico (42): deslocamentos de 4 bytes, registros de 12. BigTIFF (43): de 8 bytes, registros de 20.
  const auto magico = L.u(2, 2);
  if (magico != 42u && magico != 43u) { r.erro = "Cabeçalho TIFF inválido."; return r; }
  const bool big = magico == 43u;
  if (big && (L.u(4, 2) != 8u || L.u(6, 2) != 0u)) { r.erro = "Cabeçalho BigTIFF inválido."; return r; }
  const int desl = big ? 8 : 4;                  // tamanho de um deslocamento
  const std::uint64_t registro = big ? 20 : 12;  // tamanho de um registro do diretório
  const auto ifd = L.u(big ? 8 : 4, desl);
  if (!ifd) { r.erro = "Cabeçalho TIFF incompleto."; return r; }
  const auto n = L.u(*ifd, big ? 8 : 2);
  if (!n || *n == 0 || *n > 4096) { r.erro = "Diretório de tags do TIFF inválido."; return r; }

  std::vector<Entrada> ents;
  for (std::uint64_t i = 0; i < *n; ++i) {
    const std::uint64_t p = *ifd + (big ? 8 : 2) + i * registro;
    const auto tag = L.u(p, 2), tipo = L.u(p + 2, 2), qtd = L.u(p + 4, desl);
    if (!tag || !tipo || !qtd) { r.erro = "Diretório de tags do TIFF cortado."; return r; }
    Entrada e{std::uint16_t(*tag), std::uint16_t(*tipo), *qtd, p + 4 + std::uint64_t(desl)};
    const int t = tamanhoTipo(e.tipo);
    if (e.qtd > (std::uint64_t(1) << 32)) { r.erro = "Diretório de tags do TIFF inválido."; return r; }
    if (t && std::uint64_t(t) * e.qtd > std::uint64_t(desl)) {
      const auto off = L.u(e.posValor, desl);
      if (!off) { r.erro = "Diretório de tags do TIFF cortado."; return r; }
      e.posValor = *off;
    }
    ents.push_back(e);
  }
  auto achar = [&](std::uint16_t tag) -> const Entrada* {
    for (const auto& e : ents)
      if (e.tag == tag) return &e;
    return nullptr;
  };
  auto inteiro = [&](const Entrada& e, std::uint32_t i) -> std::optional<std::uint64_t> {
    const int t = tamanhoTipo(e.tipo);
    const bool ok = e.tipo == 3 || e.tipo == 4 || e.tipo == 16;  // SHORT, LONG, LONG8
    if (!ok || i >= e.qtd) return std::nullopt;
    return L.u(e.posValor + std::uint64_t(i) * std::uint64_t(t), t);
  };
  auto reais = [&](const Entrada& e) {
    std::vector<double> v;
    if (e.tipo != 12 || e.qtd > 1024) return v;
    for (std::uint64_t i = 0; i < e.qtd; ++i) {
      auto d = L.real(e.posValor + i * 8);
      if (!d) return std::vector<double>{};
      v.push_back(*d);
    }
    return v;
  };

  const Entrada* w = achar(256);
  const Entrada* hh = achar(257);
  const std::uint64_t lw = w ? inteiro(*w, 0).value_or(0) : 0;
  const std::uint64_t lh = hh ? inteiro(*hh, 0).value_or(0) : 0;
  if (lw == 0 || lh == 0 || lw > 1000000 || lh > 1000000) { r.erro = "TIFF sem largura e altura válidas."; return r; }
  r.largura = int(lw);
  r.altura = int(lh);
  r.ok = true;

  // Chaves GeoTIFF: tipo de raster (área ou ponto) e EPSG projetado ou geográfico.
  bool pixelEhPonto = false;
  std::optional<int> epsg;
  if (const Entrada* k = achar(34735)) {
    const auto qtdChaves = inteiro(*k, 3);
    for (std::uint32_t i = 0; qtdChaves && i < *qtdChaves && 4 * (i + 1) + 3 < k->qtd; ++i) {
      const auto id = inteiro(*k, 4 * (i + 1)), local = inteiro(*k, 4 * (i + 1) + 1), valor = inteiro(*k, 4 * (i + 1) + 3);
      if (!id || !local || !valor || *local != 0) continue;  // só valores guardados na própria chave
      if (*id == 1025) pixelEhPonto = *valor == 2;
      if ((*id == 3072 || *id == 2048) && *valor > 0 && *valor < 32767 && (!epsg || *id == 3072)) epsg = int(*valor);
    }
  }

  std::optional<Georreferencia> g;
  if (const Entrada* t = achar(34264)) {
    const auto m = reais(*t);
    if (m.size() >= 16) g = Georreferencia{m[0], m[1], m[3], m[4], m[5], m[7], std::nullopt};
  }
  if (!g) {
    const Entrada* esc = achar(33550);
    const Entrada* tie = achar(33922);
    if (esc && tie) {
      const auto s = reais(*esc);
      const auto p = reais(*tie);
      if (s.size() >= 2 && p.size() >= 6 && s[0] > 0 && s[1] > 0) {
        // (I, J) do raster corresponde a (X, Y) do terreno; o eixo das linhas desce.
        g = Georreferencia{s[0], 0, p[3] - p[0] * s[0], 0, -s[1], p[4] + p[1] * s[1], std::nullopt};
      }
    }
  }
  if (g) {
    if (pixelEhPonto) {
      // PixelIsPoint: as coordenadas apontam o centro do pixel; leva para o canto, como o GDAL.
      g->c -= 0.5 * (g->a + g->b);
      g->f -= 0.5 * (g->d + g->e);
    }
    g->epsg = epsg;
    r.geo = g;
  }
  return r;
}

CabecalhoTiff lerCabecalhoTiff(std::string_view bytes) {
  return lerCabecalhoTiff([&](std::uint64_t pos, std::size_t n, unsigned char* d) {
    if (pos > bytes.size() || n > bytes.size() - pos) return false;
    std::memcpy(d, bytes.data() + pos, n);
    return true;
  });
}

CabecalhoTiff lerCabecalhoTiffArquivo(const std::string& caminho) {
  std::ifstream f(caminho, std::ios::binary);
  if (!f) {
    CabecalhoTiff r;
    r.erro = "Não foi possível abrir " + caminho;
    return r;
  }
  return lerCabecalhoTiff([&](std::uint64_t pos, std::size_t n, unsigned char* d) {
    f.clear();
    f.seekg(std::streamoff(pos));
    f.read(reinterpret_cast<char*>(d), std::streamsize(n));
    return f.gcount() == std::streamsize(n);
  });
}

// ------------------------------------------------------------------ arquivo de mundo

std::optional<Georreferencia> lerArquivoDeMundo(std::string_view texto) {
  std::vector<double> v;
  std::string linha;
  std::istringstream in{std::string(texto)};
  while (std::getline(in, linha)) {
    const auto t = texto::aparar(linha);
    if (t.empty()) continue;
    double x;
    if (!texto::lerDouble(t, x) || !std::isfinite(x)) return std::nullopt;
    v.push_back(x);
  }
  if (v.size() < 6) return std::nullopt;
  const double A = v[0], D = v[1], B = v[2], E = v[3], C = v[4], F = v[5];
  if (A * E - B * D == 0) return std::nullopt;
  return Georreferencia{A, B, C - 0.5 * (A + B), D, E, F - 0.5 * (D + E), std::nullopt};
}

std::optional<Georreferencia> procurarArquivoDeMundo(const std::string& caminho) {
  const auto ponto = caminho.find_last_of('.');
  const auto barra = caminho.find_last_of("/\\");
  if (ponto == std::string::npos || (barra != std::string::npos && ponto < barra)) return std::nullopt;
  const std::string base = caminho.substr(0, ponto), ext = caminho.substr(ponto + 1);
  std::vector<std::string> candidatos;
  if (ext.size() >= 3) {
    // Convenção: primeira e última letra da extensão + "w" (tif → tfw, jpg → jgw, png → pgw), ou extensão + "w".
    candidatos.push_back(base + "." + ext.substr(0, 1) + ext.substr(ext.size() - 1) + "w");
    candidatos.push_back(base + "." + ext + "w");
  }
  candidatos.push_back(base + ".wld");
  for (auto c : candidatos) {
    for (int caixa = 0; caixa < 2; ++caixa) {
      if (caixa == 1) {
        for (size_t i = ponto + 1; i < c.size(); ++i) c[i] = char(std::toupper(static_cast<unsigned char>(c[i])));
      }
      std::ifstream f(c, std::ios::binary);
      if (!f) continue;
      std::ostringstream s;
      s << f.rdbuf();
      if (auto g = lerArquivoDeMundo(s.str())) return g;
    }
  }
  return std::nullopt;
}

}  // namespace alvs::raster
