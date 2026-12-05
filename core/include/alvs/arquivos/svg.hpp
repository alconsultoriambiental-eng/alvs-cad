#pragma once
// Exportação em SVG (gráfico vetorial da web, abre no navegador, Inkscape e Illustrator), em milímetros
// reais de papel: impresso a 100 %, a escala 1:N confere com a régua. Cada camada vira um grupo.

#include <string>

#include "alvs/arquivos/folha.hpp"
#include "alvs/documento/documento.hpp"

namespace alvs::svg {

struct Opcoes {
  double espessura = 0.25;  ///< mm, traço de todas as linhas
  bool fundoBranco = true;  ///< cor 7 sai preta
};

std::string gravar(const doc::Documento& d, const folha::Enquadramento& e, const Opcoes& o = {});
bool gravarArquivo(const std::string& caminho, const doc::Documento& d, const folha::Enquadramento& e,
                   const Opcoes& o = {}, std::string* erro = nullptr);

}  // namespace alvs::svg
