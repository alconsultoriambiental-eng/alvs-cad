#pragma once
// Georreferência de imagens: onde cada pixel cai no terreno.
// Lê as tags GeoTIFF (ModelPixelScale, ModelTiepoint, ModelTransformation e a chave do EPSG) direto do
// cabeçalho TIFF, sem biblioteca externa, e o arquivo de mundo (.tfw, .jgw, .pgw, .wld) que acompanha
// TIFF, JPG e PNG. Os pixels em si são lidos pela interface.

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "alvs/geometria/poligono.hpp"

namespace alvs::raster {

/// Transformação afim de pixel para terreno, com (coluna, linha) contados a partir do CANTO de cima à
/// esquerda da imagem (0,0 = canto; 0,5 0,5 = centro do primeiro pixel):
///   x = a·col + b·lin + c;   y = d·col + e·lin + f.
struct Georreferencia {
  double a = 1, b = 0, c = 0, d = 0, e = -1, f = 0;
  std::optional<int> epsg;

  geo::Vec2 terreno(double col, double lin) const { return {a * col + b * lin + c, d * col + e * lin + f}; }
  /// Caixa envolvente da imagem de largura × altura pixels.
  geo::Caixa extensao(int largura, int altura) const;
  /// Tamanho do pixel no terreno (média dos dois eixos).
  double tamanhoPixel() const;
};

/// Imagem sem georreferência: 1 pixel = 1 unidade, canto de baixo à esquerda na origem.
Georreferencia semGeorreferencia(int altura);

struct CabecalhoTiff {
  bool ok = false;
  std::string erro;
  int largura = 0, altura = 0;
  std::optional<Georreferencia> geo;  ///< presente quando o TIFF é GeoTIFF
};

/// Lê `n` bytes a partir de `posicao` para `destino`; devolve false se o arquivo acabar antes.
using LeitorBytes = std::function<bool(std::uint64_t posicao, std::size_t n, unsigned char* destino)>;

/// Cabeçalho de um TIFF clássico (II ou MM). BigTIFF ainda não é aceito e volta com erro explicativo.
CabecalhoTiff lerCabecalhoTiff(const LeitorBytes& ler);
CabecalhoTiff lerCabecalhoTiff(std::string_view bytes);
CabecalhoTiff lerCabecalhoTiffArquivo(const std::string& caminho);

/// Arquivo de mundo: seis números, um por linha (A, D, B, E, C, F), com C e F no CENTRO do primeiro pixel.
std::optional<Georreferencia> lerArquivoDeMundo(std::string_view texto);
/// Procura o arquivo de mundo ao lado da imagem (foto.tfw, foto.tifw, foto.wld, foto.jgw, foto.pgw...).
std::optional<Georreferencia> procurarArquivoDeMundo(const std::string& caminhoImagem);

/// EPSG de coordenadas geográficas em graus (SIRGAS 2000 = 4674, WGS 84 = 4326 e afins)?
bool epsgGeografico(int epsg);

}  // namespace alvs::raster
