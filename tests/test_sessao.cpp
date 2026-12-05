// Linha de comando de ponta a ponta, sem interface: o que a pessoa digita e clica, e o que fica no desenho.

#include <algorithm>
#include <cmath>

#include "alvs/comandos/entrada.hpp"
#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/hachura.hpp"
#include "alvs/documento/operacoes.hpp"
#include "alvs/levantamento/pontos.hpp"
#include "teste.hpp"

using namespace alvs;
using namespace alvs::cmd;

namespace {
bool contem(const std::vector<std::string>& msgs, const std::string& trecho) {
  for (const auto& m : msgs)
    if (m.find(trecho) != std::string::npos) return true;
  return false;
}
}  // namespace

TESTE("Sessão: L desenha segmentos, Enter conclui e Enter vazio repete o comando") {
  doc::Documento d;
  Sessao s(d);
  s.texto("L");
  VERIFICA(s.aviso() == "Primeiro ponto:");
  s.texto("0 0");
  s.texto("@10 0");
  s.ponto({10, 10});
  s.texto("");
  VERIFICA(d.tamanho() == 2);
  VERIFICA(!s.emComando());
  s.texto("");  // repete o último comando
  VERIFICA(s.comandoAtual() == "linha");
  s.cancelar();
  VERIFICA(contem(s.consumirMensagens(), "Cancelado"));
}

TESTE("Sessão: L com Fechar volta ao primeiro ponto; U desfaz um segmento por vez") {
  doc::Documento d;
  Sessao s(d);
  s.texto("linha");
  for (const char* p : {"0,0", "@100<90", "@100<0"}) s.texto(p);
  s.texto("F");
  VERIFICA(d.tamanho() == 3);
  s.texto("U");
  VERIFICA(d.tamanho() == 2);
  VERIFICA(contem(s.consumirMensagens(), "Desfeito: Linha"));
  s.texto("REDO");
  VERIFICA(d.tamanho() == 3);
}

TESTE("Sessão: PL por memorial (distância e rumo) cria polilinha fechada com a área certa") {
  doc::Documento d;
  Sessao s(d);
  s.texto("PL");
  s.texto("500000 9400000");
  s.texto("@100<N 0° E");
  s.texto("@50<90");
  s.texto("@100<S 0° E");
  s.texto("C");
  VERIFICA(d.tamanho() == 1);
  const auto& pl = std::get<doc::Polilinha>(d.entidades()[0].g);
  VERIFICA(pl.fechada && pl.v.size() == 4);
  VERIFICA(contem(s.consumirMensagens(), "área 5.000,000"));
}

TESTE("Sessão: C por centro e raio digitado; DI e AA relatam medidas") {
  doc::Documento d;
  Sessao s(d);
  s.texto("C");
  s.texto("0 0");
  s.texto("2,5");
  VERIFICA(d.tamanho() == 1);
  PERTO(std::get<doc::Circulo>(d.entidades()[0].g).r, 2.5, 1e-12);
  s.consumirMensagens();
  s.texto("DI");
  s.texto("0 0");
  s.texto("30 40");
  auto m = s.consumirMensagens();
  VERIFICA(contem(m, "Distância 50,000"));
  VERIFICA(contem(m, "ΔX 30,000"));
  s.texto("AA");
  for (const char* p : {"0 0", "10 0", "10 10", "0 10"}) s.texto(p);
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "Área 100,000   Perímetro 40,000"));
  VERIFICA(d.tamanho() == 1);  // medir não desenha nada
}

TESTE("Sessão: ID mostra latitude e longitude quando o fuso é conhecido") {
  doc::Documento d;
  Sessao s(d);
  s.fuso = 23;
  s.texto("ID");
  s.texto("500000 9400000");
  auto m = s.consumirMensagens();
  VERIFICA(contem(m, "X (Este) 500.000,000"));
  VERIFICA(contem(m, "Latitude -5°25'"));
}

TESTE("Sessão: ORTHO alinha o ponto; comandos de vista e arquivo viram pedidos para a interface") {
  doc::Documento d;
  Sessao s(d);
  s.texto("ORTHO");
  VERIFICA(s.orto);
  s.texto("L");
  s.texto("0 0");
  s.ponto({10, 2});
  s.texto("");
  PERTO(std::get<doc::Linha>(d.entidades()[0].g).b.y, 0, 0);
  s.texto("Z E");
  s.texto("OPEN");
  s.texto("SAVE");
  auto p = s.consumirPedidos();
  VERIFICA(p.size() == 3 && p[0] == Pedido::ZoomExtensao && p[1] == Pedido::Abrir && p[2] == Pedido::Salvar);
}

TESTE("Sessão: erros de digitação não alteram o desenho") {
  doc::Documento d;
  Sessao s(d);
  s.texto("XYZ");
  VERIFICA(contem(s.consumirMensagens(), "Comando desconhecido"));
  s.texto("L");
  s.texto("abc 5");
  VERIFICA(contem(s.consumirMensagens(), "Número inválido"));
  s.texto("abc");
  VERIFICA(contem(s.consumirMensagens(), "Digite dois valores"));
  s.texto("@5<90");
  VERIFICA(contem(s.consumirMensagens(), "ponto anterior"));
  VERIFICA(d.tamanho() == 0);
  VERIFICA(s.emComando());
}

TESTE("Formato brasileiro de números") {
  VERIFICA(nf(1234567.891, 3) == "1.234.567,891");
  VERIFICA(nf(-12.5, 1) == "-12,5");
  VERIFICA(nf(0.0004, 3) == "0,000");
  VERIFICA(nf(100, 0) == "100");
}

TESTE("Sessão: TEXTO escreve linhas uma abaixo da outra, com altura e rotação; Enter conclui") {
  doc::Documento d;
  Sessao s(d);
  s.texto("TEXTO 2 0");
  s.ponto({10, 50});
  s.texto("Lote 12 – Área de preservação");
  s.texto("Quadra B");
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(d.entidades().size() == 2);
  if (d.entidades().size() == 2) {
    const auto* a = std::get_if<doc::Texto>(&d.entidades()[0].g);
    const auto* b = std::get_if<doc::Texto>(&d.entidades()[1].g);
    VERIFICA(a && b);
    if (a && b) {
      VERIFICA(a->conteudo == "Lote 12 – Área de preservação");
      PERTO(a->altura, 2.0, 0);
      PERTO(b->p.x, 10.0, 1e-12);
      PERTO(b->p.y, 50 - 3.2, 1e-12);
    }
  }
  // Girado 90°: a linha seguinte vai para a direita (+x); a altura fica para o próximo TEXTO.
  s.texto("TEXTO 1 90");
  s.ponto({0, 0});
  s.texto("A");
  s.ponto({5, 5});  // clique muda o ponto
  s.texto("B");
  s.texto("C");
  s.texto("");
  const auto& es = d.entidades();
  VERIFICA(es.size() == 5);
  if (es.size() == 5) {
    const auto* c = std::get_if<doc::Texto>(&es[4].g);
    VERIFICA(c && c->conteudo == "C");
    if (c) { PERTO(c->p.x, 6.6, 1e-12); PERTO(c->p.y, 5.0, 1e-12); PERTO(c->rotacao, 90.0, 0); }
  }
  s.texto("TEXTO");
  VERIFICA(s.aviso().find("altura 1,00") != std::string::npos);
  s.texto("");
  s.consumirMensagens();
  s.texto("TEXTO -1");
  VERIFICA(contem(s.consumirMensagens(), "Use TEXTO"));
  VERIFICA(!s.emComando());
}

TESTE("Sessão: RET desenha retângulo fechado por dois cantos, também com @largura altura") {
  doc::Documento d;
  Sessao s(d);
  s.texto("RET");
  s.ponto({0, 0});
  s.texto("@20 10");
  VERIFICA(d.entidades().size() == 1);
  if (!d.entidades().empty()) {
    const auto* pl = std::get_if<doc::Polilinha>(&d.entidades()[0].g);
    VERIFICA(pl && pl->fechada && pl->v.size() == 4);
    if (pl) PERTO(geo::area(pl->v), 200.0, 1e-9);
  }
  VERIFICA(contem(s.consumirMensagens(), "área 200,000"));
  s.texto("RET");
  s.ponto({0, 0});
  s.ponto({5, 0});
  VERIFICA(contem(s.consumirMensagens(), "sem largura ou sem altura"));
  VERIFICA(d.entidades().size() == 1);
}

TESTE("Sess\xC3\xA3o: TIN tamb\xC3\xA9m usa curvas de n\xC3\xADvel desenhadas com cota (ELEVACAO)") {
  doc::Documento d;
  Sessao s(d);
  // Duas curvas retas: cota 100 em y = 0 e cota 110 em y = 10. Sem pontos soltos.
  s.texto("PL");
  for (const char* p : {"0 0", "10 0", "20 0"}) s.texto(p);
  s.texto("");
  s.texto("ELEVACAO 100");
  s.texto("U");
  s.texto("");
  s.texto("PL");
  for (const char* p : {"0 10", "10 10", "20 10"}) s.texto(p);
  s.texto("");
  s.texto("ELEVACAO 110");
  s.texto("U");
  s.texto("");
  s.consumirMensagens();
  s.texto("TIN");
  s.texto("T");
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "6 v\xC3\xA9rtices de curvas de n\xC3\xADvel"));
  size_t arestas = 0;
  for (const auto& e : d.entidades())
    if (e.camada == "TIN")
      if (const auto* l = std::get_if<doc::Linha>(&e.g)) {
        ++arestas;
        // Cada ponta tem a cota da sua curva.
        VERIFICA(std::abs(l->za - (l->a.y < 5 ? 100 : 110)) < 1e-9);
        VERIFICA(std::abs(l->zb - (l->b.y < 5 ? 100 : 110)) < 1e-9);
      }
  VERIFICA(arestas > 0);
  // Curvas sem cota (elevação 0) não formam superfície.
  doc::Documento d2;
  Sessao s2(d2);
  s2.texto("REC");
  s2.texto("0 0");
  s2.texto("10 10");
  s2.texto("TIN");
  s2.texto("T");
  s2.texto("");
  VERIFICA(contem(s2.consumirMensagens(), "curvas de n\xC3\xADvel com cota"));
}

TESTE("Sess\xC3\xA3o: ELEVACAO d\xC3\xA1 a cota a pontos, linhas e polilinhas, e um desfazer volta tudo") {
  doc::Documento d;
  Sessao s(d);
  s.texto("PL");
  for (const char* p : {"0 0", "10 0", "10 10"}) s.texto(p);
  s.texto("");
  s.texto("L");
  s.texto("0 20");
  s.texto("10 20");
  s.texto("");
  s.texto("C");
  s.texto("50 50");
  s.texto("5");
  s.texto("ELEVACAO 845,5");
  s.texto("T");
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "2 objetos passaram para a cota 845,500. 1 objeto(s) sem cota"));
  VERIFICA(d.entidades().size() == 3);
  if (d.entidades().size() != 3) return;
  const auto* pl = std::get_if<doc::Polilinha>(&d.entidades()[0].g);
  const auto* l = std::get_if<doc::Linha>(&d.entidades()[1].g);
  VERIFICA(pl && l);
  if (pl) PERTO(pl->elevacao, 845.5, 1e-12);
  if (l) { PERTO(l->za, 845.5, 1e-12); PERTO(l->zb, 845.5, 1e-12); }
  d.desfazer();
  pl = std::get_if<doc::Polilinha>(&d.entidades()[0].g);
  VERIFICA(pl && pl->elevacao == 0);
  s.texto("ELEVACAO");
  VERIFICA(contem(s.consumirMensagens(), "Use ELEVACAO cota"));
}

TESTE("Sess\xC3\xA3o: CENTROIDE marca o centro de gravidade de cada contorno fechado") {
  doc::Documento d;
  Sessao s(d);
  // Um "L": quadrado 0..20 × 0..10 mais 0..10 × 10..20. Área 300; centroide (8,333; 8,333).
  s.texto("PL");
  for (const char* p : {"0 0", "20 0", "20 10", "10 10", "10 20", "0 20"}) s.texto(p);
  s.texto("F");
  s.texto("L");  // linha aberta: fica de fora
  s.texto("50 0");
  s.texto("60 0");
  s.texto("");
  s.texto("CENTROIDE");
  s.texto("T");
  s.texto("");
  size_t pontos = 0;
  for (const auto& e : d.entidades())
    if (const auto* p = std::get_if<doc::Ponto>(&e.g)) {
      ++pontos;
      PERTO(p->p.x, 25.0 / 3, 1e-9);
      PERTO(p->p.y, 25.0 / 3, 1e-9);
    }
  VERIFICA(pontos == 1);
  VERIFICA(contem(s.consumirMensagens(), "1 centroide marcado"));
}

TESTE("Sess\xC3\xA3o: MC marca o centro de c\xC3\xADrculo e arco com duas linhas em cruz") {
  doc::Documento d;
  Sessao s(d);
  s.texto("C");
  s.ponto({10, 20});
  s.texto("5");
  s.texto("MC");
  s.ponto({15, 20});  // em cima do círculo
  s.ponto({100, 100});  // no vazio: recusa e continua
  VERIFICA(contem(s.consumirMensagens(), "n\xC3\xA3o h\xC3\xA1 c\xC3\xADrculo nem arco"));
  s.texto("");
  VERIFICA(d.entidades().size() == 3);
  if (d.entidades().size() != 3) return;
  const auto* h = std::get_if<doc::Linha>(&d.entidades()[1].g);
  const auto* v = std::get_if<doc::Linha>(&d.entidades()[2].g);
  VERIFICA(h && v);
  if (!h || !v) return;
  PERTO(h->a.x, 4.5, 1e-9);
  PERTO(h->b.x, 15.5, 1e-9);
  PERTO(h->a.y, 20.0, 1e-9);
  PERTO(v->a.y, 14.5, 1e-9);
  PERTO(v->b.y, 25.5, 1e-9);
  PERTO(v->a.x, 10.0, 1e-9);
  // Desfazer tira as duas linhas de uma vez.
  d.desfazer();
  VERIFICA(d.entidades().size() == 1);
}

TESTE("Sess\xC3\xA3o: C TTR desenha c\xC3\xADrculo tangente a duas linhas, ou a linha e c\xC3\xADrculo, pelo lado clicado") {
  doc::Documento d;
  Sessao s(d);
  s.texto("L");
  s.texto("0 0");
  s.texto("20 0");
  s.texto("");
  s.texto("L");
  s.texto("0 0");
  s.texto("0 20");
  s.texto("");
  s.texto("C");
  s.texto("TTR");
  s.ponto({10, 0});
  s.ponto({0, 10});
  s.texto("3");
  VERIFICA(d.entidades().size() == 3);
  if (d.entidades().size() == 3) {
    const auto* c = std::get_if<doc::Circulo>(&d.entidades()[2].g);
    VERIFICA(c);
    if (c) { PERTO(c->c.x, 3.0, 1e-9); PERTO(c->c.y, 3.0, 1e-9); PERTO(c->r, 3.0, 1e-12); }
  }
  // A opção também se escreve T; Enter sem o raio não desenha nada.
  s.texto("C");
  s.texto("T");
  s.ponto({10, 0});
  s.ponto({0, 10});
  s.texto("");  // Enter sem raio não desenha
  VERIFICA(d.entidades().size() == 3);
  // Linha y = 0 e círculo de centro (10, 8) e raio 5: tangente por fora, raio 2, do lado esquerdo.
  doc::Documento d2;
  Sessao s2(d2);
  s2.texto("L");
  s2.texto("-10 0");
  s2.texto("30 0");
  s2.texto("");
  s2.texto("C");
  s2.texto("10 8");
  s2.texto("5");
  s2.texto("C");
  s2.texto("TTR");
  s2.ponto({5, 0});
  s2.ponto({10, 3});
  s2.texto("2");
  VERIFICA(d2.entidades().size() == 3);
  if (d2.entidades().size() == 3) {
    const auto* c = std::get_if<doc::Circulo>(&d2.entidades()[2].g);
    VERIFICA(c);
    if (c) { PERTO(c->c.x, 10 - std::sqrt(13.0), 1e-9); PERTO(c->c.y, 2.0, 1e-9); }
  }
  // Raio pequeno demais para alcançar os dois: recusa e espera outro.
  s2.texto("C");
  s2.texto("TTR");
  s2.ponto({5, 0});
  s2.ponto({10, 3});
  s2.texto("1");
  VERIFICA(contem(s2.consumirMensagens(), "tente outro raio"));
  VERIFICA(d2.entidades().size() == 3);
}

