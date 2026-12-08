// Modelo 3D: triangulação, extrusão das paredes e gravação em OBJ.

#include <cmath>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/modelo3d.hpp"
#include "teste.hpp"

using namespace alvs;

TESTE("3D: triangular um L côncavo dá n-2 triângulos") {
  const std::vector<geo::Vec2> l = {{0, 0}, {4, 0}, {4, 1}, {1, 1}, {1, 3}, {0, 3}};
  const auto t = doc::triangularPoligono(l);
  VERIFICA(t.size() == 4);
  double a = 0;
  for (const auto& tri : t)
    a += geo::vetorial(l[tri[1]] - l[tri[0]], l[tri[2]] - l[tri[0]]) / 2;
  PERTO(a, 6.0, 1e-9);
}

TESTE("3D: caixa extrudada tem volume = área × altura") {
  doc::Malha m;
  doc::extrudar(m, {{0, 0}, {10, 0}, {10, 0.2}, {0, 0.2}}, 0, 2.8);
  PERTO(m.volume(), 5.6, 1e-9);
  VERIFICA(m.f.size() == 12);
}

TESTE("3D: polígono em sentido horário também dá volume positivo") {
  doc::Malha m;
  doc::extrudar(m, {{0, 0}, {0, 2}, {3, 2}, {3, 0}}, 1, 2);
  PERTO(m.volume(), 6.0, 1e-9);
}

TESTE("3D: anel (parede fechada) desconta o vazio de dentro") {
  doc::Malha m;
  doc::extrudarAnel(m, {{-0.2, -0.2}, {4, -0.2}, {4, 3}, {-0.2, 3}}, {{0.2, 0.2}, {3.6, 0.2}, {3.6, 2.6}, {0.2, 2.6}}, 0, 2.8);
  PERTO(m.volume(), (4.2 * 3.2 - 3.4 * 2.4) * 2.8, 1e-9);
}

TESTE("3D: paredes da sessão viram malha e OBJ") {
  doc::Documento d;
  cmd::Sessao s(d);
  for (const char* c : {"PL", "0 0", "10 0", "10 5", "", "REC", "20 0", "24 3"}) s.texto(c);
  s.texto("PAREDE 0,2");
  s.texto("T");
  s.texto("");
  const auto m = doc::modeloDasParedes(d, 2.8);
  // L aberto: eixo 15 m × 0,2; retângulo fechado: perímetro 14 m × 0,2.
  PERTO(m.volume(), (15 * 0.2 + 14 * 0.2) * 2.8, 1e-6);
  const auto obj = doc::gravarObj(m);
  VERIFICA(obj.find("\nv ") != std::string::npos);
  VERIFICA(obj.find("\nf ") != std::string::npos);
  VERIFICA(obj.find(",", obj.find("\nv ")) == std::string::npos);  // ponto decimal, não vírgula
}

TESTE("3D: vista do sul mostra só a face sul da caixa, e de sudoeste mostra três faces em ordem") {
  doc::Malha m;
  doc::extrudar(m, {{0, 0}, {4, 0}, {4, 2}, {0, 2}}, 0, 3);
  const auto sul = doc::vistaOrbital(m, 180, 0);
  VERIFICA(sul.size() == 2);
  // Olhando para o norte, o leste (x maior) fica à direita e a altura vira o y da tela.
  double xmax = -1e9, ymax = -1e9;
  for (const auto& t : sul)
    for (const auto& p : t.p) xmax = std::max(xmax, p.x), ymax = std::max(ymax, p.y);
  PERTO(xmax, 4.0, 1e-9);
  PERTO(ymax, 3.0, 1e-9);
  const auto sudoeste = doc::vistaOrbital(m, 225, 30);
  VERIFICA(sudoeste.size() == 6);  // sul, oeste e topo
  for (size_t i = 1; i < sudoeste.size(); ++i) VERIFICA(sudoeste[i - 1].profundidade >= sudoeste[i].profundidade);
}

