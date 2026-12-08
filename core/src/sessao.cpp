#include "alvs/comandos/sessao.hpp"

#include <algorithm>
#include <set>
#include <cctype>
#include <cmath>
#include <limits>
#include <cstdio>

#include "alvs/comandos/entrada.hpp"
#include "alvs/documento/aparar.hpp"
#include "alvs/documento/edificacao.hpp"
#include "alvs/levantamento/memorial.hpp"
#include "alvs/levantamento/pontos.hpp"
#include "alvs/superficie/tin.hpp"
#include "alvs/geometria/poligono.hpp"
#include "alvs/geometria/recorte.hpp"
#include "alvs/texto/texto.hpp"

namespace alvs::cmd {

std::string nf(double v, int casas) { return texto::numeroBR(v, casas); }

std::vector<std::string> Sessao::consumirMensagens() {
  std::vector<std::string> m;
  m.swap(msgs_);
  return m;
}

std::vector<Pedido> Sessao::consumirPedidos() {
  std::vector<Pedido> p;
  p.swap(pedidos_);
  return p;
}

std::string Sessao::aviso() const {
  const size_t n = pts_.size();
  if (canto_) return "Outro canto da janela:";
  if (atual_ == "sobreposicao" && etapa_ == Etapa::Objeto)
    return "Clique no contorno de refer\xC3\xAAncia (APP, reserva...): " + std::to_string(referencias_.size()) + " escolhido(s); Enter calcula:";
  if (atual_ == "comodo" && etapa_ == Etapa::Objeto) return "Clique dentro do c\xC3\xB4modo (Enter conclui):";
  if ((atual_ == "porta" || atual_ == "janela") && etapa_ == Etapa::Objeto)
    return "Clique no eixo da parede, no centro do v\xC3\xA3o (Enter conclui):";
  if (atual_ == "matrizcaminho" && etapa_ == Etapa::Objeto) return "Clique no caminho (linha, polilinha, arco ou c\xC3\xADrculo):";
  if (atual_ == "copiarprop" && etapa_ == Etapa::Objeto) return "Clique no objeto modelo (camada, cor e altura de texto):";
  if (atual_ == "copiarprop" && etapa_ == Etapa::Selecionar) return "Selecione os objetos que v\xC3\xA3o mudar (Enter conclui):";
  if (atual_ == "subtrair" && etapa_ == Etapa::Objeto)
    return "Clique nos contornos a subtrair (borda ou dentro): " + std::to_string(referencias_.size()) + " escolhido(s); Enter conclui:";
  if (atual_ == "subtrair" && etapa_ == Etapa::Selecionar) return "Selecione a área de partida (de onde tirar; Enter conclui):";
  if ((atual_ == "uniao" || atual_ == "intersecao") && etapa_ == Etapa::Selecionar)
    return "Selecione os contornos fechados (T = todos; Enter conclui):";
  if (atual_ == "sobreposicao" && etapa_ == Etapa::Selecionar) return "Selecione as áreas a conferir (lotes; T = todos; Enter conclui):";
  if (etapa_ == Etapa::Selecionar) return "Selecione objetos (clique ou janela; T = todos; Enter conclui):";
  if (atual_ == "deslocar") {
    if (etapa_ == Etapa::Distancia)
    {
      const std::string opcoes = std::string("Dist\xC3\xA2ncia de deslocamento ou [P = passando por um ponto, A = apagar o original: ") +
                                 (deslocarApaga_ ? "Sim" : "N\xC3\xA3o") + "]";
      return deslocarPassante_ ? opcoes + " <passando por um ponto>:" : distDeslocar_ > 0 ? opcoes + " <" + nf(distDeslocar_, 3) + ">:" : opcoes + ":";
    }
    if (etapa_ == Etapa::Objeto) return "Objeto a deslocar (Enter conclui):";
    return deslocarPassante_ ? "Ponto por onde a c\xC3\xB3pia deve passar:" : "Clique do lado para onde deslocar:";
  }
  if (etapa_ == Etapa::ApagarOriginais) return "Apagar os originais? [Sim/Não] <Não>:";
  if (etapa_ == Etapa::Matriz) {
    const auto& m = matriz_;
    if (m.passo == 0) return std::string("Tipo de matriz [Retangular/Polar] <") + (m.polar ? "Polar" : "Retangular") + ">:";
    if (!m.polar) {
      if (m.passo == 1) return "Número de linhas <" + std::to_string(m.linhas) + ">:";
      if (m.passo == 2) return "Número de colunas <" + std::to_string(m.colunas) + ">:";
      if (m.passo == 3) return "Distância entre linhas (para cima; negativa para baixo) <" + nf(m.dLinhas, 3) + ">:";
      return "Distância entre colunas (para a direita; negativa para a esquerda) <" + nf(m.dColunas, 3) + ">:";
    }
    if (m.passo == 1) return "Centro da matriz polar:";
    if (m.passo == 2) return "Número de itens, contando o original <" + std::to_string(m.itens) + ">:";
    return "Ângulo a preencher (graus, anti-horário; negativo = horário) <" + nf(m.angulo, 0) + ">:";
  }
  if (atual_ == "esticar") return "Novo ponto da alça (Esc cancela):";
  if (atual_ == "cotalinear" || atual_ == "cotaalinhada")
    return n == 0 ? "Origem da primeira linha de chamada:" : n == 1 ? "Origem da segunda linha de chamada:" : "Posição da linha de cota:";
  if (atual_ == "aparar") return "Clique no trecho a aparar (Enter conclui):";
  if (atual_ == "quebrar") return objCanto_ ? "Segundo ponto da quebra (@ = no mesmo ponto):" : "Clique no objeto, no primeiro ponto da quebra:";
  if (atual_ == "quebrarponto") return "Clique no ponto do objeto onde quebrar:";
  if (atual_ == "estender") return "Clique perto da ponta a estender (Enter conclui):";
  if (atual_ == "concordar") {
    if (etapa_ == Etapa::Distancia) return "Raio da concordância <" + nf(raioConcordar_, 3) + ">:";
    return std::string(objCanto_ ? "Segunda linha" : "Primeira linha, polilinha ou [Raio]") + " (raio " + nf(raioConcordar_, 3) + "):";
  }
  if (atual_ == "chanfrar") {
    if (etapa_ == Etapa::Distancia) return "Distâncias do chanfro, uma ou duas <" + nf(chanfro1_, 3) + " " + nf(chanfro2_, 3) + ">:";
    return std::string(objCanto_ ? "Segunda linha" : "Primeira linha, polilinha ou [Distâncias]") + " (" + nf(chanfro1_, 3) + " e " + nf(chanfro2_, 3) + "):";
  }
  if (atual_ == "mover") return n == 0 ? "Ponto base ou deslocamento:" : "Segundo ponto (Enter usa o primeiro como deslocamento):";
  if (atual_ == "copiar") return n == 0 ? "Ponto base ou deslocamento:" : "Segundo ponto (Enter conclui):";
  if (atual_ == "girar") {
    if (n == 0) return "Ponto base:";
    if (escalaRef_ == 1) return n == 1 ? "\xC3\x82ngulo de refer\xC3\xAAncia (graus ou primeiro ponto):" : "Segundo ponto da refer\xC3\xAAncia:";
    if (escalaRef_ == 2) return "Novo \xC3\xA2ngulo (graus ou ponto); refer\xC3\xAAncia " + nf(refComprimento_, 4) + "\xC2\xB0:";
    return copiaEdicao_ ? "\xC3\x82ngulo de giro da c\xC3\xB3pia em graus, anti-hor\xC3\xA1rio (ou clique) ou [R = refer\xC3\xAAncia]:"
                        : "\xC3\x82ngulo de giro em graus, anti-hor\xC3\xA1rio (ou clique) ou [C = c\xC3\xB3pia, R = refer\xC3\xAAncia]:";
  }
  if (atual_ == "escala") {
    if (n == 0) return "Ponto base:";
    if (escalaRef_ == 1) return n == 1 ? "Comprimento de refer\xC3\xAAncia (n\xC3\xBAmero ou primeiro ponto):" : "Segundo ponto da refer\xC3\xAAncia:";
    if (escalaRef_ == 2) return "Novo comprimento (n\xC3\xBAmero ou ponto, medido do ponto base); refer\xC3\xAAncia " + nf(refComprimento_, 3) + ":";
    return copiaEdicao_ ? "Fator de escala da c\xC3\xB3pia (ou clique) ou [R = refer\xC3\xAAncia]:"
                        : "Fator de escala (ou clique) ou [C = c\xC3\xB3pia, R = refer\xC3\xAAncia]:";
  }
  if (atual_ == "espelhar") return n == 0 ? "Primeiro ponto do eixo de espelhamento:" : "Segundo ponto do eixo:";
  if (atual_ == "dividirarea") {
    if (n == 0) return "Dire\xC3\xA7\xC3\xA3o do corte, primeiro ponto (" + nf(dividirAreaAlvo, 2) + " m\xC2\xB2):";
    if (n == 1) return "Dire\xC3\xA7\xC3\xA3o do corte, segundo ponto:";
    return "Clique do lado que fica com " + nf(dividirAreaAlvo, 2) + " m\xC2\xB2:";
  }
  if (atual_ == "alinhar") {
    if (n == 0) return "Primeiro ponto de origem:";
    if (n == 1) return "Primeiro ponto de destino:";
    if (n == 2) return "Segundo ponto de origem (Enter s\xC3\xB3 move):";
    if (n == 3) return "Segundo ponto de destino:";
    return "Escalar para os pontos coincidirem? S ou N <N>:";
  }
  if (atual_ == "linha") return n == 0 ? "Primeiro ponto:" : (n >= 3 ? "Próximo ponto ou [Fechar] (Enter conclui):" : "Próximo ponto (Enter conclui):");
  if (atual_ == "polilinha" && plArco_ && n > 0) return std::string("Fim do arco (tangente ao trecho anterior) ou [L = linha") + (n >= 2 ? ", Fechar" : "") + "] (Enter conclui):";
  if (atual_ == "polilinha") return n == 0 ? "Primeiro ponto:" : (n >= 2 ? "Próximo ponto ou [A = arco, Fechar] (Enter conclui):" : "Próximo ponto ou [A = arco]:");
  if (atual_ == "circulo" && circuloModo_ == 2) return n == 0 ? "Primeira ponta do di\xC3\xA2metro:" : "Segunda ponta do di\xC3\xA2metro:";
  if (atual_ == "circulo" && circuloModo_ == 4)
    return tangentes_.empty() ? "Primeiro objeto tangente (linha, c\xC3\xADrculo ou arco):"
         : tangentes_.size() == 1 ? "Segundo objeto tangente:" : "Raio do c\xC3\xADrculo:";
  if (atual_ == "circulo" && circuloModo_ == 3) return n == 0 ? "Primeiro ponto do c\xC3\xADrculo:" : n == 1 ? "Segundo ponto:" : "Terceiro ponto:";
  if (atual_ == "circulo") return n == 0 ? "Centro ou [2P = dois pontos do di\xC3\xA2metro, 3P = tr\xC3\xAAs pontos]:" : "Raio (número ou ponto):";
  if (atual_ == "arco" && arcoCentro_) return n == 0 ? "Centro do arco:" : (n == 1 ? "In\xC3\xAD""cio do arco (d\xC3\xA1 o raio):" : "Fim do arco (sentido anti-hor\xC3\xA1rio; s\xC3\xB3 a dire\xC3\xA7\xC3\xA3o conta):");
  if (atual_ == "arco") return n == 0 ? "Início do arco ou [C = centro, início e fim]:" : (n == 1 ? "Ponto do arco:" : "Fim do arco:");
  if (atual_ == "elipse") return n == 0 ? "Centro da elipse:" : (n == 1 ? "Fim do primeiro eixo:" : "Outro semieixo (número ou ponto):");
  if (atual_ == "poligono" && poligonoModo_ == 2) return n == 0 ? "Primeira ponta do lado:" : "Segunda ponta do lado (ou comprimento; o pol\xC3\xADgono fica \xC3\xA0 esquerda):";
  if (atual_ == "poligono" && poligonoModo_ == 1) return n == 0 ? "Centro do pol\xC3\xADgono circunscrito de " + std::to_string(poligonoLados) + " lados:" : "Meio de um lado (ou raio do c\xC3\xADrculo inscrito):";
  if (atual_ == "poligono") return n == 0 ? "Centro do polígono de " + std::to_string(poligonoLados) + " lados ou [C = circunscrito, L = pelo lado]:" : "Vértice (ou raio):";
  if (atual_ == "carimbo") return "Canto inferior esquerdo da folha " + folhaFormato + " em 1:" + nf(folhaEscala, 0) + ":";
  if (atual_ == "pontogeo")
    return "Latitude e longitude (ex.: -15,7801 -47,9292 ou 15\xC2\xB0" "46'48\"S 47\xC2\xB0" "55'45\"W; Enter conclui):";
  if (atual_ == "ponto") return "Ponto (clique, x y ou x y z; cota " + nf(pontoCota, 3) + "; Enter conclui):";
  if (atual_ == "norte") return "Ponto da seta do norte (escala 1:" + nf(folhaEscala, 0) + "):";
  if (atual_ == "escalagrafica") return "Canto inferior esquerdo da escala gráfica (1:" + nf(folhaEscala, 0) + "):";
  if (atual_ == "cotaangular")
    return n == 0 ? "Vértice do ângulo:" : n == 1 ? "Ponto no primeiro lado:" : n == 2 ? "Ponto no segundo lado:" : "Posição do arco de cota:";
  if (atual_ == "cotaraio" || atual_ == "cotadiametro")
    return cotaCirculo_ ? "Posição do valor (fora ou dentro do círculo):" : "Clique no círculo ou arco a cotar:";
  if (atual_ == "alongar") {
    if (alongarDelta == 0) return "Quanto alongar (número; negativo encurta):";
    return "Clique perto da ponta a " + std::string(alongarDelta > 0 ? "alongar " : "encurtar ") + nf(std::abs(alongarDelta), 3) + " (Enter conclui):";
  }
  if (atual_ == "alinhartextos" && etapa_ == Etapa::Pontos) return std::string("Clique no ponto de refer\xC3\xAAncia (os textos ficam com o mesmo ") + (alinharTextosEmColuna_ ? "x" : "y") + "):";
  if (atual_ == "somartextos" && etapa_ == Etapa::Pontos) return "Clique onde escrever a soma (Enter s\xC3\xB3 mostra):";
  if (atual_ == "camadaobj") return "Clique no objeto cuja camada vai ser a atual:";
  if (atual_ == "desligarcamada") return "Clique num objeto para desligar a camada dele (Enter conclui):";
  if (atual_ == "travarcamada") return "Clique num objeto para travar a camada dele (Enter conclui):";
  if (atual_ == "numerar") return "Onde escrever \"" + numerarPrefixo_ + std::to_string(numerarProximo_) + "\" (Enter conclui):";
  if (atual_ == "textolinha")
    return textoLinhaAngulo_ ? "Clique nos textos a girar (" + nf(*textoLinhaAngulo_, 2) + "\xC2\xB0; Enter conclui):"
                             : "Clique na linha, polilinha ou arco que o texto deve acompanhar:";
  if (atual_ == "substituir")
    return substProcurar_ ? "Trocar \"" + *substProcurar_ + "\" por (Enter cancela):" : "Trecho a procurar nos textos (Enter conclui):";
  if (atual_ == "editartexto") {
    const auto* e = textoEditado_ ? doc_.procurar(*textoEditado_) : nullptr;
    const auto* t = e ? std::get_if<doc::Texto>(&e->g) : nullptr;
    return t ? "Novo texto (atual: " + t->conteudo + "; Enter mantém):" : "Clique no texto a editar (Enter conclui):";
  }
  if (atual_ == "estirar")
    return n == 0 ? "Primeiro canto da janela (o que ela pegar estica; o que estiver inteiro dentro anda):"
         : n == 1 ? "Canto oposto da janela:"
         : n == 2 ? "Ponto base:"
                  : "Segundo ponto (ou @dx dy):";
  if (atual_ == "chamada")
    return n == 0 ? "Ponta da seta (o que a chamada aponta):" : n == 1 ? "Onde fica o texto:" : "Texto da chamada (altura " + nf(textoAltura, 2) + "):";
  if (atual_ == "nuvem")
    return n == 0 ? "Primeiro canto da nuvem (ou comprimento do arco; atual: " + (nuvemArco > 0 ? nf(nuvemArco, 3) : std::string("autom\xC3\xA1tico")) + "):"
                  : "Canto oposto (ou @largura altura):";
  if (atual_ == "retangulo") return n == 0 ? "Primeiro canto:" : "Canto oposto (ou @largura altura):";
  if (atual_ == "texto") return n == 0 ? "Ponto de inserção do texto (altura " + nf(textoAltura, 2) + "):" : "Texto (Enter conclui; clique para mudar o ponto):";
  if (atual_ == "distancia") return n == 0 ? "Primeiro ponto:" : "Segundo ponto:";
  if (atual_ == "coordenada") return "Ponto:";
  if (atual_ == "contorno") return "Clique dentro da área fechada (Enter conclui):";
  if (atual_ == "rampa") return rampa_.empty() ? "Primeiro ponto (com cota):" : "Segundo ponto (com cota):";
  if (atual_ == "semelhantes") return "Clique no objeto modelo (mesmo tipo e mesma camada):";
  if (atual_ == "marcacentro") return "Clique no c\xC3\xADrculo ou arco (Enter conclui):";
  if (atual_ == "incluirvertice") return "Clique no trecho da polilinha onde entra o v\xC3\xA9rtice (Enter conclui):";
  if (atual_ == "tirarvertice") return "Clique no v\xC3\xA9rtice a tirar (Enter conclui):";
  if (atual_ == "rotcoord") return n == 0 ? "Ponto a rotular (Enter conclui):" : "Posição do rótulo:";
  if (atual_ == "area") return n < 3 ? "Ponto do contorno:" : "Próximo ponto (Enter calcula):";
  return "Comando:";
}

bool Sessao::mostraElastico() const {
  if (pts_.empty()) return false;
  if (ehEdicao(atual_)) return etapa_ == Etapa::Pontos;
  return atual_ == "linha" || atual_ == "polilinha" || atual_ == "distancia" || atual_ == "area" || (atual_ == "circulo" && circuloModo_ != 4) || atual_ == "retangulo" || atual_ == "nuvem" || atual_ == "arco" || atual_ == "poligono" || atual_ == "elipse" || atual_ == "rotcoord" || (atual_ == "cotaangular" && pts_.size() < 3) ||
         atual_ == "esticar" || (atual_ == "chamada" && pts_.size() == 1) || (atual_ == "estirar" && pts_.size() != 2) || ((atual_ == "cotalinear" || atual_ == "cotaalinhada") && pts_.size() == 1);
}

void Sessao::cancelar() {
  if (atual_.empty()) {
    // Sem comando, o Esc desfaz a janela começada ou, depois, a seleção.
    if (canto_) canto_.reset();
    else selecao_.clear();
    return;
  }
  if (atual_ == "polilinha" && pts_.size() >= 2) {
    escrever("*Cancelado* (a polilinha não foi criada)");
  } else {
    escrever("*Cancelado*");
  }
  encerrar();
}

void Sessao::encerrar() {
  if (ehEdicao(atual_)) selecao_.clear();
  if (!atual_.empty() && atual_ != "esticar") ultimo_ = atual_;  // Enter não repete o arraste de alça
  atual_.clear();
  pts_.clear();
  etapa_ = Etapa::Pontos;
  canto_.reset();
  removendo_ = false;
  objDeslocar_.reset();
  objCanto_.reset();
  alca_.reset();
  textoEditado_.reset();
  substProcurar_.reset();
  textoLinhaAngulo_.reset();
  rampa_.clear();
  cotaCirculo_.reset();
  lotesSobrepor_.clear();
  referencias_.clear();
  escalaRef_ = 0;
  copiaEdicao_ = false;
  arcoCentro_ = false;
  circuloModo_ = 0;
  tangentes_.clear();
  poligonoModo_ = 0;
  plArco_ = false;
  plBulge_.clear();
}

void Sessao::texto(const std::string& entrada) {
  const std::string s(texto::aparar(entrada));
  if (atual_.empty()) {
    if (s.empty()) {
      if (!ultimo_.empty()) iniciar(ultimo_, {});
      return;
    }
    auto c = resolverComando(s);
    if (!c) {
      escrever("Comando desconhecido: \"" + s + "\". Digite ? para ver a lista.");
      return;
    }
    argsOriginais_ = c->originais;
    iniciar(c->id, c->args);
    return;
  }

  const std::string opc = texto::maiusculaSemAcento(s);
  if (etapa_ == Etapa::Selecionar) {
    if (s.empty()) {
      canto_.reset();
      filtrarSelecao();
      if (selecao_.empty()) { escrever("Nada selecionado."); encerrar(); return; }
      comecarEdicao();
      return;
    }
    if (opc == "T" || opc == "TODOS" || opc == "ALL") { selecionarTodos(); return; }
    if (opc == "U" || opc == "ULTIMO" || opc == "L" || opc == "LAST") {
      if (ultimaCriada_ && doc_.procurar(*ultimaCriada_)) acrescentar({*ultimaCriada_}, "último");
      else escrever("Não há último objeto desenhado.");
      return;
    }
    if (opc == "R" || opc == "REMOVER" || opc == "REMOVE") {
      removendo_ = true;
      escrever("Clique (ou abra uma janela) nos objetos a retirar da sele\xC3\xA7\xC3\xA3o; A volta a acrescentar; Enter conclui.");
      return;
    }
    if (opc == "A" || opc == "ADICIONAR" || opc == "ADD") {
      removendo_ = false;
      escrever("Clique nos objetos a acrescentar; Enter conclui.");
      return;
    }
    if (opc == "P" || opc == "ANTERIOR" || opc == "PREVIOUS") {
      // A seleção usada pelo último comando de edição (só os objetos que ainda existem e podem ser editados).
      std::vector<doc::Id> ids;
      for (doc::Id i : selecaoAnterior_)
        if (const auto* e = doc_.procurar(i); e && editavel(*e)) ids.push_back(i);
      if (ids.empty()) escrever("N\xC3\xA3o h\xC3\xA1 sele\xC3\xA7\xC3\xA3o anterior.");
      else acrescentar(ids, "sele\xC3\xA7\xC3\xA3o anterior");
      return;
    }
    escrever("Clique nos objetos ou abra uma janela; T seleciona todos, U o \xC3\xBAltimo, P a sele\xC3\xA7\xC3\xA3o anterior, R retira objetos; Enter conclui.");
    return;
  }
  if (etapa_ == Etapa::Matriz) {
    textoMatriz(s, opc);
    return;
  }
  if (etapa_ == Etapa::ApagarOriginais) {
    const bool apagar = opc == "S" || opc == "SIM" || opc == "Y" || opc == "YES";
    if (!s.empty() && !apagar && opc != "N" && opc != "NAO" && opc != "NO") { escrever("Responda S (sim) ou N (não)."); return; }
    aplicarEdicao(doc::Afim::espelho(pts_[0], pts_[1]), !apagar, "Espelhar");
    encerrar();
    return;
  }
  if (ehCanto(atual_)) {
    textoCanto(s, opc);
    return;
  }
  if (atual_ == "deslocar" && etapa_ == Etapa::Distancia) {
    if (s.empty()) {
      if (distDeslocar_ > 0 || deslocarPassante_) etapa_ = Etapa::Objeto;
      else escrever("Digite a distância.");
      return;
    }
    if (opc == "P" || opc == "PASSANTE" || opc == "T" || opc == "THROUGH") {
      deslocarPassante_ = true;
      etapa_ = Etapa::Objeto;
      return;
    }
    if (opc == "A" || opc == "APAGAR" || opc == "E" || opc == "ERASE") {
      // Liga e desliga; fica valendo para os próximos O (como o OFFSETERASE do AutoCAD).
      deslocarApaga_ = !deslocarApaga_;
      escrever(deslocarApaga_ ? "O original ser\xC3\xA1 apagado (a c\xC3\xB3pia fica no lugar dele)." : "O original fica.");
      return;
    }
    const double d = numeroDigitado(s);
    if (!(d > 0)) { escrever("A distância precisa ser um número maior que zero."); return; }
    distDeslocar_ = d;
    deslocarPassante_ = false;
    etapa_ = Etapa::Objeto;
    return;
  }
  if (atual_ == "copiarprop" && etapa_ == Etapa::Objeto) {
    if (s.empty()) { selecao_.clear(); encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever("Clique no objeto modelo (Enter cancela).");
    return;
  }
  if ((atual_ == "sobreposicao" || atual_ == "subtrair") && etapa_ == Etapa::Objeto) {
    if (s.empty()) {
      if (atual_ == "subtrair") operacaoAreas("subtrair");
      else sobrepor();
      return;
    }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(atual_ == "subtrair" ? "Clique no contorno a subtrair ou Enter para concluir." : "Clique no contorno de referência ou Enter para calcular.");
    return;
  }
  if (atual_ == "deslocar" && etapa_ == Etapa::Objeto) {
    if (s.empty()) { encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);  // coordenada digitada vale como clique
    if (p.ok) aceitarPonto(p.p);
    else escrever("Clique no objeto a deslocar (Enter conclui).");
    return;
  }
  if ((atual_ == "porta" || atual_ == "janela" || atual_ == "comodo") && etapa_ == Etapa::Objeto) {
    if (s.empty()) { encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(p.erro);
    return;
  }
  if (atual_ == "matrizcaminho" && etapa_ == Etapa::Objeto) {
    if (s.empty()) { encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(p.erro);
    return;
  }
  if (atual_ == "alinhartextos" && etapa_ == Etapa::Pontos) {
    if (s.empty()) { encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(p.erro);
    return;
  }
  if (atual_ == "somartextos" && etapa_ == Etapa::Pontos) {
    if (s.empty()) { encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(p.erro);
    return;
  }
  if (atual_ == "numerar") {
    if (s.empty()) { encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(p.erro);
    return;
  }
  if (atual_ == "camadaobj" || atual_ == "desligarcamada" || atual_ == "travarcamada") {
    if (s.empty()) { encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(p.erro);
    return;
  }
  if (atual_ == "textolinha") {
    if (s.empty()) { encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(p.erro);
    return;
  }
  if (atual_ == "rampa") {
    if (s.empty()) { encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(p.erro);
    return;
  }
  if (atual_ == "semelhantes") {
    if (s.empty()) { encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(p.erro);
    return;
  }
  if (atual_ == "marcacentro") {
    if (s.empty()) { encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(p.erro);
    return;
  }
  if (atual_ == "cotaraio" || atual_ == "cotadiametro") {
    if (s.empty()) { encerrar(); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(p.erro);
    return;
  }
  if (atual_ == "alongar") {
    if (s.empty()) { encerrar(); return; }
    if (s.find_first_of(" ;") == std::string::npos) {
      const double d = numeroDigitado(s);
      if (std::isfinite(d) && d != 0) { alongarDelta = d; return; }
      escrever("Digite um número diferente de zero (negativo encurta).");
      return;
    }
    if (alongarDelta == 0) { escrever("Digite primeiro quanto alongar."); return; }
    const auto p = interpretarPonto(s, std::nullopt);
    if (p.ok) aceitarPonto(p.p);
    else escrever(p.erro);
    return;
  }
  if (atual_ == "substituir") {
    if (!substProcurar_) {
      if (s.empty()) { encerrar(); return; }
      substProcurar_ = s;
      return;
    }
    if (s.empty()) { escrever("Nada trocado."); encerrar(); return; }
    const std::string de = *substProcurar_;
    size_t textos = 0, vezes = 0;
    // Junta as trocas antes de mexer no documento (substituir enquanto percorre a lista não é seguro).
    std::vector<std::pair<doc::Id, doc::Texto>> trocas;
    for (const auto& e : doc_.entidades()) {
      const auto* t = std::get_if<doc::Texto>(&e.g);
      if (!t) continue;
      if (const auto* c = doc_.camada(e.camada); c && c->travada) continue;  // camada travada não muda
      std::string novo;
      size_t n = 0, i = 0;
      for (size_t j; (j = t->conteudo.find(de, i)) != std::string::npos; i = j + de.size()) {
        novo += t->conteudo.substr(i, j - i) + s;
        ++n;
      }
      if (n == 0) continue;
      novo += t->conteudo.substr(i);
      doc::Texto x = *t;
      x.conteudo = novo;
      trocas.push_back({e.id, x});
      ++textos;
      vezes += n;
    }
    if (!trocas.empty()) {
      doc_.iniciar("Substituir texto");
      for (const auto& [id, x] : trocas) doc_.substituir(id, x);
      doc_.confirmar();
    }
    escrever(vezes == 0 ? "\"" + de + "\" n\xC3\xA3o aparece em nenhum texto."
                        : std::to_string(vezes) + (vezes == 1 ? " troca" : " trocas") + " em " + std::to_string(textos) +
                              (textos == 1 ? " texto." : " textos."));
    encerrar();
    return;
  }
  if (atual_ == "editartexto") {
    if (!textoEditado_) {
      if (s.empty()) { encerrar(); return; }
      // Coordenada digitada vale como clique.
      const auto p = interpretarPonto(s, std::nullopt);
      if (p.ok) { aceitarPonto(p.p); return; }
      escrever("Clique no texto a editar (Enter conclui).");
      return;
    }
    const auto* e = doc_.procurar(*textoEditado_);
    const auto* t = e ? std::get_if<doc::Texto>(&e->g) : nullptr;
    if (t && !s.empty() && s != t->conteudo) {
      doc::Texto novo = *t;
      novo.conteudo = s;
      doc_.iniciar("Editar texto");
      doc_.substituir(*textoEditado_, novo);
      doc_.confirmar();
      escrever("Texto trocado.");
    }
    textoEditado_.reset();  // pode clicar no próximo
    return;
  }
  if (atual_ == "pontogeo") {
    if (s.empty()) { encerrar(); return; }
    const auto ll = lerLatLon(s);
    if (!ll) { escrever("N\xC3\xA3o entendi a latitude e longitude. Ex.: -15,7801 -47,9292 ou 15 46 48 S 47 55 45 W."); return; }
    // Sem fuso definido no desenho, usa o fuso da longitude e o hemisfério da latitude.
    const int f = fuso ? *fuso : geodesia::fusoDe(ll->second);
    const auto h = fuso ? hemisferio : (ll->first < 0 ? geodesia::Hemisferio::Sul : geodesia::Hemisferio::Norte);
    const auto u = geodesia::geoParaUtm(ll->first, ll->second, f, h);
    escrever("Latitude " + geo::gms(ll->first, 2) + "   Longitude " + geo::gms(ll->second, 2) + "  \xE2\x86\x92  E " + nf(u.e, 3) + "   N " + nf(u.n, 3) +
             " (fuso " + std::to_string(f) + (h == geodesia::Hemisferio::Sul ? " S" : " N") + (fuso ? ")" : "; use FUSO para fixar o do desenho)"));
    criarPonto({u.e, u.n}, pontoCota);
    return;
  }
  if (atual_ == "ponto") {
    if (s.empty()) { encerrar(); return; }
    // "x y z": três números separados por espaço ou ponto e vírgula.
    std::vector<std::string> partes;
    std::string atual;
    for (char c : s) {
      if (c == ' ' || c == ';' || c == '\t') { if (!atual.empty()) partes.push_back(atual), atual.clear(); }
      else atual += c;
    }
    if (!atual.empty()) partes.push_back(atual);
    if (partes.size() == 3) {
      const double x = numeroDigitado(partes[0]), y = numeroDigitado(partes[1]), z = numeroDigitado(partes[2]);
      if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z)) { criarPonto({x, y}, z); return; }
    }
  }
  if (atual_ == "chamada" && pts_.size() == 2) {
    if (s.empty()) { escrever("Digite o texto da chamada (Esc cancela)."); return; }
    criarChamada(s);
    encerrar();
    return;
  }
  if (atual_ == "arco" && pts_.empty() && (opc == "C" || opc == "CE" || opc == "CENTRO" || opc == "CENTER")) {
    arcoCentro_ = true;
    return;
  }
  if (atual_ == "texto" && pts_.size() == 1) {
    if (s.empty()) { encerrar(); return; }
    doc::Entidade e = novaEntidade();
    e.g = doc::Texto{pts_[0], textoAltura, textoRotacao, s};
    doc_.iniciar("Texto");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    // A próxima linha vai embaixo desta, como no DTEXT (1,6 × a altura, respeitando a rotação).
    const double a = geo::rad(textoRotacao - 90);
    pts_[0] = pts_[0] + geo::Vec2{std::cos(a), std::sin(a)} * (1.6 * textoAltura);
    return;
  }
  if (atual_ == "alinhar" && etapa_ == Etapa::Pontos && (s.empty() || pts_.size() == 4)) {
    if (pts_.size() == 2 && s.empty()) {
      aplicarEdicao(doc::Afim::translacao(pts_[1] - pts_[0]), false, "Alinhar");
      encerrar();
      return;
    }
    if (pts_.size() == 4) {
      const bool sim = opc == "S" || opc == "SIM" || opc == "Y" || opc == "YES";
      if (!s.empty() && !sim && opc != "N" && opc != "NAO" && opc != "NO") { escrever("Responda S (sim) ou N (não)."); return; }
      alinhar(sim);
      return;
    }
    if (s.empty()) { encerrar(); return; }
  }
  if (s.empty()) {
    concluir();
    return;
  }
  if ((atual_ == "escala" || atual_ == "girar") && etapa_ == Etapa::Pontos && pts_.size() == 1 && escalaRef_ == 0 &&
      (opc == "C" || opc == "COPIA" || opc == "COPY")) {
    copiaEdicao_ = true;  // os originais ficam; a cópia sai girada ou na escala nova
    return;
  }
  if (atual_ == "escala" && etapa_ == Etapa::Pontos && !pts_.empty()) {
    // Escala por referência: comprimento que existe → comprimento que deve ter.
    if (escalaRef_ == 0 && pts_.size() == 1 && (opc == "R" || opc == "REFERENCIA" || opc == "REFERENCE")) {
      escalaRef_ = 1;
      return;
    }
    // "8 0" é um ponto, não o número 80.
    const double v = s.find_first_of(" \t") == std::string::npos ? numeroDigitado(s) : std::numeric_limits<double>::quiet_NaN();
    if (escalaRef_ == 1 && std::isfinite(v)) {
      if (!(v > 0)) { escrever("O comprimento precisa ser maior que zero."); return; }
      refComprimento_ = v;
      escalaRef_ = 2;
      return;
    }
    if (escalaRef_ == 2 && std::isfinite(v)) {
      if (!(v > 0)) { escrever("O comprimento precisa ser maior que zero."); return; }
      aplicarEscalaReferencia(v);
      return;
    }
  }
  if (atual_ == "girar" && etapa_ == Etapa::Pontos && !pts_.empty()) {
    // Giro por referência: ângulo que existe → ângulo que deve ter (graus, anti-horário a partir do leste).
    if (escalaRef_ == 0 && pts_.size() == 1 && (opc == "R" || opc == "REFERENCIA" || opc == "REFERENCE")) {
      escalaRef_ = 1;
      return;
    }
    if (escalaRef_ > 0) {
      double v = s.find_first_of(" \t") == std::string::npos ? numeroDigitado(s) : std::numeric_limits<double>::quiet_NaN();
      if (!std::isfinite(v) && s.find_first_of(" \t") == std::string::npos) v = interpretarAngulo(s);
      if (std::isfinite(v)) {
        if (escalaRef_ == 1) { refComprimento_ = v; escalaRef_ = 2; }
        else aplicarGiroReferencia(v);
        return;
      }
    }
  }
  if (pts_.size() == 1 && (atual_ == "girar" || atual_ == "escala") && escalaRef_ == 0) {
    double v = numeroDigitado(s);
    if (!std::isfinite(v) && atual_ == "girar") v = interpretarAngulo(s);
    if (std::isfinite(v)) {
      if (atual_ == "girar") {
        aplicarEdicao(doc::Afim::rotacao(pts_[0], geo::rad(v)), copiaEdicao_, "Girar");
      } else {
        if (!(v > 0)) { escrever("O fator precisa ser maior que zero."); return; }
        aplicarEdicao(doc::Afim::escala(pts_[0], v), copiaEdicao_, "Escala");
      }
      encerrar();
      return;
    }
  }
  if ((atual_ == "linha" || atual_ == "polilinha" || atual_ == "area") && !pts_.empty() && (opc == "U" || opc == "DESFAZER" || opc == "UNDO")) {
    // Desfaz só o último ponto e continua no comando (como o U dentro do LINE e do PLINE do AutoCAD).
    if (atual_ == "linha" && pts_.size() >= 2) doc_.desfazer();  // cada segmento da linha é uma transação
    pts_.pop_back();
    plBulge_.resize(pts_.size());
    if (!plBulge_.empty()) plBulge_.back() = 0;
    escrever(pts_.empty() ? "Primeiro ponto desfeito." : "\xC3\x9Altimo ponto desfeito.");
    return;
  }
  if (atual_ == "polilinha" && !pts_.empty() && (opc == "A" || opc == "ARCO" || opc == "ARC")) {
    plArco_ = true;
    return;
  }
  if (atual_ == "polilinha" && (opc == "L" || opc == "LINHA" || opc == "LINE")) {
    plArco_ = false;
    return;
  }
  if ((atual_ == "linha" || atual_ == "polilinha") && (opc == "F" || opc == "FECHAR" || opc == "C" || opc == "CLOSE")) {
    if (atual_ == "linha" && pts_.size() >= 3) {
      doc::Entidade e = novaEntidade();
      e.g = doc::Linha{pts_.back(), pts_.front()};
      doc_.iniciar("Linha");
      ultimaCriada_ = doc_.adicionar(e);
      doc_.confirmar();
      escrever("Linha fechada.");
      encerrar();
      return;
    }
    if (atual_ == "polilinha" && pts_.size() >= 3) {
      doc::Entidade e = novaEntidade();
      e.g = doc::Polilinha{pts_, bulgesPolilinha(), true, 0};  // o trecho de fechamento é reto
      doc_.iniciar("Polilinha");
      ultimaCriada_ = doc_.adicionar(e);
      doc_.confirmar();
      escrever("Polilinha fechada com " + std::to_string(pts_.size()) + " vértices; área " + nf(std::abs(doc::areaDe(e.g)), 3) + ".");
      encerrar();
      return;
    }
    escrever("São precisos pelo menos 3 pontos para fechar.");
    return;
  }
  if (atual_ == "poligono" && pts_.empty() && (opc == "C" || opc == "I" || opc == "L" || opc == "E" || opc == "LADO" || opc == "EDGE")) {
    poligonoModo_ = opc == "C" ? 1 : opc == "I" ? 0 : 2;
    return;
  }
  if (atual_ == "poligono" && pts_.size() == 1 && s.find_first_of(" ;") == std::string::npos) {
    const double r = numeroDigitado(s);
    if (std::isfinite(r)) {
      if (!(r > 0)) { escrever(poligonoModo_ == 2 ? "O lado precisa ser maior que zero." : "O raio precisa ser maior que zero."); return; }
      aceitarPonto(pts_[0] + (poligonoModo_ == 2 ? geo::Vec2{r, 0} : geo::Vec2{0, r}));  // lado na horizontal; vértice (ou meio do lado) para cima
      return;
    }
  }
  if (atual_ == "elipse" && pts_.size() == 2 && s.find_first_of(" ;") == std::string::npos) {
    const double b = numeroDigitado(s);
    if (std::isfinite(b)) {
      if (!(b > 0)) { escrever("O semieixo precisa ser maior que zero."); return; }
      const geo::Vec2 u = pts_[1] - pts_[0];
      aceitarPonto(pts_[0] + geo::perpendicular(u) * (b / geo::norma(u)));
      return;
    }
  }
  if (atual_ == "nuvem" && pts_.empty() && s.find_first_of(" ;") == std::string::npos) {
    const double c = numeroDigitado(s);
    if (std::isfinite(c)) {
      if (c < 0) { escrever("O comprimento do arco n\xC3\xA3o pode ser negativo (0 = autom\xC3\xA1tico)."); return; }
      nuvemArco = c;
      escrever(c > 0 ? "Arcos da nuvem com " + nf(c, 3) + " de comprimento." : std::string("Arcos da nuvem autom\xC3\xA1ticos."));
      return;
    }
  }
  if (atual_ == "circulo" && pts_.empty() && tangentes_.empty() && (opc == "2P" || opc == "3P" || opc == "TTR" || opc == "T")) {
    circuloModo_ = opc == "2P" ? 2 : opc == "3P" ? 3 : 4;
    return;
  }
  if (atual_ == "circulo" && circuloModo_ == 4 && tangentes_.size() == 2) {
    const double r = numeroDigitado(s);
    if (!(r > 0)) { escrever("Digite o raio (maior que zero)."); return; }
    const auto c = centroTTR(r);
    if (!c) { escrever("N\xC3\xA3o h\xC3\xA1 c\xC3\xADrculo com esse raio tangente aos dois objetos: tente outro raio."); return; }
    doc::Entidade e = novaEntidade();
    e.g = doc::Circulo{*c, r};
    doc_.iniciar("C\xC3\xADrculo");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    escrever("C\xC3\xADrculo tangente de centro " + nf(c->x, 3) + " " + nf(c->y, 3) + " e raio " + nf(r, 3) + ".");
    encerrar();
    return;
  }
  if (atual_ == "circulo" && circuloModo_ == 0 && pts_.size() == 1 && s.find_first_of(" ;") == std::string::npos) {
    const double r = numeroDigitado(s);
    if (std::isfinite(r)) {
      if (!(r > 0)) { escrever("O raio precisa ser maior que zero."); return; }
      aceitarPonto(pts_[0] + geo::Vec2{r, 0});
      return;
    }
  }
  const std::optional<geo::Vec2> anterior = pts_.empty() ? std::nullopt : std::optional<geo::Vec2>(pts_.back());
  const auto p = interpretarPonto(s, anterior);
  if (!p.ok) {
    escrever(p.erro);
    return;
  }
  aceitarPonto(p.p);
}

void Sessao::ponto(geo::Vec2 p) {
  // Clique numa alça de um objeto selecionado (sem comando): começa a esticar.
  if (atual_.empty() && !canto_ && mostraAlcas()) {
    if (auto a = alcaEm(p)) {
      alca_ = a;
      atual_ = "esticar";
      etapa_ = Etapa::Pontos;
      pts_ = {doc::alcas(doc_.procurar(a->first)->g)[a->second]};
      return;
    }
  }
  if (atual_.empty() || etapa_ == Etapa::Selecionar) {
    selecionarEm(p);
    return;
  }
  aceitarPonto(p);
}

void Sessao::iniciar(const std::string& id, const std::vector<std::string>& args) {
  pts_.clear();
  if (id == "zoom") {
    const std::string a = args.empty() ? "E" : args[0];
    if (a == "E" || a == "EXTENSAO" || a == "EXTENTS" || a == "T" || a == "TUDO") pedir(Pedido::ZoomExtensao);
    else if (a == "+") pedir(Pedido::ZoomMais);
    else if (a == "-") pedir(Pedido::ZoomMenos);
    else escrever("Use Z E (enquadrar tudo), Z + ou Z -.");
    ultimo_ = id;
    return;
  }
  if (id == "selcor") {
    // Seleciona pela cor do objeto (1 a 255, ou PORCAMADA = 256). Com seleção feita, filtra dentro dela, como o SELTIPO.
    long long n = 0;
    const std::string t = args.size() == 1 ? texto::maiusculaSemAcento(args[0]) : std::string();
    if (t == "PORCAMADA" || t == "BYLAYER" || t == "DACAMADA") n = 256;
    else if (!(args.size() == 1 && texto::lerInt(args[0], n) && n >= 1 && n <= 256)) {
      escrever("Use SELCOR n\xC3\xBAmero (1 a 255) ou SELCOR PORCAMADA (ex.: SELCOR 1 pega os vermelhos).");
      return;
    }
    const bool filtrar = !selecao_.empty();
    std::vector<doc::Id> ids;
    if (filtrar) {
      for (doc::Id i : selecao_)
        if (const auto* e = doc_.procurar(i); e && e->cor == n) ids.push_back(i);
    } else {
      for (const auto& e : doc_.entidades())
        if (e.cor == n && editavel(e)) ids.push_back(e.id);
    }
    selecao_ = ids;
    escrever(std::to_string(ids.size()) + (ids.size() == 1 ? " objeto selecionado" : " objetos selecionados") +
             (filtrar ? " (dentro da sele\xC3\xA7\xC3\xA3o anterior)." : " no desenho."));
    return;
  }
  if (id == "inverterselecao") {
    // Troca a seleção: o que estava selecionado sai e todo o resto (visível e destravado) entra.
    std::vector<doc::Id> ids;
    for (const auto& e : doc_.entidades())
      if (editavel(e) && std::find(selecao_.begin(), selecao_.end(), e.id) == selecao_.end()) ids.push_back(e.id);
    selecao_ = ids;
    escrever(std::to_string(ids.size()) + (ids.size() == 1 ? " objeto selecionado." : " objetos selecionados."));
    return;
  }
  if (id == "seltipo") {
    // Seleciona por tipo (LINHA, POLILINHA, CIRCULO, ARCO, TEXTO, PONTO). Se já há seleção, filtra dentro dela
    // (assim SELCAMADA LOTES e depois SELTIPO TEXTO pega só os textos de LOTES).
    std::string t = args.size() == 1 ? texto::maiusculaSemAcento(args[0]) : std::string();
    if (t.size() > 1 && t.back() == 'S') t.pop_back();  // aceita o plural: LINHAS, TEXTOS...
    static const std::pair<const char*, size_t> tipos[] = {
        {"PONTO", 0}, {"POINT", 0}, {"LINHA", 1}, {"LINE", 1}, {"POLILINHA", 2}, {"PL", 2}, {"PLINE", 2}, {"POLYLINE", 2},
        {"CIRCULO", 3}, {"CIRCLE", 3}, {"ARCO", 4}, {"ARC", 4}, {"TEXTO", 5}, {"TEXT", 5}};
    std::optional<size_t> tipo;
    for (const auto& [nome, i] : tipos)
      if (t == nome) tipo = i;
    if (!tipo) { escrever("Use SELTIPO tipo: LINHA, POLILINHA, CIRCULO, ARCO, TEXTO ou PONTO (ex.: SELTIPO TEXTO)."); return; }
    const bool filtrar = !selecao_.empty();
    std::vector<doc::Id> ids;
    if (filtrar) {
      for (doc::Id i : selecao_)
        if (const auto* e = doc_.procurar(i); e && e->g.index() == *tipo) ids.push_back(i);
    } else {
      for (const auto& e : doc_.entidades())
        if (e.g.index() == *tipo && editavel(e)) ids.push_back(e.id);
    }
    selecao_ = ids;
    escrever(std::to_string(ids.size()) + (ids.size() == 1 ? " objeto selecionado" : " objetos selecionados") +
             (filtrar ? " (dentro da sele\xC3\xA7\xC3\xA3o anterior)." : " no desenho."));
    return;
  }
  if (id == "selcamada") {
    // Seleciona todos os objetos (visíveis e destravados) de uma camada, pelo nome; a seleção fica para o próximo comando.
    std::string nome;
    for (const auto& a : argsOriginais_) nome += (nome.empty() ? "" : " ") + a;
    if (nome.empty()) { escrever("Use SELCAMADA nome (ex.: SELCAMADA LOTES)."); return; }
    std::string achada;
    for (const auto& [n, c] : doc_.camadas())
      if (texto::maiusculaSemAcento(n) == texto::maiusculaSemAcento(nome)) achada = n;
    if (achada.empty()) { escrever("N\xC3\xA3o existe a camada " + nome + ". Use LA para ver a lista."); return; }
    selecao_.clear();
    for (const auto& e : doc_.entidades())
      if (e.camada == achada && editavel(e)) selecao_.push_back(e.id);
    escrever(std::to_string(selecao_.size()) + (selecao_.size() == 1 ? " objeto selecionado" : " objetos selecionados") + " na camada " + achada + ".");
    return;
  }
  if (id == "limparcamadas") {
    // Como o PURGE do AutoCAD para camadas: apaga as camadas sem nenhum objeto (menos a 0 e a atual).
    std::vector<std::string> vazias;
    for (const auto& [nome, c] : doc_.camadas())
      if (nome != "0" && nome != camadaAtual) vazias.push_back(nome);
    std::vector<std::string> removidas;
    for (const auto& nome : vazias)
      if (doc_.removerCamada(nome)) removidas.push_back(nome);
    std::erase_if(camadasIsoladas_, [&](const std::string& n) { return !doc_.camada(n); });
    if (removidas.empty()) { escrever("Nenhuma camada vazia para limpar."); return; }
    std::string lista;
    for (const auto& n : removidas) lista += (lista.empty() ? "" : ", ") + n;
    escrever(std::to_string(removidas.size()) + (removidas.size() == 1 ? " camada vazia apagada: " : " camadas vazias apagadas: ") + lista + ".");
    return;
  }
  if (id == "ligarcamadas" || id == "destravarcamadas") {
    // LAYON / destravar tudo: liga (ou destrava) todas as camadas de uma vez.
    const bool ligar = id == "ligarcamadas";
    std::vector<doc::Camada> mudar;
    for (const auto& [nome, c] : doc_.camadas())
      if (ligar ? !c.visivel : c.travada) mudar.push_back(c);
    for (auto c : mudar) {
      if (ligar) c.visivel = true;
      else c.travada = false;
      doc_.definirCamada(c);
    }
    if (ligar) camadasIsoladas_.clear();
    const size_t n = mudar.size();
    escrever(n == 0 ? std::string(ligar ? "Todas as camadas j\xC3\xA1 estavam ligadas." : "Nenhuma camada estava travada.")
                    : std::to_string(n) + (n == 1 ? " camada " : " camadas ") + (ligar ? (n == 1 ? "ligada." : "ligadas.") : (n == 1 ? "destravada." : "destravadas.")));
    return;
  }
  if (id == "desisolar") {
    size_t n = 0;
    for (const auto& nome : camadasIsoladas_)
      if (const auto* c = doc_.camada(nome); c && !c->visivel) {
        doc::Camada x = *c;
        x.visivel = true;
        doc_.definirCamada(x);
        ++n;
      }
    camadasIsoladas_.clear();
    escrever(n == 0 ? "Nada a religar (o ISOLAR n\xC3\xA3o desligou camadas)." : std::to_string(n) + (n == 1 ? " camada religada." : " camadas religadas."));
    return;
  }
  if (id == "desfazer") {
    const auto nome = doc_.desfazer();
    escrever(nome.empty() ? "Nada para desfazer." : "Desfeito: " + nome);
    return;
  }
  if (id == "refazer") {
    const auto nome = doc_.refazer();
    escrever(nome.empty() ? "Nada para refazer." : "Refeito: " + nome);
    return;
  }
  if (id == "abrir") { pedir(Pedido::Abrir); return; }
  if (id == "salvar") { pedir(Pedido::Salvar); return; }
  if (id == "salvarcomo") { pedir(Pedido::SalvarComo); return; }
  if (id == "exportar") { pedir(Pedido::Exportar); return; }
  if (id == "imagem") { pedir(Pedido::InserirImagem); return; }
  if (id == "importar") { pedir(Pedido::Importar); return; }
  if (id == "exportargis") { pedir(Pedido::ExportarGis); return; }
  if (id == "vista3d") { pedir(Pedido::Vista3D); return; }
  if (id == "pavimento") {
    long long n = 0;
    if (args.empty()) {
      escrever("Pavimento atual: " + std::to_string(pavimento_) + " (1 = t\xC3\xA9rreo). Use PAVIMENTO n para trocar.");
    } else if (args.size() == 1 && texto::lerInt(args[0], n) && n >= 1 && n <= 200) {
      pavimento_ = int(n);
      escrever("Pavimento " + std::to_string(pavimento_) + ": PAREDE, LAJE e TELHADO agora trabalham neste andar.");
    } else {
      escrever("Use PAVIMENTO n (1 = t\xC3\xA9rreo, 2 = primeiro andar...).");
    }
    return;
  }
  if (id == "exportarobj") { pedir(Pedido::ExportarObj); return; }
  if (id == "aprender") {
    licaoPedida = 0;
    if (!args.empty()) {
      long long n = 0;
      if (texto::lerInt(args[0], n) && n > 0) licaoPedida = int(n);
    }
    pedir(Pedido::Aprender);
    return;
  }
  if (id == "fuso") {
    std::string a;
    for (const auto& x : args) a += x;
    if (a.empty()) {
      if (fuso) escrever("Fuso UTM do desenho: " + std::to_string(*fuso) + (hemisferio == geodesia::Hemisferio::Sul ? "S" : "N") + " (SIRGAS 2000).");
      else escrever("O desenho ainda não tem fuso UTM. Defina com FUSO e o número, por exemplo FUSO 23S.");
      return;
    }
    char h = 'S';
    if (!a.empty() && (a.back() == 'S' || a.back() == 'N')) { h = a.back(); a.pop_back(); }
    long long n = 0;
    if (!texto::lerInt(a, n) || n < 1 || n > 60) { escrever("Fuso inválido: use de 1 a 60, com S ou N (ex.: FUSO 23S)."); return; }
    fuso = int(n);
    hemisferio = h == 'N' ? geodesia::Hemisferio::Norte : geodesia::Hemisferio::Sul;
    const auto epsg = geodesia::epsgSirgas(*fuso, hemisferio);
    escrever("Fuso UTM " + std::to_string(*fuso) + h + " (meridiano central " + nf(geodesia::meridianoCentral(*fuso), 0) + "°" +
             (epsg ? ", EPSG " + std::to_string(*epsg) : "") + ").");
    return;
  }
  if (id == "cotaescala" || id == "cotacasas") {
    const bool escala = id == "cotaescala";
    if (args.empty()) {
      escrever(escala ? "Escala das cotas: 1:" + nf(estiloCota.escala, 0) + " (texto de " + nf(estiloCota.alturaTexto, 1) + " mm no papel = " +
                            nf(estiloCota.alturaTexto * estiloCota.mm(), 3) + " no desenho). Use DIMSCALE N."
                      : "Casas decimais das cotas: " + std::to_string(estiloCota.casas) + ". Use DIMDEC n (0 a 6).");
      return;
    }
    const double v = numeroDigitado(args[0]);
    if (escala) {
      if (!(v > 0) || !std::isfinite(v)) { escrever("A escala é o N de 1:N, maior que zero (ex.: DIMSCALE 500)."); return; }
      estiloCota.escala = v;
      escrever("Cotas na escala 1:" + nf(v, 0) + ": texto de " + nf(estiloCota.alturaTexto * estiloCota.mm(), 3) + " no desenho.");
    } else {
      if (!(v >= 0 && v <= 6) || v != std::floor(v)) { escrever("Casas decimais de 0 a 6."); return; }
      estiloCota.casas = int(v);
      escrever("Cotas com " + std::to_string(estiloCota.casas) + " casas decimais.");
    }
    return;
  }
  if (id == "camada") { comandoCamada(args, argsOriginais_.size() == args.size() ? argsOriginais_ : args); return; }
  if (id == "cor") { comandoCor(args); return; }
  if (id == "aderir") {
    struct Modo { const char* nomes[3]; bool doc::ModosAderencia::*campo; const char* rotulo; };
    static const Modo lista[] = {
        {{"EXT", "EXTREMO", "END"}, &doc::ModosAderencia::extremo, "extremo"},
        {{"MEI", "MEIO", "MID"}, &doc::ModosAderencia::meio, "meio"},
        {{"CEN", "CENTRO", "CENTER"}, &doc::ModosAderencia::centro, "centro"},
        {{"QUA", "QUADRANTE", "QUAD"}, &doc::ModosAderencia::quadrante, "quadrante"},
        {{"INT", "INTERSECAO", "INTERSECTION"}, &doc::ModosAderencia::intersecao, "interseção"},
        {{"PER", "PERPENDICULAR", "PERP"}, &doc::ModosAderencia::perpendicular, "perpendicular"},
        {{"TAN", "TANGENTE", "TANGENT"}, &doc::ModosAderencia::tangente, "tangente"},
        {{"PRO", "PROXIMO", "NEA"}, &doc::ModosAderencia::proximo, "mais próximo"},
    };
    auto resumo = [&] {
      std::string s;
      for (const auto& m : lista)
        if (modos.*(m.campo)) s += std::string(s.empty() ? "" : ", ") + m.rotulo;
      return s.empty() ? std::string("nenhum") : s;
    };
    if (args.empty()) {
      aderencia = !aderencia;
      escrever(std::string("Aderência ") + (aderencia ? "ligada (" + resumo() + ")." : "desligada."));
      return;
    }
    for (const auto& a : args) {
      const std::string A = texto::maiusculaSemAcento(a);
      if (A == "?") continue;
      bool achou = false;
      for (const auto& m : lista)
        for (const char* n : m.nomes)
          if (!achou && A == n) {
            modos.*(m.campo) = !(modos.*(m.campo));
            achou = true;
          }
      if (!achou) { escrever("Modo de aderência desconhecido: " + a + ". Use EXT, MEI, CEN, QUA, INT, PER, TAN ou PRO."); return; }
    }
    aderencia = true;
    escrever("Aderência ligada: " + resumo() + ".");
    return;
  }
  if (id == "orto") { orto = !orto; escrever(std::string("Modo ortogonal ") + (orto ? "ligado." : "desligado.")); return; }
  if (id == "ajuda") {
    escrever("Comandos:");
    for (const auto& c : comandos()) {
      std::string ap;
      for (const auto& a : c.apelidos) ap += (ap.empty() ? "" : ", ") + a;
      escrever("  " + ap + " — " + c.descricao);
    }
    escrever("Pontos: clique na planta, ou digite x y, @Δx Δy, ou @distância<azimute (ex.: @241,67<94°16'17\" ou @50<N 30° E).");
    return;
  }
  canto_.reset();
  if (id == "hachura" && !ajustarHachura(args)) return;
  if (id == "grade") {
    gradeIntervalo = 0;
    gradeLinhas = false;
    bool ok = args.size() <= 2;
    for (const auto& a : args) {
      std::string m;
      for (char c : a) m += char(std::toupper(static_cast<unsigned char>(c)));
      if (m == "L") gradeLinhas = true;
      else if (m == "C") gradeLinhas = false;
      else if (const double d = numeroDigitado(a); d > 0) gradeIntervalo = d;
      else ok = false;
    }
    if (!ok) { escrever("Use GRADE [intervalo] [C = cruzetas | L = linhas]. Ex.: GRADE 50 L (sem intervalo, escolhe um redondo)."); return; }
  }
  if (id == "azdist") {
    azdistAltura = 0;
    azdistRumo = false;
    bool ok = args.size() <= 2;
    for (const auto& a : args) {
      const std::string m = texto::maiusculaSemAcento(a);
      if (m == "R" || m == "RUMO") azdistRumo = true;
      else if (m == "A" || m == "AZIMUTE") azdistRumo = false;
      else if (const double d = numeroDigitado(a); d > 0) azdistAltura = d;
      else ok = false;
    }
    if (!ok) { escrever("Use AZDIST [altura do texto] [R = rumo | A = azimute]. Ex.: AZDIST 1,5 R"); return; }
  }
  if (id == "dividir") {
    long long n = 0;
    if (args.size() != 1 || !texto::lerInt(args[0], n) || n < 2 || n > 100000) {
      escrever("Use DIVIDIR partes (de 2 a 100.000). Ex.: DIVIDIR 5");
      return;
    }
    dividirPartes = int(n);
  }
  if (id == "buffer") {
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : std::numeric_limits<double>::quiet_NaN();
    if (!(d > 0)) { escrever("Use BUFFER distância. Ex.: BUFFER 30 (polígono da APP de um rio com até 10 m de largura)."); return; }
    faixaDistancia = d;
  }
  if (id == "faixa") {
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : std::numeric_limits<double>::quiet_NaN();
    if (!(d > 0)) { escrever("Use FAIXA distância (para cada lado). Ex.: FAIXA 30 (APP de rio com até 10 m de largura)."); return; }
    faixaDistancia = d;
  }
  if (id == "dividirarea") {
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : std::numeric_limits<double>::quiet_NaN();
    if (!(d > 0)) { escrever("Use DIVIDIRAREA \xC3\xA1rea em m\xC2\xB2. Ex.: DIVIDIRAREA 5000 (separa 0,5 ha do lote)."); return; }
    dividirAreaAlvo = d;
  }
  if (id == "numerar") {
    // O texto digitado depois do comando é o modelo: os algarismos do fim dão o número inicial e o
    // resto é o prefixo, como foi digitado. Ex.: "Lote 7" dá "Lote 7", "Lote 8"...; "L-1" dá "L-1", "L-2"...
    const auto& orig = argsOriginais_.size() == args.size() ? argsOriginais_ : args;
    std::string modelo;
    for (size_t i = 0; i < orig.size(); ++i) modelo += (i ? " " : "") + orig[i];
    size_t fim = modelo.size();
    while (fim > 0 && modelo[fim - 1] >= '0' && modelo[fim - 1] <= '9') --fim;
    numerarProximo_ = 1;
    if (fim < modelo.size() && modelo.size() - fim <= 9) numerarProximo_ = std::stoll(modelo.substr(fim));
    numerarPrefixo_ = modelo.substr(0, fim);
  }
  if (id == "copiarcamada") {
    const auto& orig = argsOriginais_.size() == args.size() ? argsOriginais_ : args;
    std::string nome;
    for (const auto& a : orig) nome += (nome.empty() ? "" : " ") + a;
    if (nome.empty()) { escrever("Use COPIARCAMADA nome (a camada que recebe as c\xC3\xB3pias). Ex.: COPIARCAMADA APP"); return; }
    for (const auto& [n, c0] : doc_.camadas())
      if (texto::maiusculaSemAcento(n) == texto::maiusculaSemAcento(nome)) nome = n;
    copiarCamadaDestino_ = nome;
  }
  if (id == "elevacao") {
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : std::numeric_limits<double>::quiet_NaN();
    if (!std::isfinite(d)) { escrever("Use ELEVACAO cota (o Z dos objetos selecionados). Ex.: ELEVACAO 845,5"); return; }
    elevacaoNova = d;
  }
  if (id == "alinhartextos") {
    const std::string o = args.empty() ? std::string("V") : texto::maiusculaSemAcento(args[0]);
    if (o == "V" || o == "VERTICAL" || o == "COLUNA") alinharTextosEmColuna_ = true;
    else if (o == "H" || o == "HORIZONTAL" || o == "LINHA") alinharTextosEmColuna_ = false;
    else { escrever("Use ALINHARTEXTOS V (em coluna, mesmo x) ou ALINHARTEXTOS H (em linha, mesmo y)."); return; }
  }
  if (id == "incrementar") {
    long long n = 1;
    if (!args.empty() && !(args.size() == 1 && texto::lerInt(args[0], n))) {
      escrever("Use INCREMENTAR n (soma n ao n\xC3\xBAmero de cada texto selecionado; sem n soma 1; -1 diminui).");
      return;
    }
    incrementarPor_ = n;
  }
  if (id == "rotacaotexto") {
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : std::numeric_limits<double>::quiet_NaN();
    if (!std::isfinite(d)) { escrever("Use ROTACAOTEXTO \xC3\xA2ngulo (graus, anti-hor\xC3\xA1rio a partir do eixo x; 0 deixa na horizontal). Ex.: ROTACAOTEXTO 0"); return; }
    rotacaoTextoNova_ = d;
  }
  if (id == "alturatexto") {
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : std::numeric_limits<double>::quiet_NaN();
    if (!(d > 0)) { escrever("Use ALTURATEXTO altura (a nova altura dos textos selecionados). Ex.: ALTURATEXTO 2,5"); return; }
    alturaTextoNova = d;
  }
  if (id == "simplificar") {
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : std::numeric_limits<double>::quiet_NaN();
    if (!(d > 0)) { escrever("Use SIMPLIFICAR tolerância (quanto a linha pode se afastar). Ex.: SIMPLIFICAR 0,5"); return; }
    simplificarTolerancia = d;
  }
  if (id == "estacas") {
    estacasIntervalo = 20;
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : (args.empty() ? 20 : std::numeric_limits<double>::quiet_NaN());
    if (!(d > 0)) { escrever("Use ESTACAS [intervalo]. Ex.: ESTACAS 20 (sem número, 20 m)."); return; }
    estacasIntervalo = d;
  }
  if (id == "comodo") {
    std::string nome;
    for (const auto& a : argsOriginais_) nome += (nome.empty() ? "" : " ") + a;
    comodoNome_ = nome.empty() ? "C\xC3\x94MODO" : texto::maiuscula(nome);
    atual_ = id;
    etapa_ = Etapa::Objeto;
    return;
  }
  if (id == "porta" || id == "janela") {
    const double padrao = id == "porta" ? 0.80 : 1.20;
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : (args.empty() ? padrao : std::numeric_limits<double>::quiet_NaN());
    if (!(d > 0)) {
      escrever(id == "porta" ? "Use PORTA [largura]. Ex.: PORTA 0,80 e clique no eixo da parede." : "Use JANELA [largura]. Ex.: JANELA 1,20 e clique no eixo da parede.");
      return;
    }
    aberturaLargura_ = d;
    atual_ = id;
    etapa_ = Etapa::Objeto;
    return;
  }
  if (id == "parede") {
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : (args.empty() ? 0.15 : std::numeric_limits<double>::quiet_NaN());
    if (!(d > 0)) { escrever("Use PAREDE [espessura]. Ex.: PAREDE 0,15 (sem n\xC3\xBAmero, 0,15) e selecione os eixos."); return; }
    paredeEspessura_ = d;
  }
  if (id == "laje" || id == "telhado") {
    const bool laje = id == "laje";
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : (args.empty() ? (laje ? 0.10 : 30.0) : std::numeric_limits<double>::quiet_NaN());
    if (!(d > 0)) {
      escrever(laje ? "Use LAJE [espessura]. Ex.: LAJE 0,12 (sem n\xC3\xBAmero, 0,10) e selecione os contornos fechados."
                    : "Use TELHADO [inclina\xC3\xA7\xC3\xA3o em %]. Ex.: TELHADO 35 (sem n\xC3\xBAmero, 30 %) e selecione os contornos fechados.");
      return;
    }
    coberturaValor_ = laje ? d : d / 100;
  }
  if (id == "matrizcaminho") {
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : std::numeric_limits<double>::quiet_NaN();
    if (!(d > 0)) { escrever("Use MATRIZCAMINHO dist\xC3\xA2ncia (uma c\xC3\xB3pia a cada tanto ao longo do caminho). Ex.: MATRIZCAMINHO 10 (postes a cada 10 m)."); return; }
    caminhoDistancia_ = d;
  }
  if (id == "medir") {
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : std::numeric_limits<double>::quiet_NaN();
    if (!(d > 0)) { escrever("Use MEDIR distância. Ex.: MEDIR 20 (um ponto a cada 20 m, como estacas)."); return; }
    medirDistancia = d;
  }
  if (id == "tabelapontos" || id == "quadroareas") {
    tabelaAltura = 0;
    if (args.size() > 1 || (args.size() == 1 && !(numeroDigitado(args[0]) > 0))) {
      escrever(id == "tabelapontos" ? "Use TABELAPONTOS [altura do texto]. Ex.: TABELAPONTOS 1,5"
                                    : "Use QUADROAREAS [altura do texto]. Ex.: QUADROAREAS 2");
      return;
    }
    if (args.size() == 1) tabelaAltura = numeroDigitado(args[0]);
  }
  if (id == "rotulos") {
    rotulosAltura = 0;
    if (args.size() > 1 || (args.size() == 1 && !(numeroDigitado(args[0]) > 0))) {
      escrever("Use ROTULOS [altura do texto]. Ex.: ROTULOS 0,5 (sem altura, escolhe pelo tamanho do levantamento).");
      return;
    }
    if (args.size() == 1) rotulosAltura = numeroDigitado(args[0]);
  }
  if ((id == "tin" || id == "curvas" || id == "volume" || id == "perfil" || id == "secoes" || id == "declividade") && !ajustarSuperficie(id, args)) return;
  if (ehEdicao(id)) {
    atual_ = id;
    filtrarSelecao();
    if (selecao_.empty()) etapa_ = Etapa::Selecionar;
    else comecarEdicao();
    return;
  }
  atual_ = id;
  if (ehCanto(id)) {
    etapa_ = Etapa::Objeto;
    objCanto_.reset();
    std::vector<double> v;
    for (const auto& a : args) {
      const double d = numeroDigitado(a);
      if (std::isfinite(d) && d >= 0) v.push_back(d);
    }
    if (id == "concordar" && !v.empty()) raioConcordar_ = v[0];
    if (id == "chanfrar" && !v.empty()) { chanfro1_ = v[0]; chanfro2_ = v.size() > 1 ? v[1] : v[0]; }
    return;
  }
  if (id == "deslocar") {
    etapa_ = Etapa::Distancia;
    if (!args.empty()) {
      const std::string a = texto::maiusculaSemAcento(args[0]);
      const double d = numeroDigitado(args[0]);
      if (a == "P" || a == "PASSANTE" || a == "T" || a == "THROUGH") { deslocarPassante_ = true; etapa_ = Etapa::Objeto; }
      else if (d > 0) { distDeslocar_ = d; deslocarPassante_ = false; etapa_ = Etapa::Objeto; }
    }
    return;
  }
  if (id == "ponto" && !args.empty()) {
    const double z = args.size() == 1 ? numeroDigitado(args[0]) : std::numeric_limits<double>::quiet_NaN();
    if (!std::isfinite(z)) { escrever("Use PONTO [cota]. Ex.: PONTO 102,35"); encerrar(); return; }
    pontoCota = z;
  }
  if ((id == "norte" || id == "escalagrafica") && !args.empty()) {
    std::string m = texto::maiusculaSemAcento(args[0]);
    if (m.rfind("1:", 0) == 0) m = m.substr(2);
    const double n = numeroDigitado(m);
    if (args.size() > 1 || !(n > 0 && n <= 1e7)) {
      escrever(id == "norte" ? "Use NORTE [escala]. Ex.: NORTE 1:1000" : "Use ESCALAGRAFICA [escala]. Ex.: ESCALAGRAFICA 1:1000");
      encerrar();
      return;
    }
    folhaEscala = n;  // a mesma escala da folha (CARIMBO)
  }
  if (id == "carimbo") {
    bool ok = args.size() <= 2;
    for (const auto& a : args) {
      std::string m = texto::maiusculaSemAcento(a);
      if (m == "A0" || m == "A1" || m == "A2" || m == "A3" || m == "A4") { folhaFormato = m; continue; }
      if (m.rfind("1:", 0) == 0) m = m.substr(2);
      const double n = numeroDigitado(m);
      if (n > 0 && n <= 1e7) folhaEscala = n;
      else ok = false;
    }
    if (!ok) { escrever("Use CARIMBO [A0 a A4] [escala, ex.: 1000 ou 1:1000]. Ex.: CARIMBO A1 1:2000"); encerrar(); return; }
  }
  if (id == "alongar" && !args.empty()) {
    const double d = args.size() == 1 ? numeroDigitado(args[0]) : NAN;
    if (!std::isfinite(d) || d == 0) {
      escrever("Use ALONGAR [distância diferente de zero; negativa encurta]. Ex.: ALONGAR 5");
      encerrar();
      return;
    }
    alongarDelta = d;
  }
  if (id == "poligono" && !args.empty()) {
    long long n = 0;
    if (args.size() > 1 || !texto::lerInt(args[0], n) || n < 3 || n > 1024) {
      escrever("Use POLIGONO [lados, de 3 a 1024]. Ex.: POLIGONO 8");
      encerrar();
      return;
    }
    poligonoLados = int(n);
  }
  if (id == "texto") {
    for (size_t i = 0; i < args.size(); ++i) {
      double v = numeroDigitado(args[i]);
      if (!std::isfinite(v) && i == 1) v = interpretarAngulo(args[i]);
      if (!std::isfinite(v) || (i == 0 && !(v > 0)) || i > 1) {
        escrever("Use TEXTO [altura] [rotação em graus]. Ex.: TEXTO 2,5 0");
        encerrar();
        return;
      }
      if (i == 0) textoAltura = v;
      else textoRotacao = v;
    }
  }
  etapa_ = Etapa::Pontos;
}

void Sessao::aceitarPonto(geo::Vec2 p) {
  if (orto && !pts_.empty() && atual_ != "circulo") p = ortogonal(pts_.back(), p);
  if (atual_ == "porta" || atual_ == "janela") {
    abrirVao(p);
    return;
  }
  if (atual_ == "comodo") {
    rotularComodo(p);
    return;
  }
  if (ehCanto(atual_)) {
    pontoCanto(p);
    return;
  }
  if (atual_ == "cotalinear" || atual_ == "cotaalinhada") {
    if (pts_.size() == 1 && geo::quase(pts_[0], p)) { escrever("A segunda origem coincide com a primeira."); return; }
    if (pts_.size() < 2) { pts_.push_back(p); return; }
    const auto partes = previaCota(p);
    if (partes.empty()) { escrever("Nessa direção a medida é zero: escolha outra posição."); return; }
    doc_.iniciar("Cota");
    for (const auto& g : partes) {
      doc::Entidade e = novaEntidade();
      e.g = g;
      ultimaCriada_ = doc_.adicionar(std::move(e));
    }
    doc_.confirmar();
    const auto* t = std::get_if<doc::Texto>(&partes.back());
    if (t) escrever("Cota: " + t->conteudo);
    encerrar();
    return;
  }
  if (atual_ == "estirar") {
    if (pts_.size() == 1 && (std::abs(p.x - pts_[0].x) < 1e-12 || std::abs(p.y - pts_[0].y) < 1e-12)) {
      escrever("A janela ficaria sem largura ou sem altura.");
      return;
    }
    if (pts_.size() < 3) { pts_.push_back(p); return; }
    estirar(p);
    encerrar();
    return;
  }
  if (atual_ == "esticar") {
    const doc::Entidade* e = alca_ ? doc_.procurar(alca_->first) : nullptr;
    const auto g = e ? doc::moverAlca(e->g, alca_->second, p) : std::nullopt;
    if (!g) { escrever("Assim o objeto ficaria degenerado; escolha outro ponto."); return; }
    doc_.iniciar("Esticar");
    doc_.substituir(alca_->first, *g);
    doc_.confirmar();
    encerrar();  // a seleção continua, para editar outra alça
    return;
  }
  if (atual_ == "matrizcaminho") {
    // Cópias da seleção ao longo do caminho, a cada tanto: cada cópia é levada do início do caminho ao ponto
    // àquela distância (sem girar). O original fica onde está; o próprio caminho não é copiado.
    const auto idCaminho = objetoEm(p);
    const auto* c = idCaminho ? doc_.procurar(*idCaminho) : nullptr;
    const double total = c ? doc::comprimento(c->g) : 0;
    if (!(total > 0)) { escrever("A\xC3\xAD n\xC3\xA3o h\xC3\xA1 caminho: clique numa linha, polilinha, arco ou c\xC3\xADrculo."); return; }
    const doc::Geometria caminho = c->g;
    const auto inicio = doc::pontoNaDistancia(caminho, 0);
    const double n = std::floor(total / caminhoDistancia_ + 1e-9);
    if (!inicio || n > 10000) { escrever("Seriam mais de 10.000 c\xC3\xB3pias: use uma dist\xC3\xA2ncia maior."); return; }
    const bool fechado = std::holds_alternative<doc::Circulo>(caminho) ||
                         (std::holds_alternative<doc::Polilinha>(caminho) && std::get<doc::Polilinha>(caminho).fechada);
    std::vector<doc::Entidade> modelos;
    for (doc::Id id : selecao_)
      if (const auto* e = doc_.procurar(id); e && id != *idCaminho) modelos.push_back(*e);
    size_t copias = 0;
    doc_.iniciar("Matriz no caminho");
    for (int k = 1; k <= int(n); ++k) {
      const double d = std::min(caminhoDistancia_ * k, total);
      if (fechado && d > total - 1e-9) break;  // no fechado o fim é o próprio início
      const auto q = doc::pontoNaDistancia(caminho, d);
      if (!q) continue;
      const auto t = doc::Afim::translacao(*q - *inicio);
      for (const auto& m : modelos) {
        doc::Entidade e = m;
        e.g = doc::transformar(m.g, t);
        ultimaCriada_ = doc_.adicionar(std::move(e));
      }
      ++copias;
    }
    doc_.confirmar();
    escrever(std::to_string(copias) + (copias == 1 ? " c\xC3\xB3pia" : " c\xC3\xB3pias") + " ao longo do caminho (a cada " + nf(caminhoDistancia_, 3) + ").");
    encerrar();
    return;
  }
  if (atual_ == "alinhartextos") {
    // Os textos selecionados passam a ter o mesmo x (coluna) ou o mesmo y (linha) do ponto clicado.
    size_t n = 0;
    doc_.iniciar("Alinhar textos");
    for (doc::Id id : selecao_) {
      const auto* e = doc_.procurar(id);
      const auto* t = e ? std::get_if<doc::Texto>(&e->g) : nullptr;
      if (!t) continue;
      doc::Texto novo = *t;
      (alinharTextosEmColuna_ ? novo.p.x : novo.p.y) = alinharTextosEmColuna_ ? p.x : p.y;
      if (novo.p.x == t->p.x && novo.p.y == t->p.y) continue;
      doc_.substituir(id, novo);
      ++n;
    }
    doc_.confirmar();
    escrever(std::to_string(n) + (n == 1 ? " texto alinhado." : " textos alinhados."));
    encerrar();
    return;
  }
  if (atual_ == "somartextos") {
    doc::Entidade e = novaEntidade();
    e.g = doc::Texto{p, textoAltura, textoRotacao, texto::numeroBR(somaTextos_, 2)};
    doc_.iniciar("Somar textos");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    encerrar();
    return;
  }
  if (ehEdicao(atual_) || atual_ == "deslocar") {
    pontoEdicao(p);
    return;
  }
  if (atual_ == "linha") {
    if (!pts_.empty()) {
      if (geo::quase(pts_.back(), p)) { escrever("O ponto coincide com o anterior."); return; }
      doc::Entidade e = novaEntidade();
      e.g = doc::Linha{pts_.back(), p};
      doc_.iniciar("Linha");
      ultimaCriada_ = doc_.adicionar(e);
      doc_.confirmar();
    }
    pts_.push_back(p);
    return;
  }
  if (atual_ == "polilinha" || atual_ == "area") {
    if (!pts_.empty() && geo::quase(pts_.back(), p)) { escrever("O ponto coincide com o anterior."); return; }
    if (atual_ == "polilinha" && !pts_.empty()) {
      double b = 0;
      if (plArco_) {
        const auto ba = bulgeArcoAte(p);
        if (!ba) { escrever("O fim est\xC3\xA1 bem atr\xC3\xA1s da tangente: o arco n\xC3\xA3o fecha. Escolha outro ponto."); return; }
        b = *ba;
      }
      plBulge_.resize(pts_.size(), 0.0);
      plBulge_.push_back(0.0);
      plBulge_[pts_.size() - 1] = b;  // trecho do último ponto até p
    }
    pts_.push_back(p);
    return;
  }
  if (atual_ == "chamada") {
    if (pts_.size() == 1 && geo::quase(pts_[0], p)) { escrever("O ponto coincide com a ponta da seta."); return; }
    if (pts_.size() < 2) pts_.push_back(p);
    else pts_[1] = p;  // clique antes de digitar muda o lugar do texto
    return;
  }
  if (atual_ == "texto") {
    if (pts_.empty()) pts_.push_back(p);
    else pts_[0] = p;  // clique durante a digitação muda o ponto da próxima linha
    return;
  }
  if (atual_ == "arco" && arcoCentro_) {
    if (!pts_.empty() && geo::quase(pts_.back(), p)) { escrever("O ponto coincide com o anterior."); return; }
    if (pts_.size() < 2) { pts_.push_back(p); return; }
    const geo::Vec2 c = pts_[0], ini = pts_[1];
    if (geo::quase(c, p)) { escrever("O fim coincide com o centro: clique na dire\xC3\xA7\xC3\xA3o do fim."); return; }
    const double r = geo::distancia(c, ini);
    const double a0 = geo::graus(std::atan2(ini.y - c.y, ini.x - c.x)), a1 = geo::graus(std::atan2(p.y - c.y, p.x - c.x));
    double abertura = std::fmod(a1 - a0, 360.0);
    if (abertura < 0) abertura += 360;
    if (abertura < 1e-9) { escrever("O fim est\xC3\xA1 na mesma dire\xC3\xA7\xC3\xA3o do in\xC3\xAD""cio: escolha outro fim."); return; }
    doc::Entidade e = novaEntidade();
    e.g = doc::Arco{c, r, a0, a1};
    doc_.iniciar("Arco");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    escrever("Arco de raio " + nf(r, 3) + ", \xC3\xA2ngulo " + nf(abertura, 4) + "\xC2\xB0, comprimento " + nf(geo::rad(abertura) * r, 3) + ".");
    encerrar();
    return;
  }
  if (atual_ == "arco") {
    if (!pts_.empty() && geo::quase(pts_.back(), p)) { escrever("O ponto coincide com o anterior."); return; }
    if (pts_.size() < 2) { pts_.push_back(p); return; }
    const geo::Vec2 a = pts_[0], b = pts_[1];
    const auto c = geo::circuloPor3Pontos(a, b, p);
    if (!c || geo::quase(a, p)) { escrever("Os três pontos estão alinhados (ou o fim coincide com o início): escolha outro fim."); return; }
    double a0 = geo::graus(std::atan2(a.y - c->c.y, a.x - c->c.x)), a1 = geo::graus(std::atan2(p.y - c->c.y, p.x - c->c.x));
    if (geo::vetorial(b - a, p - a) < 0) std::swap(a0, a1);  // horário: o arco vai do fim ao início, anti-horário
    doc::Entidade e = novaEntidade();
    e.g = doc::Arco{c->c, c->r, a0, a1};
    doc_.iniciar("Arco");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    double abertura = std::fmod(a1 - a0, 360.0);
    if (abertura < 0) abertura += 360;
    escrever("Arco de raio " + nf(c->r, 3) + ", ângulo " + nf(abertura, 4) + "°, comprimento " + nf(geo::rad(abertura) * c->r, 3) + ".");
    encerrar();
    return;
  }
  if (atual_ == "elipse") {
    if (pts_.empty()) { pts_.push_back(p); return; }
    if (pts_.size() == 1) {
      if (!(geo::norma(p - pts_[0]) > 0)) { escrever("O fim do eixo coincide com o centro."); return; }
      pts_.push_back(p);
      return;
    }
    // O outro semieixo é a distância do centro ao ponto (como no AutoCAD).
    const geo::Vec2 c = pts_[0], u = pts_[1] - c;
    const double a = geo::norma(u), b = geo::norma(p - c);
    if (!(b > 0)) { escrever("O ponto coincide com o centro."); return; }
    const geo::Vec2 w = geo::perpendicular(u) * (b / a);
    // Fica como polilinha fechada de 128 lados, igual à ELLIPSE importada do DXF.
    const int n = 128;
    doc::Polilinha pl;
    for (int k = 0; k < n; ++k) {
      const double t = 2 * geo::PI * k / n;
      pl.v.push_back(c + u * std::cos(t) + w * std::sin(t));
    }
    pl.bulge.assign(pl.v.size(), 0.0);
    pl.fechada = true;
    doc::Entidade e = novaEntidade();
    e.g = std::move(pl);
    doc_.iniciar("Elipse");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    // Perímetro pela fórmula de Ramanujan (erro desprezível para desenho).
    const double h = (a - b) * (a - b) / ((a + b) * (a + b));
    const double perimetro = geo::PI * (a + b) * (1 + 3 * h / (10 + std::sqrt(4 - 3 * h)));
    escrever("Elipse de semieixos " + nf(a, 3) + " e " + nf(b, 3) + ", área " + nf(geo::PI * a * b, 3) + ", perímetro " +
             nf(perimetro, 3) + ".");
    encerrar();
    return;
  }
  if (atual_ == "poligono") {
    if (pts_.empty()) { pts_.push_back(p); return; }
    if (geo::quase(pts_[0], p)) { escrever(poligonoModo_ == 2 ? "As pontas do lado coincidem." : "O ponto coincide com o centro."); return; }
    const double meioAngulo = geo::PI / poligonoLados;
    geo::Vec2 c = pts_[0], v = p - c;
    if (poligonoModo_ == 1) {
      // Circunscrito: o clique é o meio de um lado; o vértice fica meio ângulo adiante, a apótema ÷ cos.
      v = geo::girar(v, meioAngulo) / std::cos(meioAngulo);
    } else if (poligonoModo_ == 2) {
      // Pelo lado: o centro fica à esquerda do lado, à distância da apótema.
      const geo::Vec2 lado = p - pts_[0];
      const double apotema = geo::norma(lado) / (2 * std::tan(meioAngulo));
      c = (pts_[0] + p) * 0.5 + geo::perpendicular(geo::unitario(lado)) * apotema;
      v = pts_[0] - c;
    }
    const double r = geo::norma(v);
    doc::Polilinha pl;
    for (int k = 0; k < poligonoLados; ++k) {
      const double t = 2 * geo::PI * k / poligonoLados, co = std::cos(t), si = std::sin(t);
      pl.v.push_back(c + geo::Vec2{v.x * co - v.y * si, v.x * si + v.y * co});
    }
    pl.bulge.assign(pl.v.size(), 0.0);
    pl.fechada = true;
    doc::Entidade e = novaEntidade();
    e.g = std::move(pl);
    doc_.iniciar("Polígono");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    const double lado = 2 * r * std::sin(geo::PI / poligonoLados);
    escrever("Polígono de " + std::to_string(poligonoLados) + " lados de " + nf(lado, 3) + ", raio " + nf(r, 3) + ", área " +
             nf(poligonoLados * r * r * std::sin(2 * geo::PI / poligonoLados) / 2, 3) + ".");
    encerrar();
    return;
  }
  if (atual_ == "ponto") {
    criarPonto(p, pontoCota);
    return;
  }
  if (atual_ == "cotaangular") {
    if (!pts_.empty() && geo::quase(pts_[0], p)) { escrever("O ponto coincide com o vértice."); return; }
    if (pts_.size() < 3) { pts_.push_back(p); return; }
    const auto partes = doc::cotaAngular(pts_[0], pts_[1], pts_[2], p, estiloCota);
    if (partes.empty()) { escrever("Os dois lados estão na mesma direção: não há ângulo."); encerrar(); return; }
    doc_.iniciar("Cota");
    for (const auto& g : partes) {
      doc::Entidade e = novaEntidade();
      e.g = g;
      ultimaCriada_ = doc_.adicionar(std::move(e));
    }
    doc_.confirmar();
    if (const auto* t = std::get_if<doc::Texto>(&partes.back())) escrever("Cota: " + t->conteudo);
    encerrar();
    return;
  }
  if (atual_ == "numerar") {
    doc::Entidade e = novaEntidade();
    const std::string t = numerarPrefixo_ + std::to_string(numerarProximo_);
    e.g = doc::Texto{p, textoAltura, textoRotacao, t};
    doc_.iniciar("Numerar");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    ++numerarProximo_;
    return;
  }
  if (atual_ == "desligarcamada" || atual_ == "travarcamada") {
    // Como o LAYOFF e o LAYLCK do AutoCAD: desliga (ou trava) a camada do objeto clicado. Continua até o Enter.
    const auto id = objetoEm(p);
    const auto* e = id ? doc_.procurar(*id) : nullptr;
    if (!e) { escrever("A\xC3\xAD n\xC3\xA3o h\xC3\xA1 objeto: clique em cima de um (Enter conclui)."); return; }
    const std::string nome = e->camada;  // copia: a entidade pode sair da seleção
    const std::vector<std::string> a{atual_ == "travarcamada" ? "TRAVA" : "DESL", nome};
    comandoCamada(a, a);
    return;
  }
  if (atual_ == "camadaobj") {
    // Como o LAYMCUR do AutoCAD: a camada do objeto clicado passa a ser a atual.
    const auto id = objetoEm(p);
    const auto* e = id ? doc_.procurar(*id) : nullptr;
    if (!e) { escrever("A\xC3\xAD n\xC3\xA3o h\xC3\xA1 objeto: clique em cima de um."); return; }
    camadaAtual = e->camada;
    escrever("Camada atual: " + camadaAtual + ".");
    encerrar();
    return;
  }
  if (atual_ == "textolinha") {
    const auto id = objetoEm(p);
    const auto* e = id ? doc_.procurar(*id) : nullptr;
    if (!textoLinhaAngulo_) {
      // Direção da linha no ponto clicado: o segmento mais perto (polilinha) ou a tangente (arco, círculo).
      std::optional<geo::Vec2> d;
      if (const auto* l = e ? std::get_if<doc::Linha>(&e->g) : nullptr) d = l->b - l->a;
      else if (const auto* pl = e ? std::get_if<doc::Polilinha>(&e->g) : nullptr) {
        double menor = std::numeric_limits<double>::infinity();
        const size_t n = pl->v.size(), segs = pl->fechada ? n : n - 1;
        for (size_t i = 0; i < segs; ++i) {
          const geo::Segmento sg{pl->v[i], pl->v[(i + 1) % n]};
          if (const double dist = geo::distancia(p, sg); dist < menor) { menor = dist; d = sg.b - sg.a; }
        }
      } else if (const auto* a = e ? std::get_if<doc::Arco>(&e->g) : nullptr) d = geo::perpendicular(p - a->c);
      else if (const auto* c = e ? std::get_if<doc::Circulo>(&e->g) : nullptr) d = geo::perpendicular(p - c->c);
      if (!d || geo::norma(*d) < 1e-12) { escrever("A\xC3\xAD n\xC3\xA3o h\xC3\xA1 linha, polilinha nem arco: clique em cima de um."); return; }
      // Sempre legível: o ângulo fica entre -90° e 90°.
      double ang = geo::graus(std::atan2(d->y, d->x));
      if (ang > 90 + 1e-9) ang -= 180;
      if (ang <= -90 + 1e-9) ang += 180;
      textoLinhaAngulo_ = ang;
      return;
    }
    const auto* t = e ? std::get_if<doc::Texto>(&e->g) : nullptr;
    if (!t) { escrever("A\xC3\xAD n\xC3\xA3o h\xC3\xA1 texto: clique em cima de um (Enter conclui)."); return; }
    doc::Texto novo = *t;
    novo.rotacao = *textoLinhaAngulo_;
    doc_.iniciar("Girar texto");
    doc_.substituir(*id, novo);
    doc_.confirmar();
    escrever("Texto girado para " + nf(novo.rotacao, 2) + "\xC2\xB0.");
    return;
  }
  if (atual_ == "rampa") {
    const auto id = objetoEm(p);
    const auto* e = id ? doc_.procurar(*id) : nullptr;
    const auto* q = e ? std::get_if<doc::Ponto>(&e->g) : nullptr;
    if (!q) { escrever("A\xC3\xAD n\xC3\xA3o h\xC3\xA1 ponto com cota: clique num ponto (PO, ou importado de .csv)."); return; }
    if (!rampa_.empty() && geo::quase(rampa_[0].first, q->p)) { escrever("\xC3\x89 o mesmo ponto: clique em outro."); return; }
    rampa_.push_back({q->p, q->z});
    if (rampa_.size() < 2) return;
    const double h = geo::distancia(rampa_[0].first, rampa_[1].first);
    const double dz = rampa_[1].second - rampa_[0].second;
    const double i = dz / h;
    escrever("Dist\xC3\xA2ncia horizontal " + nf(h, 3) + "   Desn\xC3\xADvel " + nf(dz, 3) + "   Dist\xC3\xA2ncia inclinada " + nf(std::hypot(h, dz), 3));
    escrever("Inclina\xC3\xA7\xC3\xA3o " + nf(i * 100, 2) + "% (" + nf(geo::graus(std::atan(std::abs(i))), 2) + "\xC2\xB0" +
             (std::abs(i) > 1e-12 ? ", 1:" + nf(1 / std::abs(i), 1) : std::string()) + (dz > 0 ? ", subindo" : dz < 0 ? ", descendo" : ", plana") + ")");
    encerrar();
    return;
  }
  if (atual_ == "semelhantes") {
    const auto id = objetoEm(p);
    const auto* m = id ? doc_.procurar(*id) : nullptr;
    if (!m) { escrever("A\xC3\xAD n\xC3\xA3o h\xC3\xA1 objeto: clique em cima de um."); return; }
    const std::string camada = m->camada;
    const size_t tipo = m->g.index();
    std::vector<doc::Id> ids;
    for (const auto& e : doc_.entidades())
      if (e.g.index() == tipo && e.camada == camada && editavel(e)) ids.push_back(e.id);
    selecao_.clear();
    acrescentar(ids, "semelhan\xC3\xA7" "a");
    encerrar();  // a seleção fica, pronta para o próximo comando
    return;
  }
  if (atual_ == "marcacentro") {
    // Duas linhas em cruz pelo centro, passando 10% do raio além do círculo (como as linhas de centro do desenho técnico).
    const auto id = objetoEm(p);
    const auto* e = id ? doc_.procurar(*id) : nullptr;
    std::optional<std::pair<geo::Vec2, double>> k;
    if (const auto* c = e ? std::get_if<doc::Circulo>(&e->g) : nullptr) k = {{c->c, c->r}};
    else if (const auto* a = e ? std::get_if<doc::Arco>(&e->g) : nullptr) k = {{a->c, a->r}};
    if (!k) { escrever("A\xC3\xAD n\xC3\xA3o h\xC3\xA1 c\xC3\xADrculo nem arco: clique em cima de um."); return; }
    const auto [c, r] = *k;
    const double m = r * 1.1;
    doc_.iniciar("Marca de centro");
    for (const auto& g : {doc::Linha{c - geo::Vec2{m, 0}, c + geo::Vec2{m, 0}}, doc::Linha{c - geo::Vec2{0, m}, c + geo::Vec2{0, m}}}) {
      doc::Entidade n = novaEntidade();
      n.g = g;
      ultimaCriada_ = doc_.adicionar(std::move(n));
    }
    doc_.confirmar();
    escrever("Marca de centro em " + nf(c.x, 3) + " " + nf(c.y, 3) + ".");
    return;
  }
  if (atual_ == "cotaraio" || atual_ == "cotadiametro") {
    if (!cotaCirculo_) {
      const auto id = objetoEm(p);
      const auto* e = id ? doc_.procurar(*id) : nullptr;
      if (const auto* c = e ? std::get_if<doc::Circulo>(&e->g) : nullptr) cotaCirculo_ = {{c->c, c->r}};
      else if (const auto* a = e ? std::get_if<doc::Arco>(&e->g) : nullptr) cotaCirculo_ = {{a->c, a->r}};
      else escrever("Aí não há círculo nem arco: clique em cima de um.");
      return;
    }
    const auto partes = doc::cotaRaio(cotaCirculo_->first, cotaCirculo_->second, p, estiloCota, atual_ == "cotadiametro");
    doc_.iniciar("Cota");
    for (const auto& g : partes) {
      doc::Entidade e = novaEntidade();
      e.g = g;
      ultimaCriada_ = doc_.adicionar(std::move(e));
    }
    doc_.confirmar();
    if (const auto* t = partes.empty() ? nullptr : std::get_if<doc::Texto>(&partes.back())) escrever("Cota: " + t->conteudo);
    encerrar();
    return;
  }
  if (atual_ == "alongar") {
    if (alongarDelta == 0) { escrever("Digite primeiro quanto alongar."); return; }
    const auto id = objetoEm(p);
    const auto* e = id ? doc_.procurar(*id) : nullptr;
    if (!e) { escrever("Aí não há objeto: clique perto da ponta de uma linha, arco ou polilinha aberta."); return; }
    auto g = doc::alongar(e->g, p, alongarDelta);
    if (!g) {
      escrever("Não dá para alongar este objeto nesta ponta (círculo, polilinha fechada ou com a ponta curva, ou o trecho sumiria).");
      return;
    }
    doc_.iniciar(alongarDelta > 0 ? "Alongar" : "Encurtar");
    doc_.substituir(*id, std::move(*g));
    doc_.confirmar();
    escrever("Comprimento agora " + nf(doc::comprimento(doc_.procurar(*id)->g), 3) + ".");
    return;
  }
  if (atual_ == "editartexto") {
    const auto id = objetoEm(p);
    const auto* e = id ? doc_.procurar(*id) : nullptr;
    if (!e || !std::holds_alternative<doc::Texto>(e->g)) { escrever("Aí não há texto: clique em cima de um texto."); return; }
    textoEditado_ = *id;
    return;
  }
  if (atual_ == "norte") { desenharNorte(p); encerrar(); return; }
  if (atual_ == "escalagrafica") { desenharEscalaGrafica(p); encerrar(); return; }
  if (atual_ == "carimbo") {
    desenharFolha(p);
    encerrar();
    return;
  }
  if (atual_ == "nuvem") {
    if (pts_.empty()) { pts_.push_back(p); return; }
    const double x0 = std::min(pts_[0].x, p.x), x1 = std::max(pts_[0].x, p.x);
    const double y0 = std::min(pts_[0].y, p.y), y1 = std::max(pts_[0].y, p.y);
    const double w = x1 - x0, h = y1 - y0;
    if (w < 1e-12 || h < 1e-12) { escrever("A nuvem ficaria sem largura ou sem altura."); return; }
    const double c = nuvemArco > 0 ? nuvemArco : std::min(w, h) / 4;
    const auto nw = static_cast<long long>(std::max(1.0, std::round(w / c)));
    const auto nh = static_cast<long long>(std::max(1.0, std::round(h / c)));
    if (2 * (nw + nh) > 4000) { escrever("Arcos demais para esta nuvem: aumente o comprimento do arco."); return; }
    // Contorno no sentido anti-horário; bojo positivo curva para a direita, ou seja, para fora.
    // Bojo 0,577 = tan(30°): cada arco tem 120°, o desenho clássico de nuvem.
    doc::Polilinha pl;
    pl.fechada = true;
    const geo::Vec2 cantos[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    const long long partes[4] = {nw, nh, nw, nh};
    for (int k = 0; k < 4; ++k) {
      const geo::Vec2 a = cantos[k], b = cantos[(k + 1) % 4];
      for (long long i = 0; i < partes[k]; ++i) {
        pl.v.push_back(a + (b - a) * (double(i) / double(partes[k])));
        pl.bulge.push_back(std::tan(geo::PI / 6));
      }
    }
    doc::Entidade e = novaEntidade();
    e.g = pl;
    doc_.iniciar("Nuvem");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    escrever("Nuvem de revis\xC3\xA3o com " + std::to_string(pl.v.size()) + " arcos.");
    encerrar();
    return;
  }
  if (atual_ == "retangulo") {
    if (pts_.empty()) { pts_.push_back(p); return; }
    const geo::Vec2 a = pts_[0];
    if (std::abs(p.x - a.x) < 1e-12 || std::abs(p.y - a.y) < 1e-12) { escrever("O retângulo ficaria sem largura ou sem altura."); return; }
    doc::Entidade e = novaEntidade();
    e.g = doc::Polilinha{{a, {p.x, a.y}, p, {a.x, p.y}}, std::vector<double>(4, 0.0), true, 0};
    doc_.iniciar("Retângulo");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    escrever("Retângulo de " + nf(std::abs(p.x - a.x), 3) + " × " + nf(std::abs(p.y - a.y), 3) + ", área " +
             nf(std::abs((p.x - a.x) * (p.y - a.y)), 3) + ".");
    encerrar();
    return;
  }
  if (atual_ == "circulo" && circuloModo_ == 4) {
    if (tangentes_.size() == 2) { escrever("Digite o raio do c\xC3\xADrculo."); return; }
    const auto id = objetoEm(p);
    const auto* e = id ? doc_.procurar(*id) : nullptr;
    if (const auto* l = e ? std::get_if<doc::Linha>(&e->g) : nullptr; l && !geo::quase(l->a, l->b))
      tangentes_.push_back({p, geo::Reta::porDoisPontos(l->a, l->b)});
    else if (const auto* c = e ? std::get_if<doc::Circulo>(&e->g) : nullptr)
      tangentes_.push_back({p, geo::Circulo{c->c, c->r}});
    else if (const auto* a = e ? std::get_if<doc::Arco>(&e->g) : nullptr)
      tangentes_.push_back({p, geo::Circulo{a->c, a->r}});
    else
      escrever("A\xC3\xAD n\xC3\xA3o h\xC3\xA1 linha, c\xC3\xADrculo nem arco: clique em cima de um.");
    return;
  }
  if (atual_ == "circulo" && circuloModo_ != 0) {
    if (!pts_.empty() && geo::quase(pts_.back(), p)) { escrever("O ponto coincide com o anterior."); return; }
    if (pts_.size() + 1 < size_t(circuloModo_)) { pts_.push_back(p); return; }
    geo::Vec2 c;
    double r;
    if (circuloModo_ == 2) {
      c = (pts_[0] + p) * 0.5;
      r = geo::distancia(pts_[0], p) / 2;
    } else {
      const auto k = geo::circuloPor3Pontos(pts_[0], pts_[1], p);
      if (!k) { escrever("Os tr\xC3\xAAs pontos est\xC3\xA3o alinhados: escolha outro."); return; }
      c = k->c;
      r = k->r;
    }
    doc::Entidade e = novaEntidade();
    e.g = doc::Circulo{c, r};
    doc_.iniciar("C\xC3\xADrculo");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    escrever("C\xC3\xADrculo de centro " + nf(c.x, 3) + " " + nf(c.y, 3) + " e raio " + nf(r, 3) + ", \xC3\xA1rea " + nf(geo::PI * r * r, 3) + ".");
    encerrar();
    return;
  }
  if (atual_ == "circulo") {
    if (pts_.empty()) { pts_.push_back(p); return; }
    const double r = geo::distancia(pts_[0], p);
    if (!(r > 0)) { escrever("O raio precisa ser maior que zero."); return; }
    doc::Entidade e = novaEntidade();
    e.g = doc::Circulo{pts_[0], r};
    doc_.iniciar("Círculo");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    escrever("Círculo de raio " + nf(r, 3) + ", área " + nf(geo::PI * r * r, 3) + ".");
    encerrar();
    return;
  }
  if (atual_ == "distancia") {
    if (pts_.empty()) { pts_.push_back(p); return; }
    relatarDistancia(pts_[0], p);
    encerrar();
    return;
  }
  if (atual_ == "rotcoord") {
    if (pts_.empty()) { pts_.push_back(p); return; }
    rotuloCoordenada(pts_[0], p);
    pts_.clear();  // pode rotular o próximo ponto
    return;
  }
  if (atual_ == "contorno") {
    criarContorno(p);  // continua no comando: pode clicar em outra região
    return;
  }
  if (atual_ == "incluirvertice" || atual_ == "tirarvertice") {
    editarVertice(p, atual_ == "incluirvertice");  // continua no comando: pode clicar no próximo
    return;
  }
  if (atual_ == "coordenada") {
    escrever("X (Este) " + nf(p.x, 3) + "   Y (Norte) " + nf(p.y, 3));
    if (fuso) {
      const auto g = geodesia::utmParaGeo(p.x, p.y, *fuso, hemisferio);
      escrever("Latitude " + geo::gms(g.lat, 4) + "   Longitude " + geo::gms(g.lon, 4) + "   (SIRGAS 2000, fuso " + std::to_string(*fuso) + ")");
    }
    encerrar();
    return;
  }
}

void Sessao::estirar(geo::Vec2 destino) {
  geo::Caixa j;
  j.incluir(pts_[0]);
  j.incluir(pts_[1]);
  const geo::Vec2 delta = destino - pts_[2];
  std::vector<std::pair<doc::Id, doc::Geometria>> novos;
  int inteiros = 0, degenerados = 0;
  doc_.naRegiao(j, [&](const doc::Entidade& e) {
    if (!editavel(e) || !doc::tocaJanela(e.g, j)) return;
    const auto g = doc::esticarNaJanela(e.g, j, delta);
    if (!g) {
      // Pegou o objeto, mas nada mudou nele: só é problema se algum vértice estava na janela.
      bool algumDentro = false;
      for (const auto& v : doc::alcas(e.g)) algumDentro = algumDentro || (v.x >= j.min.x && v.x <= j.max.x && v.y >= j.min.y && v.y <= j.max.y);
      if (algumDentro && !geo::quase(delta, {0, 0})) ++degenerados;
      return;
    }
    if (doc::dentroDaJanela(e.g, j)) ++inteiros;
    novos.emplace_back(e.id, *g);
  });
  if (novos.empty()) {
    escrever(degenerados ? "Assim os objetos ficariam degenerados; nada foi esticado." : "Nenhum vértice dentro da janela: nada foi esticado.");
    return;
  }
  doc_.iniciar("Estirar");
  for (const auto& [id, g] : novos) doc_.substituir(id, g);
  doc_.confirmar();
  const size_t n = novos.size();
  escrever(std::to_string(n) + (n == 1 ? " objeto alterado" : " objetos alterados") + " (" + std::to_string(inteiros) + " movido(s) inteiro(s), " +
           std::to_string(n - inteiros) + " esticado(s)); deslocamento " + nf(geo::distancia({0, 0}, delta), 3) + "." +
           (degenerados ? " " + std::to_string(degenerados) + " ficaria(m) degenerado(s) e n\xC3\xA3o mudou(aram)." : ""));
}

void Sessao::relatarDistancia(geo::Vec2 a, geo::Vec2 b) {
  const auto m = medir(a, b);
  if (!(m.dist > 0.0005)) { escrever("Os dois pontos coincidem."); return; }
  const auto r = geo::rumoDe(m.azimute);
  escrever("Distância " + nf(m.dist, 3));
  escrever("Azimute " + geo::gms(m.azimute) + " · rumo " + geo::gms(r.angulo) + " " + r.quadrante);
  escrever("ΔX " + nf(m.dx, 3) + "   ΔY " + nf(m.dy, 3));
}

std::vector<double> Sessao::bulgesPolilinha() const {
  std::vector<double> b = plBulge_;
  b.resize(pts_.size(), 0.0);
  b.back() = 0;  // depois do último vértice não há trecho (na fechada, o de fechamento é reto)
  return b;
}

std::optional<double> Sessao::bulgeArcoAte(geo::Vec2 p) const {
  // Arco tangente ao trecho anterior (no primeiro trecho, tangente ao leste): o ângulo α entre a tangente
  // e a corda dá o ângulo central 2α, e o bulge é tan(α/2).
  const geo::Vec2 t = tangenteFinalPolilinha(), corda = p - pts_.back();
  const double alfa = std::atan2(geo::vetorial(t, corda), geo::escalar(t, corda));
  if (std::abs(alfa) > geo::PI - 1e-9) return std::nullopt;
  return std::tan(alfa / 2);
}

std::optional<doc::Polilinha> Sessao::previaPolilinha(geo::Vec2 cursor) const {
  if (atual_ != "polilinha" || pts_.empty() || geo::quase(pts_.back(), cursor)) return std::nullopt;
  doc::Polilinha pl{pts_, plBulge_, false, 0};
  pl.bulge.resize(pts_.size(), 0.0);
  pl.bulge.back() = plArco_ ? bulgeArcoAte(cursor).value_or(0) : 0;
  pl.v.push_back(cursor);
  pl.bulge.push_back(0);
  return pl;
}

geo::Vec2 Sessao::tangenteFinalPolilinha() const {
  const size_t n = pts_.size();
  if (n < 2) return {1, 0};
  const geo::Vec2 corda = pts_[n - 1] - pts_[n - 2];
  const double b = n - 2 < plBulge_.size() ? plBulge_[n - 2] : 0;
  // No fim de um arco a tangente é a corda girada de metade do ângulo central (θ = 4·atan(bulge)).
  return geo::girar(corda, 2 * std::atan(b));
}

void Sessao::concluir() {
  if (atual_ == "mover" && pts_.size() == 1) {
    // Enter no segundo ponto: o primeiro é o próprio deslocamento (como no AutoCAD).
    aplicarEdicao(doc::Afim::translacao(pts_[0]), false, "Mover");
  } else if (atual_ == "polilinha") {
    if (pts_.size() >= 2) {
      doc::Entidade e = novaEntidade();
      e.g = doc::Polilinha{pts_, bulgesPolilinha(), false, 0};
      doc_.iniciar("Polilinha");
      ultimaCriada_ = doc_.adicionar(e);
      doc_.confirmar();
      escrever("Polilinha com " + std::to_string(pts_.size()) + " vértices, comprimento " + nf(doc::comprimento(e.g), 3) + ".");
    }
  } else if (atual_ == "area") {
    if (pts_.size() >= 3) {
      escrever("Área " + nf(geo::area(pts_), 3) + "   Perímetro " + nf(geo::perimetro(pts_), 3));
    } else {
      escrever("São precisos pelo menos 3 pontos para medir área.");
    }
  }
  encerrar();
}

// ------------------------------------------------------------------ seleção e edição

bool Sessao::ehEdicao(const std::string& id) const {
  return id == "apagar" || id == "listar" || id == "mover" || id == "copiar" || id == "girar" || id == "escala" || id == "espelhar" ||
         id == "matriz" || id == "unir" || id == "explodir" || id == "inverter" || id == "rotuloarea" || id == "dividir" || id == "medir" || id == "azdist" || id == "hachura" || id == "memorial" || id == "tin" || id == "curvas" || id == "volume" || id == "perfil" || id == "secoes" || id == "declividade" || id == "rotulos" || id == "tabelapontos" || id == "quadroareas" || id == "estacas" || id == "faixa" || id == "buffer" || id == "sobreposicao" || id == "uniao" || id == "intersecao" || id == "subtrair" || id == "simplificar" || id == "copiarprop" || id == "alinhar" || id == "dividirarea" || id == "vertices" || id == "duplicados" || id == "grade" || id == "alturatexto" || id == "quebrartodos" || id == "angulos" || id == "centroide" || id == "elevacao" || id == "isolar" || id == "contar" || id == "fecharpl" || id == "copiarcamada" || id == "abrirpl" || id == "maiusculas" || id == "minusculas" || id == "rotacaotexto" || id == "somartextos" || id == "incrementar" || id == "alinhartextos" || id == "matrizcaminho" || id == "parede" || id == "laje" || id == "telhado";
}

bool Sessao::editavel(const doc::Entidade& e) const {
  const doc::Camada* c = doc_.camada(e.camada);
  return !c || (c->visivel && !c->travada);
}

std::optional<doc::Id> Sessao::objetoEm(geo::Vec2 p) const {
  geo::Caixa busca;
  busca.incluir(p - geo::Vec2{tolerancia, tolerancia});
  busca.incluir(p + geo::Vec2{tolerancia, tolerancia});
  std::optional<doc::Id> melhor;
  double dMelhor = tolerancia;
  doc_.naRegiao(busca, [&](const doc::Entidade& e) {
    if (!editavel(e)) return;
    const double d = doc::distancia(p, e.g);
    if (d <= dMelhor) { dMelhor = d; melhor = e.id; }
  });
  return melhor;
}

void Sessao::filtrarSelecao() {
  std::erase_if(selecao_, [&](doc::Id id) { return doc_.procurar(id) == nullptr; });
}

void Sessao::acrescentar(const std::vector<doc::Id>& ids, const char* como) {
  size_t novos = 0;
  for (doc::Id id : ids) {
    if (std::find(selecao_.begin(), selecao_.end(), id) != selecao_.end()) continue;
    selecao_.push_back(id);
    ++novos;
  }
  if (!atual_.empty())
    escrever(std::to_string(novos) + (novos == 1 ? " objeto" : " objetos") + " por " + como + "; " + std::to_string(selecao_.size()) + " na seleção.");
}

void Sessao::selecionarTodos() {
  std::vector<doc::Id> ids;
  for (const auto& e : doc_.entidades())
    if (editavel(e)) ids.push_back(e.id);
  acrescentar(ids, "seleção total");
}

void Sessao::retirar(const std::vector<doc::Id>& ids) {
  size_t n = 0;
  for (doc::Id id : ids) {
    const auto it = std::find(selecao_.begin(), selecao_.end(), id);
    if (it == selecao_.end()) continue;
    selecao_.erase(it);
    ++n;
  }
  escrever(std::to_string(n) + (n == 1 ? " objeto retirado; " : " objetos retirados; ") + std::to_string(selecao_.size()) + " na sele\xC3\xA7\xC3\xA3o.");
}

void Sessao::selecionarEm(geo::Vec2 p) {
  if (canto_) {
    // Da esquerda para a direita: janela (só o que está inteiro dentro). Da direita para a esquerda: cruzamento.
    const bool cruzando = p.x < canto_->x;
    geo::Caixa j;
    j.incluir(*canto_);
    j.incluir(p);
    canto_.reset();
    std::vector<doc::Id> ids;
    doc_.naRegiao(j, [&](const doc::Entidade& e) {
      if (!editavel(e)) return;
      if (cruzando ? doc::tocaJanela(e.g, j) : doc::dentroDaJanela(e.g, j)) ids.push_back(e.id);
    });
    if (removendo_ && etapa_ == Etapa::Selecionar) retirar(ids);
    else acrescentar(ids, cruzando ? "cruzamento" : "janela");
    return;
  }
  if (auto id = objetoEm(p)) {
    if (removendo_ && etapa_ == Etapa::Selecionar) retirar({*id});
    else acrescentar({*id}, "clique");
    return;
  }
  canto_ = p;
}

void Sessao::comecarEdicao() {
  selecaoAnterior_ = selecao_;  // para o P (anterior) da próxima seleção
  if (atual_ == "uniao" || atual_ == "intersecao") { operacaoAreas(atual_); return; }
  if (atual_ == "copiarprop") {
    lotesSobrepor_.assign(selecao_.begin(), selecao_.end());  // destinos
    selecao_.clear();
    etapa_ = Etapa::Objeto;
    return;
  }
  if (atual_ == "sobreposicao" || atual_ == "subtrair") {
    lotesSobrepor_.assign(selecao_.begin(), selecao_.end());
    referencias_.clear();
    selecao_.clear();
    etapa_ = Etapa::Objeto;
    return;
  }
  if (atual_ == "unir") { unirSelecao(); return; }
  if (atual_ == "explodir") { explodirSelecao(); return; }
  if (atual_ == "inverter") { inverterSelecao(); return; }
  if (atual_ == "rotuloarea") { rotularAreas(); return; }
  if (atual_ == "centroide") { marcarCentroides(); return; }
  if (atual_ == "dividir" || atual_ == "medir") { marcarAoLongo(); return; }
  if (atual_ == "azdist") { rotularSegmentos(); return; }
  if (atual_ == "hachura") { hachurarSelecao(); return; }
  if (atual_ == "memorial") { gerarMemorial(); return; }
  if (atual_ == "rotulos") { rotularPontos(); return; }
  if (atual_ == "tabelapontos") { tabelaPontos(); return; }
  if (atual_ == "quadroareas") { quadroAreas(); return; }
  if (atual_ == "estacas") { estaquear(); return; }
  if (atual_ == "simplificar") { simplificarSelecao(); return; }
  if (atual_ == "vertices") { pontosNosVertices(); return; }
  if (atual_ == "duplicados") { apagarDuplicados(); return; }
  if (atual_ == "alturatexto") { mudarAlturaTextos(); return; }
  if (atual_ == "rotacaotexto") { mudarRotacaoTextos(); return; }
  if (atual_ == "maiusculas" || atual_ == "minusculas") { trocarCaixaTextos(atual_ == "maiusculas"); return; }
  if (atual_ == "isolar") { isolarCamadas(); return; }
  if (atual_ == "contar") { contarSelecao(); return; }
  if (atual_ == "somartextos") { somarTextos(); return; }
  if (atual_ == "incrementar") { incrementarTextos(); return; }
  if (atual_ == "matrizcaminho") { etapa_ = Etapa::Objeto; return; }
  if (atual_ == "alinhartextos") {
    etapa_ = Etapa::Pontos;  // a seleção fica; falta o clique de referência
    return;
  }
  if (atual_ == "parede") { criarParedes(); return; }
  if (atual_ == "laje" || atual_ == "telhado") { criarCobertura(); return; }
  if (atual_ == "fecharpl") { fecharPolilinhas(); return; }
  if (atual_ == "abrirpl") { abrirPolilinhas(); return; }
  if (atual_ == "copiarcamada") { copiarParaCamada(); return; }
  if (atual_ == "elevacao") { mudarElevacao(); return; }
  if (atual_ == "quebrartodos") { quebrarNasIntersecoes(); return; }
  if (atual_ == "angulos") { rotularAngulosInternos(); return; }
  if (atual_ == "faixa") { desenharFaixa(); return; }
  if (atual_ == "buffer") { desenharBuffer(); return; }
  if (atual_ == "grade") { gradeCoordenadas(); return; }
  if (atual_ == "tin" || atual_ == "curvas" || atual_ == "volume" || atual_ == "perfil" || atual_ == "secoes" || atual_ == "declividade") { gerarSuperficie(); return; }
  if (atual_ == "matriz") {
    etapa_ = Etapa::Matriz;
    matriz_.passo = 0;
    // Espaçamento sugerido: uma vez e meia o tamanho do que foi selecionado (como o AutoCAD).
    geo::Caixa cx;
    for (doc::Id id : selecao_)
      if (const auto* e = doc_.procurar(id)) cx.incluir(doc::caixa(e->g));
    const double w = cx.max.x - cx.min.x, h = cx.max.y - cx.min.y;
    matriz_.dColunas = w > 0 ? 1.5 * w : 1;
    matriz_.dLinhas = h > 0 ? 1.5 * h : 1;
    return;
  }
  if (atual_ == "listar") {
    size_t n = 0, comMedida = 0, fechados = 0;
    double somaComprimento = 0, somaArea = 0;
    for (doc::Id id : selecao_) {
      const doc::Entidade* e = doc_.procurar(id);
      if (!e) continue;
      // Soma de todos (mesmo além dos 50 listados): comprimentos e perímetros, e áreas dos contornos fechados.
      const double comp = doc::comprimento(e->g);
      if (comp > 0) { somaComprimento += comp; ++comMedida; }
      if (doc::contornoFechado(e->g)) { somaArea += std::abs(doc::areaDe(e->g)); ++fechados; }
      if (++n > 50) continue;
      std::string linha = std::string(doc::nomeTipo(e->g)) + " · camada " + e->camada;
      if (const auto* p = std::get_if<doc::Polilinha>(&e->g)) {
        // Com trechos curvos (bulge), área e comprimento contam o arco, não a corda.
        linha += " · " + std::to_string(p->v.size()) + " vértices";
        if (p->fechada) linha += " · área " + nf(std::abs(doc::areaDe(e->g)), 3) + " · perímetro " + nf(comp, 3);
        else linha += " · comprimento " + nf(comp, 3);
      } else if (const auto* l = std::get_if<doc::Linha>(&e->g)) {
        linha += " · comprimento " + nf(geo::distancia(l->a, l->b), 3);
      } else if (const auto* c = std::get_if<doc::Circulo>(&e->g)) {
        linha += " · raio " + nf(c->r, 3) + " · área " + nf(geo::PI * c->r * c->r, 3);
      } else if (std::holds_alternative<doc::Arco>(e->g)) {
        linha += " · raio " + nf(std::get<doc::Arco>(e->g).r, 3) + " · comprimento " + nf(comp, 3);
      } else if (const auto* p = std::get_if<doc::Ponto>(&e->g)) {
        linha += " · X " + nf(p->p.x, 3) + " Y " + nf(p->p.y, 3) + (p->z != 0 ? " Z " + nf(p->z, 3) : "");
      }
      escrever(linha);
      for (const auto& [k, v] : e->atributos) escrever("    " + k + " = " + v);
    }
    if (n > 50) escrever("... e mais " + std::to_string(n - 50) + " objetos.");
    if (n > 1)
      escrever("Total: " + std::to_string(n) + " objetos · comprimento somado " + nf(somaComprimento, 3) + " (" + std::to_string(comMedida) +
               ")" + (fechados ? " · área somada " + nf(somaArea, 3) + " (" + std::to_string(fechados) + (fechados == 1 ? " contorno)" : " contornos)") : ""));
    encerrar();
    return;
  }
  if (atual_ == "apagar") {
    doc_.iniciar("Apagar");
    for (doc::Id id : selecao_) doc_.remover(id);
    doc_.confirmar();
    escrever(std::string("Apagado") + (selecao_.size() == 1 ? "" : "s") + " " + std::to_string(selecao_.size()) +
             (selecao_.size() == 1 ? " objeto." : " objetos."));
    encerrar();
    return;
  }
  etapa_ = Etapa::Pontos;
}

void Sessao::aplicarEdicao(const doc::Afim& t, bool copiar, const char* nome) {
  filtrarSelecao();
  doc_.iniciar(nome);
  for (doc::Id id : selecao_) {
    doc::Entidade e = *doc_.procurar(id);  // cópia: adicionar pode realocar o vetor de entidades
    if (copiar) {
      e.g = doc::transformar(e.g, t);
      ultimaCriada_ = doc_.adicionar(std::move(e));
    } else {
      doc_.substituir(id, doc::transformar(e.g, t));
    }
  }
  doc_.confirmar();
  escrever(std::string(nome) + ": " + std::to_string(selecao_.size()) + (selecao_.size() == 1 ? " objeto." : " objetos."));
}

void Sessao::pontoEdicao(geo::Vec2 p) {
  if (atual_ == "copiarprop") {
    const auto id = objetoEm(p);
    if (!id) { escrever("Nenhum objeto neste ponto: clique no objeto modelo."); return; }
    copiarPropriedades(*id);
    return;
  }
  if (atual_ == "sobreposicao" || atual_ == "subtrair") {
    const auto id = contornoNoPonto(p, lotesSobrepor_);
    if (!id) { escrever("Aí não há contorno fechado (polilinha fechada ou círculo)."); return; }
    if (atual_ == "subtrair" && std::find(lotesSobrepor_.begin(), lotesSobrepor_.end(), *id) != lotesSobrepor_.end() &&
        lotesSobrepor_.size() == 1) {
      escrever("Esse contorno é a própria área de partida.");
      return;
    }
    if (std::find(referencias_.begin(), referencias_.end(), *id) == referencias_.end()) referencias_.push_back(*id);
    return;
  }
  if (atual_ == "deslocar") {
    if (etapa_ == Etapa::Objeto) {
      const auto id = objetoEm(p);
      if (!id) { escrever("Nenhum objeto neste ponto."); return; }
      const auto& g = doc_.procurar(*id)->g;
      if (std::holds_alternative<doc::Ponto>(g) || std::holds_alternative<doc::Texto>(g)) {
        escrever(std::string(doc::nomeTipo(g)) + " não tem cópia paralela; escolha linha, polilinha, círculo ou arco.");
        return;
      }
      objDeslocar_ = id;
      etapa_ = Etapa::Lado;
      return;
    }
    if (etapa_ == Etapa::Lado) {
      const doc::Entidade* e = objDeslocar_ ? doc_.procurar(*objDeslocar_) : nullptr;
      etapa_ = Etapa::Objeto;
      if (!e) return;
      double dist = distDeslocar_;
      if (deslocarPassante_) {
        dist = doc::distancia(p, e->g);
        if (!(dist > 1e-9)) { escrever("O ponto está sobre o objeto: escolha um ponto fora dele."); return; }
      }
      const auto g = doc::deslocar(e->g, dist, p);
      if (!g) { escrever("Não cabe uma cópia paralela a " + nf(dist, 3) + " deste lado."); return; }
      if (deslocarPassante_) escrever("C\xC3\xB3pia a " + nf(dist, 3) + ".");
      doc::Entidade c = *e;
      c.g = *g;
      doc_.iniciar("Deslocar");
      if (deslocarApaga_) {
        doc_.remover(e->id);  // e deixa de valer aqui: a cópia já está em c
        objDeslocar_.reset();
      }
      ultimaCriada_ = doc_.adicionar(std::move(c));
      doc_.confirmar();
    }
    return;
  }
  if (atual_ == "matriz") {
    if (etapa_ == Etapa::Matriz && matriz_.polar && matriz_.passo == 1) {
      matriz_.centro = p;
      matriz_.passo = 2;
    } else {
      escrever("Responda à pergunta da linha de comando.");
    }
    return;
  }
  if (atual_ == "dividirarea") {
    if (pts_.size() == 1 && geo::quase(pts_[0], p)) { escrever("Os dois pontos da direção coincidem."); return; }
    if (pts_.size() < 2) { pts_.push_back(p); return; }
    dividirArea(p);
    return;
  }
  if (atual_ == "alinhar") {
    if (pts_.size() >= 4) { escrever("Responda S ou N."); return; }
    if (pts_.size() == 3 && geo::quase(pts_[1], p)) { escrever("Os dois pontos de destino coincidem."); return; }
    if (pts_.size() == 2 && geo::quase(pts_[0], p)) { escrever("Os dois pontos de origem coincidem."); return; }
    pts_.push_back(p);
    return;
  }
  if (pts_.empty()) {
    pts_.push_back(p);
    return;
  }
  const geo::Vec2 base = pts_[0];
  if (atual_ == "mover" || atual_ == "copiar") {
    if (geo::quase(base, p)) { escrever("O segundo ponto coincide com o ponto base."); return; }
    aplicarEdicao(doc::Afim::translacao(p - base), atual_ == "copiar", atual_ == "copiar" ? "Copiar" : "Mover");
    if (atual_ == "mover") encerrar();
    return;
  }
  if (atual_ == "girar" && escalaRef_ == 1) {
    pts_.push_back(p);
    if (pts_.size() == 3) {
      if (geo::quase(pts_[1], pts_[2])) { escrever("Os dois pontos coincidem."); pts_.pop_back(); return; }
      refComprimento_ = geo::graus(std::atan2(pts_[2].y - pts_[1].y, pts_[2].x - pts_[1].x));
      escalaRef_ = 2;
    }
    return;
  }
  if (atual_ == "girar" && escalaRef_ == 2) {
    if (geo::quase(base, p)) { escrever("Clique fora do ponto base para dar a direção."); return; }
    aplicarGiroReferencia(geo::graus(std::atan2(p.y - base.y, p.x - base.x)));
    return;
  }
  if (atual_ == "girar") {  // sem referência
    if (geo::quase(base, p)) { escrever("Clique fora do ponto base para dar a direção."); return; }
    aplicarEdicao(doc::Afim::rotacao(base, std::atan2(p.y - base.y, p.x - base.x)), copiaEdicao_, "Girar");
    encerrar();
    return;
  }
  if (atual_ == "escala" && escalaRef_ == 1) {
    pts_.push_back(p);
    if (pts_.size() == 3) {
      refComprimento_ = geo::distancia(pts_[1], pts_[2]);
      if (!(refComprimento_ > 1e-12)) { escrever("Os dois pontos coincidem."); pts_.pop_back(); return; }
      escalaRef_ = 2;
    }
    return;
  }
  if (atual_ == "escala" && escalaRef_ == 2) {
    const double novo = geo::distancia(base, p);
    if (!(novo > 1e-12)) { escrever("O comprimento precisa ser maior que zero."); return; }
    aplicarEscalaReferencia(novo);
    return;
  }
  if (atual_ == "escala") {
    const double f = geo::distancia(base, p);
    if (!(f > 1e-12)) { escrever("O fator precisa ser maior que zero."); return; }
    aplicarEdicao(doc::Afim::escala(base, f), copiaEdicao_, "Escala");
    encerrar();
    return;
  }
  if (atual_ == "espelhar") {
    if (geo::quase(base, p)) { escrever("Os dois pontos do eixo coincidem."); return; }
    pts_.push_back(p);
    etapa_ = Etapa::ApagarOriginais;
    return;
  }
}

std::optional<doc::Afim> Sessao::previa(geo::Vec2 cursor) const {
  if (etapa_ != Etapa::Pontos || pts_.size() != 1 || selecao_.empty()) return std::nullopt;
  const geo::Vec2 base = pts_[0];
  if (atual_ == "mover" || atual_ == "copiar") return doc::Afim::translacao(cursor - base);
  if (geo::quase(base, cursor)) return std::nullopt;
  if (atual_ == "girar") {
    if (escalaRef_ == 1) return std::nullopt;
    return doc::Afim::rotacao(base, std::atan2(cursor.y - base.y, cursor.x - base.x) - (escalaRef_ == 2 ? geo::rad(refComprimento_) : 0.0));
  }
  if (atual_ == "escala") {
    if (escalaRef_ == 1) return std::nullopt;
    return doc::Afim::escala(base, geo::distancia(base, cursor) / (escalaRef_ == 2 ? refComprimento_ : 1.0));
  }
  if (atual_ == "espelhar") return doc::Afim::espelho(base, cursor);
  return std::nullopt;
}

// ------------------------------------------------------------------ camadas e cor

doc::Entidade Sessao::novaEntidade() const {
  doc::Entidade e;
  e.camada = camadaAtual;
  e.cor = corAtual;
  return e;
}

namespace {
std::string juntar(const std::vector<std::string>& v, size_t de, size_t ate) {
  std::string s;
  for (size_t i = de; i < ate && i < v.size(); ++i) s += (s.empty() ? "" : " ") + v[i];
  return s;
}
std::string nomeCor(int c) { return c == doc::COR_DA_CAMADA ? "da camada" : std::to_string(c); }
}  // namespace

void Sessao::renomearCamada(const std::vector<std::string>& orig) {
  if (orig.size() != 3) { escrever("Use LA REN nome_atual nome_novo (nomes sem espa\xC3\xA7o; ex.: LA REN LOTE LOTES)."); return; }
  std::string velho = orig[1];
  const std::string novo = orig[2];
  for (const auto& [n, c0] : doc_.camadas())
    if (texto::maiusculaSemAcento(n) == texto::maiusculaSemAcento(velho)) velho = n;
  const doc::Camada* c = doc_.camada(velho);
  if (!c) { escrever("N\xC3\xA3o existe a camada " + velho + ". Use LA para ver a lista."); return; }
  if (velho == "0") { escrever("A camada 0 n\xC3\xA3o pode ser renomeada."); return; }
  for (const auto& [n, c0] : doc_.camadas())
    if (n != velho && texto::maiusculaSemAcento(n) == texto::maiusculaSemAcento(novo)) {
      escrever("J\xC3\xA1 existe a camada " + n + ". Para juntar, selecione os objetos e use LA PARA " + n + ".");
      return;
    }
  doc::Camada nova = *c;
  nova.nome = novo;
  doc_.definirCamada(nova);
  // Os objetos passam para o nome novo numa transação só (desfazer volta os objetos; a camada velha é recriada).
  std::vector<doc::Id> ids;
  for (const auto& e : doc_.entidades())
    if (e.camada == velho) ids.push_back(e.id);
  doc_.iniciar("Renomear camada");
  for (const auto id : ids)
    if (const auto* e = doc_.procurar(id)) doc_.mudarPropriedades(id, novo, e->cor);
  doc_.confirmar();
  if (velho != novo) doc_.removerCamada(velho);
  if (camadaAtual == velho) camadaAtual = novo;
  for (auto& n : camadasIsoladas_)
    if (n == velho) n = novo;
  escrever("Camada " + velho + " agora se chama " + novo + ".");
}

void Sessao::comandoCamada(const std::vector<std::string>& args, const std::vector<std::string>& orig) {
  if (args.empty()) {
    escrever("Camadas (atual: " + camadaAtual + "):");
    for (const auto& [nome, c] : doc_.camadas()) {
      size_t n = 0;
      for (const auto& e : doc_.entidades()) n += e.camada == nome;
      escrever(std::string(nome == camadaAtual ? "  * " : "    ") + nome + " · cor " + std::to_string(c.cor) + (c.visivel ? "" : " · desligada") +
               (c.travada ? " · travada" : "") + " · " + std::to_string(n) + (n == 1 ? " objeto" : " objetos"));
    }
    escrever("LA N nome cria · LA A nome torna atual · LA COR nome n · LA DESL/LIG nome · LA TRAVA/DESTRAVA nome · LA PARA nome move os selecionados · LA REN nome novo renomeia.");
    return;
  }
  const std::string op = texto::maiusculaSemAcento(args[0]);
  if (op == "REN" || op == "RENOMEAR" || op == "RENAME") { renomearCamada(orig); return; }
  const bool comCor = op == "COR" || op == "C" || op == "COLOR";
  std::string nome = comCor ? juntar(orig, 1, orig.size() - 1) : juntar(orig, 1, orig.size());
  if (nome.empty()) { escrever("Falta o nome da camada (ex.: LA A LOTES)."); return; }
  // Nomes de camada não diferenciam maiúsculas nem acentos (como no AutoCAD): usa a que já existe.
  for (const auto& [n, c0] : doc_.camadas())
    if (texto::maiusculaSemAcento(n) == texto::maiusculaSemAcento(nome)) nome = n;
  const doc::Camada* existente = doc_.camada(nome);
  doc::Camada c = existente ? *existente : doc::Camada{nome, 7, true, false};
  if (op == "N" || op == "NOVA" || op == "NEW" || op == "M" || op == "MAKE" || op == "A" || op == "ATUAL" || op == "S" || op == "SET") {
    if (!existente) { doc_.definirCamada(c); escrever("Camada " + nome + " criada."); }
    if (op != "N" && op != "NOVA" && op != "NEW") {
      camadaAtual = nome;
      escrever("Camada atual: " + nome + ".");
    }
    return;
  }
  if (!existente && op != "PARA" && op != "P") { escrever("Não existe a camada " + nome + ". Use LA para ver a lista."); return; }
  if (comCor) {
    long long n = 0;
    if (!texto::lerInt(args.back(), n) || n < 1 || n > 255) { escrever("A cor é um número de 1 a 255 (ex.: LA COR LOTES 3)."); return; }
    c.cor = int(n);
    doc_.definirCamada(c);
    escrever("Camada " + nome + " com a cor " + std::to_string(n) + ".");
    return;
  }
  if (op == "DESL" || op == "DESLIGAR" || op == "OFF" || op == "LIG" || op == "LIGAR" || op == "ON") {
    c.visivel = op == "LIG" || op == "LIGAR" || op == "ON";
    doc_.definirCamada(c);
    escrever("Camada " + nome + (c.visivel ? " ligada." : " desligada.") + (!c.visivel && nome == camadaAtual ? " (Ela é a atual: o que você desenhar nela não vai aparecer.)" : ""));
    if (!c.visivel)  // o que some da tela sai da seleção
      std::erase_if(selecao_, [&](doc::Id id) { const auto* e = doc_.procurar(id); return !e || e->camada == nome; });
    return;
  }
  if (op == "TRAVA" || op == "TRAVAR" || op == "LOCK" || op == "DESTRAVA" || op == "DESTRAVAR" || op == "UNLOCK") {
    c.travada = op == "TRAVA" || op == "TRAVAR" || op == "LOCK";
    doc_.definirCamada(c);
    escrever("Camada " + nome + (c.travada ? " travada (aparece, mas não se edita)." : " destravada."));
    return;
  }
  if (op == "PARA" || op == "P") {
    filtrarSelecao();
    if (selecao_.empty()) { escrever("Selecione antes os objetos e depois use LA PARA nome."); return; }
    doc_.iniciar("Mudar de camada");
    for (doc::Id id : selecao_) doc_.mudarPropriedades(id, nome, doc_.procurar(id)->cor);
    doc_.confirmar();
    escrever(std::to_string(selecao_.size()) + (selecao_.size() == 1 ? " objeto foi" : " objetos foram") + " para a camada " + nome + ".");
    return;
  }
  escrever("Opção desconhecida: " + args[0] + ". Digite LA para ver as opções.");
}

void Sessao::comandoCor(const std::vector<std::string>& args) {
  if (args.empty()) { escrever("Cor atual: " + nomeCor(corAtual) + ". Use COR n (1 a 255) ou COR DACAMADA."); return; }
  const std::string a = texto::maiusculaSemAcento(juntar(args, 0, args.size()));
  int cor = 0;
  long long n = 0;
  if (a == "DACAMADA" || a == "DA CAMADA" || a == "BYLAYER" || a == "CAMADA") cor = doc::COR_DA_CAMADA;
  else if (texto::lerInt(a, n) && n >= 1 && n <= 255) cor = int(n);
  else { escrever("A cor é um número de 1 a 255 ou DACAMADA (1 vermelho, 2 amarelo, 3 verde, 4 ciano, 5 azul, 6 magenta, 7 branco/preto)."); return; }
  filtrarSelecao();
  if (!selecao_.empty()) {
    doc_.iniciar("Mudar cor");
    for (doc::Id id : selecao_) doc_.mudarPropriedades(id, doc_.procurar(id)->camada, cor);
    doc_.confirmar();
    escrever("Cor " + nomeCor(cor) + " em " + std::to_string(selecao_.size()) + (selecao_.size() == 1 ? " objeto." : " objetos."));
    return;
  }
  corAtual = cor;
  escrever("Cor atual: " + nomeCor(cor) + ".");
}

// ------------------------------------------------------------------ matriz (ARRAY)

void Sessao::textoMatriz(const std::string& s, const std::string& opc) {
  auto& m = matriz_;
  auto inteiro = [&](int& alvo, int max) {
    if (s.empty()) return true;
    long long n = 0;
    if (!texto::lerInt(s, n) || n < 1 || n > max) { escrever("Digite um número inteiro de 1 a " + std::to_string(max) + "."); return false; }
    alvo = int(n);
    return true;
  };
  auto real = [&](double& alvo, bool podeZero) {
    if (s.empty()) return true;
    const double v = numeroDigitado(s);
    if (!std::isfinite(v) || (!podeZero && v == 0)) { escrever(podeZero ? "Digite um número." : "Digite um número diferente de zero."); return false; }
    alvo = v;
    return true;
  };
  if (m.passo == 0) {
    if (opc == "P" || opc == "POLAR" || opc == "PO") m.polar = true;
    else if (opc == "R" || opc == "RETANGULAR" || opc == "RE" || opc == "REC" || opc == "RECTANGULAR") m.polar = false;
    else if (!s.empty()) { escrever("Responda R (retangular) ou P (polar)."); return; }
    m.passo = 1;
    return;
  }
  if (!m.polar) {
    if (m.passo == 1 && inteiro(m.linhas, 1000)) m.passo = 2;
    else if (m.passo == 2 && inteiro(m.colunas, 1000)) {
      if (m.linhas * m.colunas < 2) { escrever("Com 1 linha e 1 coluna não há cópia: aumente uma delas."); m.passo = 1; return; }
      if (m.linhas * m.colunas > 100000) { escrever("No máximo 100.000 itens por matriz."); m.passo = 1; return; }
      m.passo = m.linhas > 1 ? 3 : 4;
    } else if (m.passo == 3 && real(m.dLinhas, false)) m.passo = m.colunas > 1 ? 4 : 5;
    else if (m.passo == 4 && real(m.dColunas, false)) m.passo = 5;
    if (m.passo == 5) aplicarMatriz();
    return;
  }
  if (m.passo == 1) {
    const auto p = interpretarPonto(s, std::nullopt);
    if (!p.ok) { escrever(p.erro); return; }
    m.centro = p.p;
    m.passo = 2;
    return;
  }
  if (m.passo == 2) {
    if (!inteiro(m.itens, 10000)) return;
    if (m.itens < 2) { escrever("São precisos pelo menos 2 itens."); return; }
    m.passo = 3;
    return;
  }
  if (m.passo == 3 && real(m.angulo, false)) {
    if (std::abs(m.angulo) > 360) { escrever("O ângulo vai de -360 a 360 graus."); return; }
    aplicarMatriz();
  }
}

void Sessao::aplicarMatriz() {
  filtrarSelecao();
  const auto& m = matriz_;
  std::vector<doc::Afim> ts;
  if (!m.polar) {
    for (int i = 0; i < m.linhas; ++i)
      for (int j = 0; j < m.colunas; ++j)
        if (i || j) ts.push_back(doc::Afim::translacao({j * m.dColunas, i * m.dLinhas}));
  } else {
    // Volta inteira: os itens se repartem em 360°; senão o primeiro e o último ficam nas pontas do ângulo.
    const bool voltaInteira = std::abs(std::abs(m.angulo) - 360) < 1e-9;
    const double passo = voltaInteira ? m.angulo / m.itens : m.angulo / (m.itens - 1);
    for (int k = 1; k < m.itens; ++k) ts.push_back(doc::Afim::rotacao(m.centro, geo::rad(passo * k)));
  }
  doc_.iniciar("Matriz");
  for (const auto& t : ts)
    for (doc::Id id : selecao_) {
      doc::Entidade e = *doc_.procurar(id);
      e.g = doc::transformar(e.g, t);
      ultimaCriada_ = doc_.adicionar(std::move(e));
    }
  doc_.confirmar();
  escrever("Matriz " + std::string(m.polar ? "polar" : "retangular") + ": " + std::to_string(ts.size()) + (ts.size() == 1 ? " cópia de " : " cópias de ") +
           std::to_string(selecao_.size()) + (selecao_.size() == 1 ? " objeto." : " objetos."));
  encerrar();
}

// ------------------------------------------------------------------ alças

std::optional<std::pair<doc::Id, size_t>> Sessao::alcaEm(geo::Vec2 p) const {
  std::optional<std::pair<doc::Id, size_t>> melhor;
  double dMelhor = tolerancia;
  for (doc::Id id : selecao_) {
    const doc::Entidade* e = doc_.procurar(id);
    if (!e || !editavel(*e)) continue;
    const auto pts = doc::alcas(e->g);
    for (size_t i = 0; i < pts.size(); ++i) {
      const double d = geo::distancia(p, pts[i]);
      if (d <= dMelhor) { dMelhor = d; melhor = std::pair{id, i}; }
    }
  }
  return melhor;
}

std::vector<doc::Geometria> Sessao::previaCota(geo::Vec2 cursor) const {
  if ((atual_ != "cotalinear" && atual_ != "cotaalinhada") || pts_.size() != 2) return {};
  return atual_ == "cotalinear" ? doc::cotaLinear(pts_[0], pts_[1], cursor, estiloCota) : doc::cotaAlinhada(pts_[0], pts_[1], cursor, estiloCota);
}

std::optional<doc::Geometria> Sessao::previaAlca(geo::Vec2 cursor) const {
  if (atual_ != "esticar" || !alca_) return std::nullopt;
  const doc::Entidade* e = doc_.procurar(alca_->first);
  return e ? doc::moverAlca(e->g, alca_->second, cursor) : std::nullopt;
}

// ------------------------------------------------------------------ aparar, estender, concordar, chanfrar

bool Sessao::ehCanto(const std::string& id) const {
  return id == "aparar" || id == "estender" || id == "concordar" || id == "chanfrar" || id == "quebrar" || id == "quebrarponto";
}

void Sessao::textoCanto(const std::string& s, const std::string& opc) {
  if (etapa_ == Etapa::Distancia) {
    etapa_ = Etapa::Objeto;
    if (s.empty()) return;  // Enter mantém as medidas
    std::vector<double> v;
    std::string parte;
    for (char ch : s + " ") {
      if (ch == ' ' || ch == ';' || ch == '\t') {
        if (!parte.empty()) v.push_back(numeroDigitado(parte));
        parte.clear();
      } else {
        parte += ch;
      }
    }
    const bool ok = !v.empty() && v.size() <= (atual_ == "chanfrar" ? 2u : 1u) &&
                    std::all_of(v.begin(), v.end(), [](double d) { return std::isfinite(d) && d >= 0; });
    if (!ok) {
      escrever(atual_ == "chanfrar" ? "Digite uma ou duas distâncias (zero ou mais)." : "O raio precisa ser um número, zero ou mais.");
      etapa_ = Etapa::Distancia;
      return;
    }
    if (atual_ == "concordar") raioConcordar_ = v[0];
    else { chanfro1_ = v[0]; chanfro2_ = v.size() > 1 ? v[1] : v[0]; }
    return;
  }
  if (s.empty()) { encerrar(); return; }
  if (atual_ == "concordar" && (opc == "R" || opc == "RAIO" || opc == "RADIUS")) { etapa_ = Etapa::Distancia; return; }
  if (atual_ == "chanfrar" && (opc == "D" || opc == "DISTANCIA" || opc == "DISTANCIAS" || opc == "DISTANCE")) { etapa_ = Etapa::Distancia; return; }
  if (atual_ == "quebrar" && objCanto_ && s == "@") { pontoCanto(cliqueCanto_); return; }
  // Um ponto digitado vale como clique (útil em roteiros e para quem prefere coordenadas).
  const auto pt = interpretarPonto(s, std::nullopt);
  if (pt.ok) { pontoCanto(pt.p); return; }
  escrever(atual_ == "aparar" || atual_ == "estender" || atual_ == "quebrar" || atual_ == "quebrarponto" ? "Clique no objeto (Enter conclui)."
                                                                                                         : "Clique nas duas linhas.");
}

void Sessao::pontoCanto(geo::Vec2 p) {
  if (atual_ == "quebrar" || atual_ == "quebrarponto") {
    if (atual_ == "quebrar" && objCanto_) {
      quebrarObjeto(*objCanto_, cliqueCanto_, p);
      return;
    }
    const auto alvo = objetoEm(p);
    if (!alvo) { escrever("Nenhum objeto neste ponto."); return; }
    if (atual_ == "quebrarponto") { quebrarObjeto(*alvo, p, p); return; }
    objCanto_ = alvo;
    cliqueCanto_ = p;
    return;
  }
  const auto id = objetoEm(p);
  if (!id) { escrever("Nenhum objeto neste ponto."); return; }
  const doc::Entidade alvo = *doc_.procurar(*id);  // cópia: o documento muda logo abaixo

  if (atual_ == "aparar" || atual_ == "estender") {
    // Arestas: os objetos visíveis (inclusive em camada travada, que não se edita mas corta).
    std::vector<const doc::Geometria*> arestas;
    auto juntar = [&](const doc::Entidade& e) {
      const doc::Camada* c = doc_.camada(e.camada);
      if (e.id != *id && (!c || c->visivel)) arestas.push_back(&e.g);
    };
    if (atual_ == "aparar") {
      doc_.naRegiao(doc::caixa(alvo.g), juntar);  // só corta quem cruza a caixa do objeto
    } else {
      for (const auto& e : doc_.entidades()) juntar(e);
    }
    if (atual_ == "estender") {
      const auto g = doc::estender(alvo.g, p, arestas);
      if (!g) { escrever("Nenhum limite alcançado por esta ponta."); return; }
      doc_.iniciar("Estender");
      doc_.substituir(*id, *g);
      doc_.confirmar();
      return;
    }
    if (std::holds_alternative<doc::Ponto>(alvo.g) || std::holds_alternative<doc::Texto>(alvo.g)) {
      escrever(std::string(doc::nomeTipo(alvo.g)) + " não se apara.");
      return;
    }
    const auto r = doc::aparar(alvo.g, p, arestas);
    if (!r.mudou) { escrever("Nada a aparar aqui (o círculo e a polilinha fechada precisam de dois cortes)."); return; }
    doc_.iniciar("Aparar");
    if (r.pedacos.empty()) {
      doc_.remover(*id);
    } else {
      doc_.substituir(*id, r.pedacos[0]);
      for (size_t i = 1; i < r.pedacos.size(); ++i) {
        doc::Entidade c = alvo;
        c.g = r.pedacos[i];
        ultimaCriada_ = doc_.adicionar(std::move(c));
      }
    }
    doc_.confirmar();
    return;
  }

  // Polilinha clicada primeiro: todos os vértices dela (como a opção Polilinha do AutoCAD).
  if (const auto* pl = std::get_if<doc::Polilinha>(&alvo.g); pl && !objCanto_) {
    const bool conc = atual_ == "concordar";
    if (conc && raioConcordar_ <= 0) { escrever("Defina um raio maior que zero (R) para concordar a polilinha."); return; }
    const auto r = conc ? doc::concordarPolilinha(*pl, raioConcordar_) : doc::chanfrarPolilinha(*pl, chanfro1_, chanfro2_);
    if (r.feitos == 0) {
      escrever(r.semEspaco ? "Nenhum vértice comporta " + std::string(conc ? "esse raio." : "essas distâncias.")
                           : "A polilinha não tem vértices entre trechos retos.");
      return;
    }
    doc_.iniciar(conc ? "Concordar polilinha" : "Chanfrar polilinha");
    doc_.substituir(*id, r.p);
    doc_.confirmar();
    escrever(std::to_string(r.feitos) + (r.feitos == 1 ? " vértice " : " vértices ") + (conc ? "concordado" : "chanfrado") +
             (r.feitos == 1 ? "." : "s.") +
             (r.semEspaco ? " " + std::to_string(r.semEspaco) + " sem espaço para " + (conc ? "o raio." : "as distâncias.") : ""));
    encerrar();
    return;
  }
  // Concordar e chanfrar: duas linhas.
  if (!std::holds_alternative<doc::Linha>(alvo.g)) { escrever("Concordar e chanfrar: duas linhas, ou uma polilinha (todos os vértices)."); return; }
  if (!objCanto_) {
    objCanto_ = id;
    cliqueCanto_ = p;
    return;
  }
  if (*objCanto_ == *id) { escrever("Escolha uma segunda linha, diferente da primeira."); return; }
  const doc::Entidade* primeira = doc_.procurar(*objCanto_);
  if (!primeira) { objCanto_.reset(); return; }
  const auto& la = std::get<doc::Linha>(primeira->g);
  const auto& lb = std::get<doc::Linha>(alvo.g);
  const bool conc = atual_ == "concordar";
  const auto k = conc ? doc::concordarLinhas(la, cliqueCanto_, lb, p, raioConcordar_)
                      : doc::chanfrarLinhas(la, cliqueCanto_, lb, p, chanfro1_, chanfro2_);
  if (!k) {
    escrever(conc ? "Não dá para concordar: as linhas são paralelas ou o raio não cabe."
                  : "Não dá para chanfrar: as linhas são paralelas ou as distâncias não cabem.");
    objCanto_.reset();
    return;
  }
  const doc::Id idA = *objCanto_;
  doc::Entidade lig = *primeira;
  doc_.iniciar(conc ? "Concordar" : "Chanfrar");
  doc_.substituir(idA, k->a);
  doc_.substituir(*id, k->b);
  if (k->ligacao) {
    lig.g = *k->ligacao;
    lig.atributos.clear();
    ultimaCriada_ = doc_.adicionar(std::move(lig));
  }
  doc_.confirmar();
  encerrar();
}

void Sessao::quebrarObjeto(doc::Id id, geo::Vec2 p1, geo::Vec2 p2) {
  const doc::Entidade* e = doc_.procurar(id);
  if (!e) { encerrar(); return; }
  const doc::Entidade alvo = *e;
  const auto r = doc::quebrar(alvo.g, p1, p2);
  if (!r.mudou) {
    escrever(std::holds_alternative<doc::Circulo>(alvo.g) && geo::quase(p1, p2)
                 ? "O círculo não se quebra num ponto só: dê dois pontos."
                 : "Nada a quebrar aqui (ponto na ponta do objeto, ou objeto sem traçado).");
    encerrar();
    return;
  }
  doc_.iniciar("Quebrar");
  if (r.pedacos.empty()) {
    doc_.remover(id);
  } else {
    doc_.substituir(id, r.pedacos[0]);
    for (size_t i = 1; i < r.pedacos.size(); ++i) {
      doc::Entidade c = alvo;
      c.g = r.pedacos[i];
      ultimaCriada_ = doc_.adicionar(std::move(c));
    }
  }
  doc_.confirmar();
  escrever(r.pedacos.size() == 2 ? "Objeto quebrado em dois." : r.pedacos.empty() ? "O objeto saiu inteiro." : "Trecho retirado.");
  encerrar();
}

void Sessao::desenharNorte(geo::Vec2 c) {
  // Seta de 20 mm no papel: metade esquerda vazada, direita cheia (hachurada), e a letra N em cima.
  const double k = folhaEscala / 1000, h = 20 * k;
  const geo::Vec2 topo = c + geo::Vec2{0, h / 2}, base = c - geo::Vec2{0, h / 2};
  const geo::Vec2 esq = base + geo::Vec2{-h / 4, -h / 8}, dir = base + geo::Vec2{h / 4, -h / 8};
  doc_.iniciar("Norte");
  if (!doc_.camada("CARIMBO")) doc_.definirCamada(doc::Camada{"CARIMBO", 7});
  auto add = [&](doc::Geometria g) {
    doc::Entidade e;
    e.camada = "CARIMBO";
    e.g = std::move(g);
    ultimaCriada_ = doc_.adicionar(std::move(e));
  };
  add(doc::Polilinha{{topo, esq, base}, {0, 0, 0}, true, 0});
  add(doc::Polilinha{{topo, base, dir}, {0, 0, 0}, true, 0});
  // Preenchimento da metade direita em leque, do topo até a base (sem depender da hachura).
  for (int i = 1; i < 8; ++i) add(doc::Linha{topo, base + (dir - base) * (i / 8.0), 0, 0});
  add(doc::Texto{topo + geo::Vec2{-2 * k, 2 * k}, 5 * k, 0, "N"});
  doc_.confirmar();
  escrever("Norte da quadrícula (UTM) desenhado com 20 mm no papel em 1:" + nf(folhaEscala, 0) + ", camada CARIMBO.");
}

void Sessao::desenharEscalaGrafica(geo::Vec2 o) {
  // Barra de 100 mm no papel dividida em 5 partes de valor redondo; a parte da esquerda é subdividida em 4.
  const double k = folhaEscala / 1000;
  // Cada parte vale o número redondo (1; 2; 2,5 ou 5 × 10^n m) mais perto de 20 mm no papel.
  const double alvo = 20 * k, dec = std::pow(10.0, std::floor(std::log10(alvo)));
  double passo = dec;
  for (double m : {1.0, 2.0, 2.5, 5.0, 10.0})
    if (std::abs(dec * m - alvo) < std::abs(passo - alvo)) passo = dec * m;
  const double alt = 3 * k;
  doc_.iniciar("Escala gráfica");
  if (!doc_.camada("CARIMBO")) doc_.definirCamada(doc::Camada{"CARIMBO", 7});
  auto add = [&](doc::Geometria g) {
    doc::Entidade e;
    e.camada = "CARIMBO";
    e.g = std::move(g);
    ultimaCriada_ = doc_.adicionar(std::move(e));
  };
  const int casas = passo < 1 ? 2 : (passo < 10 && std::fmod(passo, 1) != 0 ? 1 : 0);
  for (int i = 0; i < 5; ++i) {
    const double x0 = o.x + passo * i, x1 = x0 + passo;
    add(doc::Polilinha{{{x0, o.y}, {x1, o.y}, {x1, o.y + alt}, {x0, o.y + alt}}, {0, 0, 0, 0}, true, 0});
    if (i % 2 == 0)  // partes alternadas cheias, com linhas
      for (int j = 1; j < 4; ++j) add(doc::Linha{{x0, o.y + alt * j / 4}, {x1, o.y + alt * j / 4}, 0, 0});
    add(doc::Texto{{x0 - 1 * k, o.y + alt + 1.5 * k}, 2.5 * k, 0, nf(passo * i, casas)});
  }
  add(doc::Texto{{o.x + passo * 5 - 1 * k, o.y + alt + 1.5 * k}, 2.5 * k, 0, nf(passo * 5, casas) + " m"});
  add(doc::Texto{{o.x, o.y - 5 * k}, 2.5 * k, 0, "ESCALA 1:" + nf(folhaEscala, 0)});
  doc_.confirmar();
  escrever("Escala gráfica de 0 a " + nf(passo * 5, casas) + " m (5 partes de " + nf(passo, casas) + " m) em 1:" + nf(folhaEscala, 0) +
           ", camada CARIMBO.");
}

void Sessao::criarPonto(geo::Vec2 p, double z) {
  // Número seguinte ao maior "Pn" (ou "n") já usado no desenho.
  long long maior = 0;
  for (const auto& e : doc_.entidades())
    for (const auto& [k, v] : e.atributos)
      if (k == "PONTO") {
        std::string_view t = v;
        if (!t.empty() && (t[0] == 'P' || t[0] == 'p')) t.remove_prefix(1);
        long long n = 0;
        if (texto::lerInt(t, n)) maior = std::max(maior, n);
      }
  const std::string nome = "P" + std::to_string(maior + 1);
  doc::Entidade e = novaEntidade();
  e.g = doc::Ponto{p, z};
  e.atributos = {{"PONTO", nome}, {"DESCRICAO", ""}};
  doc_.iniciar("Ponto");
  ultimaCriada_ = doc_.adicionar(std::move(e));
  doc_.confirmar();
  escrever(nome + ": E " + nf(p.x, 3) + "  N " + nf(p.y, 3) + "  cota " + nf(z, 3));
  pts_.push_back(p);  // para @ relativo ao último ponto
}

void Sessao::desenharFolha(geo::Vec2 o) {
  // Formatos da série A (NBR 10068), em mm: A4 em pé, os demais deitados. Margem esquerda 25 mm (encadernação);
  // as outras 10 mm no A0 e no A1 e 7 mm do A2 ao A4.
  struct Formato { const char* nome; double l, a, margem; };
  static const Formato fs[] = {{"A0", 1189, 841, 10}, {"A1", 841, 594, 10}, {"A2", 594, 420, 7}, {"A3", 420, 297, 7}, {"A4", 210, 297, 7}};
  const Formato* f = &fs[3];
  for (const auto& x : fs) if (folhaFormato == x.nome) f = &x;
  const double k = folhaEscala / 1000;  // mm no papel → m no desenho
  auto P = [&](double x, double y) { return o + geo::Vec2{x * k, y * k}; };
  doc_.iniciar("Folha " + std::string(f->nome));
  if (!doc_.camada("FOLHA")) doc_.definirCamada(doc::Camada{"FOLHA", 7});
  if (!doc_.camada("CARIMBO")) doc_.definirCamada(doc::Camada{"CARIMBO", 7});
  auto add = [&](const char* camada, doc::Geometria g) {
    doc::Entidade e;
    e.camada = camada;
    e.g = std::move(g);
    ultimaCriada_ = doc_.adicionar(std::move(e));
  };
  auto ret = [&](const char* camada, double x0, double y0, double x1, double y1) {
    add(camada, doc::Polilinha{{P(x0, y0), P(x1, y0), P(x1, y1), P(x0, y1)}, std::vector<double>(4, 0.0), true, 0});
  };
  auto txt = [&](double x, double y, double hmm, const std::string& t) { add("CARIMBO", doc::Texto{P(x, y), hmm * k, 0, t}); };
  ret("FOLHA", 0, 0, f->l, f->a);                                   // limite do papel (linha de corte)
  ret("FOLHA", 25, f->margem, f->l - f->margem, f->a - f->margem);  // quadro
  // Carimbo de 175 × 50 mm no canto inferior direito do quadro (NBR 10582), com 4 faixas.
  const double x1 = f->l - f->margem, x0 = x1 - 175, y0 = f->margem, y1 = y0 + 50;
  ret("CARIMBO", x0, y0, x1, y1);
  for (double y : {y0 + 12, y0 + 24, y0 + 36}) add("CARIMBO", doc::Linha{P(x0, y), P(x1, y), 0, 0});
  add("CARIMBO", doc::Linha{P(x0 + 110, y0), P(x0 + 110, y0 + 24), 0, 0});
  txt(x0 + 3, y1 - 9, 5, "ALVS CAD");
  txt(x0 + 3, y0 + 28, 2.5, "TÍTULO:");
  txt(x0 + 3, y0 + 16, 2.5, "RESPONSÁVEL TÉCNICO:");
  txt(x0 + 3, y0 + 4, 2.5, "DATA:");
  txt(x0 + 113, y0 + 16, 3, "ESCALA 1:" + nf(folhaEscala, 0));
  txt(x0 + 113, y0 + 4, 3, "FOLHA " + std::string(f->nome));
  doc_.confirmar();
  escrever("Folha " + std::string(f->nome) + " em 1:" + nf(folhaEscala, 0) + ": " + nf(f->l * k, 2) + " × " + nf(f->a * k, 2) +
           " no desenho, área útil de " + nf((f->l - 25 - f->margem) * k, 2) + " × " + nf((f->a - 2 * f->margem) * k, 2) +
           " (camadas FOLHA e CARIMBO). Exporte em PDF no mesmo formato.");
}

void Sessao::rotularSegmentos() {
  struct Lado { geo::Vec2 a, b; };
  std::vector<Lado> lados;
  geo::Caixa cx;
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e) continue;
    if (const auto* l = std::get_if<doc::Linha>(&e->g)) lados.push_back({l->a, l->b});
    else if (const auto* pl = std::get_if<doc::Polilinha>(&e->g)) {
      const size_t n = pl->v.size(), trechos = n < 2 ? 0 : (pl->fechada ? n : n - 1);
      for (size_t i = 0; i < trechos; ++i)
        if (i >= pl->bulge.size() || std::abs(pl->bulge[i]) < 1e-12) lados.push_back({pl->v[i], pl->v[(i + 1) % n]});
    }
  }
  std::erase_if(lados, [](const Lado& l) { return geo::quase(l.a, l.b); });
  if (lados.empty()) { escrever("Nenhum lado reto na seleção: AZDIST escreve em linhas e polilinhas."); encerrar(); return; }
  for (const auto& l : lados) { cx.incluir(l.a); cx.incluir(l.b); }
  double h = azdistAltura;
  if (!(h > 0)) h = std::max(std::max(cx.max.x - cx.min.x, cx.max.y - cx.min.y) / 250, 0.1);
  doc_.iniciar("Azimutes e distâncias");
  if (!doc_.camada("AZIMUTES DISTANCIAS")) doc_.definirCamada(doc::Camada{"AZIMUTES DISTANCIAS", 2});
  auto add = [&](geo::Vec2 p, double rot, const std::string& t) {
    doc::Entidade e;
    e.camada = "AZIMUTES DISTANCIAS";
    e.g = doc::Texto{p, h, rot, t};
    ultimaCriada_ = doc_.adicionar(std::move(e));
  };
  auto largura = [&](const std::string& t) {
    size_t n = 0;
    for (unsigned char c : t) n += (c & 0xC0) != 0x80;
    return 0.7 * h * double(n);  // largura aproximada do texto
  };
  for (const auto& l : lados) {
    const double az = geo::azimute(l.a, l.b), dist = geo::distancia(l.a, l.b);
    std::string ang;
    if (azdistRumo) {
      const auto r = geo::rumoDe(az);
      ang = geo::gms(r.angulo) + " " + r.quadrante;
    } else {
      ang = "Az " + geo::gms(az);
    }
    const std::string d = nf(dist, 2) + " m";
    // Texto paralelo ao lado e sempre legível (girado entre −90° e 90°), centrado no meio do lado:
    // o ângulo em cima e a distância embaixo.
    double rot = geo::graus(std::atan2(l.b.y - l.a.y, l.b.x - l.a.x));
    if (rot > 90 + 1e-9) rot -= 180;
    else if (rot <= -90 + 1e-9) rot += 180;
    const geo::Vec2 u{std::cos(geo::rad(rot)), std::sin(geo::rad(rot))}, nrm{-u.y, u.x};
    const geo::Vec2 m = (l.a + l.b) * 0.5;
    add(m - u * (largura(ang) / 2) + nrm * (h * 0.4), rot, ang);
    add(m - u * (largura(d) / 2) - nrm * (h * 1.4), rot, d);
  }
  doc_.confirmar();
  escrever(std::to_string(lados.size()) + (lados.size() == 1 ? " lado rotulado" : " lados rotulados") + " com " +
           (azdistRumo ? "rumo" : "azimute") + " e distância, na camada AZIMUTES DISTANCIAS (texto de " + nf(h, 2) + ").");
  encerrar();
}

geo::Aneis Sessao::regiaoNoPonto(geo::Vec2 p) const {
  // Tudo o que é linha nas camadas ligadas entra como borda (textos e pontos não fecham área).
  geo::Aneis linhas;
  for (const auto& e : doc_.entidades()) {
    const doc::Camada* c = doc_.camada(e.camada);
    if ((c && !c->visivel) || std::holds_alternative<doc::Texto>(e.g) || std::holds_alternative<doc::Ponto>(e.g)) continue;
    if (doc::contornoFechado(e.g)) {
      auto v = doc::poligonoDe(e.g);
      if (v.size() >= 3) { v.push_back(v.front()); linhas.push_back(std::move(v)); }
    } else {
      for (auto& t : doc::tracado(e.g))
        if (t.size() >= 2) linhas.push_back(std::move(t));
    }
  }
  return geo::regiaoFechadaEm(linhas, p);
}

void Sessao::criarContorno(geo::Vec2 p) {
  const auto r = regiaoNoPonto(p);
  if (r.empty()) { escrever("Esse ponto não está numa área fechada (as linhas precisam se encontrar)."); return; }
  doc_.iniciar("Contorno");
  for (const auto& anel : r) {
    doc::Entidade x = novaEntidade();
    doc::Polilinha pl;
    pl.v = anel;
    pl.bulge.assign(anel.size(), 0.0);
    pl.fechada = true;
    x.g = std::move(pl);
    ultimaCriada_ = doc_.adicionar(std::move(x));
  }
  doc_.confirmar();
  double perimetro = 0;
  for (size_t i = 0; i < r[0].size(); ++i) perimetro += geo::distancia(r[0][i], r[0][(i + 1) % r[0].size()]);
  escrever("Contorno com " + std::to_string(r[0].size()) + " v\xC3\xA9rtices: \xC3\xA1rea " + nf(geo::areaAneis(r), 2) + " m\xC2\xB2, per\xC3\xADmetro " +
           nf(perimetro, 2) + " m" +
           (r.size() > 1 ? " (" + std::to_string(r.size() - 1) + (r.size() == 2 ? " ilha descontada)." : " ilhas descontadas).") : "."));
}

void Sessao::editarVertice(geo::Vec2 p, bool incluir) {
  // Polilinha editável mais perto do clique (dentro da tolerância); para tirar, o vértice mais perto.
  geo::Caixa busca;
  busca.incluir(p - geo::Vec2{tolerancia, tolerancia});
  busca.incluir(p + geo::Vec2{tolerancia, tolerancia});
  std::optional<doc::Id> alvo;
  size_t indice = 0;
  double dMelhor = tolerancia;
  doc_.naRegiao(busca, [&](const doc::Entidade& e) {
    const auto* pl = std::get_if<doc::Polilinha>(&e.g);
    if (!pl || !editavel(e)) return;
    if (incluir) {
      const double d = doc::distancia(p, e.g);
      if (d <= dMelhor) { dMelhor = d; alvo = e.id; }
      return;
    }
    for (size_t i = 0; i < pl->v.size(); ++i) {
      const double d = geo::distancia(p, pl->v[i]);
      if (d <= dMelhor) { dMelhor = d; alvo = e.id; indice = i; }
    }
  });
  if (!alvo) {
    escrever(incluir ? "Nenhuma polilinha neste ponto." : "Nenhum v\xC3\xA9rtice de polilinha neste ponto.");
    return;
  }
  const auto& pl = std::get<doc::Polilinha>(doc_.procurar(*alvo)->g);
  const auto novo = incluir ? doc::incluirVertice(pl, p) : doc::tirarVertice(pl, indice);
  if (!novo) {
    escrever(incluir ? "Aqui n\xC3\xA3o d\xC3\xA1: o trecho \xC3\xA9 curvo ou o ponto cai num v\xC3\xA9rtice que j\xC3\xA1 existe."
                     : (pl.fechada ? "A polilinha fechada precisa de pelo menos 3 v\xC3\xA9rtices." : "A polilinha precisa de pelo menos 2 v\xC3\xA9rtices."));
    return;
  }
  doc_.iniciar(incluir ? "Incluir v\xC3\xA9rtice" : "Tirar v\xC3\xA9rtice");
  doc_.substituir(*alvo, *novo);
  doc_.confirmar();
  escrever(std::string(incluir ? "V\xC3\xA9rtice inclu\xC3\xAD""do" : "V\xC3\xA9rtice tirado") + ": a polilinha tem agora " +
           std::to_string(novo->v.size()) + " v\xC3\xA9rtices" +
           (novo->fechada ? " e \xC3\xA1rea " + nf(std::abs(doc::areaDe(*novo)), 3) : "") + ".");
}

void Sessao::criarChamada(const std::string& conteudo) {
  // Chamada (LEADER): seta fechada na ponta, linha até o cotovelo, patamar horizontal e o texto ao lado.
  const geo::Vec2 ponta = pts_[0], cotovelo = pts_[1];
  const double h = textoAltura;
  const geo::Vec2 dir = geo::unitario(cotovelo - ponta), normal{-dir.y, dir.x};
  const double comprSeta = std::min(h, geo::distancia(ponta, cotovelo) / 2), meiaLargura = comprSeta / 6;
  const geo::Vec2 baseSeta = ponta + dir * comprSeta;
  const double lado = cotovelo.x >= ponta.x ? 1 : -1;  // o patamar segue para o lado em que está o texto
  const geo::Vec2 fimPatamar = cotovelo + geo::Vec2{lado * h, 0};
  // Largura aproximada do texto (0,6 × altura por letra) para alinhar pela direita quando ele fica à esquerda.
  size_t letras = 0;
  for (unsigned char c : conteudo) letras += (c & 0xC0) != 0x80;
  const double largura = 0.6 * h * double(letras);
  const geo::Vec2 insercao = lado > 0 ? fimPatamar + geo::Vec2{0.5 * h, -0.5 * h} : fimPatamar + geo::Vec2{-0.5 * h - largura, -0.5 * h};
  doc_.iniciar("Chamada");
  auto adicionar = [&](doc::Geometria g) {
    doc::Entidade e = novaEntidade();
    e.g = std::move(g);
    ultimaCriada_ = doc_.adicionar(std::move(e));
  };
  adicionar(doc::Polilinha{{ponta, baseSeta + normal * meiaLargura, baseSeta - normal * meiaLargura}, std::vector<double>(3, 0.0), true, 0});
  adicionar(doc::Polilinha{{baseSeta, cotovelo, fimPatamar}, std::vector<double>(3, 0.0), false, 0});
  adicionar(doc::Texto{insercao, h, 0, conteudo});
  doc_.confirmar();
  escrever("Chamada criada: " + conteudo);
}

void Sessao::rotularAngulosInternos() {
  // Ângulo interno em cada vértice das polilinhas fechadas (só trechos retos), escrito por dentro, na bissetriz,
  // na camada ANGULOS. Confere a soma com (n − 2) × 180°.
  const double h = textoAltura;
  size_t poligonos = 0, comArco = 0, rotulos = 0;
  std::vector<std::pair<doc::Id, doc::Polilinha>> alvos;
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    const auto* p = e ? std::get_if<doc::Polilinha>(&e->g) : nullptr;
    if (!p || !p->fechada || p->v.size() < 3) continue;
    if (std::any_of(p->bulge.begin(), p->bulge.end(), [](double b) { return b != 0; })) { ++comArco; continue; }
    alvos.emplace_back(id, *p);
  }
  if (alvos.empty()) {
    escrever(std::string("Selecione pol\xC3\xADgonos fechados (polilinhas fechadas de trechos retos).") +
             (comArco ? " " + std::to_string(comArco) + " com arcos ficaram de fora." : ""));
    selecao_.clear();
    encerrar();
    return;
  }
  if (!doc_.camada("ANGULOS")) doc_.definirCamada(doc::Camada{"ANGULOS", 3});
  doc_.iniciar("\xC3\x82ngulos internos");
  for (const auto& [id, p] : alvos) {
    const size_t n = p.v.size();
    const bool antiHorario = geo::areaAssinada(p.v) > 0;
    double soma = 0;
    for (size_t i = 0; i < n; ++i) {
      const geo::Vec2 v = p.v[i], u = p.v[(i + n - 1) % n] - v, w = p.v[(i + 1) % n] - v;
      if (geo::norma(u) == 0 || geo::norma(w) == 0) continue;
      // No sentido anti-horário o interior fica à esquerda: o ângulo vai de w (próximo) até u (anterior).
      const geo::Vec2 de = antiHorario ? w : u, ate = antiHorario ? u : w;
      double ang = std::atan2(geo::vetorial(de, ate), geo::escalar(de, ate));
      if (ang < 0) ang += 2 * geo::PI;
      soma += geo::graus(ang);
      const geo::Vec2 bissetriz = geo::girar(geo::unitario(de), ang / 2);
      const std::string txt = geo::gms(geo::graus(ang));
      // Centro do texto na bissetriz, por dentro, longe o bastante para a caixa do texto não tocar os lados
      // (raio da caixa ÷ seno da metade do ângulo), sem passar de 45% do lado mais curto.
      size_t letras = 0;
      for (unsigned char c : txt) letras += (c & 0xC0) != 0x80;
      const double raio = std::hypot(0.3 * h * double(letras), 0.5 * h) + 0.2 * h;
      const double dist = std::min(std::max(2 * h, raio / std::max(std::sin(ang / 2), 0.05)), 0.45 * std::min(geo::norma(u), geo::norma(w)));
      const geo::Vec2 centro = v + bissetriz * dist;
      doc::Entidade e = novaEntidade();
      e.camada = "ANGULOS";
      e.cor = doc::COR_DA_CAMADA;
      e.g = doc::Texto{centro - geo::Vec2{0.3 * h * double(letras), 0.5 * h}, h, 0, txt};
      ultimaCriada_ = doc_.adicionar(std::move(e));
      ++rotulos;
    }
    ++poligonos;
    const double esperado = (double(n) - 2) * 180;
    escrever("Pol\xC3\xADgono de " + std::to_string(n) + " v\xC3\xA9rtices: soma dos \xC3\xA2ngulos internos " + geo::gms(soma) + " (devia ser " +
             geo::gms(esperado) + ")" + (std::abs(soma - esperado) > 1e-6 ? " \xE2\x80\x94 confira: o contorno se cruza." : "."));
  }
  doc_.confirmar();
  escrever(std::to_string(rotulos) + " \xC3\xA2ngulos escritos na camada ANGULOS" +
           (comArco ? "; " + std::to_string(comArco) + " pol\xC3\xADgono(s) com arcos ficaram de fora." : "."));
  selecao_.clear();
  encerrar();
}

void Sessao::quebrarNasIntersecoes() {
  // Cada linha, arco e polilinha aberta é quebrada onde cruza ou toca outro objeto da seleção
  // (como o BREAKALL das Express Tools). Círculos e contornos fechados servem de corte, mas ficam inteiros.
  std::vector<doc::Entidade> objs;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id)) objs.push_back(*e);
  auto quebravel = [](const doc::Geometria& g) {
    if (std::holds_alternative<doc::Linha>(g) || std::holds_alternative<doc::Arco>(g)) return true;
    const auto* p = std::get_if<doc::Polilinha>(&g);
    return p && !p->fechada;
  };
  size_t objetosQuebrados = 0, pedacosNovos = 0;
  doc_.iniciar("Quebrar nas interse\xC3\xA7\xC3\xB5""es");
  for (size_t i = 0; i < objs.size(); ++i) {
    if (!quebravel(objs[i].g)) continue;
    std::vector<geo::Vec2> pontos;
    for (size_t j = 0; j < objs.size(); ++j)
      if (j != i)
        for (const auto& x : doc::intersecoes(objs[i].g, objs[j].g)) pontos.push_back(x);
    std::vector<doc::Geometria> pedacos{objs[i].g};
    for (const auto& x : pontos) {
      for (size_t k = 0; k < pedacos.size(); ++k) {
        if (doc::distancia(x, pedacos[k]) > 1e-7) continue;
        const auto r = doc::quebrar(pedacos[k], x, x);
        if (!r.mudou || r.pedacos.size() != 2) continue;  // ponto na ponta: não corta
        pedacos[k] = r.pedacos[0];
        pedacos.insert(pedacos.begin() + long(k) + 1, r.pedacos[1]);
        break;
      }
    }
    if (pedacos.size() < 2) continue;
    doc_.substituir(objs[i].id, pedacos[0]);
    for (size_t k = 1; k < pedacos.size(); ++k) {
      doc::Entidade c = objs[i];
      c.g = pedacos[k];
      ultimaCriada_ = doc_.adicionar(std::move(c));
    }
    ++objetosQuebrados;
    pedacosNovos += pedacos.size() - 1;
  }
  doc_.confirmar();
  escrever(objetosQuebrados == 0 ? std::string("Nenhuma interse\xC3\xA7\xC3\xA3o fora das pontas: nada foi quebrado.")
                                 : std::to_string(objetosQuebrados) + (objetosQuebrados == 1 ? " objeto quebrado" : " objetos quebrados") +
                                       " nas interse\xC3\xA7\xC3\xB5""es; " + std::to_string(pedacosNovos) + " peda\xC3\xA7o(s) novo(s).");
  selecao_.clear();
  encerrar();
}

void Sessao::mudarAlturaTextos() {
  // Muda só a altura: o ponto de inserção e a rotação ficam (como o SCALETEXT do AutoCAD com base "Existente").
  size_t n = 0, outros = 0;
  doc_.iniciar("Altura do texto");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    const auto* t = e ? std::get_if<doc::Texto>(&e->g) : nullptr;
    if (!t) { ++outros; continue; }
    if (t->altura == alturaTextoNova) continue;
    doc::Texto novo = *t;
    novo.altura = alturaTextoNova;
    doc_.substituir(id, novo);
    ++n;
  }
  doc_.confirmar();
  escrever(n == 0 ? "Nenhum texto mudou (j\xC3\xA1 estavam com altura " + nf(alturaTextoNova, 3) + " ou n\xC3\xA3o h\xC3\xA1 textos na sele\xC3\xA7\xC3\xA3o)."
                  : std::to_string(n) + (n == 1 ? " texto passou" : " textos passaram") + " para a altura " + nf(alturaTextoNova, 3) + "." +
                        (outros ? " " + std::to_string(outros) + " objeto(s) que n\xC3\xA3o s\xC3\xA3o texto ficaram como estavam." : ""));
  selecao_.clear();
  encerrar();
}

void Sessao::mudarRotacaoTextos() {
  // Muda só a rotação dos textos selecionados (o ponto de inserção fica), como o "Rotation" do Properties do AutoCAD.
  size_t n = 0;
  doc_.iniciar("Rota\xC3\xA7\xC3\xA3o do texto");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    const auto* t = e ? std::get_if<doc::Texto>(&e->g) : nullptr;
    if (!t || t->rotacao == rotacaoTextoNova_) continue;
    doc::Texto novo = *t;
    novo.rotacao = rotacaoTextoNova_;
    doc_.substituir(id, novo);
    ++n;
  }
  doc_.confirmar();
  escrever(n == 0 ? std::string("Nenhum texto mudou.") : std::to_string(n) + (n == 1 ? " texto girado para " : " textos girados para ") + nf(rotacaoTextoNova_, 3) + "\xC2\xB0.");
  selecao_.clear();
  encerrar();
}

void Sessao::trocarCaixaTextos(bool paraMaiuscula) {
  // Como o TCASE do AutoCAD: passa os textos selecionados para maiúsculas (ou minúsculas), mantendo os acentos.
  size_t n = 0;
  doc_.iniciar(paraMaiuscula ? "Mai\xC3\xBAsculas" : "Min\xC3\xBAsculas");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    const auto* t = e ? std::get_if<doc::Texto>(&e->g) : nullptr;
    if (!t) continue;
    doc::Texto novo = *t;
    novo.conteudo = paraMaiuscula ? texto::maiuscula(t->conteudo) : texto::minuscula(t->conteudo);
    if (novo.conteudo == t->conteudo) continue;
    doc_.substituir(id, novo);
    ++n;
  }
  doc_.confirmar();
  escrever(n == 0 ? std::string("Nenhum texto mudou.") : std::to_string(n) + (n == 1 ? " texto mudou." : " textos mudaram."));
  selecao_.clear();
  encerrar();
}

void Sessao::mudarElevacao() {
  const double z = elevacaoNova;
  size_t n = 0, outros = 0;
  doc_.iniciar("Eleva\xC3\xA7\xC3\xA3o");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e) continue;
    if (const auto* q = std::get_if<doc::Ponto>(&e->g)) {
      if (q->z == z) continue;
      doc_.substituir(id, doc::Ponto{q->p, z});
    } else if (const auto* l = std::get_if<doc::Linha>(&e->g)) {
      if (l->za == z && l->zb == z) continue;
      doc_.substituir(id, doc::Linha{l->a, l->b, z, z});
    } else if (const auto* pl = std::get_if<doc::Polilinha>(&e->g)) {
      if (pl->elevacao == z) continue;
      doc::Polilinha novo = *pl;
      novo.elevacao = z;
      doc_.substituir(id, novo);
    } else {
      ++outros;
      continue;
    }
    ++n;
  }
  doc_.confirmar();
  escrever(std::to_string(n) + (n == 1 ? " objeto passou" : " objetos passaram") + " para a cota " + nf(z, 3) + "." +
           (outros ? " " + std::to_string(outros) + " objeto(s) sem cota (c\xC3\xADrculo, arco, texto...) ficaram como estavam." : ""));
  selecao_.clear();
  encerrar();
}

void Sessao::copiarParaCamada() {
  const std::string& nome = copiarCamadaDestino_;
  const doc::Camada* c = doc_.camada(nome);
  if (c && c->travada) { escrever("A camada " + nome + " est\xC3\xA1 travada: destrave com LA DESTRAVA " + nome + "."); selecao_.clear(); encerrar(); return; }
  const bool nova = !c;
  if (nova) doc_.definirCamada(doc::Camada{nome, 7, true, false});
  std::vector<doc::Entidade> copias;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id)) {
      doc::Entidade x = *e;
      x.id = 0;
      x.camada = nome;
      copias.push_back(std::move(x));
    }
  doc_.iniciar("Copiar para camada");
  for (auto& x : copias) ultimaCriada_ = doc_.adicionar(std::move(x));
  doc_.confirmar();
  escrever(std::to_string(copias.size()) + (copias.size() == 1 ? " objeto copiado" : " objetos copiados") + " para a camada " + nome +
           (nova ? " (criada agora)." : "."));
  selecao_.clear();
  encerrar();
}

