#pragma once
// Documento do desenho: entidades, camadas e desfazer/refazer por transação.
// Cada transação guarda só os objetos que mudaram (antes e depois), e não uma cópia do projeto inteiro,
// para que desfazer custe o mesmo num desenho de cem ou de um milhão de entidades.

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

#include "alvs/documento/indice.hpp"
#include "alvs/geometria/analitica.hpp"
#include "alvs/geometria/poligono.hpp"
#include "alvs/raster/georef.hpp"

namespace alvs::doc {

using Id = std::uint64_t;

struct Ponto {
  geo::Vec2 p;
  double z = 0;
};
struct Linha {
  geo::Vec2 a, b;
  double za = 0, zb = 0;
};
/// Polilinha 2D com curvatura por trecho (bulge do DXF: tan(ângulo central / 4); 0 = reta).
struct Polilinha {
  std::vector<geo::Vec2> v;
  std::vector<double> bulge;  ///< mesmo tamanho de v (ou vazio = todos retos)
  bool fechada = false;
  double elevacao = 0;
};
struct Circulo {
  geo::Vec2 c;
  double r = 0;
};
/// Arco no sentido anti-horário, de anguloInicial a anguloFinal (graus).
struct Arco {
  geo::Vec2 c;
  double r = 0, anguloInicial = 0, anguloFinal = 0;
};
struct Texto {
  geo::Vec2 p;
  double altura = 1, rotacao = 0;  ///< rotação em graus
  std::string conteudo;            ///< UTF-8
};

using Geometria = std::variant<Ponto, Linha, Polilinha, Circulo, Arco, Texto>;

/// Cor no índice ACI (1 a 255); 256 = "da camada".
inline constexpr int COR_DA_CAMADA = 256;

/// Atributos de uma feição importada de GIS (nome do campo, valor em texto), na ordem do arquivo de origem.
using Atributos = std::vector<std::pair<std::string, std::string>>;

struct Entidade {
  Id id = 0;
  std::string camada = "0";
  int cor = COR_DA_CAMADA;
  Geometria g;
  Atributos atributos = {};
};

struct Camada {
  std::string nome;
  int cor = 7;
  bool visivel = true;
  bool travada = false;
};

/// Imagem de fundo (ortofoto, carta, planta escaneada): fica por baixo dos objetos e não se edita como eles.
/// O documento guarda só o caminho, o tamanho e a georreferência; os pixels ficam com a interface.
struct ImagemFundo {
  std::string caminho;
  int largura = 0, altura = 0;
  raster::Georreferencia geo;
  bool visivel = true;
  geo::Caixa extensao() const { return geo.extensao(largura, altura); }
};

/// Caixa envolvente de uma geometria (arcos e círculos pela extensão real, não pelo quadrado do raio).
geo::Caixa caixa(const Geometria& g);
/// Pontos notáveis para aderência (OSNAP): extremos, vértices, centros, ponto médio de linhas.
std::vector<geo::Vec2> pontosNotaveis(const Geometria& g);
/// Nome do tipo, em português ("Linha", "Polilinha"...).
const char* nomeTipo(const Geometria& g);

class Documento {
 public:
  Documento();

  // ---------------------------------------------------------------- leitura
  const std::vector<Entidade>& entidades() const { return ents_; }
  const Entidade* procurar(Id id) const;
  const std::map<std::string, Camada>& camadas() const { return camadas_; }
  const Camada* camada(const std::string& nome) const;
  /// Caixa envolvente dos objetos e das imagens de fundo.
  geo::Caixa extensao() const;
  const std::vector<ImagemFundo>& imagens() const { return imagens_; }
  void adicionarImagem(ImagemFundo i);
  bool removerImagem(size_t indice);
  size_t tamanho() const { return ents_.size(); }
  /// Muda a cada alteração aplicada (inclusive desfazer e refazer): serve para saber se há algo a salvar.
  std::uint64_t revisao() const { return revisao_; }
  /// Chama f para cada objeto cuja caixa envolvente cruza a região (pelo índice espacial, sem varrer tudo).
  void naRegiao(const geo::Caixa& regiao, const std::function<void(const Entidade&)>& f) const;

  // ---------------------------------------------------------------- alteração (sempre dentro de uma transação)
  /// Abre uma transação. Alterações feitas fora de uma transação abrem e fecham uma sozinhas.
  void iniciar(std::string nome);
  /// Fecha a transação; se nada mudou, ela não entra no histórico.
  void confirmar();
  /// Desfaz o que a transação aberta já alterou e a descarta.
  void cancelar();
  bool emTransacao() const { return aberta_.has_value(); }

  Id adicionar(Entidade e);
  /// Carga em massa (leitura de arquivo): não abre transação nem entra no histórico.
  Id carregar(Entidade e);
  bool remover(Id id);
  bool substituir(Id id, Geometria g);
  /// Troca camada e cor do objeto (a geometria e os atributos ficam), dentro da transação.
  bool mudarPropriedades(Id id, const std::string& camada, int cor);
  /// Cria ou altera uma camada (nome, cor, visível, travada). Não entra no desfazer, mas conta como alteração.
  void definirCamada(const Camada& c);
  /// Apaga uma camada vazia (sem objetos). A camada 0 nunca sai. Não entra no desfazer.
  bool removerCamada(const std::string& nome);
  /// Esvazia o documento e o histórico (ao abrir outro arquivo).
  void limpar();

  // ---------------------------------------------------------------- histórico
  bool podeDesfazer() const { return !feitas_.empty(); }
  bool podeRefazer() const { return !desfeitas_.empty(); }
  /// Nome da transação desfeita ou refeita, ou vazio quando não havia nada.
  std::string desfazer();
  std::string refazer();
  /// Limite de transações guardadas (as mais antigas saem primeiro).
  void limiteHistorico(size_t n) { limite_ = n; }

 private:
  struct Mudanca {
    Id id;
    std::optional<Entidade> antes, depois;  ///< antes vazio = criada; depois vazio = apagada
  };
  struct Transacao {
    std::string nome;
    std::vector<Mudanca> mudancas;
  };

  void registrar(Id id, std::optional<Entidade> antes, std::optional<Entidade> depois);
  void aplicar(Id id, const std::optional<Entidade>& estado);
  void garantirTransacao(bool& abriAqui, const char* nome);
  void prepararIndice() const;

  std::vector<Entidade> ents_;
  std::unordered_map<Id, size_t> indice_;
  std::map<std::string, Camada> camadas_;
  std::vector<ImagemFundo> imagens_;
  Id proximoId_ = 1;
  std::uint64_t revisao_ = 0;
  std::optional<Transacao> aberta_;
  std::vector<Transacao> feitas_, desfeitas_;
  size_t limite_ = 500;
  /// Índice espacial, construído na primeira consulta e mantido a cada alteração.
  mutable IndiceEspacial espacial_;
  mutable bool espacialOk_ = false;
};

}  // namespace alvs::doc
