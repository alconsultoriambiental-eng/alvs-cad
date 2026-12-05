#include "alvs/compressao/zip.hpp"

#include <array>
#include <cstring>

namespace alvs::zip {

// ------------------------------------------------------------------ CRC-32 (polinômio 0xEDB88320)

std::uint32_t crc32(std::string_view d) {
  static const auto tabela = [] {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
      std::uint32_t c = i;
      for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      t[i] = c;
    }
    return t;
  }();
  std::uint32_t c = 0xFFFFFFFFu;
  for (unsigned char b : d) c = tabela[(c ^ b) & 0xFF] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

// ------------------------------------------------------------------ DEFLATE

namespace {

struct Bits {
  std::string_view d;
  std::size_t pos = 0;  // byte
  std::uint32_t buf = 0;
  int n = 0;
  bool fim = false;

  int bit() {
    if (n == 0) {
      if (pos >= d.size()) { fim = true; return 0; }
      buf = static_cast<unsigned char>(d[pos++]);
      n = 8;
    }
    const int b = int(buf & 1);
    buf >>= 1;
    --n;
    return b;
  }
  std::uint32_t bits(int k) {
    std::uint32_t v = 0;
    for (int i = 0; i < k; ++i) v |= std::uint32_t(bit()) << i;
    return v;
  }
  void alinhar() { n = 0; }
};

/// Tabela de Huffman canônica: contagem por comprimento e símbolos ordenados.
struct Huffman {
  std::array<std::uint16_t, 16> contagem{};
  std::vector<std::uint16_t> simbolos;