void Sessao::abrirPolilinhas() {
  // O trecho de fechamento continua desenhado: o primeiro vértice entra de novo no fim (com o bojo dele, se era arco).
  size_t n = 0, outros = 0;
  doc_.iniciar("Abrir polilinha");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    const auto* pl = e ? std::get_if<doc::Polilinha>(&e->g) : nullptr;
    if (!pl || !pl->fechada || pl->v.size() < 2) { ++outros; continue; }
    doc::Polilinha novo = *pl;
    novo.bulge.resize(novo.v.size(), 0.0);
    novo.v.push_back(novo.v.front());
    novo.bulge.push_back(0.0);
    novo.fechada = false;
    doc_.substituir(id, novo);
    ++n;
  }
  doc_.confirmar();
  escrever(n == 0 ? "Nenhuma polilinha fechada na sele\xC3\xA7\xC3\xA3o."
                  : std::to_string(n) + (n == 1 ? " polilinha aberta" : " polilinhas abertas") + " (o desenho n\xC3\xA3o muda; a \xC3\xA1rea deixa de contar)." +
                        (outros ? " " + std::to_string(outros) + " objeto(s) ficaram como estavam." : ""));
  selecao_.clear();
  encerrar();
}

void Sessao::fecharPolilinhas() {
  size_t n = 0, outros = 0;
  doc_.iniciar("Fechar polilinha");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    const auto* pl = e ? std::get_if<doc::Polilinha>(&e->g) : nullptr;
    if (!pl || pl->fechada) { ++outros; continue; }
    doc::Polilinha novo = *pl;
    novo.bulge.resize(novo.v.size(), 0.0);
    // Último vértice em cima do primeiro (comum em GIS e GPS): vira o próprio fechamento.
    if (novo.v.size() >= 2 && geo::quase(novo.v.front(), novo.v.back())) {
      novo.v.pop_back();
      novo.bulge.pop_back();
    }
    if (novo.v.size() < 3) { ++outros; continue; }
    novo.bulge.back() = 0;  // o trecho de fechamento é reto
    novo.fechada = true;
    doc_.substituir(id, novo);
    ++n;
  }
  doc_.confirmar();
  escrever(n == 0 ? "Nenhuma polilinha aberta com 3 v\xC3\xA9rtices ou mais na sele\xC3\xA7\xC3\xA3o."
                  : std::to_string(n) + (n == 1 ? " polilinha fechada" : " polilinhas fechadas") + "." +
                        (outros ? " " + std::to_string(outros) + " objeto(s) ficaram como estavam." : ""));
  selecao_.clear();
  encerrar();
}