TESTE("3D: telhado de quatro águas no retângulo e pirâmide no quadrado") {
  doc::Malha m;
  doc::telhado(m, {{0, 0}, {10, 0}, {10, 6}, {0, 6}}, 3, 0.3);
  // Altura 3 × 0,3 = 0,9; volume do quatro águas = larg × h / 6 × (3 × comp − larg).
  PERTO(m.volume(), 6 * 0.9 / 6 * (3 * 10 - 6), 1e-9);
  double zmax = 0;
  for (const auto& v : m.v) zmax = std::max(zmax, v.z);
  PERTO(zmax, 3.9, 1e-12);
  doc::Malha q;
  doc::telhado(q, {{0, 0}, {0, 4}, {4, 4}, {4, 0}}, 0, 0.5);  // sentido horário
  PERTO(q.volume(), 16 * 1.0 / 3, 1e-9);
  doc::Malha tri;
  doc::telhado(tri, {{0, 0}, {6, 0}, {0, 6}}, 0, 1);
  VERIFICA(tri.volume() > 0);
}

TESTE("3D: LAJE e TELHADO da sessão entram no modelo do edifício") {
  doc::Documento d;
  cmd::Sessao s(d);
  for (const char* c : {"REC", "0 0", "8 5"}) s.texto(c);
  s.texto("LAJE 0,12");
  s.texto("T");
  s.texto("");
  VERIFICA(d.camada("LAJES") != nullptr);
  for (const char* c : {"REC", "-0,5 -0,5", "8,5 5,5"}) s.texto(c);
  s.texto("TELHADO 35");
  s.texto("U");
  s.texto("");
  VERIFICA(d.camada("TELHADOS") != nullptr);
  const auto m = doc::modeloDoEdificio(d, 2.8);
  double zmax = 0;
  for (const auto& v : m.v) zmax = std::max(zmax, v.z);
  PERTO(zmax, 2.8 + 0.12 + 3.0 * 0.35, 1e-9);
  // Laje 8 × 5 × 0,12 + telhado 9 × 6 com h = 1,05.
  PERTO(m.volume(), 40 * 0.12 + 6 * 1.05 / 6 * (27 - 6), 1e-6);
  // Desfazer tira o telhado.
  s.texto("U");
  VERIFICA(doc::modeloDoEdificio(d, 2.8).volume() < 40 * 0.12 + 1e-6);
}

TESTE("3D: PAVIMENTO 2 levanta paredes, laje e telhado sobre o térreo") {
  doc::Documento d;
  cmd::Sessao s(d);
  auto roda = [&](std::initializer_list<const char*> l) { for (const char* c : l) s.texto(c); };
  roda({"REC", "0 0", "8 5", "PAREDE", "U", ""});
  roda({"REC", "0 0", "8 5", "LAJE 0,12", "U", ""});
  roda({"PAVIMENTO 2"});
  const auto msgs = s.consumirMensagens();
  VERIFICA(!msgs.empty() && msgs.back().find("Pavimento 2") != std::string::npos);
  roda({"REC", "2 0", "8 5", "PAREDE", "U", ""});
  roda({"REC", "2 0", "8 5", "TELHADO 30", "U", ""});
  const auto m = doc::modeloDoEdificio(d, 2.8);
  // Térreo 0 a 2,8; laje até 2,92; segundo andar 2,92 a 5,72; telhado 6 × 5 com h = 2,5 × 0,3 = 0,75.
  double zmax = 0;
  for (const auto& v : m.v) zmax = std::max(zmax, v.z);
  PERTO(zmax, 2.92 + 2.8 + 0.75, 1e-9);
  // Só as paredes: o segundo andar começa em 2,92 mesmo sem pedir a cobertura.
  double zp = 0;
  for (const auto& v : doc::modeloDasParedes(d, 2.8).v) zp = std::max(zp, v.z);
  PERTO(zp, 5.72, 1e-9);
}