TESTE("Sess\xC3\xA3o: SUBSTITUIR troca um trecho em todos os textos, com um desfazer s\xC3\xB3") {
  doc::Documento d;
  Sessao s(d);
  s.texto("TEXTO");
  s.ponto({0, 0});
  s.texto("Lote 1 - Quadra A");
  s.texto("");
  s.texto("TEXTO");
  s.ponto({0, 10});
  s.texto("Quadra A, Quadra A");
  s.texto("");
  s.texto("TEXTO");
  s.ponto({0, 20});
  s.texto("Rua B");
  s.texto("");
  s.consumirMensagens();
  s.texto("SUBSTITUIR");
  s.texto("Quadra A");
  s.texto("Quadra C");
  VERIFICA(contem(s.consumirMensagens(), "3 trocas em 2 textos"));
  auto conteudo = [&](size_t i) {
    const auto* t = std::get_if<doc::Texto>(&d.entidades()[i].g);
    return t ? t->conteudo : std::string();
  };
  VERIFICA(d.entidades().size() == 3);
  if (d.entidades().size() != 3) return;
  VERIFICA(conteudo(0) == "Lote 1 - Quadra C");
  VERIFICA(conteudo(1) == "Quadra C, Quadra C");
  VERIFICA(conteudo(2) == "Rua B");
  d.desfazer();
  VERIFICA(conteudo(0) == "Lote 1 - Quadra A" && conteudo(1) == "Quadra A, Quadra A");
  s.texto("SUBSTITUIR");
  s.texto("Inexistente");
  s.texto("X");
  VERIFICA(contem(s.consumirMensagens(), "n\xC3\xA3o aparece em nenhum texto"));
  s.texto("SUBSTITUIR");
  s.texto("Rua");
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "Nada trocado"));
  VERIFICA(conteudo(2) == "Rua B");
}

TESTE("Sess\xC3\xA3o: ISOLAR deixa s\xC3\xB3 as camadas da sele\xC3\xA7\xC3\xA3o, e DESISOLAR religa s\xC3\xB3 as que ele desligou") {
  doc::Documento d;
  Sessao s(d);
  for (const char* c : {"LA N LOTES", "LA N RUAS", "LA N TEXTOS", "LA DESL TEXTOS"}) s.texto(c);
  s.texto("LA A LOTES");
  s.texto("REC");
  s.texto("0 0");
  s.texto("10 10");
  s.texto("LA A RUAS");
  s.texto("L");
  s.texto("0 20");
  s.texto("10 20");
  s.texto("");
  s.consumirMensagens();
  s.texto("ISOLAR");
  s.ponto({0, 5});  // o retângulo, na camada LOTES
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "Isolada(s): LOTES"));
  VERIFICA(d.camada("LOTES")->visivel);
  VERIFICA(!d.camada("RUAS")->visivel);
  VERIFICA(!d.camada("0")->visivel);
  VERIFICA(s.camadaAtual == "LOTES");  // a atual (RUAS) sumiu: passa a ser a isolada
  s.texto("DESISOLAR");
  VERIFICA(d.camada("RUAS")->visivel && d.camada("0")->visivel);
  VERIFICA(!d.camada("TEXTOS")->visivel);  // já estava desligada antes: fica
  VERIFICA(contem(s.consumirMensagens(), "2 camadas religadas"));
  s.texto("DESISOLAR");
  VERIFICA(contem(s.consumirMensagens(), "Nada a religar"));
}

TESTE("Sess\xC3\xA3o: SS seleciona os do mesmo tipo e camada, e o pr\xC3\xB3ximo comando usa essa sele\xC3\xA7\xC3\xA3o") {
  doc::Documento d;
  Sessao s(d);
  for (const char* c : {"C", "0 0", "5", "C", "20 0", "5", "LA N ARVORES", "LA A ARVORES", "C", "40 0", "5", "LA A 0", "L", "0 20", "10 20", ""}) s.texto(c);
  VERIFICA(d.entidades().size() == 4);
  s.consumirMensagens();
  s.texto("SS");
  s.ponto({5, 0});  // círculo da camada 0
  VERIFICA(contem(s.consumirMensagens(), "2 objetos por semelhan\xC3\xA7" "a"));
  VERIFICA(s.selecao().size() == 2);
  s.texto("E");  // apaga a seleção que já existe
  VERIFICA(d.entidades().size() == 2);
  size_t circulos = 0, linhas = 0;
  for (const auto& e : d.entidades()) {
    if (std::holds_alternative<doc::Circulo>(e.g)) { ++circulos; VERIFICA(e.camada == "ARVORES"); }
    if (std::holds_alternative<doc::Linha>(e.g)) ++linhas;
  }
  VERIFICA(circulos == 1 && linhas == 1);
}

TESTE("Sess\xC3\xA3o: CONTAR mostra quantos objetos h\xC3\xA1 por camada e tipo, e a sele\xC3\xA7\xC3\xA3o fica") {
  doc::Documento d;
  Sessao s(d);
  for (const char* c : {"LA N ARVORES", "LA A ARVORES", "C", "0 0", "1", "C", "10 0", "1", "C", "20 0", "1", "LA A 0", "L", "0 20", "10 20", ""}) s.texto(c);
  s.consumirMensagens();
  s.texto("CONTAR");
  s.texto("T");
  s.texto("");
  const auto m = s.consumirMensagens();
  VERIFICA(contem(m, "4 objetos selecionados"));
  VERIFICA(contem(m, "ARVORES: 3 (C\xC3\xADrculo: 3)"));
  VERIFICA(contem(m, "0: 1 (Linha: 1)"));
  VERIFICA(s.selecao().size() == 4);
}

TESTE("Sess\xC3\xA3o: FECHAR fecha polilinhas abertas, tirando o v\xC3\xA9rtice repetido do fim") {
  doc::Documento d;
  Sessao s(d);
  for (const char* c : {"PL", "0 0", "10 0", "10 10", "", "PL", "20 0", "30 0", "30 10", "20 0", "", "PL", "40 0", "50 0", "", "REC", "60 0", "70 10"})
    s.texto(c);
  VERIFICA(d.entidades().size() == 4);
  s.consumirMensagens();
  s.texto("FECHAR");
  s.texto("T");
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "2 polilinhas fechadas. 2 objeto(s) ficaram como estavam."));
  if (d.entidades().size() != 4) return;
  const auto* a = std::get_if<doc::Polilinha>(&d.entidades()[0].g);
  const auto* b = std::get_if<doc::Polilinha>(&d.entidades()[1].g);
  const auto* c = std::get_if<doc::Polilinha>(&d.entidades()[2].g);
  VERIFICA(a && a->fechada && a->v.size() == 3);
  VERIFICA(b && b->fechada && b->v.size() == 3);  // o (20, 0) repetido saiu
  VERIFICA(c && !c->fechada);                       // só dois vértices: fica aberta
  if (a) PERTO(doc::areaDe(d.entidades()[0].g), 50.0, 1e-9);
  d.desfazer();
  a = std::get_if<doc::Polilinha>(&d.entidades()[0].g);
  VERIFICA(a && !a->fechada);
}

TESTE("Sess\xC3\xA3o: COPIARCAMADA copia os selecionados para outra camada, criando-a se preciso") {
  doc::Documento d;
  Sessao s(d);
  for (const char* c : {"REC", "0 0", "10 10", "C", "20 0", "3"}) s.texto(c);
  s.consumirMensagens();
  s.texto("COPIARCAMADA \xC3\x81rea de APP");
  s.texto("T");
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "2 objetos copiados para a camada \xC3\x81rea de APP (criada agora)."));
  VERIFICA(d.entidades().size() == 4);
  VERIFICA(d.camada("\xC3\x81rea de APP") != nullptr);
  size_t naNova = 0;
  for (const auto& e : d.entidades()) naNova += e.camada == "\xC3\x81rea de APP";
  VERIFICA(naNova == 2);
  // Sem acento e em maiúsculas, acha a mesma camada.
  s.texto("COPIARCAMADA AREA DE APP");
  s.texto("U");
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "1 objeto copiado para a camada \xC3\x81rea de APP."));
  d.desfazer();
  VERIFICA(d.entidades().size() == 4);
}

TESTE("lerLatLon: graus decimais e graus, minutos e segundos com hemisf\xC3\xA9rio") {
  auto a = lerLatLon("-15,7801 -47,9292");
  VERIFICA(a.has_value());
  if (a) { PERTO(a->first, -15.7801, 1e-12); PERTO(a->second, -47.9292, 1e-12); }
  auto b = lerLatLon("15\xC2\xB0" "46'48\"S 47\xC2\xB0" "55'45\"W");
  VERIFICA(b.has_value());
  if (b) { PERTO(b->first, -(15 + 46 / 60.0 + 48 / 3600.0), 1e-12); PERTO(b->second, -(47 + 55 / 60.0 + 45 / 3600.0), 1e-12); }
  auto c = lerLatLon("47 55 45 O 15 46 48 S");  // longitude primeiro, O = oeste
  VERIFICA(c && std::abs(c->first + 15.78) < 0.01 && std::abs(c->second + 47.929) < 0.01);
  VERIFICA(!lerLatLon("abc"));
  VERIFICA(!lerLatLon("-15,78"));
  VERIFICA(!lerLatLon("95 10"));          // latitude fora de -90 a 90
  VERIFICA(!lerLatLon("15 46 S 16 10 S"));  // duas latitudes
}

TESTE("Sess\xC3\xA3o: PONTOGEO cria o ponto em UTM no fuso do desenho") {
  doc::Documento d;
  Sessao s(d);
  s.texto("FUSO 23");
  s.texto("PONTOGEO");
  s.texto("-15,7801 -47,9292");
  s.texto("");
  VERIFICA(d.entidades().size() == 1);
  if (d.entidades().empty()) return;
  const auto* p = std::get_if<doc::Ponto>(&d.entidades()[0].g);
  VERIFICA(p);
  const auto u = geodesia::geoParaUtm(-15.7801, -47.9292, 23, geodesia::Hemisferio::Sul);
  if (p) { PERTO(p->p.x, u.e, 1e-6); PERTO(p->p.y, u.n, 1e-6); }
  // Brasília fica perto de E 186 000, N 8 253 000 no fuso 23 S.
  if (p) VERIFICA(std::abs(p->p.x - 186000) < 2000 && std::abs(p->p.y - 8253000) < 3000);
  s.texto("PONTOGEO");
  s.texto("isso n\xC3\xA3o");
  VERIFICA(contem(s.consumirMensagens(), "N\xC3\xA3o entendi a latitude"));
}

TESTE("Sess\xC3\xA3o: RAMPA d\xC3\xA1 a inclina\xC3\xA7\xC3\xA3o entre dois pontos com cota") {
  doc::Documento d;
  Sessao s(d);
  s.texto("PO");
  s.texto("0 0 100");
  s.texto("40 30 105");
  s.texto("");
  s.consumirMensagens();
  s.texto("RAMPA");
  s.ponto({20, 20});  // no vazio: recusa
  VERIFICA(contem(s.consumirMensagens(), "n\xC3\xA3o h\xC3\xA1 ponto com cota"));
  s.ponto({0, 0});
  s.ponto({40, 30});
  const auto m = s.consumirMensagens();
  VERIFICA(contem(m, "Dist\xC3\xA2ncia horizontal 50,000"));
  VERIFICA(contem(m, "Desn\xC3\xADvel 5,000"));
  VERIFICA(contem(m, "Inclina\xC3\xA7\xC3\xA3o 10,00% (5,71\xC2\xB0, 1:10,0, subindo)"));
}

TESTE("Sess\xC3\xA3o: ABRIRPL abre a polilinha fechada sem mudar o desenho, e FECHAR volta ao que era") {
  doc::Documento d;
  Sessao s(d);
  for (const char* c : {"REC", "0 0", "10 5"}) s.texto(c);
  const double comp = doc::comprimento(d.entidades()[0].g);
  s.consumirMensagens();
  s.texto("ABRIRPL");
  s.texto("T");
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "1 polilinha aberta"));
  const auto* pl = std::get_if<doc::Polilinha>(&d.entidades()[0].g);
  VERIFICA(pl && !pl->fechada && pl->v.size() == 5);
  if (pl) VERIFICA(geo::quase(pl->v.front(), pl->v.back()));
  PERTO(doc::comprimento(d.entidades()[0].g), comp, 1e-9);  // mesmo perímetro: nada sumiu do desenho
  s.texto("FECHAR");
  s.texto("T");
  s.texto("");
  pl = std::get_if<doc::Polilinha>(&d.entidades()[0].g);
  VERIFICA(pl && pl->fechada && pl->v.size() == 4);
}

TESTE("Sess\xC3\xA3o: TEXTOLINHA gira os textos clicados para acompanhar a linha, sempre leg\xC3\xADveis") {
  doc::Documento d;
  Sessao s(d);
  // Linha desenhada da direita para a esquerda, a 150°: o texto fica a -30° (legível, não de cabeça para baixo).
  s.texto("L");
  s.texto("100 0");
  s.texto("80 11,547005383792516");  // 150° a partir do eixo x
  s.texto("");
  s.texto("TEXTO");
  s.ponto({0, 50});
  s.texto("Rua das Flores");
  s.texto("");
  const auto* l = std::get_if<doc::Linha>(&d.entidades()[0].g);
  VERIFICA(l);
  if (!l) return;
  s.texto("TEXTOLINHA");
  s.ponto((l->a + l->b) * 0.5);
  s.ponto({1, 50.5});  // em cima do texto
  s.texto("");
  const auto* t = std::get_if<doc::Texto>(&d.entidades()[1].g);
  VERIFICA(t);
  if (!t) return;
  PERTO(t->rotacao, -30.0, 1e-9);
}

TESTE("Sess\xC3\xA3o: NUMERAR escreve n\xC3\xBAmeros em sequ\xC3\xAAncia, com prefixo e in\xC3\xAD" "cio") {
  doc::Documento d;
  Sessao s(d);
  s.texto("NUMERAR Lote 7");
  s.ponto({0, 0});
  s.ponto({10, 0});
  s.texto("20 0");
  s.texto("");
  VERIFICA(d.entidades().size() == 3);
  std::vector<std::string> v;
  for (const auto& e : d.entidades())
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) v.push_back(t->conteudo);
  VERIFICA(v == std::vector<std::string>({"Lote 7", "Lote 8", "Lote 9"}));
  // Sem argumentos: 1, 2, ...
  s.texto("NUMERAR");
  s.ponto({0, 10});
  s.texto("");
  const auto* t = std::get_if<doc::Texto>(&d.entidades().back().g);
  VERIFICA(t && t->conteudo == "1");
  // Prefixo colado no número
  s.texto("NUMERAR L-1");
  s.ponto({0, 20});
  s.ponto({5, 20});
  s.texto("");
  t = std::get_if<doc::Texto>(&d.entidades().back().g);
  VERIFICA(t && t->conteudo == "L-2");
}

TESTE("Sess\xC3\xA3o: NUVEM desenha nuvem de revis\xC3\xA3o com arcos para fora, e aceita o comprimento do arco") {
  doc::Documento d;
  Sessao s(d);
  s.texto("NUVEM");
  s.ponto({20, 10});
  s.ponto({0, 0});  // cantos em qualquer ordem
  VERIFICA(d.entidades().size() == 1);
  if (d.entidades().empty()) return;
  const auto* pl = std::get_if<doc::Polilinha>(&d.entidades()[0].g);
  VERIFICA(pl && pl->fechada);
  if (!pl) return;
  // Automático: arco de 2,5 (um quarto do lado menor) → 8 + 4 + 8 + 4 = 24 arcos.
  VERIFICA(pl->v.size() == 24 && pl->bulge.size() == 24);
  // Cada arco de 120° com corda 2,5 soma um segmento circular fora do retângulo.
  const double r = 2.5 / (2 * std::sin(geo::PI / 3));
  const double seg = r * r / 2 * (2 * geo::PI / 3 - std::sin(2 * geo::PI / 3));
  PERTO(std::abs(doc::areaDe(d.entidades()[0].g)), 200 + 24 * seg, 1e-6);
  VERIFICA(contem(s.consumirMensagens(), "24 arcos"));
  // Comprimento digitado: 5 → 4 + 2 + 4 + 2 = 12 arcos; vale também para a próxima nuvem.
  s.texto("NUVEM");
  s.texto("5");
  s.ponto({0, 0});
  s.texto("@20 10");
  VERIFICA(d.entidades().size() == 2);
  if (d.entidades().size() == 2) {
    const auto* p2 = std::get_if<doc::Polilinha>(&d.entidades()[1].g);
    VERIFICA(p2 && p2->v.size() == 12);
  }
  VERIFICA(s.nuvemArco == 5);
  s.texto("NUVEM");
  s.ponto({0, 0});
  s.ponto({5, 0});
  VERIFICA(contem(s.consumirMensagens(), "sem largura ou sem altura"));
  VERIFICA(d.entidades().size() == 2);
}

