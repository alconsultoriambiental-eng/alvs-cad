// TIN de Delaunay e curvas de nível.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <random>

#include "alvs/comandos/sessao.hpp"
#include "alvs/levantamento/pontos.hpp"
#include "alvs/superficie/tin.hpp"
#include "teste.hpp"

using namespace alvs;

namespace {
bool noCirculo(geo::Vec2 a, geo::Vec2 b, geo::Vec2 c, geo::Vec2 p) {
  // Estritamente dentro do círculo de a, b, c (anti-horário), com folga relativa.
  const double ax = a.x - p.x, ay = a.y - p.y, bx = b.x - p.x, by = b.y - p.y, cx = c.x - p.x, cy = c.y - p.y;
  const double det = (ax * ax + ay * ay) * (bx * cy - cx * by) - (bx * bx + by * by) * (ax * cy - cx * ay) +
                     (cx * cx + cy * cy) * (ax * by - bx * ay);
  return det > 1e-6;
}
}  // namespace

TESTE("TIN: Delaunay de 400 pontos aleatórios em UTM — círculo vazio, anti-horário e 2n − h − 2 triângulos") {
  std::mt19937 g(42);
  std::uniform_real_distribution<double> ux(0, 500), uy(0, 300);
  std::vector<geo::Vec2> p;
  std::vector<double> z;
  for (int i = 0; i < 400; ++i) {
    p.push_back({541000 + ux(g), 9438000 + uy(g)});
    z.push_back(50 + 0.01 * p.back().x);
  }
  const auto tin = superficie::triangular(p, z);
  VERIFICA(tin.p.size() == 400);
  // Euler: triângulos = 2n − h − 2, com h vértices na casca. Conta h pelas arestas usadas uma vez só.
  std::map<std::pair<int, int>, int> uso;
  for (const auto& t : tin.t)
    for (int k = 0; k < 3; ++k) uso[{std::min(t[k], t[(k + 1) % 3]), std::max(t[k], t[(k + 1) % 3])}]++;
  size_t h = 0;
  for (const auto& [a, n] : uso) h += n == 1;
  VERIFICA(tin.t.size() == 2 * 400 - h - 2);
  size_t ruins = 0, horarios = 0;
  for (const auto& t : tin.t) {
    const auto a = tin.p[t[0]] - geo::Vec2{541000, 9438000}, b = tin.p[t[1]] - geo::Vec2{541000, 9438000},
               c = tin.p[t[2]] - geo::Vec2{541000, 9438000};
    if (geo::vetorial(b - a, c - a) <= 0) ++horarios;
    for (const auto& q0 : tin.p) {
      const auto q = q0 - geo::Vec2{541000, 9438000};
      if (noCirculo(a, b, c, q)) ++ruins;
    }
  }
  VERIFICA(horarios == 0);
  VERIFICA(ruins == 0);
}

TESTE("TIN: grade regular (pontos cocirculares) e pontos colineares não quebram") {
  std::vector<geo::Vec2> p;
  std::vector<double> z;
  for (int i = 0; i < 10; ++i)
    for (int j = 0; j < 10; ++j) { p.push_back({double(i), double(j)}); z.push_back(0); }
  const auto tin = superficie::triangular(p, z);
  VERIFICA(tin.t.size() == 2 * 9 * 9);
  double area = 0;
  for (const auto& t : tin.t) area += geo::vetorial(tin.p[t[1]] - tin.p[t[0]], tin.p[t[2]] - tin.p[t[0]]) / 2;
  PERTO(area, 81.0, 1e-9);
  const auto linha = superficie::triangular({{0, 0}, {1, 1}, {2, 2}, {3, 3}}, {0, 0, 0, 0});
  VERIFICA(linha.t.empty());
  // Repetidos saem.
  const auto rep = superficie::triangular({{0, 0}, {1, 0}, {0, 1}, {0, 0}}, {1, 2, 3, 9});
  VERIFICA(rep.p.size() == 3 && rep.t.size() == 1);
}