void Sessao::incrementarTextos() {
  // Renumera: soma n ao último número inteiro de cada texto selecionado ("Lote 7" → "Lote 8").
  size_t n = 0, sem = 0;
  doc_.iniciar("Incrementar");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    const auto* t = e ? std::get_if<doc::Texto>(&e->g) : nullptr;
    if (!t) continue;
    doc::Texto novo = *t;
    if (!texto::somarAoUltimoInteiro(novo.conteudo, incrementarPor_)) { ++sem; continue; }
    doc_.substituir(id, novo);
    ++n;
  }
  doc_.confirmar();
  escrever(std::to_string(n) + (n == 1 ? " texto renumerado." : " textos renumerados.") +
           (sem ? " " + std::to_string(sem) + " sem n\xC3\xBAmero ficaram como estavam." : ""));
  selecao_.clear();
  encerrar();
}

void Sessao::somarTextos() {
  // Soma o último número de cada texto selecionado (áreas, volumes, cotas), no padrão brasileiro ou com ponto.
  double soma = 0;
  size_t n = 0, semNumero = 0;
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    const auto* t = e ? std::get_if<doc::Texto>(&e->g) : nullptr;
    if (!t) continue;
    double v = 0;
    if (texto::ultimoNumero(t->conteudo, v)) { soma += v; ++n; }
    else ++semNumero;
  }
  if (n == 0) { escrever("Nenhum texto selecionado tem n\xC3\xBAmero para somar."); encerrar(); return; }
  somaTextos_ = soma;
  escrever("Soma: " + texto::numeroBR(soma, 2) + " (" + std::to_string(n) + (n == 1 ? " texto" : " textos") +
           (semNumero ? "; " + std::to_string(semNumero) + " sem n\xC3\xBAmero ficaram de fora" : "") + ").");
  selecao_.clear();
  etapa_ = Etapa::Pontos;
}

