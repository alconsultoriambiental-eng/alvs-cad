#pragma once
// Geometria analítica plana: vetores, retas, circunferências e as construções clássicas
// do desenho geométrico (interseções, tangências, concordâncias, mediatriz, bissetriz, polígonos).
// Coordenadas genéricas x, y; num desenho georreferenciado x = Este e y = Norte.

#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace alvs::geo {

inline constexpr double PI = 3.14159265358979323846;
/// Tolerância de comprimento usada nas decisões geométricas (1 nanômetro em metros).
inline constexpr double EPS = 1e-9;

struct Vec2 {
  double x = 0, y = 0;
  constexpr Vec2() = default;
  constexpr Vec2(double x_, double y_) : x(x_), y(y_) {}
  constexpr Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
  constexpr Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
  constexpr Vec2 operator*(double k) const { return {x * k, y * k}; }
  constexpr Vec2 operator/(double k) const { return {x / k, y / k}; }
  constexpr Vec2 operator-() const { return {-x, -y}; }
  constexpr bool operator==(const Vec2&) const = default;
};

constexpr double escalar(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
/// Componente z do produto vetorial: positiva quando b está à esquerda de a.
constexpr double vetorial(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
inline double norma(Vec2 a) { return std::hypot(a.x, a.y); }
inline double distancia(Vec2 a, Vec2 b) { return norma(b - a); }
inline Vec2 unitario(Vec2 a) { const double n = norma(a); return n > 0 ? a / n : Vec2{}; }
/// Perpendicular à esquerda (rotação de +90°).
constexpr Vec2 perpendicular(Vec2 a) { return {-a.y, a.x}; }
inline Vec2 girar(Vec2 a, double rad) { const double c = std::cos(rad), s = std::sin(rad); return {a.x * c - a.y * s, a.x * s + a.y * c}; }
inline bool quase(Vec2 a, Vec2 b, double tol = 1e-9) { return distancia(a, b) <= tol; }

inline double rad(double graus) { return graus * PI / 180.0; }
inline double graus(double rad) { return rad * 180.0 / PI; }

/// Reta infinita por um ponto e uma direção (não nula).
struct Reta {
  Vec2 p, d;
  static Reta porDoisPontos(Vec2 a, Vec2 b) { return {a, b - a}; }
};

struct Segmento {
  Vec2 a, b;
  double comprimento() const { return distancia(a, b); }
  Vec2 meio() const { return (a + b) * 0.5; }
};

struct Circulo {
  Vec2 c;
  double r = 0;
};

// ------------------------------------------------------------------ distâncias e projeções
/// Projeção ortogonal de p sobre a reta.
Vec2 projetar(Vec2 p, const Reta& r);
/// Distância de p à reta (sempre positiva).
double distancia(Vec2 p, const Reta& r);
/// Distância de p ao segmento (ao ponto mais próximo dele).
double distancia(Vec2 p, const Segmento& s);
/// Lado de p em relação à reta orientada: +1 esquerda, −1 direita, 0 sobre ela.
int lado(Vec2 p, const Reta& r, double tol = EPS);

// ------------------------------------------------------------------ interseções
std::optional<Vec2> intersecao(const Reta& r1, const Reta& r2);
/// Interseção de dois segmentos, extremos incluídos. Segmentos colineares sobrepostos não têm ponto único: nullopt.
std::optional<Vec2> intersecao(const Segmento& s1, const Segmento& s2);
/// Reta × circunferência: 0, 1 (tangente) ou 2 pontos, na ordem da direção da reta.
std::vector<Vec2> intersecao(const Reta& r, const Circulo& c);
/// Circunferência × circunferência: 0, 1 (tangentes) ou 2 pontos. Concêntricas: nenhum.
std::vector<Vec2> intersecao(const Circulo& a, const Circulo& b);

// ------------------------------------------------------------------ construções
/// Circunferência pelos três pontos (circunscrita ao triângulo). Pontos colineares: nullopt.
std::optional<Circulo> circuloPor3Pontos(Vec2 a, Vec2 b, Vec2 c);
/// Mediatriz do segmento AB: passa pelo ponto médio, perpendicular a AB.
Reta mediatriz(Vec2 a, Vec2 b);
/// Bissetriz do ângulo AÔB (vértice O), dirigida para dentro do ângulo.
Reta bissetriz(Vec2 a, Vec2 o, Vec2 b);
/// Pontos de tangência das retas que passam por p e tocam a circunferência (0 se p está dentro, 1 se está nela).
std::vector<Vec2> tangentesPorPonto(Vec2 p, const Circulo& c);

/// Reta tangente comum a duas circunferências, dada pelos dois pontos de tangência.
struct Tangente {
  Vec2 emA, emB;
};
/// Tangentes comuns externas (até 2) e internas (até 2) a duas circunferências.
std::vector<Tangente> tangentesComuns(const Circulo& a, const Circulo& b, bool internas);

/// Concordância (FILLET) de raio r entre duas retas: centro do arco e os dois pontos de tangência.
struct Concordancia {
  Vec2 centro, t1, t2;
  double raio = 0;
};
/// Arco de raio r que concorda os segmentos que chegam ao vértice comum (a1→v e v→b2),
/// no lado interno do ângulo. nullopt se as retas são paralelas ou o raio não cabe nos segmentos.
std::optional<Concordancia> concordar(Vec2 a1, Vec2 v, Vec2 b2, double raio);

/// Divide o segmento em n partes iguais (DIVIDE): devolve os n−1 pontos internos.
std::vector<Vec2> dividir(Vec2 a, Vec2 b, int n);

/// Polígono regular de n lados. inscrito=true: vértices sobre a circunferência de raio r;
/// false: circunscrito (apótema = r). O primeiro vértice fica no ângulo dado (radianos).
std::vector<Vec2> poligonoRegular(Vec2 centro, double r, int n, bool inscrito = true, double anguloInicial = 0);

/// Elipse por centro, semieixos e rotação: ponto no parâmetro t (radianos).
struct Elipse {
  Vec2 c;
  double a = 0, b = 0, rotacao = 0;
  Vec2 ponto(double t) const;
  /// Perímetro pela segunda aproximação de Ramanujan (erro relativo < 1e-9 para excentricidades usuais).
  double perimetro() const;
  double area() const { return PI * a * b; }
};

/// Parábola por foco e diretriz: o vértice e a distância focal p (vértice→foco).
struct Parabola {
  Vec2 foco;
  Reta diretriz;
  Vec2 vertice() const;
  double p() const;
  /// Ponto da parábola de abscissa u ao longo do eixo de simetria paralelo à diretriz, a partir do vértice.
  Vec2 ponto(double u) const;
};

}  // namespace alvs::geo