TESTE("TIN: aresta máxima tira os triângulos compridos; cota interpolada no plano") {
  std::vector<geo::Vec2> p = {{0, 0}, {10, 0}, {10, 10}, {0, 10}, {100, 5}};
  std::vector<double> z = {100, 100.5, 100.7, 100.2, 105};
  const auto todos = superficie::triangular(p, z);
  const auto curtos = superficie::triangular(p, z, 20);
  VERIFICA(todos.t.size() == 3 + 2 - 0 || todos.t.size() >= 3);
  VERIFICA(curtos.t.size() == 2);
  // Plano z = 100 + 0,05x + 0,02y: a cota em qualquer ponto interno é exata.
  std::vector<double> zp;
  for (const auto& q : p) zp.push_back(100 + 0.05 * q.x + 0.02 * q.y);
  const auto plano = superficie::triangular(p, zp);
  const auto c = superficie::cotaEm(plano, {3.3, 7.1});
  VERIFICA(c.has_value());
  if (c) PERTO(*c, 100 + 0.05 * 3.3 + 0.02 * 7.1, 1e-9);
  VERIFICA(!superficie::cotaEm(plano, {-5, -5}));
}

TESTE("Curvas de nível num plano: retas, cota exata nos vértices, mestras a cada 5") {
  std::mt19937 g(7);
  std::uniform_real_distribution<double> u(0, 200);
  std::vector<geo::Vec2> p = {{0, 0}, {200, 0}, {200, 200}, {0, 200}};
  for (int i = 0; i < 300; ++i) p.push_back({u(g), u(g)});
  std::vector<double> z;
  for (const auto& q : p) z.push_back(100 + 0.05 * q.x + 0.02 * q.y);
  const auto tin = superficie::triangular(p, z);
  const auto cv = superficie::curvasDeNivel(tin, 1, 5);
  // Níveis de 101 a 113: o 100 e o 114 só tocam um canto (um ponto, não uma linha).
  VERIFICA(!cv.empty());
  PERTO(cv.front().nivel, 101, 1e-12);
  PERTO(cv.back().nivel, 113, 1e-12);
  double erro = 0;
  size_t trechos = 0;
  for (const auto& c : cv) {
    VERIFICA(c.mestra == (std::fmod(c.nivel, 5) == 0));
    trechos += c.linhas.size();
    for (const auto& l : c.linhas)
      for (const auto& q : l) erro = std::max(erro, std::abs(100 + 0.05 * q.x + 0.02 * q.y - c.nivel));
  }
  PERTO(erro, 0, 1e-9);
  // Num plano, cada nível é um único trecho contínuo.
  size_t internos = 0;
  for (const auto& c : cv) if (c.nivel > 100.5 && c.nivel < 113.5) internos += c.linhas.size() == 1;
  VERIFICA(internos == 13);
}

TESTE("Curvas de nível num morro: curvas fechadas") {
  std::vector<geo::Vec2> p;
  std::vector<double> z;
  for (int i = -10; i <= 10; ++i)
    for (int j = -10; j <= 10; ++j) {
      p.push_back({i * 5.0 + 0.3 * std::sin(j), j * 5.0 + 0.3 * std::cos(i)});
      z.push_back(50 - 0.01 * (p.back().x * p.back().x + p.back().y * p.back().y));
    }
  const auto cv = superficie::curvasDeNivel(superficie::triangular(p, z), 5, 5);
  bool fechada = false;
  for (const auto& c : cv)
    if (std::abs(c.nivel - 40) < 1e-9)
      for (const auto& l : c.linhas) fechada |= l.size() > 3 && geo::quase(l.front(), l.back(), 1e-9);
  VERIFICA(fechada);
}

TESTE("Curvas de nível passando exatamente pelos vértices (cotas inteiras) ficam contínuas") {
  std::vector<geo::Vec2> p;
  std::vector<double> z;
  for (int i = 0; i <= 10; ++i)
    for (int j = 0; j <= 10; ++j) { p.push_back({double(i), double(j) + 0.01 * i}); z.push_back(double(i)); }
  const auto cv = superficie::curvasDeNivel(superficie::triangular(p, z), 1, 5);
  for (const auto& c : cv) {
    if (c.nivel < 0.5 || c.nivel > 9.5) continue;
    VERIFICA(c.linhas.size() == 1);
    if (c.linhas.size() == 1) {
      double comp = 0;
      for (size_t k = 1; k < c.linhas[0].size(); ++k) comp += geo::distancia(c.linhas[0][k - 1], c.linhas[0][k]);
      PERTO(comp, 10.0, 1e-9);
    }
  }
}