void Sessao::contarSelecao() {
  // camada → (tipo → quantidade), em ordem alfabética.
  std::map<std::string, std::map<std::string, size_t>> por;
  size_t total = 0;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id)) {
      ++por[e->camada][doc::nomeTipo(e->g)];
      ++total;
    }
  escrever(std::to_string(total) + (total == 1 ? " objeto selecionado:" : " objetos selecionados:"));
  for (const auto& [camada, tipos] : por) {
    size_t n = 0;
    std::string partes;
    for (const auto& [tipo, q] : tipos) {
      n += q;
      partes += (partes.empty() ? "" : ", ") + tipo + ": " + std::to_string(q);
    }
    escrever("  " + camada + ": " + std::to_string(n) + " (" + partes + ")");
  }
  // A seleção fica: dá para contar e em seguida mover, apagar ou mudar a camada.
  const auto manter = selecao_;
  encerrar();
  selecao_ = manter;
}

void Sessao::isolarCamadas() {
  std::set<std::string> manter;
  std::string primeira;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id)) {
      if (manter.empty()) primeira = e->camada;
      manter.insert(e->camada);
    }
  size_t n = 0;
  for (const auto& [nome, c] : doc_.camadas()) {
    if (manter.count(nome) || !c.visivel) continue;
    if (std::find(camadasIsoladas_.begin(), camadasIsoladas_.end(), nome) == camadasIsoladas_.end()) camadasIsoladas_.push_back(nome);
    ++n;
  }
  for (const auto& nome : camadasIsoladas_)
    if (const auto* c = doc_.camada(nome); c && c->visivel && !manter.count(nome)) {
      doc::Camada x = *c;
      x.visivel = false;
      doc_.definirCamada(x);
    }
  // A camada atual precisa continuar à vista: passa a ser a do primeiro objeto selecionado.
  if (!manter.empty() && !manter.count(camadaAtual)) camadaAtual = primeira;
  std::string lista;
  for (const auto& nome : manter) lista += (lista.empty() ? "" : ", ") + nome;
  escrever(n == 0 ? "Nenhuma camada a desligar: s\xC3\xB3 " + lista + " j\xC3\xA1 est\xC3\xA1(\xC3\xA3o) vis\xC3\xADvel(is)."
                  : "Isolada(s): " + lista + ". " + std::to_string(n) + (n == 1 ? " camada desligada" : " camadas desligadas") + " (DESISOLAR religa).");
  selecao_.clear();
  encerrar();
}