TESTE("Sessão: ARCO por três pontos, nos dois sentidos, e recusa pontos alinhados") {
  doc::Documento d;
  Sessao s(d);
  // Anti-horário: (10,0) → (0,10) → (−10,0), semicírculo de cima.
  s.texto("A");
  s.texto("10 0");
  s.texto("0 10");
  s.texto("-10 0");
  // Horário: (−10,0) → (0,−10)… não: passando por (0,10) ao contrário é o mesmo arco.
  s.texto("A");
  s.texto("-10 0");
  s.texto("0 10");
  s.texto("10 0");
  VERIFICA(d.entidades().size() == 2);
  for (const auto& e : d.entidades()) {
    const auto* a = std::get_if<doc::Arco>(&e.g);
    VERIFICA(a != nullptr);
    if (!a) continue;
    PERTO(a->r, 10.0, 1e-9);
    PERTO(a->anguloInicial, 0.0, 1e-9);
    PERTO(a->anguloFinal, 180.0, 1e-9);
  }
  VERIFICA(contem(s.consumirMensagens(), "comprimento 31,416"));
  s.texto("A");
  s.texto("0 0");
  s.texto("1 1");
  s.texto("2 2");
  VERIFICA(contem(s.consumirMensagens(), "alinhados"));
  VERIFICA(s.emComando());
  s.cancelar();
  VERIFICA(d.entidades().size() == 2);
}

TESTE("Sessão: POLIGONO regular inscrito por centro e vértice, ou por raio digitado") {
  doc::Documento d;
  Sessao s(d);
  s.texto("POLIGONO 4");
  s.texto("0 0");
  s.texto("10 0");
  VERIFICA(d.entidades().size() == 1);
  if (!d.entidades().empty()) {
    const auto* pl = std::get_if<doc::Polilinha>(&d.entidades()[0].g);
    VERIFICA(pl && pl->fechada && pl->v.size() == 4);
    if (pl) {
      PERTO(geo::area(pl->v), 200.0, 1e-9);
      PERTO(pl->v[1].y, 10.0, 1e-9);
    }
  }
  s.texto("POL");  // os lados ficam: 4
  s.texto("0 0");
  s.texto("5");
  VERIFICA(d.entidades().size() == 2);
  if (d.entidades().size() == 2) {
    const auto* pl = std::get_if<doc::Polilinha>(&d.entidades()[1].g);
    VERIFICA(pl && pl->v.size() == 4);
    if (pl) PERTO(pl->v[0].y, 5.0, 1e-12);
  }
  s.consumirMensagens();
  s.texto("POLIGONO 2");
  VERIFICA(contem(s.consumirMensagens(), "Use POLIGONO"));
  VERIFICA(!s.emComando());
}

TESTE("Sessão: no raio do círculo, \"x y\" é ponto (não o número sem espaços)") {
  doc::Documento d;
  Sessao s(d);
  s.texto("C");
  s.texto("0 0");
  s.texto("10 0");
  VERIFICA(d.entidades().size() == 1);
  if (!d.entidades().empty()) {
    const auto* c = std::get_if<doc::Circulo>(&d.entidades()[0].g);
    VERIFICA(c != nullptr);
    if (c) PERTO(c->r, 10.0, 1e-12);
  }
  s.texto("C");
  s.texto("0 0");
  s.texto("7,5");
  VERIFICA(d.entidades().size() == 2);
  if (d.entidades().size() == 2) {
    const auto* c = std::get_if<doc::Circulo>(&d.entidades()[1].g);
    if (c) PERTO(c->r, 7.5, 1e-12);
  }
}

TESTE("Sessão: X explode polilinha fechada com trecho curvo em linhas e arco, mantendo a camada") {
  doc::Documento d;
  Sessao s(d);
  // Quadrado 10×10 com o lado de cima trocado por meia-volta para fora (bulge 1, anti-horário de (10,10) a (0,10)).
  doc::Polilinha pl;
  pl.v = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
  pl.bulge = {0, 0, 1, 0};
  pl.fechada = true;
  doc::Entidade e{0, "LOTES", 3, pl};
  d.adicionar(e);
  d.adicionar({0, "0", 256, doc::Circulo{{50, 50}, 2}});
  s.selecionarTudo();
  s.texto("X");
  size_t linhas = 0, arcos = 0, circulos = 0;
  for (const auto& x : d.entidades()) {
    if (std::holds_alternative<doc::Linha>(x.g)) { ++linhas; VERIFICA(x.camada == "LOTES" && x.cor == 3); }
    if (const auto* a = std::get_if<doc::Arco>(&x.g)) {
      ++arcos;
      PERTO(a->c.x, 5.0, 1e-9);
      PERTO(a->c.y, 10.0, 1e-9);
      PERTO(a->r, 5.0, 1e-9);
      PERTO(a->anguloInicial, 0.0, 1e-9);
      PERTO(a->anguloFinal, 180.0, 1e-9);
    }
    circulos += std::holds_alternative<doc::Circulo>(x.g);
  }
  VERIFICA(linhas == 3);
  VERIFICA(arcos == 1);
  VERIFICA(circulos == 1);  // círculo não se explode
  VERIFICA(contem(s.consumirMensagens(), "1 polilinha explodida em 4 linhas e arcos"));
  s.texto("U");
  VERIFICA(d.entidades().size() == 2);
  // Trecho curvo horário (bulge −1) de (0,0) a (10,0) passa por cima: o arco gravado vai de 0° a 180°, anti-horário.
  const auto gs = doc::explodir(doc::Polilinha{{{0, 0}, {10, 0}}, {-1, 0}, false, 0});
  VERIFICA(gs.size() == 1);
  if (gs.size() == 1) {
    const auto* a = std::get_if<doc::Arco>(&gs[0]);
    VERIFICA(a != nullptr);
    if (a) {
      PERTO(a->c.x, 5.0, 1e-9);
      PERTO(std::fmod(a->anguloInicial + 360, 360), 0.0, 1e-9);
      PERTO(std::fmod(a->anguloFinal + 360, 360), 180.0, 1e-9);
    }
  }
}

TESTE("Comprimento e ponto ao longo: linha, polilinha com trecho curvo, arco e círculo") {
  doc::Polilinha pl;
  pl.v = {{0, 0}, {10, 0}, {10, 10}};
  pl.bulge = {0, 1, 0};  // meia-volta de raio 5 entre (10,0) e (10,10), anti-horário: passa por x = 15
  const double L = 10 + geo::PI * 5;
  PERTO(doc::comprimento(pl), L, 1e-9);
  const auto meio = doc::pontoNaDistancia(pl, 10 + geo::PI * 2.5);
  VERIFICA(meio.has_value());
  if (meio) { PERTO(meio->x, 15.0, 1e-9); PERTO(meio->y, 5.0, 1e-9); }
  const auto fim = doc::pontoNaDistancia(pl, L);
  if (fim) { PERTO(fim->x, 10.0, 1e-9); PERTO(fim->y, 10.0, 1e-9); }
  VERIFICA(!doc::pontoNaDistancia(pl, L + 1));
  const doc::Arco a{{0, 0}, 2, 350, 10};  // atravessa o 0°: 20°
  PERTO(doc::comprimento(a), geo::rad(20) * 2, 1e-12);
  const auto q = doc::pontoNaDistancia(a, geo::rad(10) * 2);
  if (q) { PERTO(q->x, 2.0, 1e-12); PERTO(q->y, 0.0, 1e-12); }
  PERTO(doc::comprimento(doc::Circulo{{0, 0}, 1}), 2 * geo::PI, 1e-12);
  PERTO(doc::comprimento(doc::Texto{}), 0.0, 0);
}

TESTE("Sessão: DIVIDIR e MEDIR marcam pontos ao longo dos objetos selecionados") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {100, 0}, 0, 0}});
  d.adicionar({0, "0", 256, doc::Circulo{{0, 50}, 10}});
  s.selecionarTudo();
  s.texto("DIVIDIR 4");
  std::vector<geo::Vec2> pts;
  for (const auto& e : d.entidades())
    if (const auto* p = std::get_if<doc::Ponto>(&e.g)) pts.push_back(p->p);
  VERIFICA(pts.size() == 3 + 4);  // linha aberta: 3 internos; círculo fechado: 4
  if (pts.size() == 7) {
    PERTO(pts[0].x, 25.0, 1e-12);
    PERTO(pts[2].x, 75.0, 1e-12);
    PERTO(pts[3].x, 10.0, 1e-12);  // círculo começa em 0°
    PERTO(pts[4].y, 60.0, 1e-9);
  }
  VERIFICA(contem(s.consumirMensagens(), "7 pontos em 2 objetos"));
  s.texto("U");
  s.selecionarTudo();
  s.texto("MEDIR 20");
  size_t n = 0;
  for (const auto& e : d.entidades()) n += std::holds_alternative<doc::Ponto>(e.g);
  VERIFICA(n == 5 + 3);  // linha: 20, 40, 60, 80 e 100; círculo (62,8): 20, 40, 60
  s.texto("U");
  s.consumirMensagens();
  s.texto("DIVIDIR 1");
  VERIFICA(contem(s.consumirMensagens(), "Use DIVIDIR"));
  s.texto("MEDIR");
  VERIFICA(contem(s.consumirMensagens(), "Use MEDIR"));
  VERIFICA(d.entidades().size() == 2);
}

TESTE("Sessão: AZDIST escreve azimute (ou rumo) e distância em cada lado reto, legível e paralelo") {
  doc::Documento d;
  Sessao s(d);
  doc::Polilinha pl;
  pl.v = {{0, 0}, {30, 40}, {0, 40}};  // lado 1: 50 m a 36°52'12"; lado 2: 30 m para oeste; fechamento: 40 m para o sul
  pl.bulge = {0, 0, 0};
  pl.fechada = true;
  d.adicionar({0, "0", 256, pl});
  s.selecionarTudo();
  s.texto("AZDIST 1");
  std::vector<const doc::Texto*> ts;
  for (const auto& e : d.entidades())
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) { ts.push_back(t); VERIFICA(e.camada == "AZIMUTES DISTANCIAS"); }
  VERIFICA(ts.size() == 6);
  if (ts.size() == 6) {
    VERIFICA(ts[0]->conteudo == "Az 36°52'12\"");
    VERIFICA(ts[1]->conteudo == "50,00 m");
    PERTO(ts[0]->rotacao, 53.130102354156, 1e-9);
    VERIFICA(ts[2]->conteudo == "Az 270°00'00\"");
    PERTO(ts[2]->rotacao, 0.0, 1e-9);  // para oeste, mas o texto fica de pé
    VERIFICA(ts[4]->conteudo == "Az 180°00'00\"");
    PERTO(ts[4]->rotacao, 90.0, 1e-9);
    // Ângulo acima do lado, distância abaixo (lado 2 em y = 40, texto horizontal).
    VERIFICA(ts[2]->p.y > 40 && ts[3]->p.y < 40);
  }
  s.texto("U");
  s.selecionarTudo();
  s.texto("AZDIST R");
  bool rumo = false;
  for (const auto& e : d.entidades())
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) rumo |= t->conteudo == "36°52'12\" NE";
  VERIFICA(rumo);
  s.consumirMensagens();
  s.texto("AZDIST -2");
  VERIFICA(contem(s.consumirMensagens(), "Use AZDIST"));
}

TESTE("Sessão: CARIMBO desenha a folha ABNT na escala, com quadro, margens e carimbo") {
  doc::Documento d;
  Sessao s(d);
  s.texto("CARIMBO A1 1:2000");
  s.texto("1000 5000");
  std::vector<const doc::Polilinha*> folha, carimbo;
  std::vector<std::string> textos;
  for (const auto& e : d.entidades()) {
    if (const auto* pl = std::get_if<doc::Polilinha>(&e.g)) (e.camada == "FOLHA" ? folha : carimbo).push_back(pl);
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) textos.push_back(t->conteudo);
  }
  VERIFICA(folha.size() == 2 && carimbo.size() == 1);
  if (folha.size() == 2) {
    // A1 = 841 × 594 mm; em 1:2000, 1682 × 1188 m.
    PERTO(folha[0]->v[2].x, 1000 + 1682.0, 1e-9);
    PERTO(folha[0]->v[2].y, 5000 + 1188.0, 1e-9);
    // Quadro: 25 mm à esquerda (50 m) e 10 mm nos outros lados (20 m).
    PERTO(folha[1]->v[0].x, 1050.0, 1e-9);
    PERTO(folha[1]->v[0].y, 5020.0, 1e-9);
    PERTO(folha[1]->v[2].x, 1000 + 1682 - 20.0, 1e-9);
  }
  if (carimbo.size() == 1) PERTO(carimbo[0]->v[1].x - carimbo[0]->v[0].x, 350.0, 1e-9);  // 175 mm
  VERIFICA(std::find(textos.begin(), textos.end(), "ESCALA 1:2.000") != textos.end());
  VERIFICA(std::find(textos.begin(), textos.end(), "FOLHA A1") != textos.end());
  VERIFICA(!s.emComando());
  s.texto("U");
  VERIFICA(d.entidades().empty());
  s.texto("CARIMBO A7");
  VERIFICA(contem(s.consumirMensagens(), "Use CARIMBO"));
  VERIFICA(!s.emComando());
}

TESTE("Sessão: PONTO cria pontos numerados com cota, por clique, x y z ou relativo") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Ponto{{0, 0}, 5}, {{"PONTO", "P7"}, {"DESCRICAO", ""}}});
  s.texto("PONTO 100");
  s.ponto({10, 20});
  s.texto("30 40 95,5");
  s.texto("@5 0");
  s.texto("");
  VERIFICA(!s.emComando());
  std::vector<std::pair<std::string, double>> pts;
  for (const auto& e : d.entidades())
    if (const auto* p = std::get_if<doc::Ponto>(&e.g)) pts.push_back({e.atributos.empty() ? "" : e.atributos[0].second, p->z});
  VERIFICA(pts.size() == 4);
  if (pts.size() == 4) {
    VERIFICA(pts[1].first == "P8");
    PERTO(pts[1].second, 100.0, 0);
    VERIFICA(pts[2].first == "P9");
    PERTO(pts[2].second, 95.5, 1e-12);
    VERIFICA(pts[3].first == "P10");
  }
  if (const auto* p = std::get_if<doc::Ponto>(&d.entidades().back().g)) {
    PERTO(p->p.x, 35.0, 1e-12);
    PERTO(p->p.y, 40.0, 1e-12);
  }
  s.texto("PONTO abc");
  VERIFICA(contem(s.consumirMensagens(), "Use PONTO"));
  VERIFICA(!s.emComando());
}

TESTE("Sessão: NORTE e ESCALAGRAFICA no tamanho da escala da folha") {
  doc::Documento d;
  Sessao s(d);
  s.texto("NORTE 1:1000");
  s.texto("100 100");
  double ymin = 1e300, ymax = -1e300;
  bool letraN = false;
  for (const auto& e : d.entidades()) {
    if (const auto* pl = std::get_if<doc::Polilinha>(&e.g))
      for (auto v : pl->v) { ymin = std::min(ymin, v.y); ymax = std::max(ymax, v.y); }
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) letraN |= t->conteudo == "N";
  }
  VERIFICA(letraN);
  PERTO(ymax, 110.0, 1e-9);  // 20 mm em 1:1000 = 20 m, centrada no ponto
  s.texto("U");
  VERIFICA(d.entidades().empty());
  // 1:1500: 20 mm = 30 m; o redondo mais perto é 25 m, barra de 0 a 125 m.
  s.texto("ESCALAGRAFICA 1500");
  s.texto("0 0");
  std::vector<std::string> ts;
  double xmax = -1e300;
  for (const auto& e : d.entidades()) {
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) ts.push_back(t->conteudo);
    if (const auto* pl = std::get_if<doc::Polilinha>(&e.g)) for (auto v : pl->v) xmax = std::max(xmax, v.x);
  }
  PERTO(xmax, 125.0, 1e-9);
  VERIFICA(std::find(ts.begin(), ts.end(), "125 m") != ts.end());
  VERIFICA(std::find(ts.begin(), ts.end(), "ESCALA 1:1.500") != ts.end());
  VERIFICA(contem(s.consumirMensagens(), "5 partes de 25 m"));
  // A escala fica para o próximo CARIMBO/NORTE.
  VERIFICA(s.folhaEscala == 1500);
  s.texto("NORTE x");
  VERIFICA(contem(s.consumirMensagens(), "Use NORTE"));
}

