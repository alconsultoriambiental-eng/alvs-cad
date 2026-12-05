#include "alvs/documento/documento.hpp"
#include "teste.hpp"

using namespace alvs;
using namespace alvs::doc;

namespace {
Entidade linha(double x0, double y0, double x1, double y1, std::string camada = "0") {
  Entidade e;
  e.camada = std::move(camada);
  e.g = Linha{{x0, y0}, {x1, y1}};
  return e;
}
}  // namespace

TESTE("Documento: adicionar, desfazer e refazer") {
  Documento d;
  const Id a = d.adicionar(linha(0, 0, 10, 0));
  d.adicionar(linha(0, 0, 0, 10, "EIXO"));
  VERIFICA(d.tamanho() == 2);
  VERIFICA(d.camada("EIXO") != nullptr);
  VERIFICA(d.desfazer() == "Adicionar");
  VERIFICA(d.tamanho() == 1);
  VERIFICA(d.procurar(a) != nullptr);
  d.refazer();
  VERIFICA(d.tamanho() == 2);
  VERIFICA(!d.podeRefazer());
}

TESTE("Documento: transação agrupa várias alterações num só desfazer") {
  Documento d;
  d.iniciar("Retângulo");
  d.adicionar(linha(0, 0, 10, 0));
  d.adicionar(linha(10, 0, 10, 5));
  d.adicionar(linha(10, 5, 0, 5));
  d.adicionar(linha(0, 5, 0, 0));
  d.confirmar();
  VERIFICA(d.tamanho() == 4);
  VERIFICA(d.desfazer() == "Retângulo");
  VERIFICA(d.tamanho() == 0);
  VERIFICA(d.refazer() == "Retângulo");
  VERIFICA(d.tamanho() == 4);
}

TESTE("Documento: alterar e apagar voltam ao estado anterior") {
  Documento d;
  const Id a = d.adicionar(linha(0, 0, 10, 0));
  d.substituir(a, Linha{{0, 0}, {20, 0}});
  PERTO(std::get<Linha>(d.procurar(a)->g).b.x, 20, 0);
  d.desfazer();
  PERTO(std::get<Linha>(d.procurar(a)->g).b.x, 10, 0);
  d.remover(a);
  VERIFICA(d.procurar(a) == nullptr);
  d.desfazer();
  VERIFICA(d.procurar(a) != nullptr);
}

TESTE("Documento: cancelar desfaz a transação aberta e nova alteração limpa o refazer") {
  Documento d;
  d.adicionar(linha(0, 0, 1, 1));
  d.iniciar("Teste");
  d.adicionar(linha(0, 0, 2, 2));
  d.cancelar();
  VERIFICA(d.tamanho() == 1);
  d.desfazer();
  VERIFICA(d.podeRefazer());
  d.adicionar(linha(5, 5, 6, 6));
  VERIFICA(!d.podeRefazer());
}

TESTE("Documento: extensão inclui a curvatura de arcos e círculos") {
  Documento d;
  Entidade c;
  c.g = Circulo{{0, 0}, 5};
  d.adicionar(c);
  Entidade a;
  a.g = Arco{{20, 0}, 5, 0, 180};  // semicírculo de cima: passa pelo topo (20, 5)
  d.adicionar(a);
  auto ext = d.extensao();
  PERTO(ext.min.x, -5, 1e-12);
  PERTO(ext.max.x, 25, 1e-12);
  PERTO(ext.max.y, 5, 1e-12);
  PERTO(ext.min.y, -5, 1e-12);
  const auto cx = caixa(Arco{{0, 0}, 1, 0, 90});
  PERTO(cx.max.x, 1, 1e-12);
  PERTO(cx.min.x, 0, 1e-12);  // o quarto de arco não passa pelo lado esquerdo
}

TESTE("Documento: desfazer num documento grande custa só o que mudou") {
  Documento d;
  d.iniciar("Carga");
  for (int i = 0; i < 100000; ++i) d.adicionar(linha(i, 0, i, 1));
  d.confirmar();
  const Id a = d.adicionar(linha(-1, -1, -2, -2));
  d.remover(a);
  d.desfazer();
  VERIFICA(d.procurar(a) != nullptr);
  VERIFICA(d.tamanho() == 100001);
}
