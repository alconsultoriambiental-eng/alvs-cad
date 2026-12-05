// Leitura de arquivos de pontos (mesmos casos do ALVS Infra 0.3) e inserção no desenho.

#include "alvs/levantamento/pontos.hpp"
#include "teste.hpp"

using namespace alvs;
using levantamento::FormatoPontos;

TESTE("Pontos: CSV brasileiro (; e vírgula decimal) é PNEZD") {
  const auto r = levantamento::lerPontos("Ponto;Norte;Este;Cota;Descricao\nSPT01;9438792,717;541606,662;69,339;SPT\nSPT02;9438792,495;541617,478;69,691;SPT\n");
  VERIFICA(r.pontos.size() == 2 && r.formato == FormatoPontos::PNEZD);
  VERIFICA(r.separador == ";" && r.ignoradas == 1);
  PERTO(r.pontos[0].e, 541606.662, 1e-9);
  PERTO(r.pontos[1].z, 69.691, 1e-9);
  VERIFICA(r.pontos[0].id == "SPT01" && r.pontos[0].descricao == "SPT");
}

TESTE("Pontos: TXT com espaços (E N Z) é ENZD e numera os pontos") {
  const auto r = levantamento::lerPontos("541606.662 9438792.717 69.339\n541617.478 9438792.495 69.691\n541699.292 9438807.467 77.214\n");
  VERIFICA(r.pontos.size() == 3 && r.formato == FormatoPontos::ENZD);
  VERIFICA(r.pontos[2].id == "3");
}

TESTE("Pontos: CSV com vírgula (P,E,N,Z,D) é PENZD; repetidos saem e conflitos de cota são contados") {
  const auto r = levantamento::lerPontos("1,541606.662,9438792.717,69.339,SPT\n2,541617.478,9438792.495,69.691,SPT\n3,541606.662,9438792.717,70.0,X\n");
  VERIFICA(r.formato == FormatoPontos::PENZD);
  PERTO(r.pontos[0].n, 9438792.717, 1e-9);
  VERIFICA(r.pontos.size() == 2 && r.repetidos == 1 && r.conflitos == 1);
  VERIFICA(levantamento::lerPontos("").avisos.size() == 1);
  // Milhar com ponto e vírgula decimal.
  const auto m = levantamento::lerPontos("A;9.438.792,717;541.606,662;69,339\n");
  VERIFICA(m.pontos.size() == 1);
  PERTO(m.pontos[0].n, 9438792.717, 1e-6);
}

TESTE("Pontos: volta em PNEZD e entram no desenho numa transação, com atributos") {
  const auto r = levantamento::lerPontos("P1;9400000,5;500000,25;100,125;ESTACA, BORDO\n");
  const std::string csv = levantamento::pontosParaCsv(r.pontos);
  VERIFICA(csv.find("P1,9400000.500,500000.250,100.125,ESTACA  BORDO") != std::string::npos);
  doc::Documento d;
  VERIFICA(levantamento::inserirPontos(d, r.pontos) == 1);
  VERIFICA(d.camada("PONTOS") != nullptr);
  const auto& e = d.entidades().front();
  const auto* p = std::get_if<doc::Ponto>(&e.g);
  VERIFICA(p && std::abs(p->z - 100.125) < 1e-12);
  VERIFICA(e.atributos.size() == 2 && e.atributos[0].second == "P1");
  d.desfazer();
  VERIFICA(d.tamanho() == 0);
}