TESTE("Sessão: ED troca o conteúdo do texto clicado, mantendo posição e altura; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "TEXTOS", 2, doc::Texto{{10, 10}, 2.5, 30, "Lote 1"}});
  d.adicionar({0, "0", 256, doc::Linha{{100, 100}, {200, 100}, 0, 0}});
  s.texto("ED");
  s.ponto({150, 100});  // linha não é texto
  VERIFICA(contem(s.consumirMensagens(), "não há texto"));
  s.ponto({10.2, 10.3});
  VERIFICA(s.aviso().find("atual: Lote 1") != std::string::npos);
  s.texto("Lote 1-A (desmembrado)");
  VERIFICA(s.emComando());  // pode clicar no próximo
  s.texto("10.1 10.2");  // coordenada digitada vale como clique
  VERIFICA(s.aviso().find("atual: Lote 1-A") != std::string::npos);
  s.texto("");  // Enter mantém
  s.texto("");
  VERIFICA(!s.emComando());
  const auto* t = std::get_if<doc::Texto>(&d.entidades()[0].g);
  VERIFICA(t && t->conteudo == "Lote 1-A (desmembrado)");
  if (t) { PERTO(t->altura, 2.5, 0); PERTO(t->rotacao, 30.0, 0); PERTO(t->p.x, 10.0, 0); }
  VERIFICA(d.entidades()[0].camada == "TEXTOS");
  s.texto("U");
  t = std::get_if<doc::Texto>(&d.entidades()[0].g);
  VERIFICA(t && t->conteudo == "Lote 1");
}

TESTE("Sessão: EL desenha elipse por centro, fim do eixo e semieixo digitado ou clicado") {
  doc::Documento d;
  Sessao s(d);
  s.texto("EL");
  s.ponto({10, 20});
  s.texto("40 20");  // fim do primeiro eixo: semieixo 30 na horizontal
  s.texto("10");     // outro semieixo
  VERIFICA(!s.emComando());
  VERIFICA(d.entidades().size() == 1);
  const auto* pl = std::get_if<doc::Polilinha>(&d.entidades()[0].g);
  VERIFICA(pl && pl->fechada && pl->v.size() == 128);
  if (pl) {
    PERTO(pl->v[0].x, 40.0, 1e-9);
    PERTO(pl->v[0].y, 20.0, 1e-9);
    PERTO(pl->v[32].x, 10.0, 1e-9);
    PERTO(pl->v[32].y, 30.0, 1e-9);
    PERTO(geo::area(pl->v), geo::PI * 30 * 10, 0.5);  // polígono de 128 lados quase igual à elipse
  }
  VERIFICA(contem(s.consumirMensagens(), "área 942,478"));
  // Eixo inclinado e semieixo por clique (distância do centro ao ponto).
  s.texto("ELIPSE");
  s.texto("0 0");
  s.texto("3 4");     // semieixo 5 inclinado
  s.ponto({0, 2});    // semieixo 2
  const auto* p2 = std::get_if<doc::Polilinha>(&d.entidades()[1].g);
  VERIFICA(p2 && p2->v.size() == 128);
  if (p2) {
    PERTO(p2->v[32].x, -1.6, 1e-9);  // perpendicular ao eixo, com 2 de comprimento
    PERTO(p2->v[32].y, 1.2, 1e-9);
  }
  s.texto("U");
  VERIFICA(d.entidades().size() == 1);
}

TESTE("Inverter: linha troca as pontas; polilinha aberta e fechada mantêm as curvas") {
  auto l = doc::inverter(doc::Linha{{0, 0}, {10, 0}, 1, 2});
  const auto* li = l ? std::get_if<doc::Linha>(&*l) : nullptr;
  VERIFICA(li && li->a.x == 10 && li->b.x == 0 && li->za == 2 && li->zb == 1);
  // Aberta: reto de (0,0) a (10,0), depois meia volta até (10,10).
  doc::Polilinha pl{{{0, 0}, {10, 0}, {10, 10}}, {0, 1, 0}, false, 0};
  auto r = doc::inverter(pl);
  const auto* pi = r ? std::get_if<doc::Polilinha>(&*r) : nullptr;
  VERIFICA(pi && pi->v.size() == 3 && pi->bulge.size() == 3);
  if (pi) {
    VERIFICA(pi->v[0].y == 10 && pi->v[2].x == 0);
    PERTO(pi->bulge[0], -1.0, 0);
    PERTO(pi->bulge[1], 0.0, 0);
    PERTO(doc::comprimento(*r), doc::comprimento(pl), 1e-9);
    // O meio do trecho curvo continua do mesmo lado (x = 15).
    const auto m = doc::pontoNaDistancia(*r, geo::PI * 5 / 2);
    VERIFICA(m.has_value());
    if (m) { PERTO(m->x, 15.0, 1e-9); PERTO(m->y, 5.0, 1e-9); }
  }
  // Fechada com o fechamento curvo: área e comprimento iguais, o primeiro vértice vira o último.
  doc::Polilinha f{{{0, 0}, {10, 0}, {10, 10}, {0, 10}}, {0, 0, 0, 0.5}, true, 0};
  auto rf = doc::inverter(f);
  const auto* pf = rf ? std::get_if<doc::Polilinha>(&*rf) : nullptr;
  VERIFICA(pf && pf->fechada && pf->v[3].x == 0 && pf->v[3].y == 0);
  if (pf) PERTO(pf->bulge[3], -0.5, 0);
  PERTO(doc::comprimento(*rf), doc::comprimento(f), 1e-9);
  // Inverter duas vezes devolve o original.
  auto ff = doc::inverter(*rf);
  const auto* pff = ff ? std::get_if<doc::Polilinha>(&*ff) : nullptr;
  VERIFICA(pff && pff->v == f.v && pff->bulge == f.bulge);
  VERIFICA(!doc::inverter(doc::Circulo{{0, 0}, 5}).has_value());
}

TESTE("Sessão: INV inverte a seleção e U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "EIXO", 256, doc::Linha{{0, 0}, {100, 0}, 0, 0}});
  d.adicionar({0, "0", 256, doc::Circulo{{50, 50}, 5}});
  s.texto("INV");
  s.texto("T");
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "1 objeto invertido"));
  const auto* l = std::get_if<doc::Linha>(&d.entidades()[0].g);
  VERIFICA(l && l->a.x == 100 && d.entidades()[0].camada == "EIXO");
  s.texto("U");
  l = std::get_if<doc::Linha>(&d.entidades()[0].g);
  VERIFICA(l && l->a.x == 0);
}

TESTE("Alongar: linha, arco e polilinha aberta pela ponta mais próxima") {
  auto l = doc::alongar(doc::Linha{{0, 0}, {10, 0}, 0, 0}, {9, 1}, 5);
  const auto* li = l ? std::get_if<doc::Linha>(&*l) : nullptr;
  VERIFICA(li && li->a.x == 0);
  if (li) PERTO(li->b.x, 15.0, 1e-12);
  l = doc::alongar(doc::Linha{{0, 0}, {10, 0}, 0, 0}, {1, 0}, -4);  // encurta pelo início
  li = l ? std::get_if<doc::Linha>(&*l) : nullptr;
  VERIFICA(li && li->b.x == 10);
  if (li) PERTO(li->a.x, 4.0, 1e-12);
  VERIFICA(!doc::alongar(doc::Linha{{0, 0}, {10, 0}, 0, 0}, {10, 0}, -10).has_value());  // sumiria
  // Arco de raio 10 de 0° a 90°: alongar o fim em 10·π/2 leva a 180°.
  auto a = doc::alongar(doc::Arco{{0, 0}, 10, 0, 90}, {0, 10}, 10 * geo::PI / 2);
  const auto* ar = a ? std::get_if<doc::Arco>(&*a) : nullptr;
  VERIFICA(ar && ar->anguloInicial == 0);
  if (ar) PERTO(ar->anguloFinal, 180.0, 1e-9);
  a = doc::alongar(doc::Arco{{0, 0}, 10, 0, 90}, {10, 0}, 10 * geo::PI / 4);  // pelo início: recua 45°
  ar = a ? std::get_if<doc::Arco>(&*a) : nullptr;
  if (ar) PERTO(ar->anguloInicial, -45.0, 1e-9);
  VERIFICA(!doc::alongar(doc::Arco{{0, 0}, 10, 0, 270}, {0, -10}, 10 * geo::PI).has_value());  // passaria de uma volta
  // Polilinha: só a ponta reta.
  doc::Polilinha pl{{{0, 0}, {10, 0}, {10, 10}}, {0, 0, 0}, false, 0};
  auto p = doc::alongar(pl, {10, 9}, 2);
  const auto* pp = p ? std::get_if<doc::Polilinha>(&*p) : nullptr;
  VERIFICA(pp && pp->v.size() == 3);
  if (pp) PERTO(pp->v[2].y, 12.0, 1e-12);
  pl.bulge = {0, 1, 0};
  VERIFICA(!doc::alongar(pl, {10, 9}, 2).has_value());
  VERIFICA(!doc::alongar(doc::Circulo{{0, 0}, 5}, {5, 0}, 1).has_value());
}

TESTE("Sessão: ALONGAR 5 alonga as pontas clicadas; número troca a distância; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {100, 0}, 0, 0}});
  s.texto("ALONGAR 5");
  s.ponto({99, 0});
  VERIFICA(contem(s.consumirMensagens(), "Comprimento agora 105"));
  s.texto("-10");
  VERIFICA(s.aviso().find("encurtar 10") != std::string::npos);
  s.texto("0.5 0");  // coordenada digitada vale como clique
  s.texto("");
  VERIFICA(!s.emComando());
  const auto* l = std::get_if<doc::Linha>(&d.entidades()[0].g);
  VERIFICA(l != nullptr);
  if (l) { PERTO(l->a.x, 10.0, 1e-9); PERTO(l->b.x, 105.0, 1e-9); }
  s.texto("U");
  l = std::get_if<doc::Linha>(&d.entidades()[0].g);
  if (l) PERTO(l->a.x, 0.0, 1e-9);
  s.texto("ALONGAR 0");
  VERIFICA(!s.emComando());
}

TESTE("Sessão: DRA e DDI cotam círculo e arco; recusam linha") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Circulo{{0, 0}, 5}});
  d.adicionar({0, "0", 256, doc::Arco{{100, 0}, 10, 0, 90}});
  d.adicionar({0, "0", 256, doc::Linha{{0, 50}, {10, 50}, 0, 0}});
  s.texto("DRA");
  s.ponto({5, 50});
  VERIFICA(contem(s.consumirMensagens(), "não há círculo"));
  s.ponto({5, 0});
  VERIFICA(s.aviso().find("Posição do valor") != std::string::npos);
  s.texto("12 0");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Cota: R 5,00"));
  s.texto("DIMDIAMETER");
  s.ponto({100, 10});
  s.ponto({110, 10});
  VERIFICA(contem(s.consumirMensagens(), "20,00"));
  const size_t n = d.entidades().size();
  s.texto("U");
  VERIFICA(d.entidades().size() == n - 6);
}

TESTE("Sessão: DAN cota o ângulo entre dois lados digitados") {
  doc::Documento d;
  Sessao s(d);
  s.texto("DAN");
  s.texto("0 0");
  s.texto("10 0");
  s.texto("0 10");
  s.texto("6 6");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Cota: 90,00"));
  VERIFICA(!d.entidades().empty());
}

TESTE("Área exata de contorno com trechos curvos; RAREA escreve área e perímetro na camada AREAS") {
  // Quadrado 20×20 com o lado de cima trocado por meia volta para fora (raio 10): 400 + π·100/2.
  doc::Polilinha pl{{{0, 0}, {20, 0}, {20, 20}, {0, 20}}, {0, 0, 1, 0}, true, 0};
  PERTO(doc::areaDe(pl), 400 + geo::PI * 50, 1e-9);
  pl.bulge = {0, 0, -1, 0};  // meia volta para dentro
  PERTO(doc::areaDe(pl), 400 - geo::PI * 50, 1e-9);
  // Sentido horário dá o mesmo valor.
  auto inv = doc::inverter(pl);
  if (inv) PERTO(doc::areaDe(*inv), 400 - geo::PI * 50, 1e-9);
  PERTO(doc::areaDe(doc::Circulo{{0, 0}, 100}), geo::PI * 10000, 1e-6);
  VERIFICA(doc::areaDe(doc::Linha{{0, 0}, {1, 1}, 0, 0}) == 0);

  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "LOTES", 256, doc::Polilinha{{{0, 0}, {100, 0}, {100, 50}, {0, 50}}, {0, 0, 0, 0}, true, 0}});
  d.adicionar({0, "0", 256, doc::Linha{{0, 100}, {10, 100}, 0, 0}});
  s.texto("RAREA");
  s.texto("T");
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "1 área rotulada; soma 5.000,00 m² (0,5000 ha)"));
  size_t textos = 0;
  for (const auto& e : d.entidades())
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) {
      ++textos;
      VERIFICA(e.camada == "AREAS");
      VERIFICA(t->conteudo == "\xC3\x81rea: 5.000,00 m\xC2\xB2" || t->conteudo == "Per\xC3\xADmetro: 300,00 m");
      VERIFICA(t->p.x < 50 && t->p.x > 30);  // centrado perto de x = 50
    }
  VERIFICA(textos == 2);
  s.texto("U");
  VERIFICA(d.entidades().size() == 2);
}

TESTE("Sessão: RCO rotula E e N de vários pontos com linha de chamada; U desfaz o último") {
  doc::Documento d;
  Sessao s(d);
  s.texto("RCO");
  s.texto("500123.4567 9400000");
  s.texto("@10 5");
  VERIFICA(contem(s.consumirMensagens(), "E 500.123,457  N 9.400.000,000"));
  VERIFICA(s.emComando());  // pode rotular o próximo
  s.texto("0 0");
  s.texto("-10 5");  // à esquerda: o patamar vai para a esquerda
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(d.entidades().size() == 10);
  size_t textos = 0;
  for (const auto& e : d.entidades()) {
    VERIFICA(e.camada == "COORDENADAS");
    if (const auto* t = std::get_if<doc::Texto>(&e.g); t && t->conteudo == "N 0,000") {
      ++textos;
      VERIFICA(t->p.x < -10);
    }
  }
  VERIFICA(textos == 1);
  s.texto("U");
  VERIFICA(d.entidades().size() == 5);
}

TESTE("Sessão: QAREAS monta o quadro com o nome do texto de dentro, área, hectares, perímetro e total") {
  doc::Documento d;
  Sessao s(d);
  // Dois lotes lado a lado; só o primeiro tem nome escrito dentro.
  d.adicionar({0, "LOTES", 256, doc::Polilinha{{{0, 0}, {100, 0}, {100, 50}, {0, 50}}, {0, 0, 0, 0}, true, 0}});
  d.adicionar({0, "LOTES", 256, doc::Polilinha{{{100, 0}, {200, 0}, {200, 100}, {100, 100}}, {0, 0, 0, 0}, true, 0}});
  d.adicionar({0, "TEXTOS", 256, doc::Texto{{40, 20}, 2, 0, "Lote 1"}});
  s.texto("QAREAS");
  s.texto("T");
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Quadro com 2 áreas; total 15.000,00 m² (1,5000 ha)"));
  std::vector<std::string> textos;
  for (const auto& e : d.entidades())
    if (const auto* t = std::get_if<doc::Texto>(&e.g); t && e.camada == "QUADRO AREAS") textos.push_back(t->conteudo);
  auto tem = [&](const std::string& x) { return std::find(textos.begin(), textos.end(), x) != textos.end(); };
  VERIFICA(tem("QUADRO DE \xC3\x81REAS (2)"));
  VERIFICA(tem("Lote 1") && tem("\xC3\x81rea 1"));  // o lote mais alto vem primeiro e não tem nome
  VERIFICA(tem("10.000,00") && tem("1,0000") && tem("400,00"));
  VERIFICA(tem("5.000,00") && tem("300,00") && tem("TOTAL") && tem("15.000,00"));
  s.texto("U");
  VERIFICA(d.entidades().size() == 3);
}

