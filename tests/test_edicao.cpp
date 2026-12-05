// Seleção e comandos de edição de ponta a ponta pela linha de comando.

#include <cmath>

#include "alvs/comandos/sessao.hpp"
#include "teste.hpp"

using namespace alvs;
using namespace alvs::cmd;

namespace {
bool contem(const std::vector<std::string>& msgs, const std::string& trecho) {
  for (const auto& m : msgs)
    if (m.find(trecho) != std::string::npos) return true;
  return false;
}
const doc::Linha& linha(const doc::Documento& d, doc::Id id) { return std::get<doc::Linha>(d.procurar(id)->g); }
}  // namespace

TESTE("Seleção: clique pega o objeto mais próximo; janela só o que está inteiro; cruzamento o que toca") {
  doc::Documento d;
  Sessao s(d);
  s.tolerancia = 0.5;
  const auto a = d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {10, 0}}});
  const auto b = d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 5}, {10, 5}}});
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Circulo{{20, 0}, 2}});

  s.ponto({5, 0.3});  // sem comando: seleciona primeiro
  VERIFICA(s.selecao().size() == 1 && s.selecao()[0] == a);
  s.cancelar();  // Esc limpa a seleção
  VERIFICA(s.selecao().empty());

  s.ponto({-1, -1});  // nada aqui: começa uma janela
  VERIFICA(s.cantoJanela().has_value());
  VERIFICA(s.aviso() == "Outro canto da janela:");
  s.ponto({11, 6});  // da esquerda para a direita: janela
  VERIFICA(s.selecao().size() == 2);
  s.cancelar();

  s.ponto({5, 6});
  s.ponto({4, -1});  // da direita para a esquerda: cruzamento pega as duas linhas que atravessam
  VERIFICA(s.selecao().size() == 2);
  s.cancelar();
  s.ponto({5, 6});
  s.ponto({6, -1});  // mesma região como janela: nenhuma linha está inteira dentro
  VERIFICA(s.selecao().empty());
  (void)b;
}

TESTE("Mover, copiar e apagar com seleção prévia e com seleção dentro do comando; U desfaz tudo de uma vez") {
  doc::Documento d;
  Sessao s(d);
  s.tolerancia = 0.5;
  const auto a = d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {10, 0}}});
  const auto b = d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 5}, {10, 5}}});

  // Seleciona antes e depois chama o comando.
  s.ponto({-1, -1});
  s.ponto({11, 6});
  s.texto("M");
  VERIFICA(s.aviso() == "Ponto base ou deslocamento:");
  s.texto("0 0");
  const auto prev = s.previa({3, 4});
  VERIFICA(prev && std::abs((*prev)({0, 0}).x - 3) < 1e-12);
  s.texto("@100 0");
  VERIFICA(!s.emComando() && s.selecao().empty());
  PERTO(linha(d, a).a.x, 100.0, 1e-12);
  PERTO(linha(d, b).b.x, 110.0, 1e-12);
  s.texto("U");
  VERIFICA(contem(s.consumirMensagens(), "Desfeito: Mover"));
  PERTO(linha(d, a).a.x, 0.0, 1e-12);
  PERTO(linha(d, b).a.x, 0.0, 1e-12);

  // Comando primeiro: pede a seleção; Enter conclui a seleção.
  s.texto("CO");
  VERIFICA(s.selecionando());
  s.ponto({5, 0.2});
  s.texto("");
  VERIFICA(s.aviso() == "Ponto base ou deslocamento:");
  s.texto("0 0");
  s.texto("0 20");
  s.texto("0 40");
  s.texto("");
  VERIFICA(d.tamanho() == 4);

  // Apagar com T (todos).
  s.texto("E");
  s.texto("T");
  s.texto("");
  VERIFICA(d.tamanho() == 0);
  VERIFICA(contem(s.consumirMensagens(), "Apagados 4 objetos."));
  s.texto("U");
  VERIFICA(d.tamanho() == 4);
}

