#include "alvs/arquivos/dxf.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
template <class T>
size_t contar(const doc::Documento& d) {
  size_t n = 0;
  for (const auto& e : d.entidades()) n += std::holds_alternative<T>(e.g);
  return n;
}
}  // namespace

TESTE("DXF: lê o R12 gerado pelo ALVS Infra 0.3") {
  doc::Documento d;
  auto r = dxf::lerArquivo(std::string(ALVS_DADOS_TESTE) + "/exemplo_r12.dxf", d);
  VERIFICA(r.ok);
  VERIFICA(r.versao == "AC1009");
  VERIFICA(contar<doc::Ponto>(d) == 4);
  VERIFICA(contar<doc::Polilinha>(d) == 1);
  for (const auto& e : d.entidades())
    if (auto pl = std::get_if<doc::Polilinha>(&e.g)) VERIFICA(pl->v.size() == 4);
}

TESTE("DXF: lê o R2000 com LWPOLYLINE") {
  doc::Documento d;
  auto r = dxf::lerArquivo(std::string(ALVS_DADOS_TESTE) + "/exemplo_r2000.dxf", d);
  VERIFICA(r.ok);
  VERIFICA(r.versao == "AC1015");
  VERIFICA(contar<doc::Polilinha>(d) == 2);
  VERIFICA(contar<doc::Ponto>(d) == 1);
}

TESTE("DXF: gravar em R12 e ler de volta mantém geometria, camadas e acentos") {
  doc::Documento d;
  doc::Entidade e;
  e.camada = "EIXO_ESTRADA";
  e.g = doc::Linha{{543806.125, 9438711.5}, {543906.25, 9438811.75}};
  d.adicionar(e);
  e.camada = "POLÍGONOS";
  e.cor = 1;
  e.g = doc::Polilinha{{{0, 0}, {10, 0}, {10, 10}}, {0, 0.414213562, 0}, true, 12.5};
  d.adicionar(e);
  e.cor = doc::COR_DA_CAMADA;
  e.camada = "TEXTOS";
  e.g = doc::Texto{{1, 2}, 2.5, 30, "Área de preservação"};
  d.adicionar(e);
  e.g = doc::Arco{{5, 5}, 3, 10, 200};
  d.adicionar(e);
  e.g = doc::Circulo{{-5, -5}, 1.25};
  d.adicionar(e);

  const std::string s = dxf::gravarR12(d);
  doc::Documento lido;
  auto r = dxf::ler(s, lido);
  VERIFICA(r.ok);
  VERIFICA(r.lidas == 5);
  VERIFICA(r.ignorados.empty());
  VERIFICA(r.cp1252);  // o R12 grava em Windows-1252 e a leitura converte de volta
  VERIFICA(lido.camada("POLÍGONOS") != nullptr);
  for (const auto& x : lido.entidades()) {
    if (auto l = std::get_if<doc::Linha>(&x.g)) {
      PERTO(l->a.x, 543806.125, 1e-9);
      PERTO(l->b.y, 9438811.75, 1e-9);
      VERIFICA(x.camada == "EIXO_ESTRADA");
    } else if (auto pl = std::get_if<doc::Polilinha>(&x.g)) {
      VERIFICA(pl->fechada);
      VERIFICA(pl->v.size() == 3);
      PERTO(pl->bulge[1], 0.414213562, 1e-9);
      PERTO(pl->elevacao, 12.5, 1e-9);
      VERIFICA(x.cor == 1);
    } else if (auto t = std::get_if<doc::Texto>(&x.g)) {
      VERIFICA(t->conteudo == "Área de preservação");
      PERTO(t->rotacao, 30, 1e-9);
    } else if (auto a = std::get_if<doc::Arco>(&x.g)) {
      PERTO(a->anguloFinal, 200, 1e-9);
    } else if (auto c = std::get_if<doc::Circulo>(&x.g)) {
      PERTO(c->r, 1.25, 1e-9);
    }
  }
}

TESTE("DXF: tipos não suportados são contados, \\U+ e %%d são decodificados") {
  const char* s =
      "0\nSECTION\n2\nENTITIES\n"
      "0\nSPLINE\n8\n0\n70\n8\n"
      "0\nTEXT\n8\nCOTAS\n10\n0\n20\n0\n40\n1\n1\n45%%d \\U+00E1rea\n"
      "0\nMTEXT\n8\n0\n10\n1\n20\n1\n40\n2\n3\nPrimeira\n1\n\\PSegunda {\\fArial|b0;linha}\n"
      "0\nENDSEC\n0\nEOF\n";
  doc::Documento d;
  auto r = dxf::ler(s, d);
  VERIFICA(r.ok);
  VERIFICA(r.lidas == 2);
  VERIFICA(r.ignorados["SPLINE"] == 1);
  bool achouTexto = false, achouMtext = false;
  for (const auto& e : d.entidades()) {
    auto t = std::get_if<doc::Texto>(&e.g);
    if (!t) continue;
    if (t->conteudo == "45° área") achouTexto = true;
    if (t->conteudo == "Primeira\nSegunda linha") achouMtext = true;
  }
  VERIFICA(achouTexto);
  VERIFICA(achouMtext);
}

TESTE("DXF: arquivo inválido é recusado com mensagem") {
  doc::Documento d;
  VERIFICA(!dxf::ler("isto não é dxf\n", d).ok);
  VERIFICA(!dxf::lerArquivo("/caminho/que/nao/existe.dxf", d).ok);
  VERIFICA(!dxf::ler("AutoCAD Binary DXF\r\n\x1a", d).ok);
}