TESTE("CURVAS e TIN pela linha de comando: camadas, cota nos atributos e desfazer") {
  doc::Documento d;
  cmd::Sessao s(d);
  std::vector<levantamento::PontoLevantado> pts;
  for (int i = 0; i <= 8; ++i)
    for (int j = 0; j <= 8; ++j)
      pts.push_back({std::to_string(i * 9 + j), 500000 + i * 10.0 + 0.1 * j, 9400000 + j * 10.0, 100 + i * 1.3 + j * 0.4, "TN"});
  VERIFICA(levantamento::inserirPontos(d, pts) == pts.size());
  const size_t antes = d.entidades().size();
  s.selecionarTudo();
  s.texto("CURVAS 0");  // intervalo zero: recusa
  VERIFICA(d.entidades().size() == antes);
  s.selecionarTudo();
  s.texto("CURVAS 1 5");
  size_t normais = 0, mestras = 0;
  bool cotaOk = true;
  for (const auto& e : d.entidades()) {
    if (e.camada != "CURVAS" && e.camada != "CURVAS MESTRAS") continue;
    const auto* pl = std::get_if<doc::Polilinha>(&e.g);
    VERIFICA(pl != nullptr);
    if (!pl) continue;
    (e.camada == "CURVAS" ? normais : mestras)++;
    cotaOk &= !e.atributos.empty() && e.atributos[0].first == "COTA";
    if (e.camada == "CURVAS MESTRAS") cotaOk &= std::fmod(pl->elevacao, 5.0) == 0;
  }
  VERIFICA(cotaOk);
  VERIFICA(mestras == 2);   // 105 e 110 (cotas de 100 a 113,6)
  VERIFICA(normais + mestras == 13);  // 101 a 113
  s.texto("U");
  VERIFICA(d.entidades().size() == antes);
  s.selecionarTudo();
  s.texto("TIN");
  size_t arestas = 0;
  for (const auto& e : d.entidades()) arestas += e.camada == "TIN" && std::holds_alternative<doc::Linha>(e.g);
  VERIFICA(arestas == 3 * 81 - 3 - 32);  // 3n − 3 − h, com h = 32 pontos no contorno
}

TESTE("Volume ao plano: exato num plano inclinado e numa pirâmide; equilíbrio na cota média") {
  // Quadrado 10 × 10 com z = x (0 a 10). Até a cota 5: corte = aterro = ∫ metade × 5 × ... = 125 m³.
  std::vector<geo::Vec2> p;
  std::vector<double> z;
  for (int i = 0; i <= 10; ++i)
    for (int j = 0; j <= 10; ++j) { p.push_back({double(i), double(j) + 0.003 * i}); z.push_back(double(i)); }
  const auto tin = superficie::triangular(p, z);
  auto v = superficie::volumeAoPlano(tin, 5);
  PERTO(v.area, 100.0, 1e-6);
  PERTO(v.corte, 125.0, 1e-6);
  PERTO(v.aterro, 125.0, 1e-6);
  v = superficie::volumeAoPlano(tin, 2.5);  // corte = ∫ de 2,5 a 10 de (x − 2,5)·10 = 281,25; aterro = 31,25
  PERTO(v.corte, 281.25, 1e-6);
  PERTO(v.aterro, 31.25, 1e-6);
  v = superficie::volumeAoPlano(tin, -1);   // tudo acima: corte = 10 × 10 × (5 + 1)
  PERTO(v.corte, 600.0, 1e-6);
  PERTO(v.aterro, 0.0, 1e-9);
  PERTO(*superficie::cotaDeEquilibrio(tin), 5.0, 1e-9);
  // Pirâmide de base 2 × 2 e altura 3: volume 4; acima da cota 1,5 sobra a pirâmide semelhante de altura 1,5 → 0,5.
  const std::vector<geo::Vec2> q{{0, 0}, {2, 0}, {2, 2}, {0, 2}, {1, 1}};
  const std::vector<double> zq{0, 0, 0, 0, 3};
  const auto pir = superficie::triangular(q, zq);
  PERTO(superficie::volumeAoPlano(pir, 0).corte, 4.0, 1e-9);
  v = superficie::volumeAoPlano(pir, 1.5);
  PERTO(v.corte, 0.5, 1e-9);
  PERTO(v.aterro, 4 * 1.5 - (4.0 - 0.5), 1e-9);  // caixa até 1,5 menos o que a pirâmide ocupa abaixo dela
  PERTO(*superficie::cotaDeEquilibrio(pir), 1.0, 1e-9);  // volume / área = 4 / 4
}