TESTE("Mover: Enter no segundo ponto usa o primeiro como deslocamento") {
  doc::Documento d;
  Sessao s(d);
  s.tolerancia = 0.5;
  const auto a = d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {10, 0}}});
  s.ponto({5, 0});
  s.texto("MOVER");
  s.texto("3 4");
  s.texto("");
  PERTO(linha(d, a).a.x, 3.0, 1e-12);
  PERTO(linha(d, a).a.y, 4.0, 1e-12);
}

TESTE("Girar, escala e espelhar") {
  doc::Documento d;
  Sessao s(d);
  s.tolerancia = 0.5;
  const auto a = d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {10, 0}}});

  s.ponto({5, 0});
  s.texto("RO");
  s.texto("0 0");
  s.texto("90");
  PERTO(linha(d, a).b.x, 0.0, 1e-9);
  PERTO(linha(d, a).b.y, 10.0, 1e-9);

  s.ponto({0, 5});
  s.texto("SC");
  s.texto("0 0");
  s.texto("0,5");
  PERTO(linha(d, a).b.y, 5.0, 1e-9);

  // Espelhar mantendo o original (Enter = Não) e depois apagando o original.
  s.ponto({0, 2});
  s.texto("MI");
  s.texto("1 0");
  s.texto("1 10");
  VERIFICA(s.aviso() == "Apagar os originais? [Sim/Não] <Não>:");
  s.texto("");
  VERIFICA(d.tamanho() == 2);
  s.ponto({0, 2});
  s.texto("MI");
  s.texto("1 0");
  s.texto("1 10");
  s.texto("S");
  VERIFICA(d.tamanho() == 2);
  PERTO(linha(d, a).a.x, 2.0, 1e-9);
}

TESTE("Deslocar (offset): distância, objeto e lado, repetindo até Enter; lembra a última distância") {
  doc::Documento d;
  Sessao s(d);
  s.tolerancia = 0.5;
  d.adicionar({0, "EIXO", 3, doc::Linha{{0, 0}, {10, 0}}});
  s.texto("O");
  VERIFICA(s.aviso() == "Distância de deslocamento ou [P = passando por um ponto, A = apagar o original: Não]:");
  s.texto("3,5");
  VERIFICA(s.aviso() == "Objeto a deslocar (Enter conclui):");
  s.ponto({5, 0.1});
  s.ponto({5, 1});
  s.ponto({5, 0});
  s.ponto({5, -1});
  s.texto("");
  VERIFICA(d.tamanho() == 3);
  bool achouCima = false, achouBaixo = false;
  for (const auto& e : d.entidades()) {
    const auto& l = std::get<doc::Linha>(e.g);
    VERIFICA(e.camada == "EIXO" && e.cor == 3);  // a cópia herda camada e cor
    achouCima |= std::abs(l.a.y - 3.5) < 1e-12;
    achouBaixo |= std::abs(l.a.y + 3.5) < 1e-12;
  }
  VERIFICA(achouCima && achouBaixo);
  s.texto("O");
  VERIFICA(s.aviso() == "Distância de deslocamento ou [P = passando por um ponto, A = apagar o original: Não] <3,500>:");
  s.texto("");
  VERIFICA(s.aviso() == "Objeto a deslocar (Enter conclui):");
  s.cancelar();
}

TESTE("Camada travada não entra na seleção") {
  doc::Documento d;
  Sessao s(d);
  s.tolerancia = 0.5;
  d.definirCamada({"TRAVADA", 1, true, true});
  d.adicionar({0, "TRAVADA", doc::COR_DA_CAMADA, doc::Linha{{0, 0}, {10, 0}}});
  s.ponto({5, 0});
  VERIFICA(s.selecao().empty());
  s.texto("E");
  s.texto("T");
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "Nada selecionado."));
  VERIFICA(d.tamanho() == 1);
}
