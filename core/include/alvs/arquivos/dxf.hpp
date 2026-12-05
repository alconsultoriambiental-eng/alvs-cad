#pragma once
// DXF ASCII: leitura de R12 a 2018 e gravação em R12, escritos a partir da especificação pública
// (AutoCAD DXF Reference). Sem código de terceiros.
//
// Lidos: LINE, POINT, CIRCLE, ARC, LWPOLYLINE, POLYLINE/VERTEX/SEQEND (2D e 3D), TEXT, MTEXT e a tabela de camadas.
// Os demais tipos são contados em `ignorados`, para o usuário saber o que ficou de fora.

#include <map>
#include <string>
#include <string_view>

#include "alvs/documento/documento.hpp"

namespace alvs::dxf {

struct Relatorio {
  bool ok = false;
  std::string erro;
  std::string versao;  ///< $ACADVER (AC1009 = R12, AC1015 = 2000, AC1032 = 2018...)
  size_t lidas = 0;
  std::map<std::string, size_t> ignorados;
  bool cp1252 = false;  ///< textos convertidos de Windows-1252 para UTF-8
};

/// Lê o conteúdo de um DXF para o documento (que é esvaziado antes). Não entra no histórico de desfazer.
Relatorio ler(std::string_view conteudo, doc::Documento& d);
Relatorio lerArquivo(const std::string& caminho, doc::Documento& d);

/// Grava o documento em DXF R12 (abre em qualquer CAD), textos em Windows-1252.
std::string gravarR12(const doc::Documento& d);
bool gravarArquivo(const std::string& caminho, const doc::Documento& d, std::string* erro = nullptr);

}  // namespace alvs::dxf