TESTE("VOLUME pela linha de comando: cota digitada, equilíbrio e uso errado") {
  doc::Documento d;
  cmd::Sessao s(d);
  std::vector<levantamento::PontoLevantado> pts;
  for (int i = 0; i <= 10; ++i)
    for (int j = 0; j <= 10; ++j)
      pts.push_back({std::to_string(i * 11 + j), 500000 + i * 1.0, 9400000 + j * 1.0 + 0.003 * i, 100.0 + i, ""});
  levantamento::inserirPontos(d, pts);
  const size_t antes = d.entidades().size();
  std::string saida;
  auto ler = [&] { for (const auto& m : s.consumirMensagens()) saida += m + "\n"; };
  s.selecionarTudo();
  s.texto("VOLUME 102,5");
  ler();
  VERIFICA(saida.find("corte 281,25 m³, aterro 31,25 m³, saldo 250,00 m³ (sobra material)") != std::string::npos);
  VERIFICA(saida.find("Cota de equilíbrio (corte = aterro): 105,000") != std::string::npos);
  saida.clear();
  s.selecionarTudo();
  s.texto("VOL");
  ler();
  VERIFICA(saida.find("Até a cota 105,000 (equilíbrio): corte 125,00 m³, aterro 125,00 m³") != std::string::npos);
  saida.clear();
  s.texto("VOLUME abc");
  ler();
  VERIFICA(saida.find("Use VOLUME") != std::string::npos);
  VERIFICA(d.entidades().size() == antes);  // só mede, não desenha
}

TESTE("Perfil: exato num plano, quebra fora da superfície e estacas acumuladas") {
  // Plano z = 100 + 0,1 x + 0,05 y num quadrado 0..50.
  std::vector<geo::Vec2> p;
  std::vector<double> z;
  for (int i = 0; i <= 5; ++i)
    for (int j = 0; j <= 5; ++j) { p.push_back({i * 10.0, j * 10.0 + 0.01 * i}); z.push_back(100 + i * 1.0 + 0.05 * p.back().y); }
  const auto tin = superficie::triangular(p, z);
  const auto pf = superficie::perfil(tin, {{5, 5}, {45, 5}, {45, 45}});
  VERIFICA(pf.size() == 1);
  if (pf.size() == 1) {
    VERIFICA(pf[0].size() > 6);  // cruza várias arestas
    PERTO(pf[0].front().distancia, 0.0, 1e-12);
    PERTO(pf[0].back().distancia, 80.0, 1e-9);
    for (const auto& q : pf[0]) {
      const double x = q.distancia <= 40 ? 5 + q.distancia : 45, y = q.distancia <= 40 ? 5 : 5 + (q.distancia - 40);
      PERTO(q.cota, 100 + 0.1 * x + 0.05 * y, 1e-9);
    }
  }
  // Eixo que sai e volta para a superfície (aresta máxima abre um buraco no meio): duas partes.
  std::vector<geo::Vec2> q{{0, 0}, {10, 0}, {0, 10}, {10, 10}, {40, 0}, {50, 0}, {40, 10}, {50, 10}};
  std::vector<double> zq(q.size(), 5.0);
  const auto duas = superficie::triangular(q, zq, 15);
  const auto pf2 = superficie::perfil(duas, {{1, 5}, {49, 5}});
  VERIFICA(pf2.size() == 2);
  if (pf2.size() == 2) {
    PERTO(pf2[0].front().distancia, 0.0, 1e-12);
    PERTO(pf2[1].back().distancia, 48.0, 1e-9);
    VERIFICA(pf2[0].back().distancia < 10 && pf2[1].front().distancia > 38);
  }
}

