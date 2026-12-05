#include "alvs/texto/texto.hpp"
#include "teste.hpp"

using namespace alvs::texto;

TESTE("Texto: maiúsculas sem acento e codificações") {
  VERIFICA(maiusculaSemAcento("ação Círculo") == "ACAO CIRCULO");
  VERIFICA(utf8Valido("árvore"));
  VERIFICA(!utf8Valido("\xE1rvore"));  // "árvore" em Windows-1252
  VERIFICA(cp1252ParaUtf8("\xE1rvore \x80") == "árvore €");
  VERIFICA(utf8ParaCp1252("árvore €") == "\xE1rvore \x80");
  VERIFICA(utf8ParaCp1252("π") == "?");
}

TESTE("Texto: números sem depender da localidade") {
  double v = 0;
  VERIFICA(lerDouble(" 9438711.123456 ", v));
  PERTO(v, 9438711.123456, 1e-9);
  VERIFICA(lerDouble("-1.5e3", v));
  PERTO(v, -1500, 0);
  VERIFICA(lerDouble("1e+20", v));
  PERTO(v, 1e20, 1e5);
  VERIFICA(lerDouble(".5", v));
  PERTO(v, 0.5, 0);
  VERIFICA(!lerDouble("1,5", v));
  VERIFICA(!lerDouble("abc", v));
  VERIFICA(!lerDouble("", v));
  VERIFICA(formatar(1.5) == "1.5");
  VERIFICA(formatar(-0.0000001) == "0");
  VERIFICA(formatar(543806.25, 3) == "543806.25");
  long long n = 0;
  VERIFICA(lerInt("  70", n) && n == 70);
  VERIFICA(!lerInt("7a", n));
}

TESTE("Texto: mai\xC3\xBAsculas e min\xC3\xBAsculas mantendo os acentos") {
  VERIFICA(maiuscula("a\xC3\xA7\xC3\xA3o 3x") == "A\xC3\x87\xC3\x83O 3X");
  VERIFICA(minuscula("A\xC3\x87\xC3\x83O") == "a\xC3\xA7\xC3\xA3o");
  VERIFICA(maiuscula("\xC3\xB7") == "\xC3\xB7");  // ÷ fica
  VERIFICA(minuscula("\xC3\x97") == "\xC3\x97");  // × fica
}

TESTE("Texto: o \xC3\xBAltimo n\xC3\xBAmero de um texto, no padr\xC3\xA3o brasileiro ou com ponto") {
  double v = 0;
  VERIFICA(ultimoNumero("Lote 3 - 450,25 m\xC2\xB2", v) && v == 450.25);
  VERIFICA(ultimoNumero("1.234,5", v) && v == 1234.5);
  VERIFICA(ultimoNumero("12.5", v) && v == 12.5);
  VERIFICA(ultimoNumero("Cota -3,2.", v) && v == -3.2);
  VERIFICA(ultimoNumero("A = 1.250.000,00 m2", v) && v == 1250000.0);  // o 2 de m2 é unidade
  VERIFICA(ultimoNumero("L-1", v) && v == 1.0);
  VERIFICA(!ultimoNumero("Rua A", v));
}

TESTE("Texto: somar ao \xC3\xBAltimo inteiro mant\xC3\xA9m os zeros e ignora unidades") {
  std::string t = "Lote 7";
  VERIFICA(somarAoUltimoInteiro(t, 1) && t == "Lote 8");
  t = "P-009";
  VERIFICA(somarAoUltimoInteiro(t, 1) && t == "P-010");
  t = "Lote 12 - 300 m2";
  VERIFICA(somarAoUltimoInteiro(t, 10) && t == "Lote 12 - 310 m2");
  t = "Q 3";
  VERIFICA(!somarAoUltimoInteiro(t, -5) && t == "Q 3");
  t = "Rua A";
  VERIFICA(!somarAoUltimoInteiro(t, 1));
}
