#pragma once
// Arquivos de pontos de topografia, RTK e estação total (CSV ou TXT).
// Separador ; , tabulação ou espaço; vírgula ou ponto decimal; colunas PNEZD, PENZD, NEZD ou ENZD,
// detectadas sozinhas (o Norte do hemisfério sul tem 7 dígitos; o Este fica entre 160 e 840 km).
// Portado de pontos.js do ALVS Infra 0.3.

#include <string>
#include <string_view>
#include <vector>

#include "alvs/documento/documento.hpp"

namespace alvs::levantamento {

enum class FormatoPontos { Auto, PNEZD, PENZD, NEZD, ENZD };
const char* nomeFormato(FormatoPontos f);

struct PontoLevantado {
  std::string id;  ///< nome do ponto (numerado em sequência quando o arquivo não traz)
  double e = 0, n = 0, z = 0;
  std::string descricao;  ///< código do ponto
};

struct LeituraPontos {
  std::vector<PontoLevantado> pontos;  ///< sem os repetidos na mesma posição
  FormatoPontos formato = FormatoPontos::PNEZD;
  std::string separador;  ///< ";", ",", "tab" ou "espaço"
  size_t lidos = 0, ignoradas = 0, repetidos = 0, conflitos = 0;  ///< conflitos: repetidos com cota diferente
  std::vector<std::string> avisos;
};

LeituraPontos lerPontos(std::string_view texto, FormatoPontos formato = FormatoPontos::Auto);

/// Texto PNEZD com ponto decimal e vírgula separadora (o que o Civil 3D importa), cabeçalho comentado com #.
std::string pontosParaCsv(const std::vector<PontoLevantado>& pontos);

/// Põe os pontos no desenho (uma transação: U desfaz a importação inteira), como objetos Ponto com cota,
/// e o nome e a descrição como atributos (PONTO, DESCRICAO). A camada é criada se não existir.
size_t inserirPontos(doc::Documento& d, const std::vector<PontoLevantado>& pontos, const std::string& camada = "PONTOS");

/// Os objetos Ponto do desenho (todos, ou só os de `ids` quando não vazio) como pontos levantados,
/// com o nome e a descrição dos atributos PONTO e DESCRICAO (ou numerados, se não houver).
std::vector<PontoLevantado> pontosDoDesenho(const doc::Documento& d, const std::vector<doc::Id>& ids = {});

}  // namespace alvs::levantamento