TESTE("Sessão: TABELAPONTOS continua igual depois de usar a tabela compartilhada") {
  doc::Documento d;
  Sessao s(d);
  s.texto("PONTO 10");
  s.texto("0 0");
  s.texto("10 10");
  s.texto("");
  s.texto("TABELAPONTOS 1");
  s.texto("T");
  s.texto("");
  size_t textos = 0;
  bool titulo = false;
  for (const auto& e : d.entidades())
    if (const auto* t = std::get_if<doc::Texto>(&e.g); t && e.camada == "TABELA PONTOS") {
      ++textos;
      titulo = titulo || t->conteudo == "TABELA DE PONTOS (2)";
      PERTO(t->altura, 1.0, 0);
    }
  VERIFICA(titulo);
  VERIFICA(textos >= 1 + 5 + 2 * 4);  // título, cabeçalho e as células com conteúdo
}

TESTE("Sessão: ESTACAS marca e numera as estacas do eixo, com a final fracionária") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "EIXO", 256, doc::Polilinha{{{0, 0}, {50, 0}, {50, 55}}, {0, 0, 0}, false, 0}});  // 105 m
  s.texto("ESTACAS");
  s.texto("T");
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "7 estacas de 20,00 m em 1 eixo; a última é 5 + 5,00"));
  std::vector<std::string> nomes;
  size_t tracos = 0;
  for (const auto& e : d.entidades()) {
    if (e.camada != "ESTAQUEAMENTO") continue;
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) nomes.push_back(t->conteudo);
    if (std::holds_alternative<doc::Linha>(e.g)) ++tracos;
  }
  VERIFICA(tracos == 7);
  VERIFICA(nomes.size() == 7 && nomes[0] == "0" && nomes[2] == "2" && nomes[6] == "5 + 5,00");
  // A estaca 3 (60 m) fica no segundo trecho, em (50, 10), com o traço na horizontal.
  for (const auto& e : d.entidades())
    if (const auto* l = std::get_if<doc::Linha>(&e.g); l && e.camada == "ESTAQUEAMENTO" && std::abs((l->a.y + l->b.y) / 2 - 10) < 1e-6) {
      PERTO((l->a.x + l->b.x) / 2, 50.0, 1e-6);
      PERTO(l->a.y, l->b.y, 1e-6);
    }
  s.texto("ESTACAS 50");
  s.ponto({30, 0});  // só o eixo (as estacas já desenhadas também são linhas)
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "a última é 2 + 5,00"));
  s.texto("ESTACAS 0");
  VERIFICA(!s.emComando());
}

TESTE("Sessão: FAIXA 30 desenha as paralelas dos dois lados do rio, na camada da faixa") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "RIO", 256, doc::Polilinha{{{0, 0}, {100, 0}, {200, 50}}, {0, 0, 0}, false, 0}});
  s.texto("FAIXA 30");
  s.texto("T");
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Faixa de 30,00 m para cada lado de 1 objeto"));
  std::vector<const doc::Polilinha*> lados;
  for (const auto& e : d.entidades())
    if (e.camada == "FAIXA 30,00 m")
      if (const auto* p = std::get_if<doc::Polilinha>(&e.g)) lados.push_back(p);
  VERIFICA(lados.size() == 2);
  if (lados.size() == 2) {
    // Um lado começa em (0, 30) e o outro em (0, −30).
    const double y0 = lados[0]->v[0].y, y1 = lados[1]->v[0].y;
    PERTO(std::max(y0, y1), 30.0, 1e-9);
    PERTO(std::min(y0, y1), -30.0, 1e-9);
  }
  s.texto("U");
  VERIFICA(d.entidades().size() == 1);
  s.texto("FAIXA");
  VERIFICA(!s.emComando());
  // Nascente (ponto): círculo de 50 m em volta.
  d.adicionar({0, "NASCENTES", 256, doc::Ponto{{500, 500}, 0}});
  s.texto("FAIXA 50");
  s.ponto({500, 500});
  s.texto("");
  bool circulo = false;
  for (const auto& e : d.entidades())
    if (const auto* c = std::get_if<doc::Circulo>(&e.g); c && e.camada == "FAIXA 50,00 m") circulo = c->r == 50 && c->c == geo::Vec2(500, 500);
  VERIFICA(circulo);
}

TESTE("Sessão: BUFFER une as áreas em volta de rio e nascente e informa a área") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "RIO", 256, doc::Linha{{0, 0}, {100, 0}, 0, 0}});
  d.adicionar({0, "NASCENTES", 256, doc::Ponto{{300, 0}, 0}});
  d.adicionar({0, "NASCENTES", 256, doc::Ponto{{310, 0}, 0}});  // os dois círculos se sobrepõem: viram um polígono
  s.texto("BUFFER 30");
  s.texto("T");
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Buffer de 30,00 m: 2 polígonos"));
  double area = 0;
  size_t n = 0;
  for (const auto& e : d.entidades())
    if (const auto* p = std::get_if<doc::Polilinha>(&e.g); p && e.camada == "BUFFER 30,00 m") {
      VERIFICA(p->fechada);
      area += geo::area(p->v);
      ++n;
    }
  VERIFICA(n == 2);
  // Rio: 100×60 + π·30². Nascentes: dois círculos de raio 30 com centros a 10 m (união).
  const double r = 30, dd = 10;
  const double lente = 2 * r * r * std::acos(dd / (2 * r)) - dd / 2 * std::sqrt(4 * r * r - dd * dd);
  const double esperado = 6000 + geo::PI * 900 + 2 * geo::PI * 900 - lente;
  PERTO(area, esperado, esperado * 1e-4);
  s.texto("U");
  VERIFICA(d.entidades().size() == 3);
}

TESTE("Sessão: SOBREPOSICAO mede quanto de cada lote cai dentro da referência") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "LOTES", 256, doc::Polilinha{{{0, 0}, {100, 0}, {100, 50}, {0, 50}}, {0, 0, 0, 0}, true, 0}});
  d.adicionar({0, "LOTES", 256, doc::Polilinha{{{0, 100}, {100, 100}, {100, 150}, {0, 150}}, {0, 0, 0, 0}, true, 0}});
  d.adicionar({0, "TEXTOS", 2, doc::Texto{{20, 25}, 2.5, 0, "Lote A"}});
  // Referência (APP): cobre de x = 75 em diante nos dois lotes; um círculo também conta.
  d.adicionar({0, "APP", 256, doc::Polilinha{{{75, -10}, {200, -10}, {200, 200}, {75, 200}}, {0, 0, 0, 0}, true, 0}});
  const size_t antes = d.entidades().size();
  s.texto("SOBREPOSICAO");
  VERIFICA(s.emComando());
  s.ponto({50, 0});
  s.ponto({50, 150});
  s.texto("");
  s.ponto({200, 50});
  s.texto("");
  VERIFICA(!s.emComando());
  const auto msgs = s.consumirMensagens();
  VERIFICA(contem(msgs, "Lote A: 1.250,00 m\xC2\xB2 dentro (25,00%), 3.750,00 m\xC2\xB2 fora."));
  VERIFICA(contem(msgs, "\xC3\x81rea 1: 1.250,00 m\xC2\xB2 dentro (25,00%)"));
  VERIFICA(contem(msgs, "Total: 2.500,00 m\xC2\xB2 (0,2500 ha)"));
  double area = 0;
  size_t n = 0;
  bool total = false;
  for (const auto& e : d.entidades()) {
    if (e.camada != "SOBREPOSICAO") continue;
    if (const auto* p = std::get_if<doc::Polilinha>(&e.g); p && p->fechada && doc::caixa(e.g).max.x <= 100 + 1e-6) { area += geo::area(p->v); ++n; }
    if (const auto* t = std::get_if<doc::Texto>(&e.g); t && t->conteudo == "TOTAL") total = true;
  }
  VERIFICA(n >= 2);
  PERTO(area, 2500.0, 1e-3);
  VERIFICA(total);
  s.texto("U");
  VERIFICA(d.entidades().size() == antes);
  // Com T a referência também é selecionada; um clique dentro dela a escolhe e ela não entra como lote.
  s.texto("SOBREPOSICAO");
  s.texto("T");
  s.texto("");
  s.ponto({150, 120});
  s.texto("");
  const auto msgs2 = s.consumirMensagens();
  VERIFICA(contem(msgs2, "Lote A: 1.250,00 m\xC2\xB2 dentro"));
  VERIFICA(contem(msgs2, "em 2 \xC3\xA1reas"));
}

TESTE("Sessão: SOBREPOSICAO com referências que se cobrem não conta a parte comum duas vezes") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "LOTES", 256, doc::Polilinha{{{0, 0}, {100, 0}, {100, 50}, {0, 50}}, {0, 0, 0, 0}, true, 0}});
  d.adicionar({0, "APP", 256, doc::Polilinha{{{50, -10}, {120, -10}, {120, 60}, {50, 60}}, {0, 0, 0, 0}, true, 0}});
  d.adicionar({0, "RL", 256, doc::Polilinha{{{75, -10}, {130, -10}, {130, 60}, {75, 60}}, {0, 0, 0, 0}, true, 0}});
  s.texto("SOBREPOSICAO");
  s.ponto({30, 0});
  s.texto("");
  s.ponto({52, 55});
  s.ponto({125, 20});
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "\xC3\x81rea 1: 2.500,00 m\xC2\xB2 dentro (50,00%)"));
}

TESTE("Sessão: UNIAO, INTERSECAO e SUBTRAIR trocam os contornos pelo resultado; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  auto quadrado = [&](double x, double y) {
    d.adicionar({0, "LOTES", 3, doc::Polilinha{{{x, y}, {x + 10, y}, {x + 10, y + 10}, {x, y + 10}}, {0, 0, 0, 0}, true, 0}});
  };
  auto soma = [&] {
    double a = 0;
    for (const auto& e : d.entidades())
      if (const auto* p = std::get_if<doc::Polilinha>(&e.g)) a += geo::area(p->v);
    return a;
  };
  quadrado(0, 0);
  quadrado(5, 5);
  // União: 100 + 100 - 25.
  s.texto("UNIAO");
  s.texto("T");
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Uni\xC3\xA3o: 1 contorno, \xC3\xA1rea 175,00 m\xC2\xB2 (antes 200,00 m\xC2\xB2)."));
  VERIFICA(d.entidades().size() == 1);
  VERIFICA(d.entidades()[0].camada == "LOTES" && d.entidades()[0].cor == 3);
  PERTO(soma(), 175.0, 1e-6);
  s.texto("U");
  VERIFICA(d.entidades().size() == 2);
  // Interseção: só o quadrado de 5 × 5 do meio.
  s.texto("IN");
  s.texto("T");
  s.texto("");
  VERIFICA(d.entidades().size() == 1);
  PERTO(soma(), 25.0, 1e-6);
  s.texto("U");
  // Subtrair: do primeiro quadrado tira o segundo (clique dentro dele, fora da área de partida).
  s.texto("SUBTRAIR");
  s.ponto({0, 5});
  s.texto("");
  s.ponto({12, 12});
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Subtra\xC3\xA7\xC3\xA3o: 1 contorno, \xC3\xA1rea 75,00 m\xC2\xB2"));
  VERIFICA(d.entidades().size() == 1);
  PERTO(soma(), 75.0, 1e-6);
  s.texto("U");
  VERIFICA(d.entidades().size() == 2);
  // Um furo: subtrair um círculo de dentro deixa dois anéis (área 100 - π).
  d.adicionar({0, "0", 256, doc::Circulo{{3, 3}, 1}});
  s.texto("SU");
  s.ponto({0, 5});
  s.texto("");
  s.ponto({3, 3});
  s.texto("");
  double liquida = 0;
  for (const auto& e : d.entidades())
    if (const auto* p = std::get_if<doc::Polilinha>(&e.g); p && p->v.size() > 4) liquida = std::abs(geo::area(p->v));
  VERIFICA(d.entidades().size() == 3);  // contorno externo, furo e o segundo quadrado intacto
  PERTO(liquida, geo::PI, 1e-2);
}

TESTE("Sessão: CONTORNO cria a polilinha fechada da área clicada, com ilha; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "DIVISAS", 256, doc::Linha{{0, 0}, {40, 0}, 0, 0}});
  d.adicionar({0, "DIVISAS", 256, doc::Linha{{40, 0}, {40, 25}, 0, 0}});
  d.adicionar({0, "DIVISAS", 256, doc::Polilinha{{{40, 25}, {0, 25}, {0, 0}}, {0, 0, 0}, false, 0}});
  d.adicionar({0, "DIVISAS", 256, doc::Linha{{20, 0}, {20, 25}, 0, 0}});  // divide em dois lotes
  d.adicionar({0, "CASA", 256, doc::Circulo{{10, 12}, 3}});
  d.adicionar({0, "TEXTOS", 256, doc::Texto{{30, 12}, 2, 0, "Lote 2"}});
  const size_t antes = d.entidades().size();
  s.texto("CONTORNO");
  s.ponto({30, 5});
  VERIFICA(s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Contorno com 4 v\xC3\xA9rtices: \xC3\xA1rea 500,00 m\xC2\xB2, per\xC3\xADmetro 90,00 m."));
  s.ponto({2, 2});
  VERIFICA(contem(s.consumirMensagens(), "1 ilha descontada"));
  s.ponto({100, 100});
  VERIFICA(contem(s.consumirMensagens(), "não está numa área fechada"));
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(d.entidades().size() == antes + 3);
  s.texto("U");
  VERIFICA(d.entidades().size() == antes + 1);
}

TESTE("Sessão: SIMPLIFICAR reduz os vértices das polilinhas sem arcos; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  std::vector<geo::Vec2> v;
  for (int i = 0; i <= 20; ++i) v.push_back({double(i), i % 2 ? 0.02 : 0.0});
  d.adicionar({0, "RIO", 256, doc::Polilinha{v, std::vector<double>(v.size(), 0.0), false, 0}});
  d.adicionar({0, "0", 256, doc::Polilinha{{{0, 5}, {10, 5}}, {1, 0}, false, 0}});  // com arco: fica igual
  s.texto("SIMPLIFICAR");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Use SIMPLIFICAR"));
  s.texto("SIMPLIFICAR 0,1");
  s.texto("T");
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "1 polilinha simplificada: 21 \xE2\x86\x92 2 v\xC3\xA9rtices (toler\xC3\xA2ncia 0,100). 1 com arcos ficaram como estavam."));
  VERIFICA(std::get<doc::Polilinha>(d.entidades()[0].g).v.size() == 2);
  s.texto("U");
  VERIFICA(std::get<doc::Polilinha>(d.entidades()[0].g).v.size() == 21);
}

TESTE("Sessão: MA copia camada, cor e altura de texto do modelo; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {10, 0}, 0, 0}});
  d.adicionar({0, "0", 256, doc::Texto{{0, 5}, 1, 0, "Lote 1"}});
  d.adicionar({0, "LOTES", 3, doc::Texto{{20, 5}, 2.5, 0, "Lote 2"}});  // modelo
  s.texto("MA");
  s.ponto({5, 0});
  s.ponto({0.5, 5.3});
  s.texto("");
  s.ponto({20.5, 5.5});
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "2 objetos mudaram para a camada LOTES, cor 3, altura de texto 2,50."));
  for (const auto& e : d.entidades()) {
    VERIFICA(e.camada == "LOTES" && e.cor == 3);
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) PERTO(t->altura, 2.5, 0);
  }
  s.texto("U");
  VERIFICA(d.entidades()[0].camada == "0");
  VERIFICA(std::get<doc::Texto>(d.entidades()[1].g).altura == 1);
}

