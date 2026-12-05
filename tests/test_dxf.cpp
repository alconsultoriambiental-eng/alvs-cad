#include <algorithm>
#include <cmath>
#include <sstream>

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
      "0\n3DSOLID\n8\n0\n70\n1\n"
      "0\nTEXT\n8\nCOTAS\n10\n0\n20\n0\n40\n1\n1\n45%%d \\U+00E1rea\n"
      "0\nMTEXT\n8\n0\n10\n1\n20\n1\n40\n2\n3\nPrimeira\n1\n\\PSegunda {\\fArial|b0;linha}\n"
      "0\nENDSEC\n0\nEOF\n";
  doc::Documento d;
  auto r = dxf::ler(s, d);
  VERIFICA(r.ok);
  VERIFICA(r.lidas == 2);
  VERIFICA(r.ignorados["3DSOLID"] == 1);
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

TESTE("DXF 2000: grava handles únicos abaixo do $HANDSEED e volta igual pela leitura, com a imagem de fundo") {
  doc::Documento d;
  d.definirCamada(doc::Camada{"MURO", 3});
  d.adicionar({0, "MURO", 1, doc::Linha{{0, 0}, {10, 5}, 0, 0}});
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Polilinha{{{0, 0}, {10, 0}, {10, 10}}, {0, 0.5, 0}, true, 2.5}});
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Arco{{5, 5}, 3, 10, 200}});
  d.adicionar({0, "MURO", doc::COR_DA_CAMADA, doc::Texto{{1, 1}, 2.5, 30, "Ação"}});
  doc::ImagemFundo im;
  im.caminho = "/projetos/obra/fotos/orto.tif";
  im.largura = 200;
  im.altura = 100;
  im.geo.a = 0.5;
  im.geo.e = -0.5;
  im.geo.c = 500000;
  im.geo.f = 9400050;
  d.adicionarImagem(im);

  const std::string s = dxf::gravar2000(d, "/projetos/obra");
  VERIFICA(s.find("AC1015") != std::string::npos);
  VERIFICA(s.find("\n  1\nfotos/orto.tif\n") != std::string::npos);  // relativo à pasta do DXF

  // Handles (código 5 e 105) únicos e menores que o $HANDSEED.
  std::vector<unsigned long> hs;
  unsigned long seed = 0;
  std::istringstream in(s);
  std::string cod, val, anterior;
  while (std::getline(in, cod) && std::getline(in, val)) {
    const int c = std::stoi(cod);
    if (anterior == "$HANDSEED" && c == 5) seed = std::stoul(val, nullptr, 16);
    else if (c == 5 || c == 105) hs.push_back(std::stoul(val, nullptr, 16));
    if (c == 9) anterior = val;
  }
  std::sort(hs.begin(), hs.end());
  VERIFICA(std::adjacent_find(hs.begin(), hs.end()) == hs.end());
  VERIFICA(!hs.empty() && seed > hs.back());

  doc::Documento lido;
  const auto r = dxf::ler(s, lido);
  VERIFICA(r.ok && r.versao == "AC1015");
  VERIFICA(r.lidas == 4 && r.ignorados.empty());
  VERIFICA(r.imagens == 1 && lido.imagens().size() == 1);
  VERIFICA(lido.camada("MURO") && lido.camada("MURO")->cor == 3);
  if (!lido.imagens().empty()) {
    const auto& li = lido.imagens()[0];
    VERIFICA(li.caminho == "fotos/orto.tif" && li.largura == 200 && li.altura == 100);
    const auto a = li.geo.terreno(0, 0), b = im.geo.terreno(0, 0);
    PERTO(a.x, b.x, 1e-9);
    PERTO(a.y, b.y, 1e-9);
    PERTO(li.geo.a, 0.5, 1e-12);
    PERTO(li.geo.e, -0.5, 1e-12);
  }
  for (const auto& x : lido.entidades()) {
    if (const auto* pl = std::get_if<doc::Polilinha>(&x.g)) {
      VERIFICA(pl->fechada && pl->v.size() == 3);
      PERTO(pl->bulge[1], 0.5, 1e-12);
      PERTO(pl->elevacao, 2.5, 1e-12);
    } else if (const auto* t = std::get_if<doc::Texto>(&x.g)) {
      VERIFICA(t->conteudo == "Ação" && x.camada == "MURO");
    } else if (const auto* l = std::get_if<doc::Linha>(&x.g)) {
      VERIFICA(x.cor == 1);
      PERTO(l->b.y, 5, 1e-12);
    }
  }
}

TESTE("DXF 2000 sem imagens nem objetos ainda tem a estrutura mínima") {
  doc::Documento d;
  const std::string s = dxf::gravar2000(d);
  for (const char* item : {"*Model_Space", "*Paper_Space", "ACAD_GROUP", "ACAD_LAYOUT", "BLOCK_RECORD", "$HANDSEED"})
    VERIFICA(s.find(item) != std::string::npos);
  VERIFICA(s.find("IMAGEDEF") == std::string::npos);
  doc::Documento lido;
  VERIFICA(dxf::ler(s, lido).ok);
  VERIFICA(lido.camada("0") != nullptr);
}