TESTE("PERFIL pela linha de comando: exige eixo, desenha terreno, grade e estacas; U desfaz") {
  doc::Documento d;
  cmd::Sessao s(d);
  std::vector<levantamento::PontoLevantado> pts;
  for (int i = 0; i <= 6; ++i)
    for (int j = 0; j <= 6; ++j) pts.push_back({std::to_string(i * 7 + j), i * 10.0, j * 10.0 + 0.01 * i, 50 + i * 0.5, ""});
  levantamento::inserirPontos(d, pts);
  const size_t soPontos = d.entidades().size();
  s.selecionarTudo();
  s.texto("PERFIL");
  VERIFICA(d.entidades().size() == soPontos);  // sem eixo, recusa
  bool pediuEixo = false;
  for (const auto& m : s.consumirMensagens()) pediuEixo |= m.find("eixo do perfil") != std::string::npos;
  VERIFICA(pediuEixo);
  doc::Polilinha eixo;
  eixo.v = {{5, 5}, {55, 5}};
  eixo.bulge = {0, 0};
  d.adicionar({0, "0", 256, eixo});
  const size_t antes = d.entidades().size();
  s.selecionarTudo();
  s.texto("PERFIL 10");
  size_t terreno = 0, estacas = 0;
  for (const auto& e : d.entidades()) {
    if (e.camada == "PERFIL TERRENO") {
      ++terreno;
      const auto* pl = std::get_if<doc::Polilinha>(&e.g);
      VERIFICA(pl && pl->v.size() >= 2);
      // Plano z = 50 + 0,05 x: a 10× de exagero, a linha sobe 0,5 por metro.
      if (pl) PERTO((pl->v.back().y - pl->v.front().y) / (pl->v.back().x - pl->v.front().x), 0.5, 1e-9);
    }
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) estacas += t->conteudo.find("+0,00") != std::string::npos;
  }
  VERIFICA(terreno == 1);
  VERIFICA(estacas == 3);  // 0, 20 e 40 m (o fim, 50 m, é 2+10,00)
  s.texto("U");
  VERIFICA(d.entidades().size() == antes);
}

TESTE("Seções transversais: perpendiculares ao eixo, afastamento com sinal e cota exata num plano") {
  // Plano z = 100 + 0,1 x + 0,05 y num quadrado 0..50.
  std::vector<geo::Vec2> p;
  std::vector<double> z;
  for (int i = 0; i <= 5; ++i)
    for (int j = 0; j <= 5; ++j) { p.push_back({i * 10.0, j * 10.0 + 0.01 * i}); z.push_back(100 + 0.1 * p.back().x + 0.05 * p.back().y); }
  const auto tin = superficie::triangular(p, z);
  // Eixo em L: 5,25 → 35,25 → 35,45 (50 m); seções a cada 20 m: estacas 0, 20, 40 e 50.
  const auto sc = superficie::secoesTransversais(tin, {{5, 25}, {35, 25}, {35, 45}}, 20, 4);
  VERIFICA(sc.size() == 4);
  if (sc.size() == 4) {
    PERTO(sc[0].estaca, 0.0, 1e-12);
    PERTO(sc[3].estaca, 50.0, 1e-9);
    // Estaca 20 cai no 1º trecho (x = 25), estaca 40 no 2º (y = 35).
    PERTO(sc[1].centro.x, 25.0, 1e-9);
    PERTO(sc[2].centro.y, 35.0, 1e-9);
    PERTO(sc[2].centro.x, 35.0, 1e-9);
    // No 1º trecho (indo para +x) a esquerda é +y; no 2º (indo para +y) a esquerda é −x.
    PERTO(sc[1].esquerda.y, 29.0, 1e-9);
    PERTO(sc[2].esquerda.x, 31.0, 1e-9);
    for (const auto& s : sc) {
      VERIFICA(s.partes.size() == 1);
      if (s.partes.size() != 1) continue;
      PERTO(s.partes[0].front().distancia, -4.0, 1e-9);
      PERTO(s.partes[0].back().distancia, 4.0, 1e-9);
      const geo::Vec2 u = (s.direita - s.esquerda) * (1.0 / 8);
      for (const auto& q : s.partes[0]) {
        const geo::Vec2 c = s.centro + u * q.distancia;
        PERTO(q.cota, 100 + 0.1 * c.x + 0.05 * c.y, 1e-9);
      }
    }
  }
  // Seção que sai da superfície fica vazia; argumentos inválidos não geram nada.
  const auto fora = superficie::secoesTransversais(tin, {{100, 100}, {120, 100}}, 10, 3);
  VERIFICA(fora.size() == 3);
  for (const auto& s : fora) VERIFICA(s.partes.empty());
  VERIFICA(superficie::secoesTransversais(tin, {{5, 5}, {5, 5}}, 10, 3).empty());
  VERIFICA(superficie::secoesTransversais(tin, {{5, 5}, {45, 5}}, 0, 3).empty());
}

