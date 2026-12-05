#pragma once
// Linha de comando no costume do CAD: apelidos de comando, números com vírgula ou ponto,
// ângulos em graus decimais, em graus/minutos/segundos ou em rumo, e pontos digitados
// (absolutos, relativos com @ e polares distância<azimute). Portado de comandos.js do ALVS Infra 0.3.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "alvs/geometria/analitica.hpp"

namespace alvs::cmd {

struct Comando {
  std::string id;
  std::vector<std::string> apelidos;
  std::string descricao;
};

/// Tabela de comandos do ALVS CAD. Apelidos de uso corrente no mercado (L, PL, C, DI...) e o nome em português.
const std::vector<Comando>& comandos();

struct ComandoDigitado {
  std::string id;
  std::vector<std::string> args;       ///< em maiúsculas e sem acentos (para comparar opções)
  std::vector<std::string> originais;  ///< os mesmos argumentos como foram digitados (para nomes)
};
/// Primeira palavra digitada → comando (sem diferenciar maiúsculas nem acentos), ou nullopt.
std::optional<ComandoDigitado> resolverComando(std::string_view texto);

/// Número digitado com vírgula ou ponto decimal. Um ponto só é sempre decimal ("241.670" = 241,670);
/// o ponto só é separador de milhar com vírgula decimal ("9.438.711,50") ou com mais de um ponto ("9.438.711").
/// Devolve NaN quando o texto não é um número.
double numeroDigitado(std::string_view s);

/// Azimute em graus (horário, a partir do norte) lido de graus decimais ("94,2714"), de graus, minutos e
/// segundos ("94°16'17\"", "94d16'17\"") ou de rumo ("N 85°43' E", "85°43' SE", "S 10° O"). NaN se inválido.
double interpretarAngulo(std::string_view s);

/// Latitude e longitude digitadas, em graus decimais ("-15,7801 -47,9292") ou em graus, minutos e segundos com
/// a letra do hemisfério ("15°46'48\"S 47°55'45\"W"; L ou E = leste, O ou W = oeste). Devolve {lat, lon} ou nullopt.
std::optional<std::pair<double, double>> lerLatLon(std::string_view s);

struct PontoDigitado {
  bool ok = false;
  geo::Vec2 p;
  std::string forma;  ///< "absoluto", "relativo" ou "polar"
  std::string erro;
  double dist = 0, azimute = 0;  ///< só na forma polar
};

/// Ponto digitado:
///   absoluto  "543806 9438711", "543806;9438711", "10,5" (x,y no costume do CAD)
///   relativo  "@25 -10" (Δx Δy a partir do ponto anterior)
///   polar     "@241,67<94°16'17\"" ou "241,67<N 85°43' E" (distância<azimute a partir do anterior)
/// Com utm=true, os absolutos precisam estar na faixa UTM e Norte/Este trocados são reconhecidos pela grandeza.
PontoDigitado interpretarPonto(std::string_view texto, std::optional<geo::Vec2> anterior, bool utm = false);

struct Medida {
  double dist = 0, azimute = 0, dx = 0, dy = 0;
  std::optional<double> dz, declividade, inclinada;  ///< com as duas cotas
};
Medida medir(geo::Vec2 a, geo::Vec2 b, std::optional<double> za = std::nullopt, std::optional<double> zb = std::nullopt);

/// Modo ortogonal (ORTHO): alinha p ao anterior no eixo x ou y, o que estiver mais perto.
geo::Vec2 ortogonal(geo::Vec2 anterior, geo::Vec2 p);

}  // namespace alvs::cmd
