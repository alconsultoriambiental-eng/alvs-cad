// DEFLATE e ZIP próprios, conferidos contra fluxos gerados pelo zlib (níveis 1 e 9, bloco fixo) e um KMZ.

#include <fstream>
#include <sstream>

#include "alvs/compressao/zip.hpp"
#include "alvs/gis/importar.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
std::string ler(const std::string& caminho) {
  std::ifstream f(caminho, std::ios::binary);
  std::ostringstream s;
  s << f.rdbuf();
  return s.str();
}
const std::string DADOS = ALVS_DADOS_TESTE;
}  // namespace

TESTE("CRC-32: valores de referência") {
  VERIFICA(zip::crc32("") == 0);
  VERIFICA(zip::crc32("123456789") == 0xCBF43926u);
}

TESTE("DEFLATE: texto, dados aleatórios (blocos guardados), repetição longa e vazio, nos níveis 1 e 9") {
  struct Caso {
    const char* nome;
    std::size_t tamanho;
    std::uint32_t crc;
  };
  const Caso casos[] = {
      {"texto", 69416u, 0x01539ba6u},
      {"aleatorio", 5000u, 0x42f2d61cu},
      {"repetido", 80000u, 0xc766eb47u},
      {"vazio", 0u, 0x00000000u},
  };
  for (const auto& c : casos) {
    for (int nivel : {1, 9}) {
      const auto r = zip::inflar(ler(DADOS + "/zip/" + c.nome + "_" + std::to_string(nivel) + ".deflate"));
      VERIFICA(r.has_value());
      if (r) VERIFICA(r->size() == c.tamanho && zip::crc32(*r) == c.crc);
    }
  }
  const auto fixo = zip::inflar(ler(DADOS + "/zip/texto_fixo.deflate"));
  VERIFICA(fixo && zip::crc32(*fixo) == 0x01539ba6u);
}

TESTE("DEFLATE: dados danificados ou cortados falham sem travar, e o limite de tamanho é respeitado") {
  const std::string bom = ler(DADOS + "/zip/texto_9.deflate");
  VERIFICA(!zip::inflar(bom, 1000).has_value());  // passaria de 1000 bytes
  for (std::size_t n = 0; n < bom.size(); n += 997) (void)zip::inflar(std::string_view(bom.data(), n));
  std::string ruim = bom;
  for (std::size_t i = 100; i < ruim.size(); i += 131) ruim[i] = char(ruim[i] ^ 0x5A);
  const auto r = zip::inflar(ruim);
  VERIFICA(!r || zip::crc32(*r) != 0x01539ba6u);
  VERIFICA(!zip::inflar(std::string_view("\x07", 1)).has_value());  // tipo de bloco 3 (reservado)
}

TESTE("ZIP e KMZ: diretório, entrada guardada e comprimida, e importação do doc.kml") {
  zip::Arquivo z(ler(DADOS + "/gis/exemplo.kmz"));
  VERIFICA(z.ok() && z.entradas().size() == 2);
  const auto png = z.extrair("files/icone.png");
  VERIFICA(png && png->substr(1, 3) == "PNG");
  VERIFICA(z.extrair("doc.kml").has_value());
  VERIFICA(!z.extrair("nao_existe").has_value());
  VERIFICA(!zip::Arquivo("isto não é zip").ok());

  doc::Documento d;
  const auto r = gis::importarArquivo(DADOS + "/gis/exemplo.kmz", d);
  VERIFICA(r.ok && r.formato == "KMZ" && r.criadas == 2);
  VERIFICA(d.entidades()[0].atributos[0].second == "Nascente São João");
}
