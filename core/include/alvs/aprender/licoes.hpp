#pragma once
// Modo de aprendizado: lições curtas que ensinam a usar o programa e a teoria por trás
// (desenho geométrico, topografia, geodésia, normas e geometria descritiva).
// Cada passo é uma leitura ou uma tarefa; a tarefa diz como conferir se foi feita, olhando o desenho.

#include <functional>
#include <string>
#include <vector>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/documento.hpp"

namespace alvs::aprender {

struct Passo {
  std::string texto;  ///< texto do passo (parágrafos separados por linha em branco)
  /// Vazio = passo de leitura. Senão, diz se a tarefa já foi feita no desenho.
  std::function<bool(const doc::Documento&, const cmd::Sessao&)> feito;
  bool tarefa() const { return static_cast<bool>(feito); }
};

struct Licao {
  std::string titulo;
  std::string assunto;  ///< "Uso do programa", "Desenho geométrico", "Topografia"...
  std::vector<Passo> passos;
};

/// Todas as lições, na ordem sugerida.
const std::vector<Licao>& licoes();

// Conferências reutilizáveis (tolerância em unidades do desenho).
bool temLinha(const doc::Documento& d, geo::Vec2 a, geo::Vec2 b, double tol = 1e-6);
bool temCirculo(const doc::Documento& d, geo::Vec2 c, double r, double tol = 1e-6);
bool temArco(const doc::Documento& d, geo::Vec2 c, double r, double tol = 1e-6);

}  // namespace alvs::aprender