void Sessao::simplificarSelecao() {
  // Só polilinhas de segmentos retos (com arcos, o desenho mudaria de forma).
  size_t n = 0, comArco = 0, antes = 0, depois = 0;
  doc_.iniciar("Simplificar");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    const auto* p = e ? std::get_if<doc::Polilinha>(&e->g) : nullptr;
    if (!p) continue;
    if (std::any_of(p->bulge.begin(), p->bulge.end(), [](double b) { return b != 0; })) { ++comArco; continue; }
    auto v = geo::simplificar(p->v, simplificarTolerancia, p->fechada);
    if (v.size() >= p->v.size()) continue;
    antes += p->v.size();
    depois += v.size();
    doc::Polilinha q = *p;
    q.bulge.assign(v.size(), 0.0);
    q.v = std::move(v);
    doc_.substituir(id, q);
    ++n;
  }
  doc_.confirmar();
  if (n == 0)
    escrever("Nada a simplificar com toler\xC3\xA2ncia de " + nf(simplificarTolerancia, 3) + " (s\xC3\xB3 polilinhas sem arcos)." +
             (comArco ? " " + std::to_string(comArco) + " com arcos ficaram como estavam." : ""));
  else
    escrever(std::to_string(n) + (n == 1 ? " polilinha simplificada: " : " polilinhas simplificadas: ") + std::to_string(antes) + " \xE2\x86\x92 " +
             std::to_string(depois) + " v\xC3\xA9rtices (toler\xC3\xA2ncia " + nf(simplificarTolerancia, 3) + ")." +
             (comArco ? " " + std::to_string(comArco) + " com arcos ficaram como estavam." : ""));
  selecao_.clear();
  encerrar();
}

