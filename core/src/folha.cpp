#include "alvs/arquivos/folha.hpp"

#include <algorithm>
#include <cmath>

namespace alvs::folha {

Folha formatoA(const std::string& nome, bool retrato) {
  // NBR 10068: dimensões em mm (lado menor × lado maior).
  double menor = 297, maior = 420;
  std::string n = nome.empty() ? "A3" : nome;
  if (n == "A0") { menor = 841; maior = 1189; }
  else if (n == "A1") { menor = 594; maior = 841; }
  else if (n == "A2") { menor = 420; maior = 594; }
  else if (n == "A3") { menor = 297; maior = 420; }
  else if (n == "A4") { menor = 210; maior = 297; }
  else n = "A3";
  return retrato ? Folha{n, menor, maior} : Folha{n, maior, menor};
}

bool melhorRetrato(const geo::Caixa& r) { return !r.vazia() && r.altura() > r.largura(); }

Enquadramento enquadrar(const geo::Caixa& regiao, const Folha& f, std::optional<double> escalaN, double margem) {
  Enquadramento e;
  e.folha = f;
  e.margem = margem;
  const double uw = std::max(f.largura - 2 * margem, 1.0), uh = std::max(f.altura - 2 * margem, 1.0);
  if (regiao.vazia()) {
    e.mmPorUnidade = escalaN && *escalaN > 0 ? 1000.0 / *escalaN : 1;
    e.origem = {f.largura / 2, f.altura / 2};
    return e;
  }
  if (escalaN && *escalaN > 0) {
    e.mmPorUnidade = 1000.0 / *escalaN;
  } else {
    const double w = std::max(regiao.largura(), 1e-12), h = std::max(regiao.altura(), 1e-12);
    e.mmPorUnidade = std::min(uw / w, uh / h);
  }
  e.base = regiao.centro();
  e.origem = {f.largura / 2, f.altura / 2};
  return e;
}

}  // namespace alvs::folha
