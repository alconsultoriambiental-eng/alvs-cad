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
