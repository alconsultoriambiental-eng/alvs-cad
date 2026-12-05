#include "alvs/documento/indice.hpp"

#include <algorithm>
#include <cmath>

namespace alvs::doc {
namespace {
/// Um objeto que ocuparia mais que isto de células vai para a lista dos grandes.
constexpr std::int64_t MAX_CELULAS_POR_OBJETO = 64;
}  // namespace

std::int64_t IndiceEspacial::coord(double v) const {
  const double q = std::floor(v / celula_);
  // Coordenadas absurdas (ou infinitas) não podem estourar o inteiro.
  return std::int64_t(std::clamp(q, -1e15, 1e15));
}

IndiceEspacial::Chave IndiceEspacial::chave(std::int64_t i, std::int64_t j) const {
  // Mistura as duas coordenadas em 64 bits; colisões só custam desempenho, porque cada consulta confere a caixa.
  const std::uint64_t a = std::uint64_t(i) * 0x9E3779B97F4A7C15ull;
  const std::uint64_t b = std::uint64_t(j) + 0x632BE59BD9B4E019ull + (a << 6) + (a >> 2);
  return a ^ b;
}

bool IndiceEspacial::ehGrande(const geo::Caixa& c) const {
  const double ni = c.largura() / celula_ + 1, nj = c.altura() / celula_ + 1;
  return !(ni * nj <= double(MAX_CELULAS_POR_OBJETO));
}

void IndiceEspacial::porNasCelulas(Id id, const geo::Caixa& c) {
  for (auto i = coord(c.min.x), i1 = coord(c.max.x); i <= i1; ++i)
    for (auto j = coord(c.min.y), j1 = coord(c.max.y); j <= j1; ++j) celulas_[chave(i, j)].push_back(id);
}

void IndiceEspacial::tirarDasCelulas(Id id, const geo::Caixa& c) {
  for (auto i = coord(c.min.x), i1 = coord(c.max.x); i <= i1; ++i)
    for (auto j = coord(c.min.y), j1 = coord(c.max.y); j <= j1; ++j) {
      auto it = celulas_.find(chave(i, j));
      if (it == celulas_.end()) continue;
      auto& v = it->second;
      auto pos = std::find(v.begin(), v.end(), id);
      if (pos != v.end()) { *pos = v.back(); v.pop_back(); }
      if (v.empty()) celulas_.erase(it);
    }
}

void IndiceEspacial::limpar() {
  celulas_.clear();
  objetos_.clear();
  grandes_.clear();
  celula_ = 0;
}

void IndiceEspacial::construir(const std::vector<std::pair<Id, geo::Caixa>>& objetos) {
  limpar();
  // Célula = o maior entre o tamanho mediano dos objetos e a raiz da área média por objeto,
  // para que cada célula tenha poucos objetos e cada objeto ocupe poucas células.
  geo::Caixa ext;
  std::vector<double> tamanhos;
  tamanhos.reserve(objetos.size());
  for (const auto& [id, c] : objetos) {
    if (c.vazia()) continue;
    ext.incluir(c);
    tamanhos.push_back(std::max(c.largura(), c.altura()));
  }
  double cel = 1;
  if (!tamanhos.empty()) {
    auto meio = tamanhos.begin() + long(tamanhos.size() / 2);
    std::nth_element(tamanhos.begin(), meio, tamanhos.end());
    const double area = std::max(ext.largura(), 1e-9) * std::max(ext.altura(), 1e-9);
    cel = std::max(*meio, std::sqrt(area / double(tamanhos.size())) * 2);
    if (!(cel > 0) || !std::isfinite(cel)) cel = std::max({ext.largura(), ext.altura(), 1.0});
  }
  celula_ = cel;
  objetos_.reserve(objetos.size());
  celulas_.reserve(objetos.size());
  for (const auto& [id, c] : objetos) inserir(id, c);
}

void IndiceEspacial::inserir(Id id, const geo::Caixa& c) {
  if (objetos_.count(id)) remover(id);
  if (celula_ == 0) {
    // Primeiro objeto de um índice vazio: célula provisória pelo próprio tamanho (a construção em massa corrige).
    celula_ = std::max({c.vazia() ? 1.0 : c.largura(), c.vazia() ? 1.0 : c.altura(), 1e-6}) * 4;
  }
  Objeto o{c, c.vazia() || ehGrande(c)};
  if (o.grande) grandes_.push_back(id);
  else porNasCelulas(id, c);
  objetos_.emplace(id, o);
}

void IndiceEspacial::remover(Id id) {
  auto it = objetos_.find(id);
  if (it == objetos_.end()) return;
  if (it->second.grande) {
    auto pos = std::find(grandes_.begin(), grandes_.end(), id);
    if (pos != grandes_.end()) { *pos = grandes_.back(); grandes_.pop_back(); }
  } else {
    tirarDasCelulas(id, it->second.c);
  }
  objetos_.erase(it);
}

void IndiceEspacial::consultar(const geo::Caixa& r, const std::function<void(Id)>& f) const {
  if (r.vazia() || objetos_.empty()) return;
  if (++marcaAtual_ == 0) {
    for (auto& [id, o] : objetos_) o.marca = 0;
    marcaAtual_ = 1;
  }
  auto visitar = [&](Id id) {
    const Objeto& o = objetos_.at(id);
    if (o.marca == marcaAtual_) return;
    o.marca = marcaAtual_;
    if (!o.c.vazia() && o.c.cruza(r)) f(id);
  };
  for (Id id : grandes_) visitar(id);
  const double ni = std::floor(r.max.x / celula_) - std::floor(r.min.x / celula_) + 1;
  const double nj = std::floor(r.max.y / celula_) - std::floor(r.min.y / celula_) + 1;
  if (!(ni * nj <= double(celulas_.size()))) {
    // Região maior que a parte ocupada da grade (vista afastada): percorrer as células ocupadas sai mais barato.
    for (const auto& [k, lista] : celulas_)
      for (Id id : lista) visitar(id);
    return;
  }
  for (auto i = coord(r.min.x), i1 = coord(r.max.x); i <= i1; ++i)
    for (auto j = coord(r.min.y), j1 = coord(r.max.y); j <= j1; ++j) {
      auto it = celulas_.find(chave(i, j));
      if (it == celulas_.end()) continue;
      for (Id id : it->second) visitar(id);
    }
}

}  // namespace alvs::doc