void Sessao::copiarPropriedades(doc::Id modelo) {
  // Camada e cor do modelo; se modelo e destino forem textos, também a altura.
  const auto* m = doc_.procurar(modelo);
  if (!m) return;
  const doc::Entidade mod = *m;
  const auto* tm = std::get_if<doc::Texto>(&mod.g);
  size_t n = 0;
  doc_.iniciar("Copiar propriedades");
  for (doc::Id id : lotesSobrepor_) {
    const auto* e = doc_.procurar(id);
    if (!e || id == modelo) continue;
    if (const auto* t = std::get_if<doc::Texto>(&e->g); t && tm && t->altura != tm->altura) {
      doc::Texto novo = *t;
      novo.altura = tm->altura;
      doc_.substituir(id, novo);
    }
    doc_.mudarPropriedades(id, mod.camada, mod.cor);
    ++n;
  }
  doc_.confirmar();
  escrever(std::to_string(n) + (n == 1 ? " objeto mudou" : " objetos mudaram") + " para a camada " + mod.camada + ", cor " +
           (mod.cor == doc::COR_DA_CAMADA ? std::string("da camada") : std::to_string(mod.cor)) + (tm ? ", altura de texto " + nf(tm->altura, 2) : "") + ".");
  encerrar();
}

void Sessao::alinhar(bool escalar) {
  // Leva o 1º ponto de origem ao 1º de destino e gira para a direção origem→origem 2 virar destino→destino 2.
  const geo::Vec2 o1 = pts_[0], d1 = pts_[1], o2 = pts_[2], d2 = pts_[3];
  const double ang = std::atan2(d2.y - d1.y, d2.x - d1.x) - std::atan2(o2.y - o1.y, o2.x - o1.x);
  const double f = escalar ? geo::distancia(d1, d2) / geo::distancia(o1, o2) : 1.0;
  doc::Afim t;
  t.a = f * std::cos(ang);
  t.b = -f * std::sin(ang);
  t.c = f * std::sin(ang);
  t.d = f * std::cos(ang);
  t.tx = d1.x - (t.a * o1.x + t.b * o1.y);
  t.ty = d1.y - (t.c * o1.x + t.d * o1.y);
  aplicarEdicao(t, false, "Alinhar");
  double g = geo::graus(ang);
  while (g <= -180) g += 360;
  while (g > 180) g -= 360;
  escrever("Giro de " + nf(g, 4) + "\xC2\xB0" + (escalar ? ", escala " + nf(f, 6) : std::string()) + ".");
  encerrar();
}

void Sessao::dividirArea(geo::Vec2 lado) {
  // O primeiro contorno fechado da seleção vira dois: a parte com a área pedida e o resto.
  const doc::Entidade* alvo = nullptr;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id); e && doc::contornoFechado(e->g)) { alvo = e; break; }
  if (!alvo) { escrever("Selecione um contorno fechado (polilinha fechada ou c\xC3\xADrculo)."); selecao_.clear(); encerrar(); return; }
  const doc::Entidade orig = *alvo;
  const double total = doc::areaDe(orig.g);
  double t = 0;
  const auto [parte, resto] = geo::dividirPorArea(doc::poligonoDe(orig.g), pts_[0], pts_[1], lado, dividirAreaAlvo, &t);
  if (parte.empty() || resto.empty()) {
    escrever("A \xC3\xA1rea pedida (" + nf(dividirAreaAlvo, 2) + " m\xC2\xB2) precisa ser menor que a do contorno (" + nf(total, 2) + " m\xC2\xB2).");
    selecao_.clear();
    encerrar();
    return;
  }
  doc_.iniciar("Dividir \xC3\xA1rea");
  doc_.remover(orig.id);
  for (const auto* grupo : {&parte, &resto})
    for (const auto& anel : *grupo) {
      doc::Polilinha pl;
      pl.v = anel;
      pl.bulge.assign(anel.size(), 0.0);
      pl.fechada = true;
      ultimaCriada_ = doc_.adicionar({0, orig.camada, orig.cor, std::move(pl)});
    }
  doc_.confirmar();
  escrever("Dividido: " + nf(geo::areaAneis(parte), 2) + " m\xC2\xB2 + " + nf(geo::areaAneis(resto), 2) + " m\xC2\xB2 (total " + nf(total, 2) +
           " m\xC2\xB2); corte a " + nf(std::abs(t), 3) + " m da dire\xC3\xA7\xC3\xA3o dada.");
  selecao_.clear();
  encerrar();
}

void Sessao::pontosNosVertices() {
  // Um ponto (com nome V1, V2...) em cada vértice das linhas e polilinhas, sem repetir posição, na ordem do traçado.
  std::vector<geo::Vec2> vs;
  std::vector<std::string> desc;
  auto incluir = [&](geo::Vec2 p, const std::string& camada) {
    for (const auto& q : vs)
      if (geo::distancia(p, q) < 1e-6) return;
    vs.push_back(p);
    desc.push_back(camada);
  };
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e) continue;
    if (const auto* l = std::get_if<doc::Linha>(&e->g)) { incluir(l->a, e->camada); incluir(l->b, e->camada); }
    else if (const auto* p = std::get_if<doc::Polilinha>(&e->g)) for (const auto& v : p->v) incluir(v, e->camada);
    else if (std::holds_alternative<doc::Arco>(e->g))
      for (const auto& t : doc::tracado(e->g))
        if (!t.empty()) { incluir(t.front(), e->camada); incluir(t.back(), e->camada); }
  }
  if (vs.empty()) { escrever("Selecione linhas, polilinhas ou arcos."); selecao_.clear(); encerrar(); return; }
  // Continua a numeração dos vértices que já existem.
  int proximo = 1;
  for (const auto& p : levantamento::pontosDoDesenho(doc_)) {
    long long n = 0;
    if (p.id.size() > 1 && p.id[0] == 'V' && texto::lerInt(p.id.substr(1), n) && n >= proximo) proximo = int(n) + 1;
  }
  std::vector<levantamento::PontoLevantado> pts;
  for (size_t i = 0; i < vs.size(); ++i) pts.push_back({"V" + std::to_string(proximo + int(i)), vs[i].x, vs[i].y, 0, desc[i]});
  const size_t n = levantamento::inserirPontos(doc_, pts, "VERTICES");
  escrever(std::to_string(n) + (n == 1 ? " ponto criado" : " pontos criados") + " (V" + std::to_string(proximo) + " a V" +
           std::to_string(proximo + int(n) - 1) + ") na camada VERTICES. Use TABELAPONTOS para a tabela de coordenadas.");
  selecao_.clear();
  encerrar();
}

void Sessao::aplicarGiroReferencia(double novo) {
  double g = novo - refComprimento_;
  while (g <= -180) g += 360;
  while (g > 180) g -= 360;
  aplicarEdicao(doc::Afim::rotacao(pts_[0], geo::rad(g)), copiaEdicao_, "Girar");
  escrever("Giro de " + nf(g, 4) + "\xC2\xB0 (" + nf(refComprimento_, 4) + "\xC2\xB0 \xE2\x86\x92 " + nf(novo, 4) + "\xC2\xB0).");
  encerrar();
}

void Sessao::aplicarEscalaReferencia(double novo) {
  const double f = novo / refComprimento_;
  aplicarEdicao(doc::Afim::escala(pts_[0], f), copiaEdicao_, "Escala");
  escrever("Fator " + nf(f, 6) + " (" + nf(refComprimento_, 3) + " \xE2\x86\x92 " + nf(novo, 3) + ").");
  encerrar();
}

namespace {
/// Chave de comparação de um objeto: tipo, camada e coordenadas arredondadas a 0,1 mm. Linhas e polilinhas
/// abertas valem nos dois sentidos (usa-se o menor dos dois textos).
std::string chaveDuplicado(const doc::Entidade& e) {
  auto num = [](double v) {
    char b[40];
    std::snprintf(b, sizeof b, "%.4f", std::round(v * 1e4) / 1e4 + 0.0);
    return std::string(b);
  };
  auto pt = [&](geo::Vec2 p) { return num(p.x) + "," + num(p.y) + ";"; };
  std::string k = e.camada + "|" + std::to_string(e.cor) + "|" + std::to_string(e.g.index()) + "|";
  if (const auto* l = std::get_if<doc::Linha>(&e.g)) {
    const std::string a = pt(l->a) + pt(l->b), b = pt(l->b) + pt(l->a);
    return k + std::min(a, b);
  }
  if (const auto* p = std::get_if<doc::Polilinha>(&e.g)) {
    std::string a = p->fechada ? "F" : "A", b = a;
    for (size_t i = 0; i < p->v.size(); ++i)
      a += pt(p->v[i]) + num(i < p->bulge.size() && (p->fechada || i + 1 < p->v.size()) ? p->bulge[i] : 0) + ";";
    if (p->fechada) return k + a;
    // Sentido inverso: vértices ao contrário e bulges trocados de sinal e de lugar.
    const size_t n = p->v.size();
    for (size_t i = 0; i < n; ++i) {
      const size_t j = n - 1 - i;
      const double bj = (j >= 1 && j - 1 < p->bulge.size()) ? -p->bulge[j - 1] : 0;
      b += pt(p->v[j]) + num(i + 1 < n ? bj : 0) + ";";
    }
    return k + std::min(a, b);
  }
  if (const auto* c = std::get_if<doc::Circulo>(&e.g)) return k + pt(c->c) + num(c->r);
  if (const auto* a = std::get_if<doc::Arco>(&e.g)) return k + pt(a->c) + num(a->r) + num(a->anguloInicial) + num(a->anguloFinal);
  if (const auto* p = std::get_if<doc::Ponto>(&e.g)) return k + pt(p->p) + num(p->z);
  if (const auto* t = std::get_if<doc::Texto>(&e.g)) return k + pt(t->p) + num(t->altura) + num(t->rotacao) + t->conteudo;
  return k;
}
}  // namespace

void Sessao::apagarDuplicados() {
  // Objetos iguais (mesmo tipo, camada, cor e geometria, a 0,1 mm) ficam uma vez só: sobra o mais antigo.
  std::set<std::string> vistos;
  std::vector<doc::Id> repetidos;
  std::vector<doc::Id> ids(selecao_.begin(), selecao_.end());
  std::sort(ids.begin(), ids.end());
  for (doc::Id id : ids)
    if (const auto* e = doc_.procurar(id); e && !vistos.insert(chaveDuplicado(*e)).second) repetidos.push_back(id);
  doc_.iniciar("Apagar duplicados");
  for (doc::Id id : repetidos) doc_.remover(id);
  doc_.confirmar();
  escrever(repetidos.empty() ? std::string("Nenhum objeto repetido.")
                             : std::to_string(repetidos.size()) + (repetidos.size() == 1 ? " objeto repetido apagado." : " objetos repetidos apagados."));
  selecao_.clear();
  encerrar();
}

void Sessao::desenharBuffer() {
  // Linhas abertas e pontos de um lado; contornos fechados (que crescem com o miolo) do outro.
  geo::Aneis abertas, fechadas;
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e) continue;
    if (const auto* pt = std::get_if<doc::Ponto>(&e->g)) {
      abertas.push_back({pt->p});
    } else if (doc::contornoFechado(e->g)) {
      fechadas.push_back(doc::poligonoDe(e->g));
    } else if (!std::holds_alternative<doc::Texto>(e->g)) {
      for (auto& t : doc::tracado(e->g))
        if (t.size() >= 2) abertas.push_back(std::move(t));
    }
  }
  if (abertas.empty() && fechadas.empty()) {
    escrever("Nada a fazer: selecione linhas, polilinhas, arcos, círculos ou pontos.");
    encerrar();
    return;
  }
  const auto area = geo::uniao(geo::faixaEmVolta(abertas, faixaDistancia), geo::faixaEmVolta(fechadas, faixaDistancia, true));
  const std::string camada = "BUFFER " + nf(faixaDistancia, 2) + " m";
  if (!doc_.camada(camada)) doc_.definirCamada(doc::Camada{camada, 3});
  doc_.iniciar("Buffer");
  size_t buracos = 0;
  for (const auto& anel : area) {
    if (geo::areaAssinada(anel) < 0) ++buracos;
    doc::Entidade x = novaEntidade();
    x.camada = camada;
    x.cor = 256;
    doc::Polilinha pl;
    pl.v = anel;
    pl.bulge.assign(anel.size(), 0.0);
    pl.fechada = true;
    x.g = std::move(pl);
    ultimaCriada_ = doc_.adicionar(std::move(x));
  }
  doc_.confirmar();
  const double a = geo::areaAneis(area);
  escrever("Buffer de " + nf(faixaDistancia, 2) + " m: " + std::to_string(area.size() - buracos) + (area.size() - buracos == 1 ? " polígono" : " polígonos") +
           (buracos ? " e " + std::to_string(buracos) + (buracos == 1 ? " buraco" : " buracos") : "") + ", área " + nf(a, 2) + " m² (" +
           nf(a / 10000, 4) + " ha), na camada " + camada + ".");
  selecao_.clear();
  encerrar();
}

void Sessao::desenharFaixa() {
  const std::string camada = "FAIXA " + nf(faixaDistancia, 2) + " m";
  if (!doc_.camada(camada)) doc_.definirCamada(doc::Camada{camada, 3});
  size_t feitos = 0, perdidos = 0;
  doc_.iniciar("Faixa");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e) continue;
    const doc::Geometria g = e->g;
    if (const auto* pt = std::get_if<doc::Ponto>(&g)) {
      // Ponto (nascente, poço): a faixa é o círculo em volta dele (APP de nascente = 50 m de raio).
      doc::Entidade x = novaEntidade();
      x.camada = camada;
      x.cor = 256;
      x.g = doc::Circulo{pt->p, faixaDistancia};
      ultimaCriada_ = doc_.adicionar(std::move(x));
      ++feitos;
      continue;
    }
    const double total = doc::comprimento(g);
    if (!(total > 0) || std::holds_alternative<doc::Texto>(g)) continue;
    // Um ponto logo ao lado do começo do objeto, à esquerda e à direita do sentido dele, escolhe cada lado.
    const double d0 = std::min(total / 2, std::max(total * 1e-3, 1e-6));
    const auto p = doc::pontoNaDistancia(g, d0), a = doc::pontoNaDistancia(g, 0), b = doc::pontoNaDistancia(g, 2 * d0);
    if (!p || !a || !b) continue;
    const geo::Vec2 n = geo::perpendicular(geo::unitario(*b - *a)) * std::min(faixaDistancia, d0) * 0.5;
    bool algum = false;
    for (const geo::Vec2 lado : {*p + n, *p - n}) {
      if (auto r = doc::deslocar(g, faixaDistancia, lado)) {
        doc::Entidade x = novaEntidade();
        x.camada = camada;
        x.cor = 256;
        x.g = std::move(*r);
        ultimaCriada_ = doc_.adicionar(std::move(x));
        algum = true;
      } else {
        ++perdidos;  // curva do lado de dentro com raio menor que a distância
      }
    }
    if (algum) ++feitos;
  }
  doc_.confirmar();
  if (feitos == 0) escrever("Nada a fazer: selecione linhas, polilinhas, arcos, círculos ou pontos.");
  else escrever("Faixa de " + nf(faixaDistancia, 2) + " m para cada lado de " + std::to_string(feitos) + (feitos == 1 ? " objeto" : " objetos") +
                ", na camada " + camada + "." + (perdidos ? " Algum lado ficou de fora: a curva do lado de dentro é mais fechada que a distância." : ""));
  selecao_.clear();
  encerrar();
}

void Sessao::estaquear() {
  if (!doc_.camada("ESTAQUEAMENTO")) doc_.definirCamada(doc::Camada{"ESTAQUEAMENTO", 1});
  const double h = estiloCota.alturaTexto * estiloCota.mm();
  size_t eixos = 0, estacas = 0;
  std::string ultima;
  doc_.iniciar("Estaqueamento");
  auto add = [&](doc::Geometria g) {
    doc::Entidade x = novaEntidade();
    x.camada = "ESTAQUEAMENTO";
    x.cor = 256;
    x.g = std::move(g);
    ultimaCriada_ = doc_.adicionar(std::move(x));
  };
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e) continue;
    const doc::Geometria g = e->g;
    if (std::holds_alternative<doc::Circulo>(g)) continue;  // eixo tem início e fim
    const double total = doc::comprimento(g);
    if (!(total > 0) || total / estacasIntervalo > 100000) continue;
    std::vector<double> ds;
    for (int k = 0; estacasIntervalo * k <= total + 1e-9; ++k) ds.push_back(std::min(estacasIntervalo * k, total));
    if (total - ds.back() > 1e-6) ds.push_back(total);  // estaca final fracionária
    for (double d : ds) {
      const auto p = doc::pontoNaDistancia(g, d);
      if (!p) continue;
      // Direção do eixo no ponto (diferença pequena para a frente ou, no fim, para trás).
      const double eps = std::min(1e-3, total / 1000);
      const auto a = doc::pontoNaDistancia(g, std::max(0.0, d - eps)), b = doc::pontoNaDistancia(g, std::min(total, d + eps));
      geo::Vec2 t = (a && b) ? geo::unitario(*b - *a) : geo::Vec2{1, 0};
      if (geo::norma(t) == 0) t = {1, 0};
      const geo::Vec2 n = geo::perpendicular(t);  // à esquerda do sentido do eixo
      const long inteira = long(std::floor(d / estacasIntervalo + 1e-9));
      const double resto = d - inteira * estacasIntervalo;
      const bool cheia = resto < 1e-6;
      const std::string nome = cheia ? std::to_string(inteira) : std::to_string(inteira) + " + " + nf(resto, 2);
      const double meio = (cheia ? 1.0 : 0.6) * 1.5 * h;  // estaca cheia com traço maior
      add(doc::Linha{*p - n * meio, *p + n * meio, 0, 0});
      // Número à esquerda, na direção do traço, legível de baixo ou da direita.
      geo::Vec2 dir = n;
      double ang = geo::graus(std::atan2(dir.y, dir.x));
      geo::Vec2 inicio = *p + n * (1.5 * h + 0.5 * h) - t * (0.5 * h);
      if (dir.x < -1e-12 || (std::abs(dir.x) <= 1e-12 && dir.y < 0)) {
        // Texto virado: começa mais longe do eixo e volta em direção a ele.
        const double largura = 0.55 * h * double(nome.size());
        ang = geo::graus(std::atan2(-dir.y, -dir.x));
        inicio = *p + n * (2 * h + largura) + t * (0.5 * h);
      }
      add(doc::Texto{inicio, h, ang, nome});
      ++estacas;
      ultima = nome;
    }
    ++eixos;
  }
  doc_.confirmar();
  if (eixos == 0) escrever("Nada a estaquear: selecione o eixo (linha, polilinha ou arco).");
  else escrever(std::to_string(estacas) + " estacas de " + nf(estacasIntervalo, 2) + " m em " + std::to_string(eixos) +
                (eixos == 1 ? " eixo" : " eixos") + "; a última é " + ultima + " (camada ESTAQUEAMENTO).");
  selecao_.clear();
  encerrar();
}

void Sessao::marcarAoLongo() {
  const bool dividir = atual_ == "dividir";
  size_t objetos = 0, pontos = 0;
  bool demais = false;
  doc_.iniciar(dividir ? "Dividir" : "Medir");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e) continue;
    const doc::Geometria g = e->g;
    const double total = doc::comprimento(g);
    if (!(total > 0)) continue;
    const bool fechado = std::holds_alternative<doc::Circulo>(g) ||
                         (std::holds_alternative<doc::Polilinha>(g) && std::get<doc::Polilinha>(g).fechada);
    std::vector<double> ds;
    if (dividir) {
      // Aberto: os pontos internos (partes − 1). Fechado: também o do início, que é o mesmo do fim.
      for (int k = fechado ? 0 : 1; k < dividirPartes; ++k) ds.push_back(total * k / dividirPartes);
    } else {
      const double n = std::floor(total / medirDistancia + 1e-9);
      if (n > 100000) { demais = true; continue; }
      for (int k = 1; k <= int(n); ++k) {
        const double d = medirDistancia * k;
        if (fechado && d > total - 1e-9) break;  // no fechado o fim é o próprio início
        ds.push_back(std::min(d, total));
      }
    }
    for (double d : ds)
      if (const auto q = doc::pontoNaDistancia(g, d)) {
        doc::Entidade n = novaEntidade();
        n.g = doc::Ponto{*q, 0};
        ultimaCriada_ = doc_.adicionar(std::move(n));
        ++pontos;
      }
    ++objetos;
  }
  doc_.confirmar();
  if (demais) escrever("Algum objeto daria mais de 100.000 pontos com essa distância e ficou de fora.");
  if (objetos == 0) escrever("Nada a marcar: selecione linhas, polilinhas, arcos ou círculos.");
  else escrever(std::to_string(pontos) + " pontos em " + std::to_string(objetos) + (objetos == 1 ? " objeto" : " objetos") +
                (dividir ? " (" + std::to_string(dividirPartes) + " partes iguais)." : " (a cada " + nf(medirDistancia, 3) + ")."));
  encerrar();
}

