// Vetores de teste herdados do ALVS Infra 0.3 (tests/utm_vetores.json e tests/fatores_vetores.json):
// valores calculados pelo pyproj. O núcleo C++ precisa reproduzi-los dentro das tolerâncias abaixo.

#include "alvs/geodesia/utm.hpp"
#include "teste.hpp"

using namespace alvs::geodesia;

namespace {

struct VetorUtm {
  double lat, lon;
  int fuso;
  Hemisferio h;
  double e, n;
};

const VetorUtm VETORES[] = {
    {-5.077101, -44.624664, 23, Hemisferio::Sul, 541603.0185923775, 9438801.00664077},
    {-5.31, -44.48, 23, Hemisferio::Sul, 557617.0996970162, 9413044.413164938},
    {-23.55, -46.63, 23, Hemisferio::Sul, 333624.18124383315, 7394647.522132406},
    {-15.79, -47.88, 23, Hemisferio::Sul, 191433.03746801947, 8252181.874081314},
    {-3.12, -60.02, 20, Hemisferio::Sul, 831260.6536068416, 9654673.645378187},
    {2.82, -60.67, 20, Hemisferio::Norte, 759030.3292944817, 311956.4873116806},
    {-29.99, -51.2, 22, Hemisferio::Sul, 480708.50943095033, 6682305.897731905},
    {-8.05, -34.9, 25, Hemisferio::Sul, 290610.0107551748, 9109688.247115716},
};

struct VetorFator {
  int fuso;
  Hemisferio h;
  double e, n, k, conv, lat, lon;
};

const VetorFator FATORES[] = {
    {23, Hemisferio::Sul, 500000, 9400000, 0.9996000000505385, -0.0, -5.428225419945532, -45.0},
    {23, Hemisferio::Sul, 620000, 9438000, 0.9997782392602808, -0.0959367586087583, -5.08354764641524, -43.91742396195448},
    {23, Hemisferio::Sul, 300000, 8200000, 1.0000946668370356, 0.5246055045917815, -16.272556694059112, -46.871582182424184},
    {23, Hemisferio::Sul, 780000, 7400000, 1.0005685792793872, -1.0932321806531908, -23.48606871969225, -42.25860243638948},
    {21, Hemisferio::Norte, 430000, 250000, 0.99966065478539, -0.024845137126822892, 2.261679321899093, -57.629546753995044},
    {24, Hemisferio::Sul, 245000, 9200000, 1.0004048613811025, 0.29084956173267795, -7.231611687183734, -41.30926347938532},
};

}  // namespace

TESTE("UTM: geográficas → UTM iguais ao pyproj (< 0,1 mm; o ALVS Infra exigia 1 mm)") {
  for (const auto& v : VETORES) {
    const Utm u = geoParaUtm(v.lat, v.lon, v.fuso, v.h);
    PERTO(u.e, v.e, 1e-4);
    PERTO(u.n, v.n, 1e-4);
  }
}

TESTE("UTM: ida e volta devolve a mesma posição (< 1e-8 grau, cerca de 1 mm)") {
  for (const auto& v : VETORES) {
    const Utm u = geoParaUtm(v.lat, v.lon, v.fuso, v.h);
    const Geografica g = utmParaGeo(u.e, u.n, v.fuso, v.h);
    PERTO(g.lat, v.lat, 1e-8);
    PERTO(g.lon, v.lon, 1e-8);
  }
}

TESTE("UTM: fator de escala e convergência iguais ao pyproj (mesmas tolerâncias do ALVS Infra)") {
  for (const auto& f : FATORES) {
    const Fatores r = fatoresUtm(f.e, f.n, f.fuso, f.h);
    PERTO(r.k, f.k, 2e-9);
    PERTO(r.convergencia, f.conv, 1e-7);
    PERTO(r.lat, f.lat, 1e-8);
    PERTO(r.lon, f.lon, 1e-8);
  }
}

TESTE("UTM: fuso, meridiano central e EPSG do SIRGAS 2000") {
  VERIFICA(fusoDe(-44.6) == 23);
  VERIFICA(fusoDe(-34.9) == 25);
  PERTO(meridianoCentral(23), -45, 0);
  VERIFICA(epsgSirgas(23).value_or(0) == 31983);
  VERIFICA(epsgSirgas(17).value_or(0) == 31977);
  VERIFICA(epsgSirgas(22, Hemisferio::Norte).value_or(0) == 31976);
  VERIFICA(epsgSirgas(23, Hemisferio::Norte).value_or(0) == 6210);
  VERIFICA(!epsgSirgas(30).has_value());
}
