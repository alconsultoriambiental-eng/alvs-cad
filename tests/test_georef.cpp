// Georreferência de imagens: tags GeoTIFF (lidas sem biblioteca externa) e arquivo de mundo.

#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

#include "alvs/raster/georef.hpp"
#include "teste.hpp"

using namespace alvs;
using namespace alvs::raster;

namespace {
const std::string DADOS = ALVS_DADOS_TESTE;
}

TESTE("GeoTIFF: escala e ponto de amarração (little-endian, PixelIsArea)") {
  const auto c = lerCabecalhoTiffArquivo(DADOS + "/geo_area.tif");
  VERIFICA(c.ok);
  VERIFICA(c.largura == 4 && c.altura == 3);
  VERIFICA(c.geo.has_value());
  if (!c.geo) return;
  PERTO(c.geo->a, 0.5, 0);
  PERTO(c.geo->e, -0.5, 0);
  PERTO(c.geo->c, 500000.0, 0);
  PERTO(c.geo->f, 9400000.0, 0);
  VERIFICA(c.geo->epsg == 31983);  // SIRGAS 2000 / UTM 23S
  const auto ext = c.geo->extensao(c.largura, c.altura);
  PERTO(ext.max.x, 500002.0, 1e-9);
  PERTO(ext.min.y, 9399998.5, 1e-9);
  PERTO(c.geo->tamanhoPixel(), 0.5, 1e-12);
}

TESTE("GeoTIFF: big-endian e PixelIsPoint levam a origem ao canto do pixel") {
  const auto c = lerCabecalhoTiffArquivo(DADOS + "/geo_ponto_mm.tif");
  VERIFICA(c.ok && c.geo.has_value());
  if (!c.geo) return;
  PERTO(c.geo->c, 500000.0 - 0.25, 1e-9);
  PERTO(c.geo->f, 9400000.0 + 0.25, 1e-9);
}

TESTE("GeoTIFF: matriz de transformação com giro, e EPSG geográfico") {
  const auto c = lerCabecalhoTiffArquivo(DADOS + "/geo_matriz.tif");
  VERIFICA(c.ok && c.geo.has_value());
  if (!c.geo) return;
  PERTO(c.geo->a, 2 * std::cos(geo::rad(30)), 1e-12);
  PERTO(c.geo->b, -2 * std::sin(geo::rad(30)), 1e-12);
  PERTO(c.geo->c, 300000.0, 0);
  PERTO(c.geo->f, 7000000.0, 0);
  VERIFICA(c.geo->epsg == 4674 && epsgGeografico(4674) && !epsgGeografico(31983));
}

TESTE("BigTIFF (acima de 4 GB): little-endian com amarração e big-endian com matriz") {
  const auto c = lerCabecalhoTiffArquivo(DADOS + "/geo_big.tif");
  VERIFICA(c.ok && c.largura == 4 && c.altura == 3 && c.geo.has_value());
  if (c.geo) {
    PERTO(c.geo->a, 0.5, 0);
    PERTO(c.geo->c, 500000.0, 0);
    PERTO(c.geo->f, 9400000.0, 0);
    VERIFICA(c.geo->epsg == 31983);
  }
  const auto m = lerCabecalhoTiffArquivo(DADOS + "/geo_big_mm.tif");
  VERIFICA(m.ok && m.largura == 4 && m.geo.has_value());
  if (m.geo) {
    PERTO(m.geo->b, -2 * std::sin(geo::rad(30)), 1e-12);
    PERTO(m.geo->f, 7000000.0, 0);
    VERIFICA(m.geo->epsg == 4674);
  }
}

