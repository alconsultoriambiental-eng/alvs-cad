// Edificações em planta: paredes com espessura a partir do eixo.

#include <cmath>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/edificacao.hpp"
#include "alvs/documento/hachura.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
double areaAnel(const std::vector<geo::Vec2>& p) {
  double a = 0;
  for (size_t i = 0; i < p.size(); ++i) a += geo::vetorial(p[i], p[(i + 1) % p.size()]);
  return std::abs(a) / 2;
}
}  // namespace

TESTE("parede: eixo reto vira retângulo com a espessura") {
  const auto c = doc::contornoDeParede({{0, 0}, {10, 0}}, false, 0.2);
  VERIFICA(c.size() == 1);
  VERIFICA(c[0].size() == 4);
  PERTO(areaAnel(c[0]), 2.0, 1e-9);
  PERTO(c[0][0].y, 0.1, 1e-12);
  PERTO(c[0][3].y, -0.1, 1e-12);
}

TESTE("parede: canto em L com meia-esquadria (área = comprimento do eixo × espessura)") {
  const auto c = doc::contornoDeParede({{0, 0}, {10, 0}, {10, 5}}, false, 0.2);
  VERIFICA(c.size() == 1);
  PERTO(areaAnel(c[0]), 3.0, 1e-9);
  // canto de dentro e de fora no vértice (10, 0)
  PERTO(c[0][1].x, 9.9, 1e-9);
  PERTO(c[0][1].y, 0.1, 1e-9);
  PERTO(c[0][4].x, 10.1, 1e-9);
  PERTO(c[0][4].y, -0.1, 1e-9);
}

TESTE("parede: eixo fechado dá a face externa e a interna") {
  const auto c = doc::contornoDeParede({{0, 0}, {4, 0}, {4, 3}, {0, 3}}, true, 0.2);
  VERIFICA(c.size() == 2);
  // um lado 4,2 × 3,2 e o outro 3,8 × 2,8
  const double a1 = areaAnel(c[0]), a2 = areaAnel(c[1]);
  PERTO(std::max(a1, a2), 4.2 * 3.2, 1e-9);
  PERTO(std::min(a1, a2), 3.8 * 2.8, 1e-9);
}

TESTE("parede: espessura inválida ou eixo curto não faz nada") {
  VERIFICA(doc::contornoDeParede({{0, 0}, {10, 0}}, false, 0).empty());
  VERIFICA(doc::contornoDeParede({{0, 0}}, false, 0.2).empty());
  VERIFICA(doc::contornoDeParede({{0, 0}, {0, 0}}, false, 0.2).empty());
}

TESTE("Sess\xC3\xA3o: PAREDE transforma os eixos selecionados em paredes na camada PAREDES") {
  doc::Documento d;
  cmd::Sessao s(d);
  for (const char* c : {"PL", "0 0", "10 0", "10 5", "", "L", "20 0", "20 4", ""}) s.texto(c);
  s.consumirMensagens();
  s.texto("PAREDE 0,2");
  s.texto("T");
  s.texto("");
  const auto m = s.consumirMensagens();
  bool achou = false;
  for (const auto& x : m) achou |= x.find("2 paredes de espessura 0,20 na camada PAREDES") != std::string::npos;
  VERIFICA(achou);
  VERIFICA(d.camada("PAREDES") != nullptr);
  double area = 0;
  size_t n = 0;
  for (const auto& e : d.entidades())
    if (e.camada == "PAREDES") {
      ++n;
      area += std::abs(doc::areaDe(e.g));
    }
  VERIFICA(n == 2);
  PERTO(area, 3.0 + 0.8, 1e-9);
  VERIFICA(d.entidades().size() == 4);  // os eixos ficam
  s.texto("U");
  VERIFICA(d.entidades().size() == 2);
}

