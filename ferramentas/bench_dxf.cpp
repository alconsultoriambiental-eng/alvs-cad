// Medição de desempenho do núcleo (Portão 1 do roadmap).
// Uso: alvs_bench [entidades]           gera um desenho sintético, grava e lê o DXF, e mede cada etapa
//      alvs_bench --ler arquivo.dxf     mede só a leitura de um DXF real

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "alvs/arquivos/dxf.hpp"

using namespace alvs;
using Relogio = std::chrono::steady_clock;

namespace {

double segundos(Relogio::time_point a, Relogio::time_point b) { return std::chrono::duration<double>(b - a).count(); }

void relatar(const char* etapa, double s, size_t n) {
  std::printf("%-28s %8.3f s   %12.0f entidades/s\n", etapa, s, s > 0 ? double(n) / s : 0.0);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 3 && std::strcmp(argv[1], "--ler") == 0) {
    doc::Documento d;
    const auto t0 = Relogio::now();
    const auto r = dxf::lerArquivo(argv[2], d);
    const auto t1 = Relogio::now();
    if (!r.ok) { std::fprintf(stderr, "%s\n", r.erro.c_str()); return 1; }
    std::printf("Arquivo %s (%s): %zu entidades lidas\n", argv[2], r.versao.c_str(), r.lidas);
    relatar("Leitura do DXF", segundos(t0, t1), r.lidas);
    for (const auto& [tipo, n] : r.ignorados) std::printf("  ignorado: %s × %zu\n", tipo.c_str(), n);
    return 0;
  }

  const size_t n = argc > 1 ? size_t(std::strtoull(argv[1], nullptr, 10)) : 1000000;
  doc::Documento d;
  const auto t0 = Relogio::now();
  // Desenho sintético: malha de linhas e polilinhas em coordenadas UTM, como uma planta topográfica densa.
  unsigned semente = 7;
  auto aleatorio = [&] { semente = semente * 1103515245u + 12345u; return double((semente >> 8) & 0xFFFF) / 65535.0; };
  for (size_t i = 0; i < n; ++i) {
    doc::Entidade e;
    const double x = 500000 + aleatorio() * 5000, y = 9400000 + aleatorio() * 5000;
    if (i % 4 == 3) {
      e.camada = "CURVAS";
      e.g = doc::Polilinha{{{x, y}, {x + 3, y + 1}, {x + 6, y + 0.5}, {x + 9, y + 2}}, {}, false, 120};
    } else {
      e.camada = i % 2 ? "LEVANTAMENTO" : "PROJETO";
      e.g = doc::Linha{{x, y}, {x + aleatorio() * 20, y + aleatorio() * 20}};
    }
    d.carregar(std::move(e));
  }
  const auto t1 = Relogio::now();
  const std::string conteudo = dxf::gravarR12(d);
  const auto t2 = Relogio::now();
  doc::Documento lido;
  const auto r = dxf::ler(conteudo, lido);
  const auto t3 = Relogio::now();
  const auto ext = lido.extensao();
  const auto t4 = Relogio::now();

  // Índice espacial: construção na primeira consulta e consultas pequenas (como um clique ou a aderência).
  const auto t5 = Relogio::now();
  size_t achados = 0;
  geo::Caixa um;
  um.incluir({502500, 9402500});
  um.incluir({502501, 9402501});
  lido.naRegiao(um, [&](const doc::Entidade&) { ++achados; });
  const auto t6 = Relogio::now();
  for (int k = 0; k < 10000; ++k) {
    geo::Caixa c;
    const double x = 500000 + (k * 37 % 5000), y = 9400000 + (k * 91 % 5000);
    c.incluir({x, y});
    c.incluir({x + 2, y + 2});
    lido.naRegiao(c, [&](const doc::Entidade&) { ++achados; });
  }
  const auto t7 = Relogio::now();

  std::printf("Desenho sintético: %zu entidades, DXF R12 de %.1f MB\n", n, double(conteudo.size()) / 1e6);
  relatar("Criação no documento", segundos(t0, t1), n);
  relatar("Gravação DXF R12", segundos(t1, t2), n);
  relatar("Leitura DXF", segundos(t2, t3), r.lidas);
  relatar("Extensão (caixa envolvente)", segundos(t3, t4), r.lidas);
  std::printf("Extensão: %.1f × %.1f m\n", ext.largura(), ext.altura());
  relatar("Índice espacial (construção)", segundos(t5, t6), r.lidas);
  std::printf("%-28s %8.1f µs por consulta (%zu objetos achados)\n", "Consulta de 2 × 2 m", segundos(t6, t7) * 1e6 / 10000, achados);
  const double meta = 10.0 * double(n) / 1e6;
  std::printf("Meta do Portão 1: ler 1 milhão de entidades em menos de 10 s → %s\n",
              segundos(t2, t3) <= meta ? "ATINGIDA" : "NÃO ATINGIDA");
  return r.ok && r.lidas == n ? 0 : 1;
}