TESTE("SECOES pela linha de comando: exige eixo, desenha planta, quadros e terreno; U desfaz") {
  doc::Documento d;
  cmd::Sessao s(d);
  std::vector<levantamento::PontoLevantado> pts;
  for (int i = 0; i <= 6; ++i)
    for (int j = 0; j <= 6; ++j) pts.push_back({std::to_string(i * 7 + j), i * 10.0, j * 10.0 + 0.01 * i, 50 + j * 0.5, ""});
  levantamento::inserirPontos(d, pts);
  const size_t soPontos = d.entidades().size();
  s.selecionarTudo();
  s.texto("SECOES");
  VERIFICA(d.entidades().size() == soPontos);
  bool pediuEixo = false;
  for (const auto& m : s.consumirMensagens()) pediuEixo |= m.find("eixo das seções") != std::string::npos;
  VERIFICA(pediuEixo);
  s.texto("SECOES 10 x");
  bool uso = false;
  for (const auto& m : s.consumirMensagens()) uso |= m.find("Use SECOES") != std::string::npos;
  VERIFICA(uso);
  doc::Linha eixo{{5, 30}, {55, 30}, 0, 0};
  d.adicionar({0, "0", 256, eixo});
  const size_t antes = d.entidades().size();
  s.selecionarTudo();
  s.texto("SECOES 10 20 2");
  size_t planta = 0, terreno = 0, rotulos = 0;
  for (const auto& e : d.entidades()) {
    if (e.camada == "SECOES PLANTA" && std::holds_alternative<doc::Linha>(e.g)) ++planta;
    if (e.camada == "SECOES TERRENO") {
      ++terreno;
      const auto* pl = std::get_if<doc::Polilinha>(&e.g);
      VERIFICA(pl && pl->v.size() >= 2);
      // Plano z = 50 + 0,05 y; eixo para +x, então a esquerda (afastamento −) é +y e a seção desce para a direita:
      // inclinação −0,05 por metro, 2× de exagero = −0,1.
      if (pl) PERTO((pl->v.back().y - pl->v.front().y) / (pl->v.back().x - pl->v.front().x), -0.1, 1e-9);
    }
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) rotulos += t->conteudo.rfind("Estaca ", 0) == 0;
  }
  VERIFICA(planta == 4);  // 0, 20, 40 e 50 m
  VERIFICA(terreno == 4);
  VERIFICA(rotulos == 4);
  bool resumo = false;
  for (const auto& m : s.consumirMensagens()) resumo |= m.find("4 seções transversais") != std::string::npos;
  VERIFICA(resumo);
  s.texto("U");
  VERIFICA(d.entidades().size() == antes);
}