TESTE("Sessão: ALINHAR move, gira e escala por dois pares de pontos; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {10, 0}, 0, 0}});
  // Origem (0,0)-(10,0) para destino (100,100)-(100,120): gira 90° e escala 2 se pedir.
  s.texto("AL");
  s.texto("T");
  s.texto("");
  s.texto("0 0");
  s.texto("100 100");
  s.texto("10 0");
  s.texto("100 120");
  VERIFICA(s.emComando());
  s.texto("S");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Giro de 90,0000\xC2\xB0, escala 2,000000."));
  const auto& l = std::get<doc::Linha>(d.entidades()[0].g);
  PERTO(l.a.x, 100.0, 1e-9);
  PERTO(l.a.y, 100.0, 1e-9);
  PERTO(l.b.x, 100.0, 1e-9);
  PERTO(l.b.y, 120.0, 1e-9);
  s.texto("U");
  // Sem escala (Enter = N): o comprimento continua 10.
  s.texto("AL");
  s.texto("T");
  s.texto("");
  s.texto("0 0");
  s.texto("100 100");
  s.texto("10 0");
  s.texto("100 120");
  s.texto("");
  const auto& m = std::get<doc::Linha>(d.entidades()[0].g);
  PERTO(m.b.x, 100.0, 1e-9);
  PERTO(m.b.y, 110.0, 1e-9);
  s.texto("U");
  // Só um par: move.
  s.texto("AL");
  s.texto("T");
  s.texto("");
  s.texto("0 0");
  s.texto("5 5");
  s.texto("");
  VERIFICA(!s.emComando());
  PERTO(std::get<doc::Linha>(d.entidades()[0].g).b.x, 15.0, 1e-9);
}

TESTE("Sessão: DIVIDIRAREA separa a área pedida por reta paralela; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "LOTES", 3, doc::Polilinha{{{0, 0}, {100, 0}, {100, 100}, {0, 100}}, {0, 0, 0, 0}, true, 0}});
  s.texto("DIVIDIRAREA");
  VERIFICA(contem(s.consumirMensagens(), "Use DIVIDIRAREA"));
  s.texto("DIVIDIRAREA 2500");
  s.texto("T");
  s.texto("");
  s.texto("0 0");
  s.texto("100 0");
  s.texto("50 10");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Dividido: 2.500,00 m\xC2\xB2 + 7.500,00 m\xC2\xB2 (total 10.000,00 m\xC2\xB2); corte a 75,000 m"));  // o lado clicado (em cima) fica com 2.500
  VERIFICA(d.entidades().size() == 2);
  for (const auto& e : d.entidades()) VERIFICA(e.camada == "LOTES" && e.cor == 3);
  s.texto("U");
  VERIFICA(d.entidades().size() == 1);
  s.texto("DIVIDIRAREA 20000");
  s.texto("T");
  s.texto("");
  s.texto("0 0");
  s.texto("100 0");
  s.texto("50 10");
  VERIFICA(contem(s.consumirMensagens(), "precisa ser menor"));
  VERIFICA(d.entidades().size() == 1);
}

TESTE("Sessão: VERTICES cria pontos numerados nos vértices sem repetir; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "LOTES", 256, doc::Polilinha{{{0, 0}, {10, 0}, {10, 10}, {0, 10}}, {0, 0, 0, 0}, true, 0}});
  d.adicionar({0, "CERCA", 256, doc::Linha{{10, 10}, {20, 10}, 0, 0}});  // (10,10) já existe
  s.texto("VERTICES");
  s.texto("T");
  s.texto("");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "5 pontos criados (V1 a V5) na camada VERTICES."));
  const auto pts = levantamento::pontosDoDesenho(d);
  VERIFICA(pts.size() == 5);
  VERIFICA(pts[0].id == "V1" && pts[0].descricao == "LOTES");
  VERIFICA(pts[4].id == "V5" && pts[4].e == 20 && pts[4].descricao == "CERCA");
  // Outra vez só na linha: a numeração continua.
  s.texto("VERTICES");
  s.ponto({15, 10});
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "(V6 a V7)"));
  s.texto("U");
  s.texto("U");
  VERIFICA(levantamento::pontosDoDesenho(d).empty());
}

TESTE("Sessão: ESCALA com referência (R): comprimento atual para o novo; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {8, 0}, 0, 0}});  // planta escaneada: 8 unidades deveriam ser 20 m
  s.texto("SC");
  s.texto("T");
  s.texto("");
  s.texto("0 0");
  s.texto("R");
  s.texto("0 0");
  s.texto("8 0");
  s.texto("20");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Fator 2,500000 (8,000 \xE2\x86\x92 20,000)."));
  PERTO(std::get<doc::Linha>(d.entidades()[0].g).b.x, 20.0, 1e-12);
  s.texto("U");
  // Referência digitada e novo comprimento clicado (distância do ponto base).
  s.texto("SC");
  s.texto("T");
  s.texto("");
  s.texto("0 0");
  s.texto("R");
  s.texto("4");
  s.texto("0 2");
  PERTO(std::get<doc::Linha>(d.entidades()[0].g).b.x, 4.0, 1e-12);
  // Sem R continua igual.
  s.texto("SC");
  s.texto("T");
  s.texto("");
  s.texto("0 0");
  s.texto("2");
  PERTO(std::get<doc::Linha>(d.entidades()[0].g).b.x, 8.0, 1e-12);
}

TESTE("Sessão: GIRAR com referência (R): alinha uma direção do desenho a outra; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {10, 10}, 0, 0}});  // a 45°: deve ficar na horizontal
  s.texto("RO");
  s.texto("T");
  s.texto("");
  s.texto("0 0");
  s.texto("R");
  s.texto("0 0");
  s.texto("10 10");
  s.texto("0");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "Giro de -45,0000\xC2\xB0 (45,0000\xC2\xB0 \xE2\x86\x92 0,0000\xC2\xB0)."));
  const auto& l = std::get<doc::Linha>(d.entidades()[0].g);
  PERTO(l.b.x, std::sqrt(200.0), 1e-9);
  PERTO(l.b.y, 0.0, 1e-9);
  s.texto("U");
  // Referência digitada e novo ângulo clicado: de 45° para 90° (vertical).
  s.texto("RO");
  s.texto("T");
  s.texto("");
  s.texto("0 0");
  s.texto("R");
  s.texto("45");
  s.texto("0 5");
  PERTO(std::get<doc::Linha>(d.entidades()[0].g).b.x, 0.0, 1e-9);
  PERTO(std::get<doc::Linha>(d.entidades()[0].g).b.y, std::sqrt(200.0), 1e-9);
}

TESTE("Sessão: DESLOCAR passando por um ponto (O P)") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {100, 0}, 0, 0}});
  s.texto("O");
  s.texto("P");
  s.ponto({50, 0});
  s.ponto({30, 7.5});
  VERIFICA(contem(s.consumirMensagens(), "C\xC3\xB3pia a 7,500."));
  VERIFICA(d.entidades().size() == 2);
  const auto& c = std::get<doc::Linha>(d.entidades()[1].g);
  PERTO(c.a.y, 7.5, 1e-12);
  PERTO(c.b.y, 7.5, 1e-12);
  // Ponto sobre o objeto: avisa e não cria nada.
  s.ponto({50, 0});
  s.ponto({20, 0});
  VERIFICA(contem(s.consumirMensagens(), "O ponto está sobre o objeto"));
  VERIFICA(d.entidades().size() == 2);
  s.texto("");
  // Próximo O: Enter mantém o modo passante; um número volta à distância fixa.
  s.texto("O");
  s.texto("3");
  s.ponto({50, 0});
  s.ponto({50, -1});
  PERTO(std::get<doc::Linha>(d.entidades()[2].g).a.y, -3.0, 1e-12);
}

TESTE("Sessão: OVERKILL apaga objetos repetidos (também ao contrário) e mantém o mais antigo; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {10, 0}, 0, 0}});
  d.adicionar({0, "0", 256, doc::Linha{{10, 0}, {0, 0.00001}, 0, 0}});  // igual, ao contrário, a menos de 0,1 mm
  d.adicionar({0, "OUTRA", 256, doc::Linha{{0, 0}, {10, 0}, 0, 0}});    // outra camada: fica
  d.adicionar({0, "0", 256, doc::Polilinha{{{0, 0}, {5, 5}, {10, 0}}, {0.5, 0, 0}, false, 0}});
  d.adicionar({0, "0", 256, doc::Polilinha{{{10, 0}, {5, 5}, {0, 0}}, {0, -0.5, 0}, false, 0}});  // a mesma ao contrário
  d.adicionar({0, "0", 256, doc::Polilinha{{{10, 0}, {5, 5}, {0, 0}}, {0, 0.5, 0}, false, 0}});   // arco para o outro lado: fica
  d.adicionar({0, "0", 256, doc::Circulo{{3, 3}, 2}});
  d.adicionar({0, "0", 256, doc::Circulo{{3, 3}, 2}});
  s.texto("OVERKILL");
  s.texto("T");
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "3 objetos repetidos apagados."));
  VERIFICA(d.entidades().size() == 5);
  VERIFICA(std::get<doc::Linha>(d.entidades()[0].g).b.x == 10);  // o primeiro ficou
  s.texto("U");
  VERIFICA(d.entidades().size() == 8);
  s.texto("OVERKILL");
  s.ponto({3, 5});
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "Nenhum objeto repetido."));
}

TESTE("Sessão: S (STRETCH) estica pela janela, move o que está inteiro dentro e ignora camada travada; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Polilinha{{{0, 0}, {10, 0}, {10, 5}, {0, 5}}, {}, true, 0}});
  d.adicionar({0, "0", 256, doc::Circulo{{11, 2}, 0.5}});  // inteiro dentro: anda
  d.adicionar({0, "0", 256, doc::Circulo{{13, 2}, 2}});    // centro fora: fica
  d.adicionar({0, "0", 256, doc::Texto{{9, 1}, 1, 0, "A"}});
  d.adicionar({0, "0", 256, doc::Linha{{0, 10}, {10, 10}, 0, 0}});  // fora da janela
  s.texto("LA N TRAV");
  s.texto("LA TRAVA TRAV");
  d.adicionar({0, "TRAV", 256, doc::Linha{{0, 3}, {10, 3}, 0, 0}});  // travada: fica
  s.consumirMensagens();
  s.texto("S");
  VERIFICA(s.comandoAtual() == "estirar");
  s.texto("12 6");
  s.texto("8 -1");
  VERIFICA(s.aviso() == "Ponto base:");
  s.texto("0 0");
  s.texto("@5 0");
  VERIFICA(!s.emComando());
  VERIFICA(contem(s.consumirMensagens(), "3 objetos alterados (2 movido(s) inteiro(s), 1 esticado(s))"));
  const auto& pl = std::get<doc::Polilinha>(d.entidades()[0].g);
  VERIFICA(pl.v[1].x == 15 && pl.v[2].x == 15 && pl.v[0].x == 0 && pl.v[3].x == 0);
  VERIFICA(std::get<doc::Circulo>(d.entidades()[1].g).c.x == 16);
  VERIFICA(std::get<doc::Circulo>(d.entidades()[2].g).c.x == 13);
  VERIFICA(std::get<doc::Texto>(d.entidades()[3].g).p.x == 14);
  VERIFICA(std::get<doc::Linha>(d.entidades()[5].g).b.x == 10);
  s.texto("U");
  VERIFICA(std::get<doc::Polilinha>(d.entidades()[0].g).v[1].x == 10);
  // Janela que não pega vértice nenhum.
  s.texto("S");
  s.texto("4 -1");
  s.texto("6 6");
  s.texto("0 0");
  s.texto("1 1");
  VERIFICA(contem(s.consumirMensagens(), "nada foi esticado"));
}

TESTE("Sessão: RO C e SC C giram e escalam uma cópia, mantendo o original; vale com R; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {10, 0}, 0, 0}});
  s.texto("RO");
  s.texto("T");
  s.texto("");
  s.texto("0 0");
  VERIFICA(contem({s.aviso()}, "C = c\xC3\xB3pia"));
  s.texto("C");
  VERIFICA(contem({s.aviso()}, "da c\xC3\xB3pia"));
  s.texto("90");
  VERIFICA(!s.emComando());
  VERIFICA(d.entidades().size() == 2);
  VERIFICA(std::get<doc::Linha>(d.entidades()[0].g).b.x == 10);  // o original ficou
  PERTO(std::get<doc::Linha>(d.entidades()[1].g).b.y, 10.0, 1e-9);
  s.texto("U");
  VERIFICA(d.entidades().size() == 1);
  // Escala da cópia por referência: 10 → 25.
  s.texto("SC");
  s.texto("T");
  s.texto("");
  s.texto("0 0");
  s.texto("C");
  s.texto("R");
  s.texto("10");
  s.texto("25");
  VERIFICA(d.entidades().size() == 2);
  VERIFICA(std::get<doc::Linha>(d.entidades()[0].g).b.x == 10);
  PERTO(std::get<doc::Linha>(d.entidades()[1].g).b.x, 25.0, 1e-9);
  // Sem C, a próxima escala volta a mudar o original.
  s.texto("SC");
  s.texto("U");
  s.texto("");
  s.texto("0 0");
  s.texto("2");
  VERIFICA(d.entidades().size() == 2);
  PERTO(std::get<doc::Linha>(d.entidades()[1].g).b.x, 50.0, 1e-9);
}

TESTE("Sessão: LIST conta o arco da polilinha curva e mostra o total somado da seleção") {
  doc::Documento d;
  Sessao s(d);
  // Meio círculo de raio 5 fechado pelo diâmetro: bulge 1 no trecho de (0,0) a (10,0).
  d.adicionar({0, "0", 256, doc::Polilinha{{{0, 0}, {10, 0}}, {1, 0}, true, 0}});
  d.adicionar({0, "0", 256, doc::Linha{{0, 10}, {4, 10}, 0, 0}});
  d.adicionar({0, "0", 256, doc::Circulo{{50, 50}, 1}});
  s.texto("LIST");
  s.texto("T");
  s.texto("");
  const auto m = s.consumirMensagens();
  VERIFICA(contem(m, "área 39,270 · perímetro 25,708"));  // π·5²/2 e π·5 + 10 (a corda daria 0 e 20)
  // 25,708 + 4 + 6,283 = 35,991; 39,270 + 3,142 = 42,412
  VERIFICA(contem(m, "Total: 3 objetos · comprimento somado 35,991 (3) · área somada 42,412 (2 contornos)"));
}

TESTE("Sessão: ALTURATEXTO muda só a altura dos textos selecionados; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Texto{{1, 2}, 1, 30, "Lote 1"}});
  d.adicionar({0, "0", 256, doc::Texto{{5, 2}, 1, 0, "Lote 2"}});
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {10, 0}, 0, 0}});
  s.texto("ALTURATEXTO");
  VERIFICA(contem(s.consumirMensagens(), "Use ALTURATEXTO altura"));
  VERIFICA(!s.emComando());
  s.texto("ALTURATEXTO 2,5");
  s.texto("T");
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "2 textos passaram para a altura 2,500. 1 objeto(s)"));
  const auto& t = std::get<doc::Texto>(d.entidades()[0].g);
  VERIFICA(t.altura == 2.5 && t.rotacao == 30 && t.p.x == 1 && t.conteudo == "Lote 1");
  s.texto("U");
  VERIFICA(std::get<doc::Texto>(d.entidades()[1].g).altura == 1);
}

TESTE("Sessão: IV inclui e TV tira vértices da polilinha clicada, um por clique; U desfaz um por vez") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "0", 256, doc::Polilinha{{{0, 0}, {10, 0}, {10, 10}, {0, 10}}, {}, true, 0}});
  s.tolerancia = 0.5;
  s.texto("IV");
  s.ponto({5, 0.2});
  s.ponto({5, 9.9});
  s.ponto({50, 50});
  const auto m = s.consumirMensagens();
  VERIFICA(contem(m, "a polilinha tem agora 6 v\xC3\xA9rtices e \xC3\xA1rea 100,000"));
  VERIFICA(contem(m, "Nenhuma polilinha neste ponto."));
  s.texto("");
  VERIFICA(!s.emComando());
  s.texto("TV");
  s.ponto({10.1, 10});  // tira o canto (10,10): sobra um trapézio
  VERIFICA(contem(s.consumirMensagens(), "a polilinha tem agora 5 v\xC3\xA9rtices e \xC3\xA1rea 75,000"));
  s.texto("");
  s.texto("U");
  VERIFICA(std::get<doc::Polilinha>(d.entidades()[0].g).v.size() == 6);
  s.texto("U");
  VERIFICA(std::get<doc::Polilinha>(d.entidades()[0].g).v.size() == 5);
}

