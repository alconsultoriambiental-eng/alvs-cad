// Projeto .alvs: ida e volta exata de tudo (geometrias, camadas, atributos, imagens e fuso) e erros claros.

#include <cmath>
#include <cstdio>

#include "alvs/arquivos/projeto.hpp"
#include "teste.hpp"

using namespace alvs;

TESTE("Projeto .alvs: ida e volta bit a bit de todos os tipos, camadas, atributos, imagens e fuso") {
  doc::Documento d;
  d.definirCamada({"EIXO", 1, true, false});
  d.definirCamada({"OCULTA\tcom tab", 3, false, true});
  const double x = 500000.123456789012, y = 9400000.987654321098;
  doc::Entidade pt{0, "EIXO", 5, doc::Ponto{{x, y}, 812.25}};
  pt.atributos = {{"NOME", "Nascente São João"}, {"obs", "linha 1\nlinha 2\tcom tab e \\ barra"}};
  d.adicionar(pt);
  d.adicionar({0, "EIXO", doc::COR_DA_CAMADA, doc::Linha{{x, y}, {x + 1e-9, y - 0.1}, 1, 2}});
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Polilinha{{{0, 0}, {10, 0}, {10, 10}}, {0, 0.41421356237309503, 0}, true, 99.5}});
  d.adicionar({0, "0", 30, doc::Circulo{{1.0 / 3.0, 2.0 / 3.0}, std::sqrt(2.0)}});
  d.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Arco{{0, 0}, 5, 350, 10}});
  d.adicionar({0, "OCULTA\tcom tab", doc::COR_DA_CAMADA, doc::Texto{{1, 2}, 2.5, 33.3, "Área \"A\"\tB"}});
  raster::Georreferencia g{0.5, 0, 500000, 0, -0.5, 9400000, 31983};
  d.adicionarImagem({"/dados/projeto/fotos/orto.tif", 800, 600, g, false});
  d.adicionarImagem({"/outro/lugar/carta.png", 10, 20, raster::semGeorreferencia(20), true});
  projeto::Extras ex{24, geodesia::Hemisferio::Sul};

  const std::string s = projeto::gravar(d, ex, "/dados/projeto");
  VERIFICA(s.find("IMAGEM\tfotos/orto.tif") != std::string::npos);      // relativo à pasta do projeto
  VERIFICA(s.find("IMAGEM\t/outro/lugar/carta.png") != std::string::npos);  // fora dela, absoluto

  doc::Documento v;
  projeto::Extras ev;
  const auto r = projeto::ler(s, v, ev, "/dados/projeto");
  VERIFICA(r.ok && r.objetos == 6 && r.imagens == 2 && r.avisos.empty());
  VERIFICA(ev.fuso == 24 && ev.hemisferio == geodesia::Hemisferio::Sul);
  VERIFICA(v.camada("OCULTA\tcom tab") && !v.camada("OCULTA\tcom tab")->visivel && v.camada("OCULTA\tcom tab")->travada);
  VERIFICA(v.camada("EIXO")->cor == 1);
  const auto& p0 = v.entidades()[0];
  VERIFICA(std::get<doc::Ponto>(p0.g).p.x == x && std::get<doc::Ponto>(p0.g).p.y == y);  // exato, sem tolerância
  VERIFICA(p0.cor == 5 && p0.atributos == pt.atributos);
  VERIFICA(std::get<doc::Linha>(v.entidades()[1].g).b.x == x + 1e-9);
  const auto& pl = std::get<doc::Polilinha>(v.entidades()[2].g);
  VERIFICA(pl.fechada && pl.elevacao == 99.5 && pl.bulge[1] == 0.41421356237309503);
  VERIFICA(std::get<doc::Circulo>(v.entidades()[3].g).r == std::sqrt(2.0));
  VERIFICA(std::get<doc::Arco>(v.entidades()[4].g).anguloInicial == 350);
  VERIFICA(std::get<doc::Texto>(v.entidades()[5].g).conteudo == "Área \"A\"\tB");
  VERIFICA(v.imagens()[0].caminho == "/dados/projeto/fotos/orto.tif" && !v.imagens()[0].visivel);
  VERIFICA(v.imagens()[0].geo.epsg == 31983 && v.imagens()[0].geo.c == 500000);
  VERIFICA(!v.imagens()[1].geo.epsg);
  VERIFICA(!v.podeDesfazer());  // abrir não entra no histórico
  // Gravar de novo dá exatamente o mesmo texto.
  VERIFICA(projeto::gravar(v, ev, "/dados/projeto") == s);
}

TESTE("Projeto .alvs: cabeçalho, linhas danificadas e registros desconhecidos") {
  doc::Documento d;
  projeto::Extras x;
  VERIFICA(!projeto::ler("", d, x).ok);
  VERIFICA(!projeto::ler("0\nSECTION\n", d, x).ok);
  const auto r = projeto::ler("ALVSCAD\t1\nLINHA\t0\t256\t0\t0\t1\n", d, x);
  VERIFICA(!r.ok && r.erro.find("linha 2") != std::string::npos && d.tamanho() == 0);
  VERIFICA(!projeto::ler("ALVSCAD\t1\nATR\ta\tb\n", d, x).ok);
  const auto novo = projeto::ler("ALVSCAD\t2\r\nCOTA\t1\t2\r\nPONTO\t0\t256\t1\t2\t3\r\n", d, x);
  VERIFICA(novo.ok && novo.objetos == 1 && novo.avisos.size() == 2);

  // Arquivo no disco, gravado por cima de um anterior.
  const std::string c = "alvs_teste_projeto.alvs";
  doc::Documento d2;
  d2.adicionar({0, "0", doc::COR_DA_CAMADA, doc::Circulo{{0, 0}, 1}});
  VERIFICA(projeto::gravarArquivo(c, d2, {}));
  VERIFICA(projeto::gravarArquivo(c, d2, {}));
  doc::Documento d3;
  VERIFICA(projeto::lerArquivo(c, d3, x).ok && d3.tamanho() == 1);
  std::remove(c.c_str());
}