TESTE("ROTULOS: número, cota e descrição de cada ponto selecionado, em camadas próprias; U desfaz") {
  doc::Documento d;
  cmd::Sessao s(d);
  levantamento::inserirPontos(d, {{"P1", 10, 20, 101.2346, "MARCO"}, {"P2", 30, 20, 99.5, ""}});
  d.adicionar({0, "0", 256, doc::Linha{{0, 0}, {5, 5}, 0, 0}});
  const size_t antes = d.entidades().size();
  s.selecionarTudo();
  s.texto("ROTULOS 2");
  std::map<std::string, std::vector<std::string>> por;
  for (const auto& e : d.entidades())
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) {
      por[e.camada].push_back(t->conteudo);
      if (t->conteudo == "P1") { PERTO(t->p.x, 11.0, 1e-12); PERTO(t->altura, 2.0, 1e-12); }
    }
  VERIFICA((por["PONTOS NUMERO"] == std::vector<std::string>{"P1", "P2"}));
  VERIFICA((por["PONTOS COTA"] == std::vector<std::string>{"101,235", "99,500"}));
  VERIFICA((por["PONTOS DESCRICAO"] == std::vector<std::string>{"MARCO"}));
  VERIFICA(d.entidades().size() == antes + 5);
  s.texto("U");
  VERIFICA(d.entidades().size() == antes);
  s.consumirMensagens();
  s.texto("ROTULOS abc");
  bool uso = false;
  for (const auto& m : s.consumirMensagens()) uso |= m.find("Use ROTULOS") != std::string::npos;
  VERIFICA(uso);
  VERIFICA(d.entidades().size() == antes);
}

TESTE("TABELAPONTOS: grade com título, cabeçalho e uma linha por ponto; U desfaz") {
  doc::Documento d;
  cmd::Sessao s(d);
  levantamento::inserirPontos(d, {{"P1", 10, 20, 101.5, "MARCO"}, {"P2", 30, 25, 99.25, ""}, {"P3", 50, 60, 98, "CERCA"}});
  const size_t antes = d.entidades().size();
  s.selecionarTudo();
  s.texto("TABELAPONTOS 1");
  std::vector<std::string> textos;
  size_t linhas = 0, molduras = 0;
  double xmin = 1e300;
  for (const auto& e : d.entidades()) {
    if (e.camada != "TABELA PONTOS") continue;
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) { textos.push_back(t->conteudo); xmin = std::min(xmin, t->p.x); }
    if (std::holds_alternative<doc::Linha>(e.g)) ++linhas;
    if (const auto* pl = std::get_if<doc::Polilinha>(&e.g)) molduras += pl->fechada;
  }
  VERIFICA(molduras == 1);
  VERIFICA(linhas == 4 + 4);  // 4 divisões horizontais (5 linhas de tabela) e 4 entre as 5 colunas
  VERIFICA(textos.size() == 1 + 5 + 3 * 4 + 2);  // título, cabeçalho, 4 colunas por ponto e 2 descrições
  VERIFICA(textos.front() == "TABELA DE PONTOS (3)");
  VERIFICA(std::find(textos.begin(), textos.end(), "99,250") != textos.end());
  VERIFICA(std::find(textos.begin(), textos.end(), "CERCA") != textos.end());
  VERIFICA(xmin > 50);  // à direita dos pontos
  s.texto("U");
  VERIFICA(d.entidades().size() == antes);
  s.consumirMensagens();
  s.texto("TABELAPONTOS 0");
  bool uso = false;
  for (const auto& m : s.consumirMensagens()) uso |= m.find("Use TABELAPONTOS") != std::string::npos;
  VERIFICA(uso);
}

TESTE("GRADE: moldura arredondada ao intervalo, rótulos E/N, cruzetas ou linhas; U desfaz") {
  doc::Documento d;
  cmd::Sessao s(d);
  d.adicionar({0, "0", 256, doc::Linha{{1012, 2003}, {1188, 2121}, 0, 0}});
  const size_t antes = d.entidades().size();
  s.selecionarTudo();
  s.texto("GRADE 50");
  // Moldura de 1000 a 1200 (4 colunas) por 2000 a 2150 (3 linhas): 3 × 2 cruzetas internas.
  size_t tracos = 0, rotE = 0, rotN = 0;
  const doc::Polilinha* mold = nullptr;
  for (const auto& e : d.entidades()) {
    if (e.camada != "GRADE COORDENADAS") continue;
    if (std::holds_alternative<doc::Linha>(e.g)) ++tracos;
    if (const auto* pl = std::get_if<doc::Polilinha>(&e.g)) mold = pl;
    if (const auto* t = std::get_if<doc::Texto>(&e.g)) {
      rotE += t->conteudo.rfind("E ", 0) == 0;
      if (t->conteudo.rfind("N ", 0) == 0) { ++rotN; PERTO(t->rotacao, 90.0, 1e-12); }
    }
  }
  VERIFICA(mold && mold->fechada);
  if (mold) {
    PERTO(mold->v[0].x, 1000.0, 1e-9);
    PERTO(mold->v[0].y, 2000.0, 1e-9);
    PERTO(mold->v[2].x, 1200.0, 1e-9);
    PERTO(mold->v[2].y, 2150.0, 1e-9);
  }
  VERIFICA(tracos == 3 * 2 * 2);
  VERIFICA(rotE == 5 * 2);
  VERIFICA(rotN == 4 * 2);
  s.texto("U");
  VERIFICA(d.entidades().size() == antes);
  s.selecionarTudo();
  s.texto("GRADE 50 L");
  size_t linhas = 0;
  for (const auto& e : d.entidades()) linhas += e.camada == "GRADE COORDENADAS" && std::holds_alternative<doc::Linha>(e.g);
  VERIFICA(linhas == 3 + 2);  // linhas internas
  s.texto("U");
  s.consumirMensagens();
  s.texto("GRADE x");
  bool uso = false;
  for (const auto& m : s.consumirMensagens()) uso |= m.find("Use GRADE") != std::string::npos;
  VERIFICA(uso);
  VERIFICA(d.entidades().size() == antes);
}

