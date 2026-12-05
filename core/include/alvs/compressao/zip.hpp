#pragma once
// Descompressão DEFLATE (RFC 1951) e leitura de arquivos ZIP (APPNOTE da PKWARE), sem zlib.
// Serve para KMZ (KML compactado) e, adiante, para outros formatos que são ZIP por dentro.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace alvs::zip {

/// Descomprime um fluxo DEFLATE puro (sem cabeçalho zlib). `limite` protege contra "bombas" de compressão.
std::optional<std::string> inflar(std::string_view dados, std::size_t limite = std::size_t(1) << 31);

struct Entrada {
  std::string nome;
  std::uint16_t metodo = 0;  ///< 0 = guardado, 8 = DEFLATE
  std::uint32_t crc = 0;
  std::uint64_t tamanhoComprimido = 0, tamanho = 0, posicaoCabecalho = 0;
};

class Arquivo {
 public:
  /// Lê o diretório central. `ok()` diz se deu certo; `erro()` explica.
  explicit Arquivo(std::string conteudo);
  bool ok() const { return erro_.empty(); }
  const std::string& erro() const { return erro_; }
  const std::vector<Entrada>& entradas() const { return entradas_; }
  /// Conteúdo descomprimido de uma entrada, conferido pelo CRC-32.
  std::optional<std::string> extrair(const Entrada& e) const;
  std::optional<std::string> extrair(std::string_view nome) const;

 private:
  std::string dados_, erro_;
  std::vector<Entrada> entradas_;
};

std::uint32_t crc32(std::string_view dados);

}  // namespace alvs::zip