TESTE("Sessão: BREAKALL quebra nas interseções (cruzamento e T), mantém camada; círculo fica inteiro; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "RUAS", 3, doc::Linha{{0, 5}, {10, 5}, 0, 0}});
  d.adicionar({0, "RUAS", 3, doc::Linha{{5, 0}, {5, 10}, 0, 0}});
  d.adicionar({0, "RUAS", 3, doc::Linha{{10, 0}, {10, 10}, 0, 0}});  // a primeira termina nela (T)
  d.adicionar({0, "0", 256, doc::Circulo{{5, 5}, 20}});              // longe das linhas: nada
  s.texto("BREAKALL");
  s.texto("T");
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "3 objetos quebrados nas interse\xC3\xA7\xC3\xB5" "es; 3 peda\xC3\xA7o(s) novo(s)."));
  VERIFICA(d.entidades().size() == 7);
  double soma = 0;
  for (const auto& e : d.entidades())
    if (const auto* l = std::get_if<doc::Linha>(&e.g)) {
      VERIFICA(e.camada == "RUAS" && e.cor == 3);
      soma += geo::distancia(l->a, l->b);
      VERIFICA(geo::distancia(l->a, l->b) <= 5 + 1e-9);
    }
  PERTO(soma, 30.0, 1e-9);
  s.texto("U");
  VERIFICA(d.entidades().size() == 4);
  s.texto("BREAKALL");
  s.texto("T");
  s.texto("");
  s.texto("BREAKALL");
  s.texto("T");
  s.texto("");
  VERIFICA(contem(s.consumirMensagens(), "nada foi quebrado"));
}

TESTE("Sessão: CHAMADA (LEADER) faz seta, linha com patamar e texto, do lado certo; U desfaz") {
  doc::Documento d;
  Sessao s(d);
  s.texto("TEXTO 2");
  s.cancelar();
  s.texto("LEADER");
  VERIFICA(s.comandoAtual() == "chamada");
  s.texto("0 0");
  s.texto("10 10");
  VERIFICA(contem({s.aviso()}, "Texto da chamada (altura 2,00)"));
  s.texto("Marco M1");
  VERIFICA(!s.emComando());
  VERIFICA(d.entidades().size() == 3);
  const auto& seta = std::get<doc::Polilinha>(d.entidades()[0].g);
  VERIFICA(seta.fechada && seta.v[0].x == 0 && seta.v[0].y == 0);
  const auto& linha = std::get<doc::Polilinha>(d.entidades()[1].g);
  VERIFICA(!linha.fechada && linha.v[1].x == 10 && linha.v[2].x == 12 && linha.v[2].y == 10);  // patamar para a direita
  const auto& t = std::get<doc::Texto>(d.entidades()[2].g);
  VERIFICA(t.conteudo == "Marco M1" && t.altura == 2 && t.p.x == 13 && t.p.y == 9);
  // Texto à esquerda da seta: patamar para a esquerda e o texto termina perto dele.
  s.texto("CHAMADA");
  s.texto("0 0");
  s.texto("-10 5");
  s.texto("AB");
  const auto& t2 = std::get<doc::Texto>(d.entidades()[5].g);
  PERTO(t2.p.x, -12 - 1 - 2.4, 1e-9);
  s.texto("U");
  VERIFICA(d.entidades().size() == 3);
}

TESTE("Sessão: ANGULOS escreve o ângulo interno de cada vértice (por dentro) e confere a soma") {
  doc::Documento d;
  Sessao s(d);
  // Trapézio no sentido horário: ângulos 45°, 135°, 135°, 45°... na ordem dos vértices.
  d.adicionar({0, "0", 256, doc::Polilinha{{{0, 0}, {2, 2}, {8, 2}, {10, 0}}, {}, true, 0}});
  s.textoAltura = 0.2;
  s.texto("ANGULOS");
  s.texto("T");
  s.texto("");
  const auto m = s.consumirMensagens();
  VERIFICA(contem(m, "soma dos \xC3\xA2ngulos internos 360\xC2\xB0" "00'00\" (devia ser 360\xC2\xB0" "00'00\")."));
  VERIFICA(contem(m, "4 \xC3\xA2ngulos escritos na camada ANGULOS."));
  VERIFICA(d.entidades().size() == 5);
  VERIFICA(d.camada("ANGULOS") != nullptr);
  const auto& t0 = std::get<doc::Texto>(d.entidades()[1].g);
  VERIFICA(t0.conteudo == "45\xC2\xB0" "00'00\"");
  VERIFICA(std::get<doc::Texto>(d.entidades()[2].g).conteudo == "135\xC2\xB0" "00'00\"");
  // O rótulo fica dentro do trapézio.
  const double cx = t0.p.x + 0.3 * 0.2 * 9, cy = t0.p.y + 0.1;
  VERIFICA(cy > 0 && cx > cy);
  s.texto("U");
  VERIFICA(d.entidades().size() == 1);
}

TESTE("Sessão: ARCO C faz o arco por centro, início e fim (anti-horário); sem C continua por três pontos") {
  doc::Documento d;
  Sessao s(d);
  s.texto("A");
  VERIFICA(contem({s.aviso()}, "[C = centro"));
  s.texto("C");
  VERIFICA(s.aviso() == "Centro do arco:");
  s.texto("0 0");
  s.texto("10 0");
  s.texto("0 3");  // só a direção conta: 90°
  VERIFICA(!s.emComando());
  const auto& a = std::get<doc::Arco>(d.entidades()[0].g);
  VERIFICA(a.r == 10 && a.anguloInicial == 0);
  PERTO(a.anguloFinal, 90.0, 1e-9);
  VERIFICA(contem(s.consumirMensagens(), "comprimento 15,708"));
  // Do início (0,10) até a direção (10,0): anti-horário dá 270°.
  s.texto("A");
  s.texto("C");
  s.texto("0 0");
  s.texto("0 10");
  s.texto("5 0");
  VERIFICA(contem(s.consumirMensagens(), "\xC3\xA2ngulo 270,0000\xC2\xB0"));
  // A opção não fica para o próximo arco.
  s.texto("A");
  VERIFICA(contem({s.aviso()}, "In\xC3\xAD" "cio do arco ou"));
  s.texto("0 0");
  s.texto("5 5");
  s.texto("10 0");
  VERIFICA(d.entidades().size() == 3);
}

TESTE("Sessão: C 2P (diâmetro) e C 3P (três pontos); a opção não fica para o próximo círculo") {
  doc::Documento d;
  Sessao s(d);
  s.texto("C");
  VERIFICA(contem({s.aviso()}, "2P = dois pontos"));
  s.texto("2P");
  s.texto("0 0");
  s.texto("10 0");
  const auto& c1 = std::get<doc::Circulo>(d.entidades()[0].g);
  VERIFICA(c1.c.x == 5 && c1.c.y == 0 && c1.r == 5);
  s.texto("C");
  s.texto("3P");
  s.texto("0 0");
  s.texto("10 0");
  s.texto("5 5");
  const auto& c2 = std::get<doc::Circulo>(d.entidades()[1].g);
  PERTO(c2.c.x, 5.0, 1e-9);
  PERTO(c2.c.y, 0.0, 1e-9);
  PERTO(c2.r, 5.0, 1e-9);
  s.texto("C");
  s.texto("3P");
  s.texto("0 0");
  s.texto("1 1");
  s.texto("2 2");
  VERIFICA(contem(s.consumirMensagens(), "alinhados"));
  s.cancelar();
  s.texto("C");
  s.texto("0 0");
  s.texto("3");
  VERIFICA(std::get<doc::Circulo>(d.entidades()[2].g).r == 3);
}

TESTE("Sessão: O com a opção A apaga o original (e a opção fica valendo); U desfaz") {
  doc::Documento d;
  Sessao s(d);
  d.adicionar({0, "DIVISA", 5, doc::Linha{{0, 0}, {10, 0}, 0, 0}});
  s.texto("O");
  s.texto("A");
  VERIFICA(contem(s.consumirMensagens(), "O original ser\xC3\xA1 apagado"));
  VERIFICA(contem({s.aviso()}, "apagar o original: Sim"));
  s.texto("2");
  s.texto("5 0");
  s.texto("5 5");
  s.texto("");
  VERIFICA(d.entidades().size() == 1);
  const auto& e = d.entidades()[0];
  VERIFICA(e.camada == "DIVISA" && e.cor == 5 && std::get<doc::Linha>(e.g).a.y == 2);
  s.texto("U");
  VERIFICA(d.entidades().size() == 1 && std::get<doc::Linha>(d.entidades()[0].g).a.y == 0);
  // Fica valendo no próximo O; A de novo desliga.
  s.texto("O");
  VERIFICA(contem({s.aviso()}, "apagar o original: Sim"));
  s.texto("A");
  VERIFICA(contem({s.aviso()}, "apagar o original: N\xC3\xA3o"));
  s.texto("2");
  s.texto("5 0");
  s.texto("5 5");
  s.texto("");
  VERIFICA(d.entidades().size() == 2);
}

TESTE("Sessão: POLIGONO circunscrito (C) e pelo lado (L); a opção não fica para o próximo") {
  doc::Documento d;
  Sessao s(d);
  s.texto("POLIGONO 4");
  VERIFICA(contem({s.aviso()}, "C = circunscrito, L = pelo lado"));
  s.texto("C");
  s.texto("0 0");
  s.texto("5");  // círculo inscrito de raio 5: quadrado de lado 10
  const auto& q = std::get<doc::Polilinha>(d.entidades()[0].g);
  PERTO(std::abs(doc::areaDe(d.entidades()[0].g)), 100.0, 1e-9);
  PERTO(std::max(q.v[0].x, q.v[0].y), 5.0, 1e-9);
  // Hexágono pelo lado (0,0)-(10,0): fica para cima (à esquerda do lado), com área 3√3/2 · 10².
  s.texto("POLIGONO 6");
  s.texto("L");
  s.texto("0 0");
  s.texto("10");
  const auto& h = std::get<doc::Polilinha>(d.entidades()[1].g);
  PERTO(h.v[0].x, 0.0, 1e-9);
  PERTO(h.v[1].x, 10.0, 1e-9);
  PERTO(h.v[1].y, 0.0, 1e-9);
  PERTO(std::abs(doc::areaDe(d.entidades()[1].g)), 1.5 * std::sqrt(3.0) * 100, 1e-9);
  for (const auto& v : h.v) VERIFICA(v.y >= -1e-9);
  // Sem opção: inscrito pelo vértice, como antes.
  s.texto("POLIGONO 4");
  s.texto("0 0");
  s.texto("5");
  PERTO(std::abs(doc::areaDe(d.entidades()[2].g)), 50.0, 1e-9);
}

TESTE("Sessão: PL com A desenha arcos tangentes (bulge) e L volta à linha; fechar fica reto") {
  doc::Documento d;
  Sessao s(d);
  s.texto("PL");
  s.texto("0 0");
  s.texto("10 0");
  VERIFICA(contem({s.aviso()}, "A = arco"));
  s.texto("A");
  VERIFICA(contem({s.aviso()}, "Fim do arco"));
  s.texto("10 20");  // meia-volta para a esquerda: semicírculo de raio 10
  s.texto("L");
  s.texto("0 20");
  s.texto("");
  const auto& p = std::get<doc::Polilinha>(d.entidades()[0].g);
  VERIFICA(p.v.size() == 4 && p.bulge.size() == 4);
  VERIFICA(p.bulge[0] == 0 && p.bulge[2] == 0 && p.bulge[3] == 0);
  PERTO(p.bulge[1], 1.0, 1e-12);
  PERTO(doc::comprimento(d.entidades()[0].g), 20 + geo::PI * 10, 1e-9);
  // Dois arcos seguidos: o segundo continua tangente ao primeiro (S suave).
  s.texto("PL");
  s.texto("0 0");
  s.texto("A");
  s.texto("10 10");  // primeiro trecho: tangente ao leste, quarto de círculo para a esquerda
  s.texto("20 20");  // tangente agora é norte: outro quarto para a direita
  s.texto("F");
  const auto& q = std::get<doc::Polilinha>(d.entidades()[1].g);
  VERIFICA(q.fechada && q.v.size() == 3);
  PERTO(q.bulge[0], std::tan(geo::PI / 8), 1e-12);
  PERTO(q.bulge[1], -std::tan(geo::PI / 8), 1e-12);
  VERIFICA(q.bulge[2] == 0);
}

TESTE("Sessão: prévia da polilinha leva o trecho até o cursor, curvo no modo arco") {
  doc::Documento d;
  Sessao s(d);
  VERIFICA(!s.previaPolilinha({1, 1}));
  s.texto("PL");
  s.texto("0 0");
  s.texto("10 0");
  auto p = s.previaPolilinha({10, 5});
  VERIFICA(p && p->v.size() == 3 && p->bulge[1] == 0);
  s.texto("A");
  p = s.previaPolilinha({10, 20});
  VERIFICA(p.has_value());
  PERTO(p->bulge[1], 1.0, 1e-12);
  VERIFICA(!s.previaPolilinha({10, 0}));  // cursor em cima do último ponto
  s.cancelar();
}

TESTE("Sessão: U dentro de L, PL e AREA desfaz só o último ponto e continua no comando") {
  doc::Documento d;
  Sessao s(d);
  s.texto("L");
  s.texto("0 0");
  s.texto("10 0");
  s.texto("10 10");
  s.texto("U");
  VERIFICA(s.emComando() && d.tamanho() == 1 && s.pontos().size() == 2);
  s.texto("10 5");
  s.texto("");
  VERIFICA(d.tamanho() == 2);
  VERIFICA(std::get<doc::Linha>(d.entidades()[1].g).b.y == 5);
  // PL: o arco desfeito não deixa bulge para trás.
  s.texto("PL");
  s.texto("0 0");
  s.texto("10 0");
  s.texto("A");
  s.texto("10 20");
  s.texto("U");
  VERIFICA(s.emComando() && s.pontos().size() == 2);
  s.texto("L");
  s.texto("20 0");
  s.texto("");
  const auto& p = std::get<doc::Polilinha>(d.entidades()[2].g);
  VERIFICA(p.v.size() == 3 && p.bulge[1] == 0 && p.v[2].x == 20);
  s.texto("AREA");
  s.texto("0 0");
  s.texto("U");
  VERIFICA(s.emComando() && s.pontos().empty());
  VERIFICA(contem(s.consumirMensagens(), "Primeiro ponto desfeito."));
  s.cancelar();
}

TESTE("Sess\xC3\xA3o: CAMADAOBJ torna atual a camada do objeto clicado") {
  doc::Documento d;
  Sessao s(d);
  s.texto("LA S LOTES");  // cria e torna atual
  s.texto("L");
  s.ponto({0, 0});
  s.ponto({10, 0});
  s.texto("");
  s.texto("LA S 0");
  VERIFICA(s.camadaAtual == "0");
  s.texto("CAMADAOBJ");
  s.ponto({20, 20});  // fora: continua esperando
  VERIFICA(s.camadaAtual == "0");
  s.ponto({5, 0});
  VERIFICA(s.camadaAtual == "LOTES");
  VERIFICA(d.entidades().size() == 1);
}

TESTE("Sess\xC3\xA3o: DESLIGARCAMADA e TRAVARCAMADA agem na camada do objeto clicado") {
  doc::Documento d;
  Sessao s(d);
  s.texto("LA S LOTES");
  s.texto("L");
  s.ponto({0, 0});
  s.ponto({10, 0});
  s.texto("");
  s.texto("LA S RUAS");
  s.texto("L");
  s.ponto({0, 10});
  s.ponto({10, 10});
  s.texto("");
  s.texto("LA S 0");
  s.texto("TRAVARCAMADA");
  s.ponto({5, 10});
  s.texto("");
  VERIFICA(d.camada("RUAS") && d.camada("RUAS")->travada);
  VERIFICA(d.camada("LOTES") && !d.camada("LOTES")->travada);
  s.texto("DESLIGARCAMADA");
  s.ponto({5, 0});
  s.ponto({5, 0});  // já desligada: o clique não acha nada
  s.texto("");
  VERIFICA(d.camada("LOTES") && !d.camada("LOTES")->visivel);
  VERIFICA(d.camada("RUAS") && d.camada("RUAS")->visivel);
}

