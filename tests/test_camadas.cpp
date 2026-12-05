// Comandos LA (camadas) e COR: camada atual, cor, desligar, travar e mudar objetos de camada.

#include "alvs/comandos/sessao.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
bool disse(cmd::Sessao& s, const std::string& trecho) {
  for (const auto& m : s.consumirMensagens())
    if (m.find(trecho) != std::string::npos) return true;
  return false;
}
}  // namespace

TESTE("LA: cria, torna atual (com acento e sem diferenciar maiúsculas) e os objetos novos entram nela") {
  doc::Documento d;
  cmd::Sessao s(d);
  s.texto("LA A Áreas verdes");
  VERIFICA(s.camadaAtual == "Áreas verdes" && d.camada("Áreas verdes") != nullptr);
  s.texto("la a AREAS VERDES");  // a mesma camada
  VERIFICA(s.camadaAtual == "Áreas verdes" && d.camadas().size() == 2);
  s.texto("COR 3");
  s.texto("L");
  s.texto("0 0");
  s.texto("10 0");
  s.texto("");
  VERIFICA(d.tamanho() == 1 && d.entidades()[0].camada == "Áreas verdes" && d.entidades()[0].cor == 3);
  s.texto("LA COR areas verdes 5");
  VERIFICA(d.camada("Áreas verdes")->cor == 5);
  s.texto("LA");
  VERIFICA(disse(s, "* Áreas verdes · cor 5 · 1 objeto"));
  s.texto("LA X qualquer");
  VERIFICA(disse(s, "Não existe"));
}

TESTE("LA PARA e COR mudam os selecionados numa transação; DESL tira da seleção; TRAVA impede editar") {
  doc::Documento d;
  cmd::Sessao s(d);
  s.tolerancia = 0.5;
  const auto a = d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {10, 0}}});
  const auto b = d.adicionar({0, "0", 1, doc::Linha{{0, 5}, {10, 5}}});
  s.texto("LA PARA LOTES");
  VERIFICA(disse(s, "Selecione antes"));
  s.selecionarTudo();
  s.texto("LA PARA LOTES");
  VERIFICA(d.procurar(a)->camada == "LOTES" && d.procurar(b)->camada == "LOTES" && d.procurar(b)->cor == 1);
  s.texto("COR DACAMADA");
  VERIFICA(d.procurar(b)->cor == doc::COR_DA_CAMADA);
  s.texto("U");
  VERIFICA(d.procurar(b)->cor == 1);
  s.texto("U");
  VERIFICA(d.procurar(a)->camada == "0");
  s.texto("REDO");
  VERIFICA(d.procurar(a)->camada == "LOTES");

  s.texto("LA DESL LOTES");
  VERIFICA(!d.camada("LOTES")->visivel && s.selecao().empty());  // o que some sai da seleção
  s.ponto({5, 0.1});
  VERIFICA(s.selecao().empty());  // camada desligada não se seleciona
  s.texto("LA LIG LOTES");
  s.texto("LA TRAVA LOTES");
  s.ponto({5, 0.1});
  VERIFICA(s.selecao().empty());  // travada também não
  s.texto("LA DESTRAVA LOTES");
  s.ponto({5, 0.1});
  VERIFICA(s.selecao().size() == 1);
  const auto r0 = d.revisao();
  s.texto("LA COR LOTES 2");
  VERIFICA(d.revisao() != r0);  // mudar a camada conta como alteração (para perguntar se salva)
}