  bool montar(const std::uint8_t* comprimentos, int n) {
    contagem.fill(0);
    for (int i = 0; i < n; ++i) ++contagem[comprimentos[i]];
    contagem[0] = 0;
    int sobra = 1;
    for (int l = 1; l < 16; ++l) {
      sobra <<= 1;
      sobra -= contagem[l];
      if (sobra < 0) return false;  // código superdimensionado
    }
    std::array<std::uint16_t, 16> desloc{};
    for (int l = 1; l < 15; ++l) desloc[l + 1] = std::uint16_t(desloc[l] + contagem[l]);
    simbolos.assign(std::size_t(n), 0);
    for (int i = 0; i < n; ++i)
      if (comprimentos[i]) simbolos[desloc[comprimentos[i]]++] = std::uint16_t(i);
    return true;
  }
  int decodificar(Bits& b) const {
    int codigo = 0, primeiro = 0, indice = 0;
    for (int l = 1; l < 16; ++l) {
      codigo |= b.bit();
      const int c = contagem[l];
      if (codigo - c < primeiro) return simbolos[std::size_t(indice + (codigo - primeiro))];
      indice += c;
      primeiro = (primeiro + c) << 1;
      codigo <<= 1;
      if (b.fim) return -1;
    }
    return -1;
  }
};

constexpr std::uint16_t BASE_COMP[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr std::uint8_t EXTRA_COMP[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr std::uint16_t BASE_DIST[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
constexpr std::uint8_t EXTRA_DIST[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

bool bloco(Bits& b, std::string& out, const Huffman& lit, const Huffman& dist, std::size_t limite) {
  while (true) {
    const int s = lit.decodificar(b);
    if (s < 0 || b.fim) return false;
    if (s < 256) {
      if (out.size() >= limite) return false;
      out += char(s);
    } else if (s == 256) {
      return true;
    } else {
      const int i = s - 257;
      if (i >= 29) return false;
      const std::size_t comp = BASE_COMP[i] + b.bits(EXTRA_COMP[i]);
      const int ds = dist.decodificar(b);
      if (ds < 0 || ds >= 30) return false;
      const std::size_t d = BASE_DIST[ds] + b.bits(EXTRA_DIST[ds]);
      if (d > out.size() || out.size() + comp > limite || b.fim) return false;
      const std::size_t ini = out.size() - d;
      for (std::size_t k = 0; k < comp; ++k) out += out[ini + k];  // pode sobrepor: copia byte a byte
    }
  }
}

}  // namespace

std::optional<std::string> inflar(std::string_view dados, std::size_t limite) {
  Bits b{dados};
  std::string out;
  bool ultimo = false;
  while (!ultimo) {
    ultimo = b.bit() != 0;
    const std::uint32_t tipo = b.bits(2);
    if (b.fim) return std::nullopt;
    if (tipo == 0) {
      b.alinhar();
      if (b.pos + 4 > dados.size()) return std::nullopt;
      const auto* u = reinterpret_cast<const unsigned char*>(dados.data() + b.pos);
      const std::size_t len = std::size_t(u[0] | u[1] << 8), nlen = std::size_t(u[2] | u[3] << 8);
      if ((len ^ 0xFFFF) != nlen || b.pos + 4 + len > dados.size() || out.size() + len > limite) return std::nullopt;
      out.append(dados.data() + b.pos + 4, len);
      b.pos += 4 + len;
    } else if (tipo == 1) {
      static const auto fixas = [] {
        std::pair<Huffman, Huffman> h;
        std::uint8_t c[288];
        for (int i = 0; i < 144; ++i) c[i] = 8;
        for (int i = 144; i < 256; ++i) c[i] = 9;
        for (int i = 256; i < 280; ++i) c[i] = 7;
        for (int i = 280; i < 288; ++i) c[i] = 8;
        h.first.montar(c, 288);
        std::uint8_t dd[30];
        std::memset(dd, 5, sizeof dd);
        h.second.montar(dd, 30);
        return h;
      }();
      if (!bloco(b, out, fixas.first, fixas.second, limite)) return std::nullopt;
    } else if (tipo == 2) {
      const int hlit = int(b.bits(5)) + 257, hdist = int(b.bits(5)) + 1, hclen = int(b.bits(4)) + 4;
      static const int ordem[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
      std::uint8_t cc[19] = {};
      for (int i = 0; i < hclen; ++i) cc[ordem[i]] = std::uint8_t(b.bits(3));
      Huffman hc;
      if (!hc.montar(cc, 19)) return std::nullopt;
      std::uint8_t comp[320] = {};
      int i = 0;
      while (i < hlit + hdist) {
        const int s = hc.decodificar(b);
        if (s < 0 || b.fim) return std::nullopt;
        if (s < 16) { comp[i++] = std::uint8_t(s); continue; }
        int rep = 0;
        std::uint8_t v = 0;
        if (s == 16) {
          if (i == 0) return std::nullopt;
          v = comp[i - 1];
          rep = 3 + int(b.bits(2));
        } else if (s == 17) {
          rep = 3 + int(b.bits(3));
        } else {
          rep = 11 + int(b.bits(7));
        }
        if (i + rep > hlit + hdist) return std::nullopt;
        while (rep--) comp[i++] = v;
      }
      if (comp[256] == 0) return std::nullopt;  // sem símbolo de fim de bloco
      Huffman lit, dist;
      if (!lit.montar(comp, hlit) || !dist.montar(comp + hlit, hdist)) return std::nullopt;
      if (!bloco(b, out, lit, dist, limite)) return std::nullopt;
    } else {
      return std::nullopt;
    }
  }
  return out;
}

// ------------------------------------------------------------------ ZIP

namespace {
std::uint32_t le(const std::string& s, std::size_t p, int n) {
  std::uint32_t v = 0;
  for (int i = 0; i < n; ++i) v |= std::uint32_t(static_cast<unsigned char>(s[p + std::size_t(i)])) << (8 * i);
  return v;
}
}  // namespace

Arquivo::Arquivo(std::string conteudo) : dados_(std::move(conteudo)) {
  // Fim do diretório central: assinatura 0x06054b50 nos últimos 64 KiB + 22 bytes.
  if (dados_.size() < 22) { erro_ = "Arquivo curto demais para ser ZIP."; return; }
  std::size_t fim = std::string::npos;
  const std::size_t menor = dados_.size() > 65557 ? dados_.size() - 65557 : 0;
  for (std::size_t p = dados_.size() - 22 + 1; p-- > menor;)
    if (le(dados_, p, 4) == 0x06054b50u) { fim = p; break; }
  if (fim == std::string::npos) { erro_ = "Não é um arquivo ZIP (fim do diretório não encontrado)."; return; }
  const std::size_t n = le(dados_, fim + 10, 2);
  std::size_t p = le(dados_, fim + 16, 4);
  if (le(dados_, fim + 16, 4) == 0xFFFFFFFFu) { erro_ = "ZIP64 ainda não é aceito."; return; }
  for (std::size_t i = 0; i < n; ++i) {
    if (p + 46 > dados_.size() || le(dados_, p, 4) != 0x02014b50u) { erro_ = "Diretório do ZIP danificado."; return; }
    Entrada e;
    e.metodo = std::uint16_t(le(dados_, p + 10, 2));
    e.crc = le(dados_, p + 16, 4);
    e.tamanhoComprimido = le(dados_, p + 20, 4);
    e.tamanho = le(dados_, p + 24, 4);
    const std::size_t ln = le(dados_, p + 28, 2), lx = le(dados_, p + 30, 2), lc = le(dados_, p + 32, 2);
    e.posicaoCabecalho = le(dados_, p + 42, 4);
    if (p + 46 + ln > dados_.size()) { erro_ = "Diretório do ZIP danificado."; return; }
    e.nome = dados_.substr(p + 46, ln);
    entradas_.push_back(std::move(e));
    p += 46 + ln + lx + lc;
  }
}

std::optional<std::string> Arquivo::extrair(const Entrada& e) const {
  const std::size_t p = e.posicaoCabecalho;
  if (p + 30 > dados_.size() || le(dados_, p, 4) != 0x04034b50u) return std::nullopt;
  const std::size_t ini = p + 30 + le(dados_, p + 26, 2) + le(dados_, p + 28, 2);
  if (ini > dados_.size() || e.tamanhoComprimido > dados_.size() - ini) return std::nullopt;
  const std::string_view bruto(dados_.data() + ini, std::size_t(e.tamanhoComprimido));
  std::optional<std::string> r;
  if (e.metodo == 0) r = std::string(bruto);
  else if (e.metodo == 8) r = inflar(bruto, std::size_t(e.tamanho) + 1);
  if (!r || r->size() != e.tamanho || crc32(*r) != e.crc) return std::nullopt;
  return r;
}

std::optional<std::string> Arquivo::extrair(std::string_view nome) const {
  for (const auto& e : entradas_)
    if (e.nome == nome) return extrair(e);
  return std::nullopt;
}

}  // namespace alvs::zip