TESTE("Sess\xC3\xA3o: LIGARCAMADAS e DESTRAVARCAMADAS desfazem de uma vez o que foi desligado e travado") {
  doc::Documento d;
  Sessao s(d);
  s.texto("LA N A");
  s.texto("LA N B");
  s.texto("LA DESL A");
  s.texto("LA DESL B");
  s.texto("LA TRAVA A");
  VERIFICA(!d.camada("A")->visivel && !d.camada("B")->visivel && d.camada("A")->travada);
  s.texto("LIGARCAMADAS");
  VERIFICA(d.camada("A")->visivel && d.camada("B")->visivel);
  VERIFICA(d.camada("A")->travada);  // ligar não destrava
  s.texto("DESTRAVARCAMADAS");
  VERIFICA(!d.camada("A")->travada);
}

TESTE("Sess\xC3\xA3o: LIMPARCAMADAS apaga s\xC3\xB3 as camadas vazias, e desfazer traz a camada de volta") {
  doc::Documento d;
  Sessao s(d);
  s.texto("LA N VAZIA");
  s.texto("LA S ATUAL");  // vazia, mas é a atual
  s.texto("LA S LOTES");
  s.texto("L");
  s.ponto({0, 0});
  s.ponto({10, 0});
  s.texto("");
  s.texto("E");
  s.texto("T");
  s.texto("");  // apaga a linha: LOTES fica vazia
  VERIFICA(d.entidades().empty());
  s.texto("LA S ATUAL");
  s.texto("LIMPARCAMADAS");
  VERIFICA(!d.camada("VAZIA"));
  VERIFICA(!d.camada("LOTES"));
  VERIFICA(d.camada("ATUAL"));
  VERIFICA(d.camada("0"));
  s.texto("U");  // desfaz o apagar: a linha volta e a camada dela também
  VERIFICA(d.entidades().size() == 1);
  VERIFICA(d.camada("LOTES"));
}

TESTE("Sess\xC3\xA3o: LA REN renomeia a camada e leva os objetos junto") {
  doc::Documento d;
  Sessao s(d);
  s.texto("LA S LOTE");
  s.texto("LA COR LOTE 3");
  s.texto("L");
  s.ponto({0, 0});
  s.ponto({10, 0});
  s.texto("");
  s.texto("LA REN lote LOTES");  // sem diferenciar maiúsculas
  VERIFICA(!d.camada("LOTE"));
  VERIFICA(d.camada("LOTES") && d.camada("LOTES")->cor == 3);
  VERIFICA(d.entidades().size() == 1 && d.entidades()[0].camada == "LOTES");
  VERIFICA(s.camadaAtual == "LOTES");
  s.texto("LA N RUAS");
  s.texto("LA REN LOTES RUAS");  // nome já usado: não muda nada
  VERIFICA(d.camada("LOTES") && d.entidades()[0].camada == "LOTES");
  s.texto("LA REN 0 X");
  VERIFICA(d.camada("0") && !d.camada("X"));
}

TESTE("Sess\xC3\xA3o: MAIUSCULAS e MINUSCULAS trocam a caixa dos textos selecionados") {
  doc::Documento d;
  Sessao s(d);
  s.texto("TEXTO");
  s.ponto({0, 0});
  s.texto("Rua da Concei\xC3\xA7\xC3\xA3o");
  s.texto("");
  s.texto("L");
  s.ponto({0, 10});
  s.ponto({10, 10});
  s.texto("");
  VERIFICA(d.entidades().size() == 2);
  s.texto("MAIUSCULAS");
  s.texto("T");
  s.texto("");
  const auto* t = std::get_if<doc::Texto>(&d.entidades()[0].g);
  VERIFICA(t && t->conteudo == "RUA DA CONCEI\xC3\x87\xC3\x83O");
  s.texto("MINUSCULAS");
  s.texto("T");
  s.texto("");
  t = std::get_if<doc::Texto>(&d.entidades()[0].g);
  VERIFICA(t && t->conteudo == "rua da concei\xC3\xA7\xC3\xA3o");
  VERIFICA(std::get_if<doc::Linha>(&d.entidades()[1].g));
}

TESTE("Sess\xC3\xA3o: ROTACAOTEXTO muda s\xC3\xB3 a rota\xC3\xA7\xC3\xA3o dos textos selecionados") {
  doc::Documento d;
  Sessao s(d);
  s.texto("TEXTO");
  s.ponto({5, 5});
  s.texto("Rio");
  s.texto("");
  s.texto("ROTACAOTEXTO");  // sem ângulo: só explica
  VERIFICA(d.entidades().size() == 1);
  s.texto("ROTACAOTEXTO 30");
  s.texto("T");
  s.texto("");
  const auto* t = std::get_if<doc::Texto>(&d.entidades()[0].g);
  VERIFICA(t && t->rotacao == 30.0);
  VERIFICA(t && t->p.x == 5.0 && t->p.y == 5.0 && t->conteudo == "Rio");
  s.texto("U");
  t = std::get_if<doc::Texto>(&d.entidades()[0].g);
  VERIFICA(t && t->rotacao == 0.0);
}

TESTE("Sess\xC3\xA3o: SELCAMADA seleciona os objetos da camada e o pr\xC3\xB3ximo comando usa a sele\xC3\xA7\xC3\xA3o") {
  doc::Documento d;
  Sessao s(d);
  s.texto("LA S LOTES");
  s.texto("L");
  s.ponto({0, 0});
  s.ponto({10, 0});
  s.texto("");
  s.texto("C");
  s.ponto({5, 5});
  s.texto("2");
  s.texto("LA S RUAS");
  s.texto("L");
  s.ponto({0, 20});
  s.ponto({10, 20});
  s.texto("");
  VERIFICA(d.entidades().size() == 3);
  s.texto("SELCAMADA lotes");
  VERIFICA(s.selecao().size() == 2);
  s.texto("E");
  VERIFICA(d.entidades().size() == 1 && d.entidades()[0].camada == "RUAS");
  s.texto("SELCAMADA NADA");
  VERIFICA(s.selecao().empty());
}

TESTE("Sess\xC3\xA3o: SELTIPO seleciona por tipo e, com sele\xC3\xA7\xC3\xA3o feita, filtra dentro dela") {
  doc::Documento d;
  Sessao s(d);
  s.texto("LA S LOTES");
  s.texto("TEXTO");
  s.ponto({0, 0});
  s.texto("Lote 1");
  s.texto("");
  s.texto("L");
  s.ponto({0, 5});
  s.ponto({10, 5});
  s.texto("");
  s.texto("LA S RUAS");
  s.texto("TEXTO");
  s.ponto({0, 20});
  s.texto("Rua A");
  s.texto("");
  VERIFICA(d.entidades().size() == 3);
  s.texto("SELTIPO TEXTOS");
  VERIFICA(s.selecao().size() == 2);
  s.texto("SELCAMADA LOTES");
  s.texto("SELTIPO texto");  // filtra: só o texto de LOTES
  VERIFICA(s.selecao().size() == 1);
  s.texto("E");
  VERIFICA(d.entidades().size() == 2);
  for (const auto& e : d.entidades()) {
    const auto* t = std::get_if<doc::Texto>(&e.g);
    VERIFICA(!t || t->conteudo == "Rua A");
  }
  s.texto("SELTIPO NADA");
  VERIFICA(s.selecao().empty());
}

TESTE("Sess\xC3\xA3o: INVERTERSELECAO seleciona o resto do desenho") {
  doc::Documento d;
  Sessao s(d);
  s.texto("TEXTO");
  s.ponto({0, 0});
  s.texto("Lote");
  s.texto("");
  s.texto("L");
  s.ponto({0, 5});
  s.ponto({10, 5});
  s.texto("");
  s.texto("C");
  s.ponto({20, 20});
  s.texto("2");
  VERIFICA(d.entidades().size() == 3);
  s.texto("SELTIPO TEXTO");
  s.texto("INVERTERSELECAO");
  VERIFICA(s.selecao().size() == 2);
  s.texto("E");
  VERIFICA(d.entidades().size() == 1 && std::get_if<doc::Texto>(&d.entidades()[0].g));
  s.texto("INVSEL");  // sem seleção: seleciona tudo
  VERIFICA(s.selecao().size() == 1);
}

TESTE("Sess\xC3\xA3o: SELCOR seleciona pela cor do objeto") {
  doc::Documento d;
  Sessao s(d);
  s.texto("L");
  s.ponto({0, 0});
  s.ponto({10, 0});
  s.texto("");
  s.texto("COR 1");
  s.texto("L");
  s.ponto({0, 5});
  s.ponto({10, 5});
  s.texto("");
  VERIFICA(d.entidades().size() == 2 && d.entidades()[1].cor == 1);
  s.texto("SELCOR 1");
  VERIFICA(s.selecao().size() == 1 && s.selecao()[0] == d.entidades()[1].id);
  s.texto("E");
  VERIFICA(d.entidades().size() == 1 && d.entidades()[0].cor == 256);
  s.texto("SELCOR PORCAMADA");
  VERIFICA(s.selecao().size() == 1);
  s.texto("E");
  s.texto("SELCOR 300");  // fora da faixa: só explica
  VERIFICA(d.entidades().empty() && s.selecao().empty());
}

TESTE("Sess\xC3\xA3o: P na sele\xC3\xA7\xC3\xA3o pega de novo os objetos do \xC3\xBAltimo comando de edi\xC3\xA7\xC3\xA3o") {
  doc::Documento d;
  Sessao s(d);
  s.texto("L");
  s.ponto({0, 0});
  s.ponto({10, 0});
  s.texto("");
  s.texto("L");
  s.ponto({0, 5});
  s.ponto({10, 5});
  s.texto("");
  s.texto("C");
  s.ponto({50, 50});
  s.texto("2");
  s.texto("M");
  s.texto("T");
  s.texto("");
  s.ponto({0, 0});
  s.ponto({100, 0});  // move tudo 100 para a direita
  s.texto("E");
  s.texto("P");  // a seleção anterior: os três
  s.texto("");
  VERIFICA(d.entidades().empty());
  s.texto("U");  // desfaz o apagar
  VERIFICA(d.entidades().size() == 3);
  s.texto("E");
  s.texto("P");
  s.texto("");
  VERIFICA(d.entidades().empty());
}

TESTE("Sess\xC3\xA3o: R na sele\xC3\xA7\xC3\xA3o retira objetos, e A volta a acrescentar") {
  doc::Documento d;
  Sessao s(d);
  for (double y : {0.0, 10.0, 20.0}) {
    s.texto("L");
    s.ponto({0, y});
    s.ponto({10, y});
    s.texto("");
  }
  VERIFICA(d.entidades().size() == 3);
  s.texto("E");
  s.texto("T");
  s.texto("R");
  s.ponto({5, 10});  // tira a do meio
  VERIFICA(s.selecao().size() == 2);
  s.ponto({5, 10});  // já fora: nada muda
  VERIFICA(s.selecao().size() == 2);
  s.texto("A");
  s.ponto({5, 0});  // já estava: continua 2
  VERIFICA(s.selecao().size() == 2);
  s.texto("");
  VERIFICA(d.entidades().size() == 1);
  if (const auto* l = std::get_if<doc::Linha>(&d.entidades()[0].g)) VERIFICA(l->a.y == 10.0);
  // O próximo comando começa acrescentando de novo
  s.texto("E");
  s.ponto({5, 10});
  VERIFICA(s.selecao().size() == 1);
}

TESTE("Sess\xC3\xA3o: SOMARTEXTOS soma os n\xC3\xBAmeros dos textos e escreve o total") {
  doc::Documento d;
  Sessao s(d);
  const char* textos[] = {"Lote 1 - 450,25 m\xC2\xB2", "1.000,50", "Rua A"};
  double y = 0;
  for (const char* t : textos) {
    s.texto("TEXTO");
    s.ponto({0, y});
    s.texto(t);
    s.texto("");
    y += 10;
  }
  VERIFICA(d.entidades().size() == 3);
  s.texto("SOMARTEXTOS");
  s.texto("T");
  s.texto("");
  s.ponto({50, 0});
  VERIFICA(d.entidades().size() == 4);
  const auto* t = std::get_if<doc::Texto>(&d.entidades().back().g);
  VERIFICA(t && t->conteudo == "1.450,75");
  // Enter em vez do clique: só mostra
  s.texto("SOMARTEXTOS");
  s.texto("T");
  s.texto("");
  s.texto("");
  VERIFICA(d.entidades().size() == 4);
}

TESTE("Sess\xC3\xA3o: INCREMENTAR soma n ao n\xC3\xBAmero dos textos selecionados") {
  doc::Documento d;
  Sessao s(d);
  const char* textos[] = {"Lote 7", "P-009", "Rua A"};
  double y = 0;
  for (const char* t : textos) {
    s.texto("TEXTO");
    s.ponto({0, y});
    s.texto(t);
    s.texto("");
    y += 10;
  }
  s.texto("INCREMENTAR");
  s.texto("T");
  s.texto("");
  std::vector<std::string> v;
  for (const auto& e : d.entidades())
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) v.push_back(t->conteudo);
  VERIFICA(v == std::vector<std::string>({"Lote 8", "P-010", "Rua A"}));
  s.texto("INCREMENTAR -2");
  s.texto("T");
  s.texto("");
  const auto* t = std::get_if<doc::Texto>(&d.entidades()[0].g);
  VERIFICA(t && t->conteudo == "Lote 6");
  s.texto("U");
  t = std::get_if<doc::Texto>(&d.entidades()[0].g);
  VERIFICA(t && t->conteudo == "Lote 8");
}

TESTE("Sess\xC3\xA3o: ALINHARTEXTOS p\xC3\xB5" "e os textos em coluna ou em linha") {
  doc::Documento d;
  Sessao s(d);
  const geo::Vec2 pos[] = {{0, 0}, {3, 10}, {-2, 20}};
  for (const auto& p : pos) {
    s.texto("TEXTO");
    s.ponto(p);
    s.texto("Lote");
    s.texto("");
  }
  s.texto("L");
  s.ponto({0, 50});
  s.ponto({10, 50});
  s.texto("");
  s.texto("ALINHARTEXTOS");
  s.texto("T");
  s.texto("");
  s.ponto({5, 99});
  for (size_t i = 0; i < 3; ++i) {
    const auto* t = std::get_if<doc::Texto>(&d.entidades()[i].g);
    VERIFICA(t && t->p.x == 5.0 && t->p.y == pos[i].y);
  }
  const auto* l = std::get_if<doc::Linha>(&d.entidades()[3].g);
  VERIFICA(l && l->a.x == 0.0);  // a linha n\xC3\xA3o muda
  s.texto("ALINHARTEXTOS H");
  s.texto("T");
  s.texto("");
  s.texto("0 7");
  for (size_t i = 0; i < 3; ++i) {
    const auto* t = std::get_if<doc::Texto>(&d.entidades()[i].g);
    VERIFICA(t && t->p.x == 5.0 && t->p.y == 7.0);
  }
}

TESTE("Sess\xC3\xA3o: MATRIZCAMINHO copia a sele\xC3\xA7\xC3\xA3o a cada tanto ao longo do caminho") {
  doc::Documento d;
  Sessao s(d);
  s.texto("PL");
  s.ponto({0, 0});
  s.ponto({20, 0});
  s.ponto({20, 15});
  s.texto("");  // caminho: 35 de comprimento
  s.texto("C");
  s.ponto({0, 0});
  s.texto("1");  // o poste, no início do caminho
  VERIFICA(d.entidades().size() == 2);
  s.texto("MATRIZCAMINHO 10");
  s.texto("U");  // o círculo (último)
  s.texto("");
  s.ponto({10, 0});  // o caminho
  VERIFICA(d.entidades().size() == 5);  // 3 cópias: 10, 20, 30
  std::vector<geo::Vec2> cs;
  for (const auto& e : d.entidades())
    if (const auto* c = std::get_if<doc::Circulo>(&e.g)) cs.push_back(c->c);
  VERIFICA(cs.size() == 4);
  if (cs.size() == 4) {
    PERTO(cs[1].x, 10.0, 1e-9);
    PERTO(cs[2].x, 20.0, 1e-9);
    PERTO(cs[2].y, 0.0, 1e-9);
    PERTO(cs[3].x, 20.0, 1e-9);
    PERTO(cs[3].y, 10.0, 1e-9);
  }
  s.texto("U");
  VERIFICA(d.entidades().size() == 2);
  s.texto("MATRIZCAMINHO");  // sem distância: só explica
  VERIFICA(d.entidades().size() == 2);
}
