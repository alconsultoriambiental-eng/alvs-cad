// Faixa de abas: todo botão chama um comando que existe, sem repetir nome nem comando na mesma aba.

#include <set>

#include "alvs/comandos/entrada.hpp"
#include "alvs/comandos/faixa.hpp"
#include "teste.hpp"

using namespace alvs::cmd;

TESTE("faixa: a primeira aba é Início, com os grupos de desenho e edição") {
  const auto& abas = faixaDeAbas();
  VERIFICA(!abas.empty());
  VERIFICA(abas[0].nome == "In\xC3\xAD" "cio");
  std::set<std::string> grupos;
  for (const auto& g : abas[0].grupos) grupos.insert(g.nome);
  VERIFICA(grupos.count("Desenhar") == 1);
  VERIFICA(grupos.count("Modificar") == 1);
  VERIFICA(grupos.count("Camadas") == 1);
}

TESTE("faixa: todo botão chama um comando conhecido") {
  for (const auto& aba : faixaDeAbas()) {
    std::set<std::string> rotulos, comandosAba;
    for (const auto& g : aba.grupos) {
      VERIFICA(!g.botoes.empty());
      for (const auto& b : g.botoes) {
        VERIFICA(!b.rotulo.empty());
        const auto c = resolverComando(b.comando);
        VERIFICA(c.has_value());
        VERIFICA(rotulos.insert(b.rotulo).second);
        VERIFICA(comandosAba.insert(b.comando).second);
      }
    }
  }
}

TESTE("faixa: Enquadrar tudo é o zoom com a opção E") {
  const auto c = resolverComando("Z E");
  VERIFICA(c.has_value());
  VERIFICA(c->id == "zoom");
  VERIFICA(!c->args.empty() && c->args[0] == "E");
}