TESTE("TIFF: arquivos inválidos e cortados dão erro claro, sem travar") {
  VERIFICA(!lerCabecalhoTiff(std::string_view("abc")).ok);
  VERIFICA(lerCabecalhoTiff(std::string_view("XX*\0\0\0\0\0", 8)).erro == "Não é um arquivo TIFF.");
  VERIFICA(!lerCabecalhoTiff(std::string_view("II+\0\x08\0\0\0", 8)).ok);              // BigTIFF sem diretório
  VERIFICA(lerCabecalhoTiff(std::string_view("II+\0\x04\0\0\0", 8)).erro == "Cabeçalho BigTIFF inválido.");
  // Deslocamento do diretório apontando para fora do arquivo.
  VERIFICA(!lerCabecalhoTiff(std::string_view("II*\0\xff\xff\0\0", 8)).ok);
  // Arquivos reais cortados em todos os tamanhos: sem leitura além do fim (TIFF e BigTIFF).
  for (const char* nome : {"/geo_big.tif", "/geo_big_mm.tif"}) {
    std::ifstream f(DADOS + nome, std::ios::binary);
    const std::string tudo((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    for (size_t k = 0; k < tudo.size(); ++k) lerCabecalhoTiff(std::string_view(tudo.data(), k));
  }
  // Arquivo real cortado pela metade: sem leitura além do fim.
  std::ifstream f(DADOS + "/geo_area.tif", std::ios::binary);
  std::string tudo((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  for (size_t n = 0; n < tudo.size(); n += 7) (void)lerCabecalhoTiff(std::string_view(tudo.data(), n));
  VERIFICA(lerCabecalhoTiff(std::string_view(tudo)).ok);
  // TIFF comum (sem tags GeoTIFF): lê o tamanho e fica sem georreferência.
  VERIFICA(!lerCabecalhoTiffArquivo(DADOS + "/nao_existe.tif").ok);
}

TESTE("Arquivo de mundo: centro do primeiro pixel vira canto; procura .tfw ao lado da imagem") {
  const auto g = lerArquivoDeMundo("0.5\n0\n0\n-0.5\n500000.25\n9399999.75\n");
  VERIFICA(g.has_value());
  if (g) {
    PERTO(g->c, 500000.0, 1e-9);
    PERTO(g->f, 9400000.0, 1e-9);
    PERTO(g->e, -0.5, 0);
  }
  VERIFICA(!lerArquivoDeMundo("1\n0\n0\n"));
  VERIFICA(!lerArquivoDeMundo("1\n0\n0\nx\n0\n0\n"));

  const std::string base = "alvs_teste_mundo";
  { std::ofstream(base + ".jpg") << "x"; }
  { std::ofstream(base + ".jgw") << "2\n0\n0\n-2\n101\n199\n"; }
  const auto j = procurarArquivoDeMundo(base + ".jpg");
  VERIFICA(j.has_value());
  if (j) {
    PERTO(j->c, 100.0, 1e-9);
    PERTO(j->f, 200.0, 1e-9);
  }
  std::remove((base + ".jpg").c_str());
  std::remove((base + ".jgw").c_str());
  VERIFICA(!procurarArquivoDeMundo(base + ".jpg"));
}

#include "alvs/documento/documento.hpp"

TESTE("Documento: imagens de fundo entram na extensão e saem ao limpar") {
  doc::Documento d;
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{500001, 9399999}, {500001.5, 9399999.5}}});
  const auto c = lerCabecalhoTiffArquivo(DADOS + "/geo_area.tif");
  const auto rev = d.revisao();
  d.adicionarImagem({DADOS + "/geo_area.tif", c.largura, c.altura, *c.geo, true});
  VERIFICA(d.revisao() != rev);
  const auto ext = d.extensao();
  PERTO(ext.min.x, 500000.0, 1e-9);
  PERTO(ext.max.y, 9400000.0, 1e-9);
  VERIFICA(d.removerImagem(0) && !d.removerImagem(0));
  d.adicionarImagem({DADOS + "/geo_area.tif", c.largura, c.altura, *c.geo, true});
  d.limpar();
  VERIFICA(d.imagens().empty());
}
