#include "alvs/levantamento/memorial.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "alvs/geometria/poligono.hpp"
#include "alvs/texto/texto.hpp"

namespace alvs::levantamento {

using geo::Vec2;
using texto::numeroBR;

std::vector<Vec2> limparVertices(const std::vector<Vec2>& vs) {
  std::vector<Vec2> v;
  for (const Vec2& p : vs) {
    if (!std::isfinite(p.x) || !std::isfinite(p.y)) continue;
    if (!v.empty() && geo::distancia(v.back(), p) < 1e-4) continue;
    v.push_back(p);
  }
  if (v.size() > 2 && geo::distancia(v.front(), v.back()) < 1e-4) v.pop_back();
  return v;
}

std::vector<Vec2> ordenarHorario(std::vector<Vec2> v) {
  if (v.empty()) return v;
  if (geo::areaAssinada(v) > 0) std::reverse(v.begin(), v.end());
  size_t i0 = 0;
  for (size_t i = 1; i < v.size(); ++i)
    if (v[i].y > v[i0].y || (v[i].y == v[i0].y && v[i].x < v[i0].x)) i0 = i;
  std::rotate(v.begin(), v.begin() + long(i0), v.end());
  return v;
}

Poligonal calcular(const std::vector<Vec2>& v, int fuso, geodesia::Hemisferio h, double altitude, const std::string& prefixo) {
  Poligonal c;
  const size_t n = v.size();
  if (n == 0) return c;
  const double assinada = n >= 3 ? geo::areaAssinada(v) : 0;
  c.area = std::abs(assinada);
  c.ha = c.area / 10000;
  c.perimetro = n >= 2 ? geo::perimetro(v, true) : 0;
  c.horario = assinada < 0;
  c.centro = geo::centroide(v);
  const int largura = n > 99 ? 3 : 2;
  auto rot = [&](size_t i) {
    std::string num = std::to_string(i + 1);
    if (num.size() < size_t(largura)) num.insert(0, size_t(largura) - num.size(), '0');
    return prefixo + num;
  };
  for (size_t i = 0; i < n; ++i) {
    const auto g = geodesia::utmParaGeo(v[i].x, v[i].y, fuso, h);
    c.vertices.push_back({rot(i), v[i], g.lat, g.lon});
    const Vec2 q = v[(i + 1) % n];
    c.lados.push_back({rot(i), rot((i + 1) % n), geo::azimute(v[i], q), geo::distancia(v[i], q)});
  }
  const auto f = geodesia::fatoresUtm(c.centro.x, c.centro.y, fuso, h);
  c.k = f.k;
  c.convergencia = f.convergencia;
  c.fatorElevacao = geodesia::fatorElevacao(f.raio, std::isfinite(altitude) ? altitude : 0);
  c.fatorCombinado = c.k * c.fatorElevacao;
  c.areaLocal = c.area / (c.fatorCombinado * c.fatorCombinado);
  c.perimetroLocal = c.perimetro / c.fatorCombinado;
  c.autoIntersecoes = n >= 4 ? geo::autoIntersecoes(v).size() : 0;
  return c;
}

std::string memorialDescritivo(const Poligonal& c, const DadosMemorial& d) {
  const double mc = geodesia::meridianoCentral(d.fuso);
  const std::string mcTxt = numeroBR(std::abs(mc), 0) + "° " + (mc < 0 ? "W" : "E");
  const auto epsg = geodesia::epsgSirgas(d.fuso, d.hemisferio);
  auto coord = [](const Vec2& p) { return "N " + numeroBR(p.y, 3) + " m e E " + numeroBR(p.x, 3) + " m"; };
  std::vector<std::string> L;
  L.push_back("MEMORIAL DESCRITIVO");
  L.push_back("");
  L.push_back("Denominação: " + d.denominacao);
  if (!d.projeto.empty()) L.push_back("Projeto: " + d.projeto);
  L.push_back("Área: " + numeroBR(c.ha, 4) + " ha (" + numeroBR(c.area, 2) + " m²)");
  L.push_back("Perímetro: " + numeroBR(c.perimetro, 2) + " m");
  L.push_back("Sistema de referência: SIRGAS 2000, projeção UTM, fuso " + std::to_string(d.fuso) + " " +
              (d.hemisferio == geodesia::Hemisferio::Sul ? "Sul" : "Norte") + ", meridiano central " + mcTxt +
              (epsg ? " (EPSG " + std::to_string(*epsg) + ")" : ""));
  L.push_back("");
  const auto& v = c.vertices;
  const auto& l = c.lados;
  if (!v.empty()) {
    std::string t = "Inicia-se a descrição deste perímetro no vértice " + v[0].rotulo + ", de coordenadas " + coord(v[0].p) + "; ";
    for (size_t i = 0; i < l.size(); ++i) {
      const auto& prox = v[(i + 1) % v.size()];
      const bool fim = i + 1 == l.size();
      t += "deste, segue com azimute de " + geo::gms(l[i].azimute) + " e distância de " + numeroBR(l[i].distancia, 2) + " m até o vértice " +
           prox.rotulo;
      t += fim ? ", ponto inicial da descrição deste perímetro." : ", de coordenadas " + coord(prox.p) + "; ";
    }
    L.push_back(t);
    L.push_back("");
  }
  L.push_back("Todas as coordenadas aqui descritas estão georreferenciadas ao Sistema Geodésico Brasileiro e representadas no sistema UTM, "
              "referenciadas ao meridiano central " + mcTxt +
              ", tendo como datum o SIRGAS 2000. Azimutes, distâncias, área e perímetro foram calculados no plano de projeção UTM.");
  L.push_back("");
  L.push_back("Fator de escala no centro da área: " + numeroBR(c.k, 6) + ". Convergência meridiana no centro: " + geo::gms(c.convergencia) + ".");
  std::string out;
  for (const auto& x : L) out += x + "\r\n";
  return out;
}

std::string quadroVerticesCsv(const Poligonal& c) {
  auto br = [](double x, int casas) {
    char b[64];
    std::snprintf(b, sizeof b, "%.*f", casas, x);
    std::string s(b);
    for (auto& ch : s)
      if (ch == '.') ch = ',';
    return s;
  };
  std::string out = "\xEF\xBB\xBF";  // BOM: o Excel reconhece UTF-8
  out += "Vértice;Este (m);Norte (m);Latitude;Longitude;Azimute para o próximo;Distância (m)\r\n";
  for (size_t i = 0; i < c.vertices.size(); ++i) {
    const auto& p = c.vertices[i];
    out += p.rotulo + ";" + br(p.p.x, 3) + ";" + br(p.p.y, 3) + ";" + geo::gms(p.lat, 4) + ";" + geo::gms(p.lon, 4) + ";" +
           geo::gms(c.lados[i].azimute) + ";" + br(c.lados[i].distancia, 3) + "\r\n";
  }
  out += "\r\n";
  out += "Área (m²);" + br(c.area, 2) + "\r\n";
  out += "Área (ha);" + br(c.ha, 4) + "\r\n";
  out += "Perímetro (m);" + br(c.perimetro, 2) + "\r\n";
  return out;
}

}  // namespace alvs::levantamento
