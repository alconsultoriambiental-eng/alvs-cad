#include "alvs/geodesia/utm.hpp"

#include <cmath>

namespace alvs::geodesia {
namespace {

constexpr double PI = 3.14159265358979323846;
constexpr double A_ELIP = 6378137.0;
constexpr double F_ELIP = 1 / 298.257222101;
constexpr double K0 = 0.9996;
constexpr double E0 = 500000;

struct Constantes {
  double n, A, C2N;
  double alfa[3], beta[3], delta[3];
  Constantes() {
    n = F_ELIP / (2 - F_ELIP);
    const double n2 = n * n, n3 = n2 * n, n4 = n3 * n;
    A = (A_ELIP / (1 + n)) * (1 + n2 / 4 + n4 / 64);
    alfa[0] = n / 2 - (2.0 / 3) * n2 + (5.0 / 16) * n3;
    alfa[1] = (13.0 / 48) * n2 - (3.0 / 5) * n3;
    alfa[2] = (61.0 / 240) * n3;
    beta[0] = n / 2 - (2.0 / 3) * n2 + (37.0 / 96) * n3;
    beta[1] = (1.0 / 48) * n2 + (1.0 / 15) * n3;
    beta[2] = (17.0 / 480) * n3;
    delta[0] = 2 * n - (2.0 / 3) * n2 - 2 * n3;
    delta[1] = (7.0 / 3) * n2 - (8.0 / 5) * n3;
    delta[2] = (56.0 / 15) * n3;
    C2N = (2 * std::sqrt(n)) / (1 + n);
  }
};

const Constantes& K() {
  static const Constantes k;
  return k;
}

double rad(double g) { return g * PI / 180; }
double grau(double r) { return r * 180 / PI; }

}  // namespace

double meridianoCentral(int fuso) { return -183 + 6.0 * fuso; }

int fusoDe(double lon) { return int(std::floor((lon + 180) / 6)) + 1; }

Utm geoParaUtm(double lat, double lon, int fuso, Hemisferio h) {
  const auto& c = K();
  const double phi = rad(lat);
  const double dl = rad(lon - meridianoCentral(fuso));
  const double t = std::sinh(std::atanh(std::sin(phi)) - c.C2N * std::atanh(c.C2N * std::sin(phi)));
  const double xi = std::atan(t / std::cos(dl));
  const double eta = std::atanh(std::sin(dl) / std::sqrt(1 + t * t));
  double e = eta, nn = xi;
  for (int j = 1; j <= 3; ++j) {
    e += c.alfa[j - 1] * std::cos(2 * j * xi) * std::sinh(2 * j * eta);
    nn += c.alfa[j - 1] * std::sin(2 * j * xi) * std::cosh(2 * j * eta);
  }
  const double N0 = h == Hemisferio::Sul ? 10000000 : 0;
  return {E0 + K0 * c.A * e, N0 + K0 * c.A * nn};
}

Geografica utmParaGeo(double e, double nCoord, int fuso, Hemisferio h) {
  const auto& c = K();
  const double N0 = h == Hemisferio::Sul ? 10000000 : 0;
  const double xi = (nCoord - N0) / (K0 * c.A);
  const double eta = (e - E0) / (K0 * c.A);
  double xl = xi, el = eta;
  for (int j = 1; j <= 3; ++j) {
    xl -= c.beta[j - 1] * std::sin(2 * j * xi) * std::cosh(2 * j * eta);
    el -= c.beta[j - 1] * std::cos(2 * j * xi) * std::sinh(2 * j * eta);
  }
  const double chi = std::asin(std::sin(xl) / std::cosh(el));
  double phi = chi;
  for (int j = 1; j <= 3; ++j) phi += c.delta[j - 1] * std::sin(2 * j * chi);
  const double lon = meridianoCentral(fuso) + grau(std::atan(std::sinh(el) / std::cos(xl)));
  return {grau(phi), lon};
}

Fatores fatoresUtm(double e, double nCoord, int fuso, Hemisferio h) {
  const Geografica g = utmParaGeo(e, nCoord, fuso, h);
  const double phi = rad(g.lat), dl = rad(g.lon - meridianoCentral(fuso));
  const double e2 = F_ELIP * (2 - F_ELIP), ep2 = e2 / (1 - e2);
  const double s = std::sin(phi), co = std::cos(phi), t = std::tan(phi);
  const double w = std::sqrt(1 - e2 * s * s);
  const double nu = A_ELIP / w, rho = (A_ELIP * (1 - e2)) / (w * w * w);
  const double eta2 = ep2 * co * co;
  const double l2c2 = dl * dl * co * co;
  const double k = K0 * (1 + (l2c2 / 2) * (1 + eta2) + ((l2c2 * l2c2) / 24) * (5 - 4 * t * t + 14 * eta2 - 28 * t * t * eta2));
  const double conv = dl * s * (1 + (l2c2 / 3) * (1 + 3 * eta2 + 2 * eta2 * eta2) + ((l2c2 * l2c2) / 15) * (2 - t * t));
  return {k, grau(conv), std::sqrt(rho * nu), g.lat, g.lon};
}

std::optional<int> epsgSirgas(int fuso, Hemisferio h) {
  if (h == Hemisferio::Sul) {
    if (fuso >= 17 && fuso <= 25) return 31960 + fuso;  // 31977 (17S) … 31985 (25S)
    return std::nullopt;
  }
  if (fuso >= 17 && fuso <= 22) return 31954 + fuso;  // 31971 (17N) … 31976 (22N)
  if (fuso == 23) return 6210;
  if (fuso == 24) return 6211;
  return std::nullopt;
}

}  // namespace alvs::geodesia
