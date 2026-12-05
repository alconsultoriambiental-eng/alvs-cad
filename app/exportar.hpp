#pragma once
// Saída impressa do desenho numa folha: PDF (vetorial, para imprimir e enviar), SVG (vetorial, núcleo)
// e PNG (imagem). PDF e PNG são desenhados com QPainter em milímetros de papel; o SVG vem do núcleo.

#include <QString>

#include "alvs/arquivos/folha.hpp"
#include "alvs/documento/documento.hpp"

namespace saida {

enum class Formato { Pdf, Svg, Png };

/// Formato pela extensão do arquivo (.pdf, .svg, .png); PDF quando não reconhece.
Formato formatoDe(const QString& caminho);

/// Grava a folha. `dpi` vale só para PNG. Devolve false e preenche `erro` em caso de falha.
bool exportar(const QString& caminho, const alvs::doc::Documento& d, const alvs::folha::Enquadramento& e,
              Formato f, QString* erro = nullptr, int dpi = 200);

}  // namespace saida
