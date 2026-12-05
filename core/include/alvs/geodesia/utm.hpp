#pragma once
// Projeção UTM no elipsoide GRS80 (SIRGAS 2000) pelas séries de Krüger, com fator de escala,
// convergência meridiana e raio médio. Portado de utm.js do ALVS Infra 0.3, que foi conferido contra o pyproj.
// Na fase de GIS esta implementação continua como referência dos testes; as transformações gerais vêm do PROJ.

#include <optional>

namespace alvs::geodesia {

enum class Hemisferio { Norte, Sul };

struct Geografica {
  double lat = 0, lon = 0;  ///< graus decimais
};

struct Utm {
  double e = 0, n = 0;  ///< metros
};

struct Fatores {
  double k = 0;             ///< fator de escala da quadrícula
  double convergencia = 0;  ///< graus; positiva quando o norte da quadrícula fica a leste do norte geográfico
  double raio = 0;          ///< raio médio de curvatura (m)
  double lat = 0, lon = 0;
};

double meridianoCentral(int fuso);
int fusoDe(double lon);
Utm geoParaUtm(double lat, double lon, int fuso, Hemisferio h = Hemisferio::Sul);
Geografica utmParaGeo(double e, double n, int fuso, Hemisferio h = Hemisferio::Sul);
Fatores fatoresUtm(double e, double n, int fuso, Hemisferio h = Hemisferio::Sul);
/// Código EPSG do SIRGAS 2000 / UTM para o fuso e hemisfério, quando existe.
std::optional<int> epsgSirgas(int fuso, Hemisferio h = Hemisferio::Sul);

/// Fator de elevação: R / (R + h). Área no plano local = área UTM ÷ (k × fator de elevação)².
inline double fatorElevacao(double raio, double altitude) { return raio / (raio + altitude); }

}  // namespace alvs::geodesia