TESTE("Sess\xC3\xA3o: PAREDE com espessura inv\xC3\xA1lida s\xC3\xB3 explica") {
  doc::Documento d;
  cmd::Sessao s(d);
  s.texto("PAREDE abc");
  const auto m = s.consumirMensagens();
  bool achou = false;
  for (const auto& x : m) achou |= x.find("Use PAREDE") != std::string::npos;
  VERIFICA(achou);
  VERIFICA(!s.emComando());
}

TESTE("Sess\xC3\xA3o: PORTA abre o v\xC3\xA3o no eixo e desenha folha e giro") {
  doc::Documento d;
  cmd::Sessao s(d);
  for (const char* c : {"L", "0 0", "10 0", ""}) s.texto(c);
  s.texto("PORTA 0,8");
  s.texto("3 0,05");  // clique perto do eixo, centro do vão em x = 3
  s.texto("");
  size_t eixos = 0, folhas = 0, arcos = 0;
  double compEixo = 0;
  for (const auto& e : d.entidades()) {
    if (e.camada == "0") {
      ++eixos;
      compEixo += doc::comprimento(e.g);
    }
    if (e.camada == "PORTAS") {
      folhas += std::holds_alternative<doc::Linha>(e.g);
      arcos += std::holds_alternative<doc::Arco>(e.g);
    }
  }
  VERIFICA(eixos == 2);
  PERTO(compEixo, 9.2, 1e-9);
  VERIFICA(folhas == 1);
  VERIFICA(arcos == 1);
  // Depois, as paredes respeitam o vão: duas paredes, de 2,6 e 6,6 de comprimento.
  s.texto("SELCAMADA 0");
  s.texto("PAREDE 0,2");
  double area = 0;
  for (const auto& e : d.entidades())
    if (e.camada == "PAREDES") area += std::abs(doc::areaDe(e.g));
  PERTO(area, 9.2 * 0.2, 1e-9);
  s.texto("U");
  s.texto("U");
  VERIFICA(d.entidades().size() == 1);
}

TESTE("Sess\xC3\xA3o: JANELA desenha tr\xC3\xAAs linhas na espessura da parede, e vão maior que o eixo é recusado") {
  doc::Documento d;
  cmd::Sessao s(d);
  for (const char* c : {"L", "0 0", "1 0", ""}) s.texto(c);
  s.texto("JANELA 1,2");
  s.texto("0,5 0");
  size_t n = 0;
  for (const auto& e : d.entidades()) n += e.camada == "JANELAS";
  VERIFICA(n == 0);
  s.texto("");
  for (const char* c : {"L", "0 5", "10 5", ""}) s.texto(c);
  s.texto("JANELA");
  s.texto("5 5");
  s.texto("");
  for (const auto& e : d.entidades()) n += e.camada == "JANELAS";
  VERIFICA(n == 5);
}

TESTE("Sess\xC3\xA3o: COMODO escreve o nome e a \xC3\xA1rea do c\xC3\xB4modo clicado") {
  doc::Documento d;
  cmd::Sessao s(d);
  for (const char* c : {"REC", "0 0", "4 3"}) s.texto(c);
  s.consumirMensagens();
  s.texto("COMODO sala de estar");
  s.texto("2 1,5");
  s.texto("");
  const auto m = s.consumirMensagens();
  bool achou = false;
  for (const auto& x : m) achou |= x.find("SALA DE ESTAR: \xC3\xA1rea 12,00 m\xC2\xB2") != std::string::npos;
  VERIFICA(achou);
  std::vector<std::string> textos;
  for (const auto& e : d.entidades())
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) {
      VERIFICA(e.camada == "COMODOS");
      textos.push_back(t->conteudo);
    }
  VERIFICA(textos.size() == 2);
  VERIFICA(textos.size() == 2 && textos[0] == "SALA DE ESTAR");
  VERIFICA(textos.size() == 2 && textos[1] == "A = 12,00 m\xC2\xB2");
  s.texto("COMODO");
  s.texto("10 10");  // fora de qualquer cômodo
  s.texto("");
  size_t n = 0;
  for (const auto& e : d.entidades()) n += std::holds_alternative<doc::Texto>(e.g);
  VERIFICA(n == 2);
}
