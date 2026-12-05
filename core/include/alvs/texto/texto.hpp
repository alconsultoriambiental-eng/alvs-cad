#pragma once
// Utilidades de texto: maiúsculas sem acento (para reconhecer comandos digitados),
// conversão entre UTF-8 e Windows-1252 (codificação dos DXF até a versão 2004) e números sem depender da localidade.

#include <string>
#include <string_view>

namespace alvs::texto {

/// Maiúsculas e sem acentos do português (á→A, ç→C, õ→O ...). Outros caracteres não ASCII ficam como estão.
std::string maiusculaSemAcento(std::string_view s);
/// Maiúsculas (ou minúsculas) mantendo os acentos: "ação" → "AÇÃO". Vale para ASCII e as letras latinas acentuadas
/// (Latin-1: à-þ ↔ À-Þ); outros caracteres ficam como estão.
std::string maiuscula(std::string_view s);
std::string minuscula(std::string_view s);
bool utf8Valido(std::string_view s);
/// Windows-1252 → UTF-8.
std::string cp1252ParaUtf8(std::string_view s);
/// UTF-8 → Windows-1252; o que não existe em 1252 vira '?'.
std::string utf8ParaCp1252(std::string_view s);

/// Lê um número decimal com ponto ("−12.5", "1e-3", "  7 "), sem depender da localidade do sistema.
/// Devolve false se o texto não é um número completo.
bool lerDouble(std::string_view s, double& out);
bool lerInt(std::string_view s, long long& out);
/// Escreve com casas decimais fixas e ponto decimal, sem depender da localidade; remove zeros finais.
std::string formatar(double v, int casas = 6);
/// Número no padrão brasileiro: vírgula decimal e ponto de milhar ("1.234,50"); "–" se não for finito.
std::string numeroBR(double v, int casas = 2);

std::string_view aparar(std::string_view s);
/// O último número escrito num texto ("Lote 3 - 450,25 m²" → 450.25). Com vírgula, segue o padrão brasileiro
/// (ponto de milhar e vírgula decimal: "1.234,5" → 1234.5); sem vírgula, o ponto é decimal ("12.5" → 12.5).
/// Sinal de menos logo antes do número vale. Devolve false se não há número.
bool ultimoNumero(std::string_view s, double& out);
/// Soma n ao último número inteiro do texto, mantendo os zeros à esquerda ("Lote 7" +1 → "Lote 8";
/// "P-009" +1 → "P-010"). Algarismos colados numa letra ("m2") não contam. Devolve false se não há número.
bool somarAoUltimoInteiro(std::string& s, long long n);

}  // namespace alvs::texto
