// Conteúdo do modo de aprendizado. Cada tarefa é conferida olhando o desenho, então o aluno pode fazê-la
// clicando, digitando ou de qualquer outro jeito que chegue ao mesmo resultado.

#include "alvs/aprender/licoes.hpp"

#include <cmath>

namespace alvs::aprender {

using geo::Vec2;

bool temLinha(const doc::Documento& d, Vec2 a, Vec2 b, double tol) {
  for (const auto& e : d.entidades())
    if (const auto* l = std::get_if<doc::Linha>(&e.g))
      if ((geo::quase(l->a, a, tol) && geo::quase(l->b, b, tol)) || (geo::quase(l->a, b, tol) && geo::quase(l->b, a, tol))) return true;
  return false;
}

bool temCirculo(const doc::Documento& d, Vec2 c, double r, double tol) {
  for (const auto& e : d.entidades())
    if (const auto* ci = std::get_if<doc::Circulo>(&e.g))
      if (geo::quase(ci->c, c, tol) && std::abs(ci->r - r) <= tol) return true;
  return false;
}

bool temArco(const doc::Documento& d, Vec2 c, double r, double tol) {
  for (const auto& e : d.entidades())
    if (const auto* a = std::get_if<doc::Arco>(&e.g))
      if (geo::quase(a->c, c, tol) && std::abs(a->r - r) <= tol) return true;
  return false;
}

namespace {

/// Algum círculo com este centro e raio que satisfaz a condição? Devolve o raio (ou -1).
template <class F>
double raioDeCirculo(const doc::Documento& d, Vec2 c, F condicao, double tol = 1e-6) {
  for (const auto& e : d.entidades())
    if (const auto* ci = std::get_if<doc::Circulo>(&e.g))
      if (geo::quase(ci->c, c, tol) && condicao(ci->r)) return ci->r;
  return -1;
}

/// Alguma linha com uma ponta em `o` e a outra na direção `graus` (ângulo matemático), com comprimento > 1?
bool temSemirreta(const doc::Documento& d, Vec2 o, double graus, double tol = 1e-4) {
  const Vec2 u{std::cos(geo::rad(graus)), std::sin(geo::rad(graus))};
  for (const auto& e : d.entidades())
    if (const auto* l = std::get_if<doc::Linha>(&e.g))
      for (auto [p, q] : {std::pair{l->a, l->b}, std::pair{l->b, l->a}})
        if (geo::quase(p, o, tol) && geo::distancia(p, q) > 1 && std::abs(geo::vetorial(u, q - p)) <= tol * geo::distancia(p, q) &&
            geo::escalar(u, q - p) > 0)
          return true;
  return false;
}

bool temPoligonalCom(const doc::Documento& d, std::initializer_list<Vec2> vertices, double tol = 1e-3) {
  for (const auto& e : d.entidades())
    if (const auto* p = std::get_if<doc::Polilinha>(&e.g)) {
      if (!p->fechada) continue;
      bool todos = true;
      for (const Vec2& v : vertices) {
        bool achou = false;
        for (const Vec2& w : p->v) achou |= geo::quase(v, w, tol);
        todos &= achou;
      }
      if (todos) return true;
    }
  return false;
}

using D = const doc::Documento&;
using S = const cmd::Sessao&;

std::vector<Licao> montar() {
  std::vector<Licao> L;

  L.push_back({"A linha de comando", "Uso do programa", {
      {"O ALVS CAD funciona como o AutoCAD: você digita um comando (ou o apelido dele) na linha de comando, "
       "embaixo da planta, e responde ao que ela pede. Enter confirma; Enter sem nada termina o comando ou repete o "
       "último; Esc cancela.\n\n"
       "Os pontos podem ser clicados na planta ou digitados, de três formas:\n"
       "• x y: coordenadas absolutas (Este e Norte);\n"
       "• @dx dy: relativas ao último ponto;\n"
       "• @distância<azimute: polares, com o azimute contado a partir do Norte, no sentido horário.\n\n"
       "Os números aceitam vírgula ou ponto decimal.", {}},
      {"Desenhe uma linha de (0, 0) a (100, 0): digite L e Enter, depois 0 0 e Enter, 100 0 e Enter, e Enter de novo "
       "para terminar. Use Z E (zoom extensão) para enquadrar o desenho.",
       [](D d, S) { return temLinha(d, {0, 0}, {100, 0}); }},
      {"Agora uma coordenada relativa: L, 100 0, @0 50 e Enter duas vezes. O @ conta a partir do último ponto: "
       "a linha sobe 50 unidades.",
       [](D d, S) { return temLinha(d, {100, 0}, {100, 50}); }},
      {"Coordenada polar por azimute: L, 100 50, @100<270 e Enter duas vezes. O azimute 270° aponta para o Oeste, "
       "então a linha vai até (0, 50).",
       [](D d, S) { return temLinha(d, {100, 50}, {0, 50}); }},
      {"Feche o retângulo com cliques: L, aproxime o cursor de (0, 50) até aparecer o quadrado amarelo da aderência "
       "ao extremo, clique, faça o mesmo em (0, 0) e Enter. (Também vale digitar os pontos.)",
       [](D d, S) { return temLinha(d, {0, 50}, {0, 0}); }},
      {"Errou? U desfaz a última operação (Ctrl+Z) e REDO refaz (Ctrl+Y). Para apagar, selecione com um clique ou "
       "com uma janela e tecle Delete, ou use E.\n\n"
       "A janela aberta da esquerda para a direita pega só o que está inteiro dentro dela; da direita para a "
       "esquerda (cruzamento, em verde) pega tudo o que ela toca.\n\n"
       "Digite ? para ver a lista de comandos.", {}},
  }});

  L.push_back({"Mediatriz com régua e compasso", "Desenho geométrico", {
      {"A mediatriz de um segmento AB é o lugar geométrico dos pontos que estão à mesma distância de A e de B. "
       "Ela é a reta perpendicular a AB que passa pelo seu ponto médio.\n\n"
       "Construção clássica: com a ponta seca do compasso em A, e depois em B, trace dois arcos de mesmo raio, "
       "maior que a metade de AB. Os arcos se cruzam em dois pontos; a reta que passa por eles é a mediatriz. "
       "No CAD, os círculos fazem o papel do compasso.", {}},
      {"Desenhe o segmento AB: L, 0 0, 80 0 e Enter.", [](D d, S) { return temLinha(d, {0, 0}, {80, 0}); }},
      {"Compasso em A: C, 0 0 e raio 60. O raio precisa ser maior que 40, a metade de AB, para os círculos se cruzarem.",
       [](D d, S) { return raioDeCirculo(d, {0, 0}, [](double r) { return r > 40; }) > 0; }},
      {"Compasso em B com o mesmo raio: C, 80 0 e 60.",
       [](D d, S) {
         return raioDeCirculo(d, {80, 0}, [&](double r) {
                  return r > 40 && raioDeCirculo(d, {0, 0}, [&](double ra) { return std::abs(ra - r) <= 1e-6; }) > 0;
                }) > 0;
       }},
      {"Ligue os dois cruzamentos dos círculos com uma linha: L e aproxime o cursor de um cruzamento até aparecer "
       "o X amarelo (aderência de interseção); clique, faça o mesmo no outro cruzamento e Enter.",
       [](D d, S) {
         for (const auto& e : d.entidades())
           if (const auto* l = std::get_if<doc::Linha>(&e.g))
             if (std::abs(l->a.x - 40) <= 1e-6 && std::abs(l->b.x - 40) <= 1e-6 && std::abs(l->a.y - l->b.y) > 1) return true;
         return false;
       }},
      {"A linha passa por (40, 0), o meio de AB, e forma 90° com ele. Por quê? Cada cruzamento está a 60 de A e a "
       "60 de B, então pertence à mediatriz; e dois pontos bastam para definir uma reta.\n\n"
       "Confira com DI: a distância de um ponto da mediatriz até A é igual à distância até B.", {}},
  }});

  L.push_back({"Bissetriz de um ângulo", "Desenho geométrico", {
      {"A bissetriz de um ângulo é a semirreta que o divide em dois ângulos iguais. Também é o lugar geométrico dos "
       "pontos equidistantes dos dois lados.\n\n"
       "Construção: com centro no vértice O, um arco corta os lados em P e em Q. Com centro em P e em Q, dois arcos "
       "de mesmo raio se cruzam em R. A semirreta OR é a bissetriz, porque os triângulos OPR e OQR têm os três lados "
       "iguais.", {}},
      {"Desenhe os lados do ângulo a partir de O = (0, 0): L, 0 0, 100 0 e Enter; depois L, 0 0, @100<30 e Enter "
       "(azimute 30°). Os lados têm azimutes 90° e 30°: o ângulo entre eles é de 60°.",
       [](D d, S) { return temLinha(d, {0, 0}, {100, 0}) && temLinha(d, {0, 0}, {50, 50 * std::sqrt(3.0)}, 1e-4); }},
      {"Arco com centro no vértice: C, 0 0 e raio 40. Ele corta os lados em P = (40, 0) e em Q.",
       [](D d, S) { return temCirculo(d, {0, 0}, 40); }},
      {"Com centro em P e em Q, círculos de raio 40: C, 40 0, 40; e C com centro em Q (aproxime o cursor do "
       "cruzamento até aparecer o X, ou digite 20 34,641016) e raio 40.",
       [](D d, S) { return temCirculo(d, {40, 0}, 40) && temCirculo(d, {20, 20 * std::sqrt(3.0)}, 40, 1e-4); }},
      {"Os círculos de P e de Q se cruzam em O e em R. Ligue O a R: L, 0 0, clique no cruzamento R e Enter.",
       [](D d, S) { return temSemirreta(d, {0, 0}, 30); }},
      {"Meça com DI de O até R: o azimute é 60°, a média de 30° e 90°, os azimutes dos lados. A bissetriz dividiu o "
       "ângulo de 60° em dois de 30°.", {}},
  }});

  L.push_back({"Concordância (FILLET)", "Desenho geométrico", {
      {"Concordar é ligar duas linhas por um arco tangente às duas, sem quina. O centro do arco fica à distância r "
       "(o raio) de cada linha, e os pontos de tangência são os pés das perpendiculares baixadas do centro. Por isso, "
       "no ponto de tangência, o raio é perpendicular à reta e a passagem da reta para o arco é suave.\n\n"
       "No traçado de vias e de lotes as esquinas são concordadas assim; o raio vem do projeto ou da norma.", {}},
      {"Desenhe duas linhas que não se encontram: L, 0 0, 100 0 e Enter; depois L, 120 20, 120 100 e Enter.",
       [](D d, S) { return temLinha(d, {0, 0}, {100, 0}) && temLinha(d, {120, 20}, {120, 100}); }},
      {"Concorde com raio 15: F, depois R e 15, e clique perto do começo de cada linha (ou digite 10 0 e depois "
       "120 90). O ALVS estende as linhas até o canto e encaixa o arco, com centro em (105, 15).",
       [](D d, S) { return temArco(d, {105, 15}, 15); }},
      {"Com raio 0, o F faz o canto vivo. CHA (chanfro) corta o canto com uma reta, a uma ou duas distâncias do "
       "vértice (opção D).\n\n"
       "Para aparar e estender: TR corta o trecho clicado entre duas interseções; EX leva a ponta até o próximo "
       "objeto.", {}},
  }});

  L.push_back({"Azimute e rumo", "Topografia", {
      {"Azimute é o ângulo medido a partir do Norte, no sentido horário, de 0° a 360°. Rumo é o menor ângulo entre a "
       "direção e o eixo Norte–Sul, de 0° a 90°, seguido do quadrante: NE, SE, SO ou NO.\n\n"
       "Conversão de azimute para rumo:\n"
       "• 1º quadrante (NE): rumo = azimute;\n"
       "• 2º quadrante (SE): rumo = 180° − azimute;\n"
       "• 3º quadrante (SO): rumo = azimute − 180°;\n"
       "• 4º quadrante (NO): rumo = 360° − azimute.\n\n"
       "Exemplo: azimute 135° = rumo 45° SE. O ALVS aceita os dois: @50<135 ou @50<S 45° E.", {}},
      {"Desenhe uma poligonal fechada por distâncias e azimutes: PL, 0 0, @100<45, @80<135, @100<225 e C para fechar.",
       [](D d, S) {
         const double k = 50 * std::sqrt(2.0);
         return temPoligonalCom(d, {{0, 0}, {k, k}, {k + 0.8 * k, k - 0.8 * k}, {0.8 * k, -0.8 * k}});
       }},
      {"Meça os lados com DI clicando nos vértices: aparecem a distância, o azimute e o rumo. O lado de azimute 225° "
       "tem rumo 45° SO; o lado que fecha a poligonal tem azimute 315° (rumo 45° NO) e mede 80.\n\n"
       "AA mede área e perímetro: aqui, 8.000 m² e 360 m, pois a poligonal é um retângulo de 100 × 80 girado.", {}},
  }});

  L.push_back({"Coordenadas UTM e fuso", "Geodésia", {
      {"A projeção UTM (Universal Transversa de Mercator) divide a Terra em 60 fusos de 6° de longitude. Cada fuso "
       "tem um meridiano central (MC), onde o fator de escala é 0,9996.\n\n"
       "As coordenadas são E (Este) e N (Norte), em metros. No MC, E = 500.000 m. No hemisfério Sul, N vale "
       "10.000.000 m no Equador e diminui para o Sul.\n\n"
       "Fuso de uma longitude λ (em graus, negativa a Oeste): fuso = ⌊(λ + 180) / 6⌋ + 1. Meridiano central: "
       "MC = 6 × fuso − 183. Exemplo: Brasília, λ ≈ −47,9° → fuso 23, MC = −45°.\n\n"
       "No Brasil o referencial oficial é o SIRGAS 2000, e o território vai do fuso 18 ao 25.", {}},
      {"Defina o fuso do desenho: FUSO 23S.",
       [](D, S s) { return s.fuso == 23 && s.hemisferio == geodesia::Hemisferio::Sul; }},
      {"Com o fuso definido, o ID mostra também a latitude e a longitude do ponto, e os dados GIS em graus "
       "(Shapefile, GeoPackage, GeoJSON, KML) entram convertidos para este fuso.\n\n"
       "Experimente: ID e digite 500000 8250000. Você está sobre o meridiano central (−45°), perto de 15,8° Sul.", {}},
  }});

  L.push_back({"Escala e folha (NBR 10068)", "Normas técnicas", {
      {"A NBR 10068 define as folhas da série A: A0 = 841 × 1189 mm, A1 = 594 × 841, A2 = 420 × 594, "
       "A3 = 297 × 420 e A4 = 210 × 297. Cada uma é a metade da anterior. A margem esquerda é de 25 mm, para "
       "encadernar; as outras são de 10 mm no A0 e no A1, e de 7 mm do A2 ao A4.\n\n"
       "Escala 1:N quer dizer que 1 mm no papel vale N mm no real. Com o desenho em metros, 1 m vira 1000/N mm no "
       "papel: em 1:500, 1 m = 2 mm; em 1:1000, 1 m = 1 mm.", {}},
      {"Para gerar a folha: EXPORTAR (Ctrl+P), escolha o formato, a orientação, a escala (ajustada ao desenho ou "
       "1:N) e o arquivo PDF, SVG ou PNG. A cor 7, branca na tela, sai preta no papel.", {}},
  }});

  L.push_back({"O ponto na épura (Monge)", "Geometria descritiva", {
      {"Gaspard Monge (França, século XVIII) representou o espaço com dois planos perpendiculares: o plano horizontal "
       "de projeção (π′) e o plano vertical de projeção (π″). A reta comum aos dois é a linha de terra (LT).\n\n"
       "Um ponto P do espaço tem duas projeções ortogonais: P′ no plano horizontal e P″ no plano vertical. A distância "
       "de P ao plano vertical é o afastamento; a distância ao plano horizontal é a cota.\n\n"
       "Na épura, o plano horizontal gira em torno da LT até coincidir com o vertical. As duas projeções ficam na mesma "
       "perpendicular à LT, a linha de chamada: no 1º diedro, P″ fica acima da LT, à distância da cota, e P′ abaixo, "
       "à distância do afastamento.", {}},
      {"Desenhe a linha de terra: L, -50 0, 150 0 e Enter.", [](D d, S) { return temLinha(d, {-50, 0}, {150, 0}); }},
      {"O ponto P tem abscissa 40, afastamento 30 e cota 50. Trace a linha de chamada: L, 40 -30, 40 50 e Enter.",
       [](D d, S) { return temLinha(d, {40, -30}, {40, 50}); }},
      {"Marque as projeções com círculos pequenos: C, 40 50 e raio 1 para P″; C, 40 -30 e raio 1 para P′.",
       [](D d, S) {
         auto pequeno = [](double r) { return r > 0 && r <= 5; };
         return raioDeCirculo(d, {40, 50}, pequeno) > 0 && raioDeCirculo(d, {40, -30}, pequeno) > 0;
       }},
      {"Leia a épura de volta: a distância de P″ à LT é a cota (50) e a de P′ à LT é o afastamento (30).\n\n"
       "Nos outros diedros: no 2º, as duas projeções ficam acima da LT; no 3º, P′ acima e P″ abaixo; no 4º, as duas "
       "abaixo.", {}},
  }});

  return L;
}

}  // namespace

const std::vector<Licao>& licoes() {
  static const std::vector<Licao> L = montar();
  return L;
}

}  // namespace alvs::aprender
