#pragma once
// Projeto do ALVS CAD (.alvs): guarda tudo o que o DXF R12 não guarda — atributos de GIS, imagens de fundo,
// fuso UTM — com coordenadas em precisão total (17 algarismos), num texto de uma linha por registro,
// campos separados por tabulação. Lido em fluxo, sem montar o arquivo inteiro na memória.
//
//   ALVSCAD 1
//   FUSO     23  S
//   CAMADA   nome  cor  visível  travada
//   IMAGEM   caminho  largura  altura  visível  a b c d e f  epsg
//   PONTO / LINHA / POLI / CIRC / ARCO / TEXTO  camada  cor  geometria...
//   ATR      chave  valor        (atributo do objeto anterior)
//
// Tipos de linha desconhecidos são pulados com aviso, para que versões novas abram em versões antigas.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "alvs/documento/documento.hpp"
#include "alvs/geodesia/utm.hpp"

namespace alvs::projeto {

struct Extras {
  std::optional<int> fuso;
  geodesia::Hemisferio hemisferio = geodesia::Hemisferio::Sul;
};

struct Relatorio {
  bool ok = false;
  std::string erro;
  size_t objetos = 0, imagens = 0;
  std::vector<std::string> avisos;
};

/// `pastaDoProjeto`: caminhos de imagem dentro dela são gravados relativos, para o projeto poder mudar de lugar.
std::string gravar(const doc::Documento& d, const Extras& x, const std::string& pastaDoProjeto = {});
bool gravarArquivo(const std::string& caminho, const doc::Documento& d, const Extras& x, std::string* erro = nullptr);

/// Esvazia o documento e lê o projeto (sem entrar no histórico de desfazer).
Relatorio ler(std::string_view conteudo, doc::Documento& d, Extras& x, const std::string& pastaDoProjeto = {});
Relatorio lerArquivo(const std::string& caminho, doc::Documento& d, Extras& x);

}  // namespace alvs::projeto