TESTE("DXF com blocos (feito pelo ezdxf): INSERT, aninhado, MINSERT, escala diferente e atributo") {
  doc::Documento d;
  const auto r = dxf::lerArquivo(std::string(ALVS_DADOS_TESTE) + "/blocos.dxf", d);
  VERIFICA(r.ok);
  VERIFICA(r.ignorados.empty());
  VERIFICA(r.insercoes == 4);
  // Gabarito do próprio ezdxf: 8 círculos + 1 elipse (aqui polilinha) + 9 linhas + 7 polilinhas + 1 atributo.
  VERIFICA(r.lidas == 26);
  VERIFICA(contar<doc::Circulo>(d) == 8);
  VERIFICA(contar<doc::Linha>(d) == 9);
  VERIFICA(contar<doc::Polilinha>(d) == 8);
  VERIFICA(contar<doc::Texto>(d) == 1);
  bool poste = false, aninhado = false, atributo = false, placa = false;
  for (const auto& e : d.entidades()) {
    if (const auto* c = std::get_if<doc::Circulo>(&e.g)) {
      // POSTE girado 90° em (100,50): o círculo da camada 0 e cor DOBLOCO herda camada e cor do INSERT.
      if (geo::quase(c->c, {100, 50}, 1e-9)) poste = e.camada == "POSTES" && e.cor == 1 && std::abs(c->r - 1) < 1e-12;
      // POSTE dentro do LOTE (giro 30°, escala 2; o POSTE com escala 0,5): raio 1 em (1,464; 5,464).
      if (geo::quase(c->c, {4 * std::cos(geo::PI / 6) - 4 * std::sin(geo::PI / 6), 4 * std::sin(geo::PI / 6) + 4 * std::cos(geo::PI / 6)}, 1e-9))
        aninhado = std::abs(c->r - 1) < 1e-12;
    } else if (const auto* l = std::get_if<doc::Linha>(&e.g)) {
      if (geo::quase(l->a, {100, 50}, 1e-9)) placa = e.camada == "PLACAS" && geo::quase(l->b, {100, 52}, 1e-9);
    } else if (const auto* t = std::get_if<doc::Texto>(&e.g)) {
      atributo = t->conteudo == "P-07";
    }
  }
  // MINSERT 3 colunas × 2 linhas, a cada 10 e 20: um quadrado do LOTE começando em cada posição.
  size_t grade = 0;
  for (const auto& e : d.entidades())
    if (const auto* pl = std::get_if<doc::Polilinha>(&e.g))
      for (int c = 0; c < 3; ++c)
        for (int l = 0; l < 2; ++l) grade += pl->fechada && pl->v.size() == 4 && geo::quase(pl->v[0], {200.0 + 10 * c, 20.0 * l}, 1e-9);
  VERIFICA(grade == 6);
  VERIFICA(poste);
  VERIFICA(aninhado);
  VERIFICA(placa);
  VERIFICA(atributo);
}

TESTE("DXF com ELLIPSE e SPLINE (feito pelo ezdxf) vira polilinhas com a mesma extensão") {
  doc::Documento d;
  const auto r = dxf::lerArquivo(std::string(ALVS_DADOS_TESTE) + "/curvas.dxf", d);
  VERIFICA(r.ok && r.ignorados.empty());
  VERIFICA(r.lidas == 5 && contar<doc::Polilinha>(d) == 5);
  // Extensões calculadas pelo ezdxf (bbox exato das curvas), na ordem do arquivo.
  const double gabarito[5][4] = {{3.9163, 1.3941, 16.0837, 8.6059},
                                 {39.0, -4.0, 40.0, 4.0},
                                 {0.0, 14.9978, 25.0, 31.1517},
                                 {50.0, 20.0, 70.0, 24.1421},
                                 {80.0, 0.0, 90.0, 5.0}};
  size_t k = 0;
  for (const auto& e : d.entidades()) {
    if (k >= 5) break;
    const geo::Caixa cx = doc::caixa(e.g);
    PERTO(cx.min.x, gabarito[k][0], 5e-3);
    PERTO(cx.min.y, gabarito[k][1], 5e-3);
    PERTO(cx.max.x, gabarito[k][2], 5e-3);
    PERTO(cx.max.y, gabarito[k][3], 5e-3);
    ++k;
  }
  // A elipse inteira fecha; a meia elipse não.
  VERIFICA(std::get<doc::Polilinha>(d.entidades()[0].g).fechada);
  VERIFICA(!std::get<doc::Polilinha>(d.entidades()[1].g).fechada);
  // O arco racional (pesos 1, √½, 1) é um arco de círculo exato: todos os pontos a 10√2 de (60, 10).
  for (const auto& q : std::get<doc::Polilinha>(d.entidades()[3].g).v) PERTO(geo::distancia(q, {60, 10}), 10 * std::sqrt(2.0), 1e-9);
}
