#pragma once
// Índice espacial: acha os objetos de uma região sem varrer o desenho inteiro.
// Grade uniforme com tabela de espalhamento: inserir e remover custam O(células ocupadas pelo objeto),
// e a consulta só visita as células da região. O tamanho da célula é escolhido na construção em massa
// pelo tamanho típico dos objetos; objetos muito maiores que a célula ficam numa lista à parte.

#include <cstdint>
#include <functional>
#include <unordered_map>
#include <utility>
#include <vector>

#include "alvs/geometria/poligono.hpp"

namespace alvs::doc {

class IndiceEspacial {
 public:
  using Id = std::uint64_t;

  /// Recria o índice do zero com estes objetos, escolhendo o tamanho da célula.
  void construir(const std::vector<std::pair<Id, geo::Caixa>>& objetos);
  void inserir(Id id, const geo::Caixa& c);
  void remover(Id id);
  void limpar();
  size_t tamanho() const { return objetos_.size(); }
  double celula() const { return celula_; }
  size_t grandes() const { return grandes_.size(); }

  /// Chama f(id) uma vez para cada objeto cuja caixa cruza a região.
  void consultar(const geo::Caixa& regiao, const std::function<void(Id)>& f) const;

 private:
  struct Objeto {
    geo::Caixa c;
    bool grande = false;
    mutable std::uint32_t marca = 0;
  };
  using Chave = std::uint64_t;
  Chave chave(std::int64_t i, std::int64_t j) const;
  std::int64_t coord(double v) const;
  bool ehGrande(const geo::Caixa& c) const;
  void porNasCelulas(Id id, const geo::Caixa& c);
  void tirarDasCelulas(Id id, const geo::Caixa& c);

  double celula_ = 0;  ///< 0 = ainda não escolhido
  std::unordered_map<Chave, std::vector<Id>> celulas_;
  std::unordered_map<Id, Objeto> objetos_;
  std::vector<Id> grandes_;
  mutable std::uint32_t marcaAtual_ = 0;
};

}  // namespace alvs::doc
