#include "alvs/documento/cores.hpp"

#include <cmath>

namespace alvs::doc {
namespace {

Rgb deHsv(double h, double s, double v) {
  // h em graus; s e v de 0 a 1.
  const double c = v * s;
  const double hh = std::fmod(h / 60.0, 6.0);
  const double x = c * (1 - std::abs(std::fmod(hh, 2.0) - 1));
  double r = 0, g = 0, b = 0;
  if (hh < 1) { r = c; g = x; }
  else if (hh < 2) { r = x; g = c; }
  else if (hh < 3) { g = c; b = x; }
  else if (hh < 4) { g = x; b = c; }
  else if (hh < 5) { r = x; b = c; }
  else { r = c; b = x; }
  const double m = v - c;
  auto q = [&](double t) { return std::uint8_t(std::lround((t + m) * 255)); };
  return {q(r), q(g), q(b)};
}

}  // namespace

Rgb corAci(int i, bool papel) {
  static const Rgb basicas[10] = {{0, 0, 0},       {255, 0, 0},     {255, 255, 0}, {0, 255, 0},     {0, 255, 255},
                                  {0, 0, 255},     {255, 0, 255},   {255, 255, 255}, {128, 128, 128}, {192, 192, 192}};
  if (i < 1 || i > 255) i = 7;
  if (papel && (i == 7 || i == 255)) return {0, 0, 0};
  if (i <= 9) return basicas[i];
  if (i >= 250) {
    static const std::uint8_t cinzas[6] = {51, 91, 132, 173, 214, 255};
    const auto c = cinzas[i - 250];
    return {c, c, c};
  }
  // 10–249: matiz = ((i − 10) ÷ 10) × 15°; o algarismo final escolhe brilho (pares de 1,0 a 0,3) e saturação.
  static const double brilho[10] = {1.0, 1.0, 0.8, 0.8, 0.6, 0.6, 0.5, 0.5, 0.3, 0.3};
  const int unidade = i % 10;
  return deHsv(double((i - 10) / 10) * 15.0, unidade % 2 == 0 ? 1.0 : 0.5, brilho[unidade]);
}

}  // namespace alvs::doc
