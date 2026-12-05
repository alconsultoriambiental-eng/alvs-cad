// Modo de aprendizado: cada tarefa de cada lição pode ser cumprida pela linha de comando, do jeito que o texto
// ensina, e a conferência só fica verdadeira depois que a tarefa é feita.

#include <cmath>
#include <map>

#include "alvs/aprender/licoes.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
// Roteiro de cada tarefa (na ordem das tarefas da lição), com os pontos que o aluno clicaria já digitados.
const std::map<std::string, std::vector<std::vector<std::string>>> ROTEIROS = {
    {"A linha de comando",
     {{"L", "0 0", "100 0", ""}, {"L", "100 0", "@0 50", ""}, {"L", "100 50", "@100<270", ""}, {"L", "0 50", "0 0", ""}}},
    {"Mediatriz com régua e compasso",
     {{"L", "0 0", "80 0", ""}, {"C", "0 0", "60"}, {"C", "80 0", "60"},
      {"L", "40 44,721359549995796", "40 -44,721359549995796", ""}}},
    {"Bissetriz de um ângulo",
     {{"L", "0 0", "100 0", "", "L", "0 0", "@100<30", ""}, {"C", "0 0", "40"}, {"C", "40 0", "40", "C", "20 34,641016", "40"},
      {"L", "0 0", "60 34,64101615137755", ""}}},
    {"Concordância (FILLET)", {{"L", "0 0", "100 0", "", "L", "120 20", "120 100", ""}, {"F", "R", "15", "10 0", "120 90"}}},
    {"Azimute e rumo", {{"PL", "0 0", "@100<45", "@80<135", "@100<225", "C"}}},
    {"Coordenadas UTM e fuso", {{"FUSO 23S"}}},
    {"Escala e folha (NBR 10068)", {}},
    {"O ponto na épura (Monge)", {{"L", "-50 0", "150 0", ""}, {"L", "40 -30", "40 50", ""}, {"C", "40 50", "1", "C", "40 -30", "1"}}},
};
}  // namespace

TESTE("Lições: todas têm roteiro, e cada tarefa passa só depois de feita") {
  VERIFICA(aprender::licoes().size() == ROTEIROS.size());
  for (const auto& licao : aprender::licoes()) {
    const auto it = ROTEIROS.find(licao.titulo);
    VERIFICA(it != ROTEIROS.end());
    if (it == ROTEIROS.end()) continue;
    VERIFICA(!licao.passos.empty() && !licao.passos.front().tarefa());  // toda lição começa explicando
    doc::Documento d;
    cmd::Sessao s(d);
    s.tolerancia = 0.5;
    size_t t = 0;
    for (const auto& p : licao.passos) {
      if (!p.tarefa()) continue;
      VERIFICA(t < it->second.size());
      if (t >= it->second.size()) break;
      if (p.feito(d, s)) teste::falhou(__FILE__, __LINE__, licao.titulo + ": tarefa já cumprida antes de fazer: " + p.texto.substr(0, 40));
      for (const auto& entrada : it->second[t]) s.texto(entrada);
      if (!p.feito(d, s)) {
        std::string msgs;
        for (const auto& m : s.consumirMensagens()) msgs += "\n    " + m;
        teste::falhou(__FILE__, __LINE__, licao.titulo + ": tarefa não cumprida pelo roteiro: " + p.texto.substr(0, 50) + msgs);
      }
      ++t;
    }
    VERIFICA(t == it->second.size());
  }
}