TESTE("Declividade: gradiente exato do plano e áreas por classe somam a área da TIN") {
  // Plano z = 0,05 x + 0,12 y → declividade 13% em todos os triângulos.
  std::vector<geo::Vec2> p;
  std::vector<double> z;
  for (int i = 0; i <= 4; ++i)
    for (int j = 0; j <= 4; ++j) { p.push_back({i * 10.0, j * 10.0 + 0.01 * i}); z.push_back(0.05 * p.back().x + 0.12 * p.back().y); }
  const auto tin = superficie::triangular(p, z);
  for (double d : superficie::declividades(tin)) PERTO(d, 13.0, 1e-9);
  const auto c = superficie::classificarDeclividade(tin);
  VERIFICA(c.size() == 6);
  if (c.size() == 6) {
    VERIFICA(c[2].triangulos.size() == tin.t.size());  // 8–20%: ondulado
    PERTO(c[2].area, 1600.0, 1e-6);
    PERTO(c[2].de, 8.0, 0);
    VERIFICA(std::isinf(c[5].ate));
  }
  // Telhado: metade a 2%, metade a 150% (acima de 45°).
  std::vector<geo::Vec2> q{{0, 0}, {10, 0}, {0, 10}, {10, 10}, {20, 0}, {20, 10}};
  std::vector<double> zq{0, 0.2, 0, 0.2, 15.2, 15.2};
  const auto telhado = superficie::triangular(q, zq);
  const auto ct = superficie::classificarDeclividade(telhado, {3, 100});
  VERIFICA(ct.size() == 3);
  if (ct.size() == 3) {
    PERTO(ct[0].area, 100.0, 1e-9);
    PERTO(ct[1].area, 0.0, 0);
    PERTO(ct[2].area, 100.0, 1e-9);
  }
}

TESTE("DECLIVIDADE pela linha de comando: triângulos nas camadas das classes, áreas e APP; U desfaz") {
  doc::Documento d;
  cmd::Sessao s(d);
  levantamento::inserirPontos(d, {{"1", 0, 0, 0, ""}, {"2", 10, 0, 0.2, ""}, {"3", 0, 10, 0, ""}, {"4", 10, 10, 0.2, ""},
                                  {"5", 20, 0, 15.2, ""}, {"6", 20, 10, 15.2, ""}});
  const size_t antes = d.entidades().size();
  s.selecionarTudo();
  s.texto("DECLIVIDADE");
  size_t plano = 0, escarpado = 0;
  for (const auto& e : d.entidades()) {
    plano += e.camada == "DECLIVIDADE 0-3% plano";
    escarpado += e.camada == "DECLIVIDADE 75%+ escarpado";
  }
  VERIFICA(plano == 2);
  VERIFICA(escarpado == 2);
  VERIFICA(d.entidades().size() == antes + 4);
  bool app = false;
  for (const auto& m : s.consumirMensagens()) app |= m.find("Código Florestal: 0,0100 ha") != std::string::npos;
  VERIFICA(app);
  s.texto("U");
  VERIFICA(d.entidades().size() == antes);
}