void Sessao::explodirSelecao() {
  size_t explodidas = 0, partes = 0;
  doc_.iniciar("Explodir");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e) continue;
    auto gs = doc::explodir(e->g);
    if (gs.empty()) continue;
    const doc::Entidade molde = *e;  // camada, cor e atributos passam para as partes
    doc_.remover(id);
    for (auto& g : gs) {
      doc::Entidade n = molde;
      n.g = std::move(g);
      ultimaCriada_ = doc_.adicionar(std::move(n));
    }
    ++explodidas;
    partes += gs.size();
  }
  doc_.confirmar();
  if (explodidas == 0) escrever("Nada a explodir: selecione polilinhas.");
  else escrever(std::to_string(explodidas) + (explodidas == 1 ? " polilinha explodida" : " polilinhas explodidas") + " em " +
                std::to_string(partes) + " linhas e arcos.");
  selecao_.clear();
  encerrar();
}

void Sessao::inverterSelecao() {
  size_t n = 0;
  doc_.iniciar("Inverter");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e) continue;
    if (auto g = doc::inverter(e->g)) {
      doc_.substituir(id, std::move(*g));
      ++n;
    }
  }
  doc_.confirmar();
  if (n == 0) escrever("Nada a inverter: selecione linhas ou polilinhas.");
  else escrever(std::to_string(n) + (n == 1 ? " objeto invertido" : " objetos invertidos") + ": o fim agora é o início.");
  selecao_.clear();
  encerrar();
}

std::optional<geo::Vec2> Sessao::centroTTR(double r) const {
  // O centro fica a r de cada objeto: numa das paralelas a ±r da reta, ou num dos círculos concêntricos de raio R ± r.
  // Cruzando os lugares dos dois objetos, saem os candidatos; vale o que tem os pontos de tangência mais perto dos cliques.
  if (tangentes_.size() != 2) return std::nullopt;
  using Lugar = std::variant<geo::Reta, geo::Circulo>;
  auto lugares = [&](const std::variant<geo::Reta, geo::Circulo>& o) {
    std::vector<Lugar> v;
    if (const auto* reta = std::get_if<geo::Reta>(&o)) {
      const geo::Vec2 n = geo::perpendicular(reta->d) * (r / geo::norma(reta->d));
      v.push_back(geo::Reta{reta->p + n, reta->d});
      v.push_back(geo::Reta{reta->p - n, reta->d});
    } else {
      const auto& c = std::get<geo::Circulo>(o);
      v.push_back(geo::Circulo{c.c, c.r + r});
      if (std::abs(c.r - r) > 1e-12) v.push_back(geo::Circulo{c.c, std::abs(c.r - r)});
    }
    return v;
  };
  auto cruzar = [](const Lugar& a, const Lugar& b) -> std::vector<geo::Vec2> {
    if (const auto* ra = std::get_if<geo::Reta>(&a)) {
      if (const auto* rb = std::get_if<geo::Reta>(&b)) {
        const auto x = geo::intersecao(*ra, *rb);
        return x ? std::vector<geo::Vec2>{*x} : std::vector<geo::Vec2>{};
      }
      return geo::intersecao(*ra, std::get<geo::Circulo>(b));
    }
    if (const auto* rb = std::get_if<geo::Reta>(&b)) return geo::intersecao(*rb, std::get<geo::Circulo>(a));
    return geo::intersecao(std::get<geo::Circulo>(a), std::get<geo::Circulo>(b));
  };
  auto tangencia = [&](geo::Vec2 centro, const std::variant<geo::Reta, geo::Circulo>& o) {
    if (const auto* reta = std::get_if<geo::Reta>(&o)) return geo::projetar(centro, *reta);
    const auto& c = std::get<geo::Circulo>(o);
    const geo::Vec2 u = centro - c.c;
    const double n = geo::norma(u);
    return n > 1e-12 ? c.c + u * (c.r / n) : c.c + geo::Vec2{c.r, 0};
  };
  std::optional<geo::Vec2> melhor;
  double menor = std::numeric_limits<double>::infinity();
  for (const auto& a : lugares(tangentes_[0].second))
    for (const auto& b : lugares(tangentes_[1].second))
      for (const auto& c : cruzar(a, b)) {
        const double d = geo::distancia(tangencia(c, tangentes_[0].second), tangentes_[0].first) +
                         geo::distancia(tangencia(c, tangentes_[1].second), tangentes_[1].first);
        if (d < menor) { menor = d; melhor = c; }
      }
  return melhor;
}

void Sessao::rotularAreas() {
  if (!doc_.camada("AREAS")) doc_.definirCamada(doc::Camada{"AREAS", 3});
  // Altura do texto pelo estilo das cotas (2,5 mm no papel na escala do DIMSCALE).
  const double h = estiloCota.alturaTexto * estiloCota.mm();
  size_t n = 0;
  double total = 0;
  doc_.iniciar("Rótulo de área");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e || !doc::contornoFechado(e->g)) continue;
    const double a = doc::areaDe(e->g), per = doc::comprimento(e->g);
    const auto poli = doc::poligonoDe(e->g);
    const geo::Vec2 c = std::holds_alternative<doc::Circulo>(e->g) ? std::get<doc::Circulo>(e->g).c : geo::centroide(poli);
    const std::string l1 = "\xC3\x81rea: " + nf(a, 2) + " m\xC2\xB2";
    const std::string l2 = "Per\xC3\xADmetro: " + nf(per, 2) + " m";
    // Centrado no centroide: largura estimada como nas cotas (0,55 da altura por letra).
    auto centrado = [&](const std::string& t, size_t letras, double y) {
      doc::Entidade x = novaEntidade();
      x.camada = "AREAS";
      x.cor = 256;
      x.g = doc::Texto{{c.x - 0.55 * h * double(letras) / 2, y}, h, 0, t};
      ultimaCriada_ = doc_.adicionar(std::move(x));
    };
    centrado(l1, l1.size() - 2, c.y + 0.3 * h);   // Á e ² ocupam 2 bytes cada
    centrado(l2, l2.size() - 1, c.y - 1.3 * h);   // í ocupa 2 bytes
    ++n;
    total += a;
  }
  doc_.confirmar();
  if (n == 0) escrever("Selecione contornos fechados: polilinhas fechadas ou círculos.");
  else escrever(std::to_string(n) + (n == 1 ? " área rotulada" : " áreas rotuladas") + "; soma " + nf(total, 2) + " m² (" + nf(total / 10000, 4) +
                " ha), na camada AREAS.");
  selecao_.clear();
  encerrar();
}

void Sessao::marcarCentroides() {
  std::vector<geo::Vec2> centros;
  doc_.iniciar("Centroide");
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e || !doc::contornoFechado(e->g)) continue;
    // Trechos curvos entram pelo polígono que os aproxima (o mesmo da área).
    const geo::Vec2 c = std::holds_alternative<doc::Circulo>(e->g) ? std::get<doc::Circulo>(e->g).c : geo::centroide(doc::poligonoDe(e->g));
    doc::Entidade x = novaEntidade();
    x.g = doc::Ponto{c, 0};
    ultimaCriada_ = doc_.adicionar(std::move(x));
    centros.push_back(c);
  }
  doc_.confirmar();
  if (centros.empty()) escrever("Selecione contornos fechados: polilinhas fechadas ou c\xC3\xADrculos.");
  else {
    escrever(std::to_string(centros.size()) + (centros.size() == 1 ? " centroide marcado:" : " centroides marcados:"));
    for (const auto& c : centros) escrever("  " + nf(c.x, 3) + " " + nf(c.y, 3));
  }
  selecao_.clear();
  encerrar();
}

void Sessao::rotuloCoordenada(geo::Vec2 alvo, geo::Vec2 posicao) {
  if (!doc_.camada("COORDENADAS")) doc_.definirCamada(doc::Camada{"COORDENADAS", 4});
  const double h = estiloCota.alturaTexto * estiloCota.mm();
  const std::string e = "E " + nf(alvo.x, 3), n = "N " + nf(alvo.y, 3);
  const double largura = 0.55 * h * double(std::max(e.size(), n.size())) + h;
  // Linha de chamada do ponto até a posição e um patamar horizontal sob o texto, para o lado em que está a posição.
  const double lado = posicao.x >= alvo.x ? 1 : -1;
  const geo::Vec2 fim = posicao + geo::Vec2{lado * largura, 0};
  auto add = [&](doc::Geometria g) {
    doc::Entidade x = novaEntidade();
    x.camada = "COORDENADAS";
    x.cor = 256;
    x.g = std::move(g);
    ultimaCriada_ = doc_.adicionar(std::move(x));
  };
  doc_.iniciar("Rótulo de coordenada");
  add(doc::Circulo{alvo, 0.5 * h});  // marca do ponto
  if (!geo::quase(alvo, posicao)) add(doc::Linha{alvo, posicao, 0, 0});
  add(doc::Linha{posicao, fim, 0, 0});
  const double x0 = std::min(posicao.x, fim.x) + 0.5 * h;
  add(doc::Texto{{x0, posicao.y + 0.5 * h}, h, 0, n});   // N em cima do patamar
  add(doc::Texto{{x0, posicao.y - 1.5 * h}, h, 0, e});   // E embaixo
  doc_.confirmar();
  escrever("Rótulo: " + e + "  " + n + ".");
}

void Sessao::unirSelecao() {
  std::vector<doc::Id> ids;
  std::vector<doc::Geometria> gs;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id)) { ids.push_back(id); gs.push_back(e->g); }
  if (gs.size() < 2) { escrever("Selecione dois ou mais objetos para unir."); encerrar(); return; }
  // Tenta começar por cada objeto e fica com a cadeia que junta mais objetos.
  std::optional<doc::ResultadoUnir> melhor;
  size_t inicio = 0;
  for (size_t k = 0; k < gs.size(); ++k) {
    std::vector<doc::Geometria> girada(gs.begin() + long(k), gs.end());
    girada.insert(girada.end(), gs.begin(), gs.begin() + long(k));
    auto r = doc::unir(girada);
    if (r && (!melhor || r->usados.size() > melhor->usados.size())) { melhor = std::move(r); inicio = k; }
    if (melhor && melhor->usados.size() == gs.size()) break;
  }
  if (!melhor) { escrever("Nada a unir: as pontas não se tocam (linhas, arcos e polilinhas abertas)."); encerrar(); return; }
  std::vector<doc::Id> usados;
  for (size_t i : melhor->usados) usados.push_back(ids[(i + inicio) % ids.size()]);
  const doc::Id base = ids[inicio];
  doc_.iniciar("Unir");
  doc_.substituir(base, melhor->g);
  for (doc::Id id : usados)
    if (id != base) doc_.remover(id);
  doc_.confirmar();
  escrever(std::to_string(usados.size()) + " objetos unidos em " + (std::holds_alternative<doc::Linha>(melhor->g) ? "uma linha." : "uma polilinha.") +
           (usados.size() + 1 == gs.size() ? " 1 ficou de fora (não se liga)."
            : usados.size() < gs.size() ? " " + std::to_string(gs.size() - usados.size()) + " ficaram de fora (não se ligam)." : ""));
  encerrar();
}

bool Sessao::ajustarHachura(const std::vector<std::string>& args) {
  // H [ângulo] [espaçamento] [X]: os números, se vierem, mudam o estilo para as próximas hachuras.
  std::vector<double> v;
  bool cruz = false, simples = false;
  for (const auto& a : args) {
    if (a == "X" || a == "CRUZ" || a == "CRUZADA" || a == "CROSS") { cruz = true; continue; }
    if (a == "S" || a == "SIMPLES" || a == "SINGLE") { simples = true; continue; }
    const double d = numeroDigitado(a);
    if (!std::isfinite(d)) { escrever("Use H [ângulo] [espaçamento] [X = cruzada, S = simples]. Ex.: H 45 0,5 X"); return false; }
    v.push_back(d);
  }
  if (v.size() > 2 || (v.size() == 2 && !(v[1] > 0))) { escrever("O espaçamento precisa ser maior que zero."); return false; }
  if (!v.empty()) estiloHachura.angulo = v[0];
  if (v.size() == 2) estiloHachura.espacamento = v[1];
  if (cruz) estiloHachura.cruzada = true;
  if (simples) estiloHachura.cruzada = false;
  escrever("Hachura: " + nf(estiloHachura.angulo, 1) + "°, espaçamento " + nf(estiloHachura.espacamento, 3) +
           (estiloHachura.cruzada ? ", cruzada." : ", simples."));
  return true;
}

void Sessao::hachurarSelecao() {
  std::vector<doc::Geometria> contornos;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id); e && doc::contornoFechado(e->g)) contornos.push_back(e->g);
  if (contornos.empty()) { escrever("Selecione contornos fechados: círculos ou polilinhas fechadas."); encerrar(); return; }
  const auto linhas = doc::hachurar(contornos, estiloHachura);
  if (linhas.empty()) {
    escrever("Nenhuma linha gerada: o espaçamento é grande demais para a área, ou pequeno demais (mais de 50 mil linhas).");
    encerrar();
    return;
  }
  doc_.iniciar("Hachura");
  for (const auto& l : linhas) {
    doc::Entidade e = novaEntidade();
    e.g = l;
    ultimaCriada_ = doc_.adicionar(std::move(e));
  }
  doc_.confirmar();
  escrever("Hachura com " + std::to_string(linhas.size()) + " linhas em " + std::to_string(contornos.size()) + " contorno(s).");
  encerrar();
}

void Sessao::gerarMemorial() {
  const doc::Entidade* alvo = nullptr;
  size_t fechadas = 0;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id); e && std::holds_alternative<doc::Polilinha>(e->g) && std::get<doc::Polilinha>(e->g).fechada) {
      ++fechadas;
      if (!alvo) alvo = e;
    }
  if (!alvo) { escrever("Selecione uma polilinha fechada (o perímetro do imóvel ou da área)."); encerrar(); return; }
  if (!fuso) { escrever("Defina antes o fuso UTM do desenho (ex.: FUSO 23S)."); encerrar(); return; }
  const auto& pl = std::get<doc::Polilinha>(alvo->g);
  const auto v = levantamento::ordenarHorario(levantamento::limparVertices(pl.v));
  if (v.size() < 3) { escrever("A polilinha precisa de pelo menos três vértices distintos."); encerrar(); return; }
  // Nome: o digitado no comando; senão um atributo NOME da feição; senão a camada.
  std::string nome;
  for (const auto& a : argsOriginais_) nome += (nome.empty() ? "" : " ") + a;
  if (nome.empty())
    for (const auto& [campo, valor] : alvo->atributos)
      if (texto::maiusculaSemAcento(campo) == "NOME" || texto::maiusculaSemAcento(campo) == "DENOMINACAO") { nome = valor; break; }
  if (nome.empty()) nome = alvo->camada != "0" ? alvo->camada : "Poligonal";
  const auto c = levantamento::calcular(v, *fuso, hemisferio);
  levantamento::DadosMemorial dm;
  dm.denominacao = nome;
  dm.fuso = *fuso;
  dm.hemisferio = hemisferio;
  memorialTexto = levantamento::memorialDescritivo(c, dm);
  memorialQuadro = levantamento::quadroVerticesCsv(c);
  memorialNome = nome;
  escrever("Memorial de " + nome + ": " + std::to_string(c.vertices.size()) + " vértices, área " + nf(c.ha, 4) + " ha (" + nf(c.area, 2) +
           " m²), perímetro " + nf(c.perimetro, 2) + " m. Vértices em sentido horário a partir do mais ao norte.");
  if (std::any_of(pl.bulge.begin(), pl.bulge.end(), [](double b) { return b != 0; }))
    escrever("Aviso: os trechos curvos foram descritos como retos (de vértice a vértice).");
  if (c.autoIntersecoes) escrever("Aviso: o perímetro se cruza (" + std::to_string(c.autoIntersecoes) + " cruzamentos); confira os vértices.");
  if (fechadas > 1) escrever("Havia mais de uma polilinha fechada selecionada; o memorial é só da primeira.");
  pedir(Pedido::SalvarMemorial);
  encerrar();
}

void Sessao::gradeCoordenadas() {
  geo::Caixa cx;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id)) cx.incluir(doc::caixa(e->g));
  const double w = cx.max.x - cx.min.x, hgt = cx.max.y - cx.min.y, maior = std::max(w, hgt);
  if (!(maior > 0)) { escrever("A seleção não tem extensão: selecione objetos que ocupem uma área."); encerrar(); return; }
  double passo = gradeIntervalo;
  if (!(passo > 0)) {
    // Passo redondo (1, 2 ou 5 × 10^k) com umas 4 a 10 divisões no lado maior.
    passo = std::pow(10.0, std::floor(std::log10(maior / 4)));
    for (double m : {1.0, 2.0, 5.0, 10.0}) if (maior / (passo * m) <= 10) { passo *= m; break; }
  }
  const double x0 = std::floor(cx.min.x / passo) * passo, x1 = std::ceil(cx.max.x / passo) * passo;
  const double y0 = std::floor(cx.min.y / passo) * passo, y1 = std::ceil(cx.max.y / passo) * passo;
  const double nx = std::round((x1 - x0) / passo), ny = std::round((y1 - y0) / passo);
  if (nx * ny > 40000) { escrever("Intervalo pequeno demais para esta área (mais de 40.000 cruzamentos); use um maior."); encerrar(); return; }
  const double h = std::max(passo / 12, 0.05);  // altura do texto
  const int casas = passo < 1 ? 2 : 0;
  doc_.iniciar("Grade de coordenadas");
  if (!doc_.camada("GRADE COORDENADAS")) doc_.definirCamada(doc::Camada{"GRADE COORDENADAS", 8});
  auto add = [&](doc::Geometria g) {
    doc::Entidade e;
    e.camada = "GRADE COORDENADAS";
    e.g = std::move(g);
    ultimaCriada_ = doc_.adicionar(std::move(e));
  };
  doc::Polilinha moldura;
  moldura.v = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
  moldura.bulge.assign(4, 0.0);
  moldura.fechada = true;
  add(moldura);
  for (int i = 0; i <= int(nx); ++i) {
    const double x = x0 + passo * i;
    if (gradeLinhas && i > 0 && i < int(nx)) add(doc::Linha{{x, y0}, {x, y1}, 0, 0});
    add(doc::Texto{{x - h * 0.4, y0 - h * 1.5}, h, 0, "E " + nf(x, casas)});
    add(doc::Texto{{x - h * 0.4, y1 + h * 0.5}, h, 0, "E " + nf(x, casas)});
  }
  for (int j = 0; j <= int(ny); ++j) {
    const double y = y0 + passo * j;
    if (gradeLinhas && j > 0 && j < int(ny)) add(doc::Linha{{x0, y}, {x1, y}, 0, 0});
    add(doc::Texto{{x0 - h * 0.5, y - h * 0.4}, h, 90, "N " + nf(y, casas)});
    add(doc::Texto{{x1 + h * 1.5, y - h * 0.4}, h, 90, "N " + nf(y, casas)});
  }
  size_t cruzetas = 0;
  if (!gradeLinhas) {
    const double c = h * 1.5;  // meia cruzeta
    for (int i = 1; i < int(nx); ++i)
      for (int j = 1; j < int(ny); ++j) {
        const double x = x0 + passo * i, y = y0 + passo * j;
        add(doc::Linha{{x - c, y}, {x + c, y}, 0, 0});
        add(doc::Linha{{x, y - c}, {x, y + c}, 0, 0});
        ++cruzetas;
      }
  }
  doc_.confirmar();
  escrever("Grade de " + nf(passo, casas) + " m (" + nf(nx, 0) + " × " + nf(ny, 0) + " quadros" +
           (gradeLinhas ? ", em linhas" : ", " + std::to_string(cruzetas) + " cruzetas") + ") na camada GRADE COORDENADAS.");
  encerrar();
}

void Sessao::desenharTabela(const std::string& titulo, const std::string& camada, const std::vector<std::string>& cab,
                            const std::vector<std::vector<std::string>>& linhas, double h, geo::Vec2 o) {
  // Larguras das colunas em alturas de texto (≈ 0,8 h por caractere), pelo texto mais longo de cada uma.
  auto tam = [](const std::string& t) {
    size_t n = 0;
    for (unsigned char c : t) n += (c & 0xC0) != 0x80;  // conta caracteres UTF-8, não bytes
    return double(n);
  };
  std::vector<double> larg(cab.size());
  for (size_t c = 0; c < cab.size(); ++c) {
    double m = tam(cab[c]);
    for (const auto& l : linhas) m = std::max(m, tam(l[c]));
    larg[c] = (m * 0.8 + 2) * h;
  }
  double total = 0;
  for (double w : larg) total += w;
  const double alt = 2 * h;  // altura de cada linha
  if (!doc_.camada(camada)) doc_.definirCamada(doc::Camada{camada, 7});
  auto add = [&](doc::Geometria g) {
    doc::Entidade e;
    e.camada = camada;
    e.g = std::move(g);
    ultimaCriada_ = doc_.adicionar(std::move(e));
  };
  const size_t nLinhas = linhas.size() + 2;  // título, cabeçalho e as linhas
  const double base = o.y - alt * double(nLinhas);
  doc::Polilinha moldura;
  moldura.v = {o, {o.x + total, o.y}, {o.x + total, base}, {o.x, base}};
  moldura.bulge.assign(4, 0.0);
  moldura.fechada = true;
  add(moldura);
  for (size_t i = 1; i < nLinhas; ++i) add(doc::Linha{{o.x, o.y - alt * double(i)}, {o.x + total, o.y - alt * double(i)}, 0, 0});
  double x = o.x;
  for (size_t c = 0; c + 1 < larg.size(); ++c) {
    x += larg[c];
    add(doc::Linha{{x, o.y - alt}, {x, base}, 0, 0});
  }
  add(doc::Texto{{o.x + h, o.y - alt + h * 0.5}, h, 0, titulo});
  auto linha = [&](size_t i, const std::vector<std::string>& cel) {
    double xc = o.x;
    for (size_t c = 0; c < cel.size(); ++c) {
      if (!cel[c].empty()) add(doc::Texto{{xc + h, o.y - alt * double(i + 1) + h * 0.5}, h, 0, cel[c]});
      xc += larg[c];
    }
  };
  linha(1, cab);
  for (size_t k = 0; k < linhas.size(); ++k) linha(k + 2, linhas[k]);
}

void Sessao::tabelaPontos() {
  std::vector<doc::Id> ids(selecao_.begin(), selecao_.end());
  const auto pts = levantamento::pontosDoDesenho(doc_, ids);
  if (pts.empty()) { escrever("Nenhum ponto na seleção: TABELAPONTOS lista pontos (importe com IMPORTAR um .csv de pontos)."); encerrar(); return; }
  geo::Caixa cx;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id)) cx.incluir(doc::caixa(e->g));
  double h = tabelaAltura;
  if (!(h > 0)) h = std::max(std::max(cx.max.x - cx.min.x, cx.max.y - cx.min.y) / 150, 0.1);
  std::vector<std::vector<std::string>> linhas;
  for (const auto& p : pts) linhas.push_back({p.id, nf(p.e, 3), nf(p.n, 3), nf(p.z, 3), p.descricao});
  const double folga = 0.1 * std::max(cx.max.x - cx.min.x, cx.max.y - cx.min.y) + 10;
  doc_.iniciar("Tabela de pontos");
  desenharTabela("TABELA DE PONTOS (" + std::to_string(pts.size()) + ")", "TABELA PONTOS",
                 {"PONTO", "E (m)", "N (m)", "COTA (m)", "DESCRIÇÃO"}, linhas, h, {cx.max.x + folga, cx.max.y});
  doc_.confirmar();
  escrever("Tabela com " + std::to_string(pts.size()) + " pontos ao lado do desenho (camada TABELA PONTOS, texto de " + nf(h, 2) +
           ").");
  encerrar();
}

std::string Sessao::nomeDoContorno(const std::vector<geo::Vec2>& poli, geo::Vec2 centro, size_t n) const {
  // Um texto do desenho dentro do contorno (fora das camadas geradas), o mais perto do centro; senão "Área n".
  std::string nome;
  double menor = 1e300;
  for (const auto& e : doc_.entidades()) {
    const auto* t = std::get_if<doc::Texto>(&e.g);
    if (!t || e.camada == "AREAS" || e.camada == "QUADRO AREAS" || e.camada == "SOBREPOSICAO" || t->conteudo.empty() ||
        !geo::dentro(poli, t->p))
      continue;
    const double d = geo::distancia(t->p, centro);
    if (d < menor) { menor = d; nome = t->conteudo; }
  }
  return nome.empty() ? "\xC3\x81rea " + std::to_string(n) : nome;
}

namespace {
/// União de contornos que podem se sobrepor: um de cada vez (cada contorno sozinho é par-ímpar, então
/// juntar todos de uma vez apagaria a parte em que dois se cobrem).
geo::Aneis unirUmAUm(const geo::Aneis& contornos) {
  geo::Aneis r;
  for (const auto& c : contornos) r = geo::uniao(r, {c});
  return r;
}
}  // namespace

std::optional<doc::Id> Sessao::contornoNoPonto(geo::Vec2 p, const std::vector<doc::Id>& evitar) const {
  // Clique na borda de um contorno fechado; senão, clique dentro: o menor contorno fechado que contém o ponto,
  // de preferência um que não esteja em "evitar" (com T, a referência também está entre os lotes).
  if (auto id = objetoEm(p))
    if (const auto* e = doc_.procurar(*id); e && doc::contornoFechado(e->g)) return id;
  std::optional<doc::Id> id;
  double menor = 1e300;
  bool achouFora = false;
  for (const auto& x : doc_.entidades()) {
    if (!doc::contornoFechado(x.g) || x.camada == "SOBREPOSICAO" || !geo::dentro(doc::poligonoDe(x.g), p)) continue;
    const bool evitado = std::find(evitar.begin(), evitar.end(), x.id) != evitar.end();
    if (achouFora && evitado) continue;
    const double a = doc::areaDe(x.g);
    if ((!evitado && !achouFora) || a < menor) { menor = a; id = x.id; }
    if (!evitado) achouFora = true;
  }
  return id;
}

void Sessao::operacaoAreas(const std::string& op) {
  // UNIAO, INTERSECAO e SUBTRAIR com contornos fechados: os originais saem e o resultado entra como polilinhas
  // fechadas (arcos viram segmentos curtos), na camada e cor do primeiro contorno.
  std::vector<doc::Id> base;
  for (doc::Id id : (op == "subtrair" ? lotesSobrepor_ : std::vector<doc::Id>(selecao_.begin(), selecao_.end())))
    if (const auto* e = doc_.procurar(id); e && doc::contornoFechado(e->g)) base.push_back(id);
  std::vector<doc::Id> tirar;
  for (doc::Id id : referencias_)
    if (std::find(base.begin(), base.end(), id) == base.end()) tirar.push_back(id);
  base.erase(std::remove_if(base.begin(), base.end(),
                            [&](doc::Id id) { return std::find(referencias_.begin(), referencias_.end(), id) != referencias_.end(); }),
             base.end());
  const size_t minimo = op == "subtrair" ? 1 : 2;
  if (base.size() < minimo || (op == "subtrair" && tirar.empty())) {
    escrever(op == "subtrair" ? "Escolha a área de partida e pelo menos um contorno a subtrair."
                              : "Selecione dois ou mais contornos fechados (polilinhas fechadas ou círculos).");
    selecao_.clear();
    encerrar();
    return;
  }
  const auto* primeiro = doc_.procurar(base.front());
  const std::string camada = primeiro->camada;
  const int cor = primeiro->cor;
  const double areaAntes = [&] {
    double a = 0;
    for (doc::Id id : base) a += doc::areaDe(doc_.procurar(id)->g);
    return a;
  }();
  geo::Aneis r;
  if (op == "uniao") {
    for (doc::Id id : base) r.push_back(doc::poligonoDe(doc_.procurar(id)->g));
    r = unirUmAUm(r);
  } else if (op == "intersecao") {
    r = {doc::poligonoDe(doc_.procurar(base[0])->g)};
    for (size_t i = 1; i < base.size() && !r.empty(); ++i) r = geo::intersecao(r, {doc::poligonoDe(doc_.procurar(base[i])->g)});
  } else {
    geo::Aneis a, b;
    for (doc::Id id : base) a.push_back(doc::poligonoDe(doc_.procurar(id)->g));
    for (doc::Id id : tirar) b.push_back(doc::poligonoDe(doc_.procurar(id)->g));
    r = geo::diferenca(unirUmAUm(a), unirUmAUm(b));
  }
  const char* nomeOp = op == "uniao" ? "Uni\xC3\xA3o" : op == "intersecao" ? "Interse\xC3\xA7\xC3\xA3o" : "Subtra\xC3\xA7\xC3\xA3o";
  doc_.iniciar(nomeOp);
  for (doc::Id id : base) doc_.remover(id);
  for (doc::Id id : tirar) doc_.remover(id);
  for (const auto& anel : r) {
    doc::Polilinha pl;
    pl.v = anel;
    pl.bulge.assign(anel.size(), 0.0);
    pl.fechada = true;
    ultimaCriada_ = doc_.adicionar({0, camada, cor, std::move(pl)});
  }
  doc_.confirmar();
  const double areaDepois = geo::areaAneis(r);
  if (r.empty())
    escrever(std::string(nomeOp) + ": n\xC3\xA3o sobrou nada (as \xC3\xA1reas n\xC3\xA3o t\xC3\xAAm parte em comum). U desfaz.");
  else
    escrever(std::string(nomeOp) + ": " + std::to_string(r.size()) + (r.size() == 1 ? " contorno" : " contornos") + ", \xC3\xA1rea " +
             nf(areaDepois, 2) + " m\xC2\xB2 (antes " + nf(areaAntes, 2) + " m\xC2\xB2).");
  selecao_.clear();
  encerrar();
}

void Sessao::sobrepor() {
  if (referencias_.empty()) { escrever("Nenhum contorno de referência escolhido."); encerrar(); return; }
  geo::Aneis ref;
  geo::Caixa cx;  // lotes e referências juntos: o quadro fica ao lado de tudo
  for (doc::Id id : referencias_)
    if (const auto* e = doc_.procurar(id)) { ref.push_back(doc::poligonoDe(e->g)); cx.incluir(doc::caixa(e->g)); }
  ref = unirUmAUm(ref);
  struct Lote { std::string nome; double area, dentro; geo::Vec2 c; std::vector<geo::Vec2> poli; geo::Aneis comum; };
  std::vector<Lote> lotes;
  for (doc::Id id : lotesSobrepor_) {
    // A própria referência não entra como lote (com T, ela também foi selecionada).
    if (std::find(referencias_.begin(), referencias_.end(), id) != referencias_.end()) continue;
    const auto* e = doc_.procurar(id);
    if (!e || !doc::contornoFechado(e->g)) continue;
    cx.incluir(doc::caixa(e->g));
    auto poli = doc::poligonoDe(e->g);
    auto comum = geo::intersecao({poli}, ref);
    const double dentro = geo::areaAneis(comum);
    lotes.push_back({"", doc::areaDe(e->g), dentro, geo::centroide(poli), std::move(poli), std::move(comum)});
  }
  if (lotes.empty()) { escrever("Nenhum contorno fechado na primeira seleção."); encerrar(); return; }
  std::sort(lotes.begin(), lotes.end(), [](const Lote& a, const Lote& b) {
    return std::abs(a.c.y - b.c.y) > 1e-9 ? a.c.y > b.c.y : a.c.x < b.c.x;
  });
  for (size_t i = 0; i < lotes.size(); ++i) lotes[i].nome = nomeDoContorno(lotes[i].poli, lotes[i].c, i + 1);
  if (!doc_.camada("SOBREPOSICAO")) doc_.definirCamada(doc::Camada{"SOBREPOSICAO", 6});
  doc_.iniciar("Sobreposição");
  double soma = 0, somaDentro = 0;
  std::vector<std::vector<std::string>> linhas;
  for (const auto& l : lotes) {
    for (const auto& anel : l.comum) {
      doc::Entidade x;
      x.camada = "SOBREPOSICAO";
      doc::Polilinha pl;
      pl.v = anel;
      pl.bulge.assign(anel.size(), 0.0);
      pl.fechada = true;
      x.g = std::move(pl);
      ultimaCriada_ = doc_.adicionar(std::move(x));
    }
    const double pct = l.area > 0 ? 100 * l.dentro / l.area : 0;
    linhas.push_back({l.nome, nf(l.area, 2), nf(l.dentro, 2), nf(l.area - l.dentro, 2), nf(pct, 2)});
    escrever(l.nome + ": " + nf(l.dentro, 2) + " m\xC2\xB2 dentro (" + nf(pct, 2) + "%), " + nf(l.area - l.dentro, 2) + " m\xC2\xB2 fora.");
    soma += l.area;
    somaDentro += l.dentro;
  }
  linhas.push_back({"TOTAL", nf(soma, 2), nf(somaDentro, 2), nf(soma - somaDentro, 2), nf(soma > 0 ? 100 * somaDentro / soma : 0, 2)});
  const double h = std::max(std::max(cx.max.x - cx.min.x, cx.max.y - cx.min.y) / 150, 0.1);
  const double folga = 0.1 * std::max(cx.max.x - cx.min.x, cx.max.y - cx.min.y) + 10;
  desenharTabela("SOBREPOSI\xC3\x87\xC3\x83O (" + std::to_string(lotes.size()) + ")", "SOBREPOSICAO",
                 {"NOME", "\xC3\x81REA (m\xC2\xB2)", "DENTRO (m\xC2\xB2)", "FORA (m\xC2\xB2)", "DENTRO (%)"}, linhas, h,
                 {cx.max.x + folga, cx.min.y - folga});
  doc_.confirmar();
  escrever("Total: " + nf(somaDentro, 2) + " m\xC2\xB2 (" + nf(somaDentro / 10000, 4) + " ha) dentro da refer\xC3\xAAncia, em " +
           std::to_string(lotes.size()) + (lotes.size() == 1 ? " área" : " áreas") + " (camada SOBREPOSICAO).");
  selecao_.clear();
  encerrar();
}

void Sessao::quadroAreas() {
  // Contornos fechados da seleção, de cima para baixo e da esquerda para a direita (pelo centroide).
  struct Lote { std::string nome; double area, perimetro; geo::Vec2 c; std::vector<geo::Vec2> poli; };
  std::vector<Lote> lotes;
  geo::Caixa cx;
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e) continue;
    cx.incluir(doc::caixa(e->g));
    if (!doc::contornoFechado(e->g)) continue;
    auto poli = doc::poligonoDe(e->g);
    lotes.push_back({"", doc::areaDe(e->g), doc::comprimento(e->g), geo::centroide(poli), std::move(poli)});
  }
  if (lotes.empty()) { escrever("Selecione contornos fechados (polilinhas fechadas ou círculos) para o quadro de áreas."); encerrar(); return; }
  std::sort(lotes.begin(), lotes.end(), [](const Lote& a, const Lote& b) {
    return std::abs(a.c.y - b.c.y) > 1e-9 ? a.c.y > b.c.y : a.c.x < b.c.x;
  });
  for (size_t i = 0; i < lotes.size(); ++i) lotes[i].nome = nomeDoContorno(lotes[i].poli, lotes[i].c, i + 1);
  double soma = 0;
  std::vector<std::vector<std::string>> linhas;
  for (const auto& l : lotes) {
    linhas.push_back({l.nome, nf(l.area, 2), nf(l.area / 10000, 4), nf(l.perimetro, 2)});
    soma += l.area;
  }
  linhas.push_back({"TOTAL", nf(soma, 2), nf(soma / 10000, 4), ""});
  double h = tabelaAltura;
  if (!(h > 0)) h = std::max(std::max(cx.max.x - cx.min.x, cx.max.y - cx.min.y) / 150, 0.1);
  const double folga = 0.1 * std::max(cx.max.x - cx.min.x, cx.max.y - cx.min.y) + 10;
  doc_.iniciar("Quadro de áreas");
  desenharTabela("QUADRO DE \xC3\x81REAS (" + std::to_string(lotes.size()) + ")", "QUADRO AREAS",
                 {"NOME", "\xC3\x81REA (m\xC2\xB2)", "\xC3\x81REA (ha)", "PER\xC3\x8DMETRO (m)"}, linhas, h,
                 {cx.max.x + folga, cx.max.y});
  doc_.confirmar();
  escrever("Quadro com " + std::to_string(lotes.size()) + (lotes.size() == 1 ? " área" : " áreas") + "; total " + nf(soma, 2) + " m² (" +
           nf(soma / 10000, 4) + " ha), ao lado do desenho (camada QUADRO AREAS).");
  selecao_.clear();
  encerrar();
}

void Sessao::rotularPontos() {
  struct Alvo { geo::Vec2 p; double z; std::string nome, descricao; };
  std::vector<Alvo> alvos;
  geo::Caixa cx;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id))
      if (const auto* q = std::get_if<doc::Ponto>(&e->g)) {
        Alvo a{q->p, q->z, "", ""};
        for (const auto& [k, v] : e->atributos) {
          if (k == "PONTO") a.nome = v;
          else if (k == "DESCRICAO") a.descricao = v;
        }
        alvos.push_back(std::move(a));
        cx.incluir(q->p);
      }
  if (alvos.empty()) { escrever("Nenhum ponto na seleção: ROTULOS rotula pontos (importe com IMPORTAR um .csv de pontos)."); encerrar(); return; }
  double h = rotulosAltura;
  if (!(h > 0)) h = std::max(std::max(cx.max.x - cx.min.x, cx.max.y - cx.min.y) / 250, 0.1);
  doc_.iniciar("Rótulos de pontos");
  if (!doc_.camada("PONTOS NUMERO")) doc_.definirCamada(doc::Camada{"PONTOS NUMERO", 7});
  if (!doc_.camada("PONTOS COTA")) doc_.definirCamada(doc::Camada{"PONTOS COTA", 3});
  if (!doc_.camada("PONTOS DESCRICAO")) doc_.definirCamada(doc::Camada{"PONTOS DESCRICAO", 4});
  auto add = [&](const std::string& camada, geo::Vec2 p, double altura, std::string txt) {
    doc::Entidade e;
    e.camada = camada;
    e.g = doc::Texto{p, altura, 0, std::move(txt)};
    ultimaCriada_ = doc_.adicionar(std::move(e));
  };
  size_t textos = 0;
  for (const auto& a : alvos) {
    // Número acima e à direita, cota logo abaixo dele, descrição embaixo (como os rótulos de ponto do Civil 3D).
    if (!a.nome.empty()) { add("PONTOS NUMERO", a.p + geo::Vec2{h * 0.5, h * 0.3}, h, a.nome); ++textos; }
    add("PONTOS COTA", a.p + geo::Vec2{h * 0.5, -h * 1.1}, h * 0.8, nf(a.z, 3));
    ++textos;
    if (!a.descricao.empty()) { add("PONTOS DESCRICAO", a.p + geo::Vec2{h * 0.5, -h * 2.3}, h * 0.8, a.descricao); ++textos; }
  }
  doc_.confirmar();
  escrever(std::to_string(alvos.size()) + " pontos rotulados (" + std::to_string(textos) + " textos, altura " + nf(h, 2) +
           ") nas camadas PONTOS NUMERO, PONTOS COTA e PONTOS DESCRICAO; desligue uma camada com LA para esconder o rótulo.");
  encerrar();
}

bool Sessao::ajustarSuperficie(const std::string& id, const std::vector<std::string>& args) {
  // TIN [aresta máxima] · CURVAS [intervalo] [mestra a cada] [aresta máxima] · VOLUME [cota] [aresta máxima]
  std::vector<double> v;
  if (id == "declividade") {
    for (size_t i = 0; i < args.size(); ++i) {
      const double d = numeroDigitado(args[i]);
      if (!std::isfinite(d) || d < 0 || i > 0) { escrever("Use DECLIVIDADE [aresta máxima] (0 = sem limite)."); return false; }
      tinArestaMaxima = d;
    }
    return true;
  }
  if (id == "secoes") {
    double* alvo[] = {&secoesMeiaLargura, &secoesIntervalo, &secoesExagero, &tinArestaMaxima};
    for (size_t i = 0; i < args.size(); ++i) {
      const double d = numeroDigitado(args[i]);
      if (!std::isfinite(d) || d <= 0 || i > 3) {
        escrever("Use SECOES [meia largura] [intervalo] [exagero vertical] [aresta máxima]. Ex.: SECOES 15 20 2 (selecione os pontos e o eixo).");
        return false;
      }
      *alvo[i] = d;
    }
    return true;
  }
  if (id == "perfil") {
    for (size_t i = 0; i < args.size(); ++i) {
      const double d = numeroDigitado(args[i]);
      if (!std::isfinite(d) || d <= 0 || i > 1) {
        escrever("Use PERFIL [exagero vertical] [aresta máxima]. Ex.: PERFIL 10 (selecione os pontos e o eixo).");
        return false;
      }
      if (i == 0) perfilExagero = d;
      else tinArestaMaxima = d;
    }
    return true;
  }
  if (id == "volume") {
    volumeCota = std::numeric_limits<double>::quiet_NaN();
    for (size_t i = 0; i < args.size(); ++i) {
      const double d = numeroDigitado(args[i]);
      if (!std::isfinite(d) || (i > 0 && d < 0) || i > 1) {
        escrever("Use VOLUME [cota de referência] [aresta máxima]. Ex.: VOLUME 65,5 (sem cota, calcula a de equilíbrio).");
        return false;
      }
      if (i == 0) volumeCota = d;
      else tinArestaMaxima = d;
    }
    return true;
  }
  for (const auto& a : args) {
    const double d = numeroDigitado(a);
    if (!std::isfinite(d) || d < 0) {
      escrever(id == "tin" ? "Use TIN [aresta máxima] (0 = sem limite)." : "Use CURVAS [intervalo] [mestra a cada] [aresta máxima]. Ex.: CURVAS 1 5 50");
      return false;
    }
    v.push_back(d);
  }
  if (id == "tin") {
    if (!v.empty()) tinArestaMaxima = v[0];
  } else {
    if (v.size() > 0) {
      if (!(v[0] > 0)) { escrever("O intervalo das curvas precisa ser maior que zero."); return false; }
      curvasIntervalo = v[0];
    }
    if (v.size() > 1) curvasMestra = int(std::lround(v[1]));
    if (v.size() > 2) tinArestaMaxima = v[2];
  }
  return true;
}

void Sessao::gerarSuperficie() {
  std::vector<geo::Vec2> p;
  std::vector<double> z;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id))
      if (const auto* q = std::get_if<doc::Ponto>(&e->g)) { p.push_back(q->p); z.push_back(q->z); }
  // Curvas de nível desenhadas (polilinhas ou linhas com cota, veja ELEVACAO) também entram com seus vértices.
  // No PERFIL e nas SEÇÕES, a linha ou polilinha serve de eixo: ali só os pontos formam a superfície.
  size_t deCurvas = 0;
  if (atual_ != "perfil" && atual_ != "secoes")
    for (doc::Id id : selecao_)
      if (const auto* e = doc_.procurar(id)) {
        if (const auto* pl = std::get_if<doc::Polilinha>(&e->g); pl && pl->elevacao != 0) {
          for (auto q : pl->v) { p.push_back(q); z.push_back(pl->elevacao); ++deCurvas; }
        } else if (const auto* l = std::get_if<doc::Linha>(&e->g); l && (l->za != 0 || l->zb != 0)) {
          p.push_back(l->a); z.push_back(l->za);
          p.push_back(l->b); z.push_back(l->zb);
          deCurvas += 2;
        }
      }
  // PERFIL: o eixo é a primeira linha ou polilinha da seleção.
  std::vector<geo::Vec2> eixo;
  geo::Vec2 mn{std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity()}, mx = mn * -1.0;
  for (doc::Id id : selecao_)
    if (const auto* e = doc_.procurar(id)) {
      auto conta = [&](geo::Vec2 q) { mn = {std::min(mn.x, q.x), std::min(mn.y, q.y)}; mx = {std::max(mx.x, q.x), std::max(mx.y, q.y)}; };
      if (const auto* q = std::get_if<doc::Ponto>(&e->g)) conta(q->p);
      if (const auto* l = std::get_if<doc::Linha>(&e->g)) {
        conta(l->a);
        conta(l->b);
        if (eixo.empty()) eixo = {l->a, l->b};
      } else if (const auto* pl = std::get_if<doc::Polilinha>(&e->g)) {
        for (auto q : pl->v) conta(q);
        if (eixo.empty() && pl->v.size() >= 2) {
          eixo = pl->v;
          if (pl->fechada) eixo.push_back(pl->v.front());
        }
      }
    }
  if (atual_ == "perfil" && eixo.empty()) { escrever("Selecione também o eixo do perfil: uma linha ou polilinha."); encerrar(); return; }
  if (atual_ == "secoes" && eixo.empty()) { escrever("Selecione também o eixo das seções: uma linha ou polilinha."); encerrar(); return; }
  if (p.size() < 3) { escrever("Selecione pelo menos três pontos com cota (importe com IMPORTAR um .csv de pontos) ou curvas de n\xC3\xADvel com cota (ELEVACAO)."); encerrar(); return; }
  const auto tin = superficie::triangular(p, z, tinArestaMaxima);
  if (tin.t.empty()) { escrever("Não deu para formar triângulos: os pontos estão alinhados ou a aresta máxima é pequena demais."); encerrar(); return; }
  const std::string limite = tinArestaMaxima > 0 ? " (aresta máxima " + nf(tinArestaMaxima, 2) + ")" : "";
  if (atual_ == "declividade") {
    // Classes de relevo da Embrapa; a cor vai na camada, para ligar e desligar cada classe.
    static const char* nomes[] = {"0-3% plano", "3-8% suave ondulado", "8-20% ondulado", "20-45% forte ondulado",
                                  "45-75% montanhoso", "75%+ escarpado"};
    static const int cores[] = {3, 4, 2, 30, 1, 6};
    const auto classes = superficie::classificarDeclividade(tin);
    double total = 0;
    for (const auto& c : classes) total += c.area;
    doc_.iniciar("Declividade");
    for (size_t i = 0; i < classes.size(); ++i) {
      if (classes[i].triangulos.empty()) continue;
      const std::string camada = std::string("DECLIVIDADE ") + nomes[i];
      if (!doc_.camada(camada)) doc_.definirCamada(doc::Camada{camada, cores[i]});
      for (int k : classes[i].triangulos) {
        const auto& t = tin.t[size_t(k)];
        doc::Polilinha pl;
        pl.v = {tin.p[size_t(t[0])], tin.p[size_t(t[1])], tin.p[size_t(t[2])]};
        pl.bulge.assign(3, 0.0);
        pl.fechada = true;
        doc::Entidade e;
        e.camada = camada;
        e.g = std::move(pl);
        ultimaCriada_ = doc_.adicionar(std::move(e));
      }
    }
    doc_.confirmar();
    escrever("Declividade de " + std::to_string(tin.t.size()) + " triângulos (" + nf(total / 10000, 4) + " ha" + limite +
             "), por classe de relevo da Embrapa, nas camadas DECLIVIDADE:");
    for (size_t i = 0; i < classes.size(); ++i)
      escrever(std::string("  ") + nomes[i] + ": " + nf(classes[i].area / 10000, 4) + " ha (" +
               nf(total > 0 ? 100 * classes[i].area / total : 0, 1) + "%)");
    // Código Florestal (Lei 12.651/2012, art. 4º, V): encostas com mais de 45° (100%) são APP.
    double app = 0;
    const auto d = superficie::declividades(tin);
    for (size_t k = 0; k < d.size(); ++k)
      if (d[k] > 100) {
        const auto& t = tin.t[k];
        app += std::abs(geo::vetorial(tin.p[size_t(t[1])] - tin.p[size_t(t[0])], tin.p[size_t(t[2])] - tin.p[size_t(t[0])])) / 2;
      }
    escrever("Acima de 45° (100%), APP de encosta pelo Código Florestal: " + nf(app / 10000, 4) + " ha.");
    encerrar();
    return;
  }
  if (atual_ == "tin") {
    const auto as = superficie::arestas(tin);
    doc_.iniciar("TIN");
    if (!doc_.camada("TIN")) doc_.definirCamada(doc::Camada{"TIN", 8});
    for (const auto& a : as) {
      doc::Entidade e;
      e.camada = "TIN";
      e.g = doc::Linha{tin.p[size_t(a[0])], tin.p[size_t(a[1])], tin.z[size_t(a[0])], tin.z[size_t(a[1])]};
      ultimaCriada_ = doc_.adicionar(std::move(e));
    }
    doc_.confirmar();
    escrever("TIN com " + std::to_string(tin.t.size()) + " triângulos e " + std::to_string(as.size()) + " arestas na camada TIN, de " +
             std::to_string(tin.p.size()) + " pontos" + (deCurvas ? " (" + std::to_string(deCurvas) + " v\xC3\xA9rtices de curvas de n\xC3\xADvel)" : std::string()) + limite + ".");
    encerrar();
    return;
  }
  if (atual_ == "perfil") {
    const auto partes = superficie::perfil(tin, eixo);
    if (partes.empty()) { escrever("O eixo não passa sobre a superfície dos pontos selecionados."); encerrar(); return; }
    double zmin = std::numeric_limits<double>::infinity(), zmax = -zmin, comp = 0;
    for (size_t k = 0; k + 1 < eixo.size(); ++k) comp += geo::distancia(eixo[k], eixo[k + 1]);
    for (const auto& pt : partes)
      for (const auto& q : pt) { zmin = std::min(zmin, q.cota); zmax = std::max(zmax, q.cota); }
    // Grade de cotas com passo "redondo" (1, 2 ou 5 × 10^k), umas 5 a 10 linhas.
    double passo = std::pow(10.0, std::floor(std::log10(std::max(zmax - zmin, 1e-6) / 5)));
    for (double m : {1.0, 2.0, 5.0, 10.0}) if ((zmax - zmin) / (passo * m) <= 10) { passo *= m; break; }
    const double zbase = std::floor(zmin / passo) * passo;
    double ztopo = std::ceil(zmax / passo) * passo;
    if (ztopo <= zbase) ztopo = zbase + passo;
    const double ex = perfilExagero, altura = (ztopo - zbase) * ex;
    const double folga = 0.1 * std::max(mx.x - mn.x, mx.y - mn.y) + 10;
    const geo::Vec2 o{mn.x, mn.y - folga - altura};
    const double h = std::max(comp / 120, 0.2);  // altura do texto
    auto P = [&](double dist, double z) { return geo::Vec2{o.x + dist, o.y + (z - zbase) * ex}; };
    doc_.iniciar("Perfil longitudinal");
    if (!doc_.camada("PERFIL")) doc_.definirCamada(doc::Camada{"PERFIL", 7});
    if (!doc_.camada("PERFIL GRADE")) doc_.definirCamada(doc::Camada{"PERFIL GRADE", 8});
    if (!doc_.camada("PERFIL TERRENO")) doc_.definirCamada(doc::Camada{"PERFIL TERRENO", 3});
    auto add = [&](const std::string& camada, doc::Geometria g) {
      doc::Entidade e;
      e.camada = camada;
      e.g = std::move(g);
      ultimaCriada_ = doc_.adicionar(std::move(e));
    };
    // Moldura, grade de cotas e estacas de 20 m.
    doc::Polilinha moldura;
    moldura.v = {P(0, zbase), P(comp, zbase), P(comp, ztopo), P(0, ztopo)};
    moldura.bulge.assign(4, 0.0);
    moldura.fechada = true;
    add("PERFIL", moldura);
    for (double z = zbase; z <= ztopo + passo * 1e-6; z += passo) {
      add("PERFIL GRADE", doc::Linha{P(0, z), P(comp, z), 0, 0});
      add("PERFIL", doc::Texto{P(0, z) + geo::Vec2{-h * 7, -h / 2}, h, 0, nf(z, passo < 1 ? 2 : 0)});
    }
    size_t estacas = 0;
    for (double d = 0; d <= comp + 1e-6; d += 20, ++estacas) {
      add("PERFIL GRADE", doc::Linha{P(d, zbase), P(d, ztopo), 0, 0});
      add("PERFIL", doc::Texto{P(d, zbase) + geo::Vec2{-h, -h * 2}, h, 0, std::to_string(estacas) + "+0,00"});
    }
    if (std::fmod(comp, 20) > 1e-6) {
      const int n = int(std::floor(comp / 20));
      add("PERFIL", doc::Texto{P(comp, zbase) + geo::Vec2{-h, -h * 3.5}, h, 0, std::to_string(n) + "+" + nf(comp - 20.0 * n, 2)});
    }
    for (const auto& pt : partes) {
      doc::Polilinha pl;
      for (const auto& q : pt) pl.v.push_back(P(q.distancia, q.cota));
      pl.bulge.assign(pl.v.size(), 0.0);
      add("PERFIL TERRENO", pl);
    }
    add("PERFIL", doc::Texto{P(0, ztopo) + geo::Vec2{0, h}, h * 1.5, 0,
                             "PERFIL LONGITUDINAL  H 1:1  V " + nf(ex, ex == std::floor(ex) ? 0 : 2) + "× exagerado"});
    doc_.confirmar();
    escrever("Perfil de " + nf(comp, 2) + " m (" + std::to_string(estacas) + " estacas de 20 m), cotas de " + nf(zmin, 3) + " a " +
             nf(zmax, 3) + ", exagero vertical " + nf(ex, 1) + "×, abaixo do desenho (camadas PERFIL, PERFIL GRADE e PERFIL TERRENO).");
    if (partes.size() > 1) escrever("O eixo sai da superfície em " + std::to_string(partes.size() - 1) + " trecho(s): o perfil fica interrompido ali.");
    encerrar();
    return;
  }
  if (atual_ == "secoes") {
    const double L = secoesMeiaLargura, ex = secoesExagero;
    const auto secoes = superficie::secoesTransversais(tin, eixo, secoesIntervalo, L);
    size_t comTerreno = 0;
    for (const auto& sc : secoes) comTerreno += !sc.partes.empty();
    if (comTerreno == 0) { escrever("Nenhuma seção cruza a superfície dos pontos selecionados."); encerrar(); return; }
    auto nomeEstaca = [&](double d) {
      const int n = int(std::floor(d / 20 + 1e-9));
      return std::to_string(n) + "+" + nf(std::max(0.0, d - 20.0 * n), 2);
    };
    doc_.iniciar("Seções transversais");
    if (!doc_.camada("SECOES")) doc_.definirCamada(doc::Camada{"SECOES", 7});
    if (!doc_.camada("SECOES TERRENO")) doc_.definirCamada(doc::Camada{"SECOES TERRENO", 3});
    if (!doc_.camada("SECOES PLANTA")) doc_.definirCamada(doc::Camada{"SECOES PLANTA", 1});
    auto add = [&](const std::string& camada, doc::Geometria g) {
      doc::Entidade e;
      e.camada = camada;
      e.g = std::move(g);
      ultimaCriada_ = doc_.adicionar(std::move(e));
    };
    const double h = std::max(L / 20, 0.2);  // altura do texto
    // Quadro de seções à direita do desenho, em colunas de até 8, de cima para baixo.
    const double folga = 0.1 * std::max(mx.x - mn.x, mx.y - mn.y) + 10;
    const double colunaLarg = 2 * L + h * 12;
    double x0 = mx.x + folga + h * 8, y = mx.y;
    size_t naColuna = 0, desenhadas = 0;
    double zmin = std::numeric_limits<double>::infinity(), zmax = -zmin;
    for (const auto& sc : secoes) {
      // Em planta: a linha da seção e a estaca na ponta esquerda.
      add("SECOES PLANTA", doc::Linha{sc.esquerda, sc.direita, 0, 0});
      add("SECOES PLANTA", doc::Texto{sc.esquerda + geo::Vec2{h * 0.3, h * 0.3}, h * 0.6, 0, nomeEstaca(sc.estaca)});
      if (sc.partes.empty()) continue;
      double a = std::numeric_limits<double>::infinity(), b = -a;
      for (const auto& pt : sc.partes)
        for (const auto& q : pt) { a = std::min(a, q.cota); b = std::max(b, q.cota); }
      zmin = std::min(zmin, a);
      zmax = std::max(zmax, b);
      // Faixa de cotas "redonda" (passo 1, 2 ou 5 × 10^k) com folga, e altura mínima de um passo.
      double passo = std::pow(10.0, std::floor(std::log10(std::max(b - a, 0.1) / 2)));
      for (double m : {1.0, 2.0, 5.0, 10.0}) if ((b - a) / (passo * m) <= 4) { passo *= m; break; }
      const double zbase = std::floor(a / passo) * passo - passo;
      const double ztopo = std::ceil(b / passo) * passo + passo;
      const double altura = (ztopo - zbase) * ex;
      if (naColuna == 8) { naColuna = 0; x0 += colunaLarg; y = mx.y; }
      const geo::Vec2 o{x0 + L, y - altura};  // o eixo (afastamento 0) na cota zbase
      auto P = [&](double af, double z) { return geo::Vec2{o.x + af, o.y + (z - zbase) * ex}; };
      doc::Polilinha moldura;
      moldura.v = {P(-L, zbase), P(L, zbase), P(L, ztopo), P(-L, ztopo)};
      moldura.bulge.assign(4, 0.0);
      moldura.fechada = true;
      add("SECOES", moldura);
      add("SECOES", doc::Linha{P(0, zbase), P(0, ztopo), 0, 0});
      add("SECOES", doc::Texto{P(-L, zbase) + geo::Vec2{-h * 6, 0}, h * 0.8, 0, nf(zbase, passo < 1 ? 2 : 0)});
      add("SECOES", doc::Texto{P(-L, ztopo) + geo::Vec2{-h * 6, -h * 0.8}, h * 0.8, 0, nf(ztopo, passo < 1 ? 2 : 0)});
      add("SECOES", doc::Texto{P(-L, zbase) + geo::Vec2{0, -h * 1.6}, h, 0,
                               "Estaca " + nomeEstaca(sc.estaca) + [&] {
                                 const auto zc = superficie::cotaEm(tin, sc.centro);
                                 return zc ? "  eixo " + nf(*zc, 3) : std::string("  eixo fora da superfície");
                               }()});
      for (const auto& pt : sc.partes) {
        doc::Polilinha pl;
        for (const auto& q : pt) pl.v.push_back(P(q.distancia, q.cota));
        pl.bulge.assign(pl.v.size(), 0.0);
        add("SECOES TERRENO", pl);
      }
      y -= altura + h * 4;
      ++naColuna;
      ++desenhadas;
    }
    doc_.confirmar();
    escrever(std::to_string(desenhadas) + " seções transversais de " + nf(2 * L, 2) + " m a cada " + nf(secoesIntervalo, 2) +
             " m, cotas de " + nf(zmin, 3) + " a " + nf(zmax, 3) + ", exagero vertical " + nf(ex, 1) +
             "×, à direita do desenho (camadas SECOES, SECOES TERRENO e SECOES PLANTA).");
    if (desenhadas < secoes.size())
      escrever(std::to_string(secoes.size() - desenhadas) + " seção(ões) fora da superfície ficaram só em planta.");
    encerrar();
    return;
  }
  if (atual_ == "volume") {
    const auto eq = superficie::cotaDeEquilibrio(tin);
    const double cota = std::isfinite(volumeCota) ? volumeCota : eq.value_or(0);
    const auto v = superficie::volumeAoPlano(tin, cota);
    escrever("Superfície de " + std::to_string(tin.p.size()) + " pontos" + limite + ": área " + nf(v.area, 2) + " m², cotas de " +
             nf(v.minima, 3) + " a " + nf(v.maxima, 3) + ".");
    escrever("Até a cota " + nf(cota, 3) + (std::isfinite(volumeCota) ? "" : " (equilíbrio)") + ": corte " + nf(v.corte, 2) +
             " m³, aterro " + nf(v.aterro, 2) + " m³, saldo " + nf(v.corte - v.aterro, 2) + " m³ (" +
             (v.corte >= v.aterro ? "sobra" : "falta") + " material).");
    if (eq && std::isfinite(volumeCota)) escrever("Cota de equilíbrio (corte = aterro): " + nf(*eq, 3) + ".");
    escrever("Volumes geométricos, sem empolamento nem contração do solo.");
    encerrar();
    return;
  }
  const auto cv = superficie::curvasDeNivel(tin, curvasIntervalo, curvasMestra);
  if (cv.empty()) { escrever("Nenhuma curva: o intervalo é maior que o desnível do terreno."); encerrar(); return; }
  size_t n = 0, mestras = 0;
  doc_.iniciar("Curvas de nível");
  if (!doc_.camada("CURVAS")) doc_.definirCamada(doc::Camada{"CURVAS", 9});
  if (!doc_.camada("CURVAS MESTRAS")) doc_.definirCamada(doc::Camada{"CURVAS MESTRAS", 30});
  for (const auto& c : cv) {
    for (const auto& l : c.linhas) {
      doc::Polilinha pl;
      pl.v = l;
      pl.elevacao = c.nivel;
      if (pl.v.size() > 3 && geo::quase(pl.v.front(), pl.v.back(), 1e-9)) {
        pl.v.pop_back();
        pl.fechada = true;
      }
      pl.bulge.assign(pl.v.size(), 0.0);
      doc::Entidade e;
      e.camada = c.mestra ? "CURVAS MESTRAS" : "CURVAS";
      e.g = std::move(pl);
      e.atributos = {{"COTA", nf(c.nivel, 3)}};
      ultimaCriada_ = doc_.adicionar(std::move(e));
      ++n;
    }
    mestras += c.mestra;
  }
  doc_.confirmar();
  escrever(std::to_string(cv.size()) + " curvas de nível a cada " + nf(curvasIntervalo, 2) + " m (de " + nf(cv.front().nivel, 2) + " a " +
           nf(cv.back().nivel, 2) + "; " + std::to_string(mestras) + " mestras), em " + std::to_string(n) + " polilinhas com a cota" + limite + ".");
  encerrar();
}

}  // namespace alvs::cmd

namespace alvs::cmd {

void Sessao::criarParedes() {
  std::vector<std::vector<std::vector<geo::Vec2>>> contornos;
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    if (!e) continue;
    if (const auto* l = std::get_if<doc::Linha>(&e->g)) contornos.push_back(doc::contornoDeParede({l->a, l->b}, false, paredeEspessura_));
    else if (const auto* p = std::get_if<doc::Polilinha>(&e->g)) contornos.push_back(doc::contornoDeParede(p->v, p->fechada, paredeEspessura_));
  }
  size_t paredes = 0;
  for (const auto& c : contornos) paredes += !c.empty();
  if (!paredes) {
    escrever("Nenhum eixo de parede: selecione linhas ou polilinhas.");
    encerrar();
    return;
  }
  if (!doc_.camada("PAREDES")) doc_.definirCamada(doc::Camada{"PAREDES", 7});
  doc_.iniciar("Paredes");
  for (const auto& c : contornos)
    for (const auto& anel : c) {
      doc::Polilinha pl;
      pl.v = anel;
      pl.fechada = true;
      doc::Entidade e{0, "PAREDES", doc::COR_DA_CAMADA, pl};
      if (pavimento_ > 1) e.atributos.push_back({"pavimento", std::to_string(pavimento_)});
      doc_.adicionar(e);
    }
  doc_.confirmar();
  escrever(std::to_string(paredes) + (paredes == 1 ? " parede" : " paredes") + " de espessura " + nf(paredeEspessura_, 2) + " na camada PAREDES.");
  selecao_.clear();
  encerrar();
}

}  // namespace alvs::cmd

namespace alvs::cmd {

void Sessao::criarCobertura() {
  const bool laje = atual_ == "laje";
  const std::string camada = laje ? "LAJES" : "TELHADOS";
  std::vector<std::vector<geo::Vec2>> contornos;
  for (doc::Id id : selecao_) {
    const auto* e = doc_.procurar(id);
    const auto* p = e ? std::get_if<doc::Polilinha>(&e->g) : nullptr;
    if (p && p->fechada && p->v.size() >= 3) contornos.push_back(p->v);
  }
  if (contornos.empty()) {
    escrever("Nenhum contorno fechado: selecione polilinhas fechadas (REC, PL com F ou CONTORNO).");
    encerrar();
    return;
  }
  if (!doc_.camada(camada)) doc_.definirCamada(doc::Camada{camada, laje ? 8 : 1});
  char valor[32];
  std::snprintf(valor, sizeof valor, "%.4f", coberturaValor_);
  doc_.iniciar(laje ? "Laje" : "Telhado");
  for (const auto& c : contornos) {
    doc::Polilinha pl;
    pl.v = c;
    pl.fechada = true;
    doc::Entidade e{0, camada, doc::COR_DA_CAMADA, pl};
    e.atributos.push_back({laje ? "espessura" : "inclinacao", valor});
    if (pavimento_ > 1) e.atributos.push_back({"pavimento", std::to_string(pavimento_)});
    doc_.adicionar(e);
  }
  doc_.confirmar();
  const std::string n = std::to_string(contornos.size());
  if (laje) escrever(n + (contornos.size() == 1 ? " laje" : " lajes") + " de espessura " + nf(coberturaValor_, 2) + " na camada LAJES (veja em VISTA3D).");
  else escrever(n + (contornos.size() == 1 ? " telhado" : " telhados") + " com inclina\xC3\xA7\xC3\xA3o de " + nf(coberturaValor_ * 100, 0) + " % na camada TELHADOS (veja em VISTA3D).");
  selecao_.clear();
  encerrar();
}

void Sessao::abrirVao(geo::Vec2 p) {
  const bool porta = atual_ == "porta";
  const auto id = objetoEm(p);
  const auto* e = id ? doc_.procurar(*id) : nullptr;
  const auto* l = e ? std::get_if<doc::Linha>(&e->g) : nullptr;
  if (!l) { escrever("Clique numa linha de eixo de parede (use EXPLODIR se o eixo for polilinha)."); return; }
  const double comp = geo::distancia(l->a, l->b);
  const double w = aberturaLargura_;
  if (comp <= w + 1e-9) { escrever("O eixo (" + nf(comp, 2) + ") \xC3\xA9 menor que o v\xC3\xA3o (" + nf(w, 2) + ")."); return; }
  const geo::Vec2 u = (l->b - l->a) / comp;
  // Centro do vão no ponto do eixo mais perto do clique, sem passar das pontas.
  const double t = std::clamp(geo::escalar(p - l->a, u), w / 2, comp - w / 2);
  const geo::Vec2 g1 = l->a + u * (t - w / 2), g2 = l->a + u * (t + w / 2);
  const doc::Entidade original = *e;
  const std::string camada = porta ? "PORTAS" : "JANELAS";
  if (!doc_.camada(camada)) doc_.definirCamada(doc::Camada{camada, porta ? 3 : 4});
  doc_.iniciar(porta ? "Porta" : "Janela");
  doc_.remover(original.id);
  auto pedaco = [&](geo::Vec2 a, geo::Vec2 b) {
    if (geo::distancia(a, b) <= 1e-9) return;
    doc::Entidade n = original;
    n.id = 0;
    n.g = doc::Linha{a, b, 0, 0};
    doc_.adicionar(n);
  };
  const doc::Linha eixo = std::get<doc::Linha>(original.g);  // cópia: o original sai do documento
  pedaco(eixo.a, g1);
  pedaco(g2, eixo.b);
  auto linha = [&](geo::Vec2 a, geo::Vec2 b) { doc_.adicionar(doc::Entidade{0, camada, doc::COR_DA_CAMADA, doc::Linha{a, b, 0, 0}}); };
  const geo::Vec2 n = geo::perpendicular(u);
  if (porta) {
    // Folha aberta a 90 graus na ponta g1 e o giro até g2 (arco anti-horário de g2 até a folha).
    const geo::Vec2 folha = g1 + n * w;
    linha(g1, folha);
    const double a0 = std::atan2(u.y, u.x) * 180 / geo::PI;
    doc_.adicionar(doc::Entidade{0, camada, doc::COR_DA_CAMADA, doc::Arco{g1, w, a0, a0 + 90}});
  } else {
    const double h = paredeEspessura_ / 2;
    for (double k : {-h, 0.0, h}) linha(g1 + n * k, g2 + n * k);
    linha(g1 - n * h, g1 + n * h);
    linha(g2 - n * h, g2 + n * h);
  }
  doc_.confirmar();
  escrever(std::string(porta ? "Porta" : "Janela") + " de " + nf(w, 2) + " no eixo, na camada " + camada + ".");
}

}  // namespace alvs::cmd

namespace alvs::cmd {

void Sessao::rotularComodo(geo::Vec2 p) {
  const auto r = regiaoNoPonto(p);
  if (r.empty()) { escrever("Esse ponto n\xC3\xA3o est\xC3\xA1 num c\xC3\xB4modo fechado (as paredes precisam se encontrar)."); return; }
  const double area = geo::areaAneis(r);
  const double h = comodoAltura_;
  if (!doc_.camada("COMODOS")) doc_.definirCamada(doc::Camada{"COMODOS", 2});
  auto largura = [&](const std::string& t) {
    size_t n = 0;
    for (unsigned char c : t) n += (c & 0xC0) != 0x80;
    return 0.7 * h * double(n);
  };
  const std::string linhaArea = "A = " + nf(area, 2) + " m\xC2\xB2";
  // Nome em cima e área embaixo, centrados no ponto clicado (que está dentro do cômodo).
  doc_.iniciar("C\xC3\xB4modo");
  doc_.adicionar(doc::Entidade{0, "COMODOS", doc::COR_DA_CAMADA, doc::Texto{{p.x - largura(comodoNome_) / 2, p.y + h * 0.4}, h, 0, comodoNome_}});
  doc_.adicionar(doc::Entidade{0, "COMODOS", doc::COR_DA_CAMADA, doc::Texto{{p.x - largura(linhaArea) / 2, p.y - h * 1.4}, h * 0.8, 0, linhaArea}});
  doc_.confirmar();
  escrever(comodoNome_ + ": \xC3\xA1rea " + nf(area, 2) + " m\xC2\xB2.");
}

}  // namespace alvs::cmd
