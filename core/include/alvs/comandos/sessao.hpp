#pragma once
// Sessão da linha de comando: interpreta o que se digita ou clica e executa os comandos sobre o documento.
// Não depende de interface gráfica: a janela só repassa textos, cliques e Esc, e mostra as mensagens e o aviso.
// Assim o comportamento de cada comando é testado sem abrir janela nenhuma.

#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "alvs/documento/documento.hpp"
#include "alvs/documento/aderencia.hpp"
#include "alvs/documento/alcas.hpp"
#include "alvs/documento/cotas.hpp"
#include "alvs/documento/hachura.hpp"
#include "alvs/documento/operacoes.hpp"
#include "alvs/geodesia/utm.hpp"
#include "alvs/geometria/recorte.hpp"

namespace alvs::cmd {

/// Pedidos que só a interface sabe atender (diálogos de arquivo, enquadramento da vista).
enum class Pedido { ZoomExtensao, ZoomMais, ZoomMenos, Abrir, Salvar, SalvarComo, Exportar, InserirImagem, Importar, ExportarGis, Aprender, SalvarMemorial, Vista3D, ExportarObj };

class Sessao {
 public:
  explicit Sessao(doc::Documento& d) : doc_(d) {}

  /// Texto digitado e confirmado com Enter. Texto vazio = Enter sozinho (conclui o comando ou repete o último).
  void texto(const std::string& s);
  /// Ponto marcado na planta (já com aderência e modo ortogonal aplicados pela interface, se for o caso).
  void ponto(geo::Vec2 p);
  /// Esc: cancela o comando em andamento.
  void cancelar();

  /// Aviso da linha de comando ("Comando:", "Próximo ponto ou [Fechar]:"...).
  std::string aviso() const;
  bool emComando() const { return !atual_.empty(); }
  const std::string& comandoAtual() const { return atual_; }
  /// Pontos já marcados no comando em andamento (para a interface desenhar o elástico).
  const std::vector<geo::Vec2>& pontos() const { return pts_; }
  /// O elástico deve ligar o último ponto ao cursor?
  bool mostraElastico() const;
  /// Para o comando círculo: o elástico é um círculo com centro no primeiro ponto.
  bool elasticoCircular() const { return atual_ == "circulo" && circuloModo_ == 0 && pts_.size() == 1; }

  // ---------------------------------------------------------------- seleção
  /// Objetos selecionados (antes de um comando, ou sendo escolhidos dentro dele).
  const std::vector<doc::Id>& selecao() const { return selecao_; }
  /// Os cliques agora escolhem objetos (sem comando, ou na etapa "Selecione objetos")?
  bool selecionando() const { return atual_.empty() || etapa_ == Etapa::Selecionar || etapa_ == Etapa::Objeto; }
  /// Primeiro canto da janela de seleção, enquanto se espera o segundo.
  std::optional<geo::Vec2> cantoJanela() const { return canto_; }
  void limparSelecao() { selecao_.clear(); canto_.reset(); }
  /// Seleciona tudo o que está visível e destravado (Ctrl+A).
  void selecionarTudo() { selecionarTodos(); }
  /// Raio de captura de um clique, em unidades do desenho (a interface atualiza conforme o zoom).
  double tolerancia = 1;
  /// Prévia do comando de edição com o cursor neste ponto (mover, copiar, girar, escala, espelhar).
  std::optional<doc::Afim> previa(geo::Vec2 cursor) const;

  // ---------------------------------------------------------------- alças (grips)
  /// Acima disto, os objetos selecionados não mostram alças (como GRIPOBJLIMIT do AutoCAD).
  static constexpr size_t LIMITE_ALCAS = 200;
  /// As alças estão visíveis (seleção pequena, sem comando, ou esticando uma)?
  bool mostraAlcas() const { return (atual_.empty() || atual_ == "esticar") && !selecao_.empty() && selecao_.size() <= LIMITE_ALCAS; }
  /// Alça sendo arrastada: objeto e índice.
  std::optional<std::pair<doc::Id, size_t>> alcaAtiva() const { return alca_; }
  /// Objeto como fica se a alça ativa for solta no cursor.
  std::optional<doc::Geometria> previaAlca(geo::Vec2 cursor) const;

  bool orto = false;
  bool aderencia = true;
  /// Quais aderências estão ligadas (comando OS com o nome do modo liga e desliga cada uma).
  doc::ModosAderencia modos;
  /// Fuso UTM do desenho, quando ele é georreferenciado: o ID passa a mostrar latitude e longitude.
  std::optional<int> fuso;
  geodesia::Hemisferio hemisferio = geodesia::Hemisferio::Sul;
  /// Estilo das cotas (DIMSCALE muda a escala; DIMDEC as casas decimais).
  doc::EstiloCota estiloCota;
  doc::EstiloHachura estiloHachura;
  /// Último memorial descritivo e quadro de vértices gerados pelo comando MEMORIAL (a interface grava em arquivo).
  std::string memorialTexto, memorialQuadro, memorialNome;
  /// Superfície: aresta máxima da TIN (0 = sem limite), intervalo das curvas e de quantas em quantas é mestra.
  double tinArestaMaxima = 0, curvasIntervalo = 1;
  int curvasMestra = 5;
  /// Cota de referência do comando VOLUME (NaN = cota de equilíbrio, em que corte = aterro).
  double volumeCota = 0;
  /// Exagero vertical do comando PERFIL (escala vertical ÷ horizontal).
  double perfilExagero = 10;
  /// SECOES: meia largura (para cada lado do eixo), intervalo entre seções e exagero vertical.
  double secoesMeiaLargura = 20, secoesIntervalo = 20, secoesExagero = 1;
  /// ROTULOS: altura do texto (0 = automática, pelo tamanho do conjunto de pontos).
  double rotulosAltura = 0;
  /// TEXTO: altura e rotação (graus, anti-horário) dos textos novos; ficam para o próximo TEXTO.
  double textoAltura = 2.5, textoRotacao = 0;
  /// ALONGAR: quanto somar à ponta clicada (negativo encurta); fica para o próximo ALONGAR.
  double alongarDelta = 0;
  /// POLIGONO: número de lados do polígono regular.
  int poligonoLados = 6;
  double nuvemArco = 0;  ///< NUVEM: comprimento de cada arco; 0 = automático (um quarto do lado menor)
  /// DIVIDIR: em quantas partes; MEDIR: distância entre os pontos.
  int dividirPartes = 0;
  double medirDistancia = 0;
  /// ESTACAS: distância entre estacas (20 m é o padrão das obras de estrada).
  double estacasIntervalo = 20;
  double simplificarTolerancia = 0.1;
  /// ALTURATEXTO: nova altura dos textos selecionados.
  double alturaTextoNova = 2.5;
  double elevacaoNova = 0;  ///< ELEVACAO: cota (Z) dada aos objetos selecionados
  double dividirAreaAlvo = 0;
  /// FAIXA: distância para cada lado.
  double faixaDistancia = 0;
  /// AZDIST: altura do texto (0 = automática) e rumo (NE/SE/SO/NO) em vez de azimute.
  double azdistAltura = 0;
  bool azdistRumo = false;
  /// CARIMBO: formato da folha (A0 a A4) e escala 1:N.
  std::string folhaFormato = "A3";
  double folhaEscala = 1000;
  /// PONTO: cota dos pontos clicados (quem digita x y z usa a cota digitada).
  double pontoCota = 0;
  /// TABELAPONTOS: altura do texto da tabela (0 = automática).
  double tabelaAltura = 0;
  /// GRADE: intervalo (0 = automático) e se desenha linhas inteiras em vez de cruzetas.
  double gradeIntervalo = 0;
  bool gradeLinhas = false;
  /// Prévia da polilinha em desenho com o trecho até o cursor (curvo no modo arco); nullopt fora do PL.
  std::optional<doc::Polilinha> previaPolilinha(geo::Vec2 cursor) const;
  /// Prévia da cota com o cursor na posição da linha de cota (depois das duas origens).
  std::vector<doc::Geometria> previaCota(geo::Vec2 cursor) const;
  /// Camada e cor dos objetos novos (comandos LA A nome e COR n).
  std::string camadaAtual = "0";
  int corAtual = doc::COR_DA_CAMADA;
  /// Lição pedida no comando APRENDER (1 = primeira); 0 = a interface escolhe.
  int licaoPedida = 0;

  /// Mensagens novas para o histórico (a interface as consome).
  std::vector<std::string> consumirMensagens();
  std::vector<Pedido> consumirPedidos();

 private:
  enum class Etapa { Pontos, Selecionar, Distancia, Objeto, Lado, ApagarOriginais, Matriz };

  void iniciar(const std::string& id, const std::vector<std::string>& args);
  bool ehEdicao(const std::string& id) const;
  void retirar(const std::vector<doc::Id>& ids);
  void selecionarEm(geo::Vec2 p);
  void selecionarTodos();
  /// ESTIRAR (STRETCH): aplica o deslocamento base → destino ao que a janela (pts_[0], pts_[1]) pega.
  void estirar(geo::Vec2 destino);
  void acrescentar(const std::vector<doc::Id>& ids, const char* como);
  void filtrarSelecao();
  void comecarEdicao();
  void quebrarObjeto(doc::Id id, geo::Vec2 p1, geo::Vec2 p2);
  void unirSelecao();
  void explodirSelecao();
  void inverterSelecao();
  void rotularAreas();
  /// CENTROIDE: um ponto no centroide de cada contorno fechado da seleção.
  void marcarCentroides();
  void quadroAreas();
  void estaquear();
  void desenharFaixa();
  void desenharBuffer();
  void sobrepor();
  void apagarDuplicados();
  void aplicarEscalaReferencia(double novo);
  void aplicarGiroReferencia(double novo);
  void pontosNosVertices();
  void dividirArea(geo::Vec2 lado);
  void alinhar(bool escalar);
  void copiarPropriedades(doc::Id modelo);
  void simplificarSelecao();
  void mudarAlturaTextos();
  void trocarCaixaTextos(bool paraMaiuscula);
  void mudarRotacaoTextos();
  void somarTextos();
  void incrementarTextos();
  /// ISOLAR: desliga as camadas que não têm nenhum objeto selecionado.
  void isolarCamadas();
  /// CONTAR: quantos objetos da seleção há em cada camada, por tipo.
  void contarSelecao();
  /// FECHARPL: fecha as polilinhas abertas da seleção.
  void fecharPolilinhas();
  void criarParedes();
  void criarCobertura();  ///< LAJE e TELHADO: copia os contornos fechados selecionados para LAJES ou TELHADOS
  void abrirVao(geo::Vec2 p);
  void rotularComodo(geo::Vec2 p);
  geo::Aneis regiaoNoPonto(geo::Vec2 p) const;
  /// ABRIRPL: abre as polilinhas fechadas da seleção, sem mudar o desenho.
  void abrirPolilinhas();
  /// COPIARCAMADA: cópias dos selecionados, no mesmo lugar, na camada copiarCamadaDestino_.
  void copiarParaCamada();
  std::string copiarCamadaDestino_;
  std::vector<std::pair<geo::Vec2, double>> rampa_;  ///< RAMPA: os pontos já clicados e suas cotas
  /// ELEVACAO: põe a cota elevacaoNova em pontos, linhas (as duas pontas) e polilinhas da seleção.
  void mudarElevacao();
  void quebrarNasIntersecoes();
  std::vector<double> bulgesPolilinha() const;
  std::optional<double> bulgeArcoAte(geo::Vec2 p) const;
  geo::Vec2 tangenteFinalPolilinha() const;
  /// ANGULOS: escreve o ângulo interno de cada vértice das polilinhas fechadas selecionadas.
  void rotularAngulosInternos();
  /// CHAMADA (LEADER): seta em pts_[0], cotovelo em pts_[1] e o texto digitado.
  void criarChamada(const std::string& conteudo);
  /// INCLUIRVERTICE / TIRARVERTICE: um clique inclui ou tira um vértice da polilinha mais perto.
  void editarVertice(geo::Vec2 p, bool incluir);
  void criarContorno(geo::Vec2 p);
  void operacaoAreas(const std::string& op);
  std::optional<doc::Id> contornoNoPonto(geo::Vec2 p, const std::vector<doc::Id>& evitar) const;
  std::string nomeDoContorno(const std::vector<geo::Vec2>& poli, geo::Vec2 centro, size_t n) const;
  /// Tabela com título, cabeçalho e linhas; canto superior esquerdo em `o`, texto de altura `h`.
  void desenharTabela(const std::string& titulo, const std::string& camada, const std::vector<std::string>& cab,
                      const std::vector<std::vector<std::string>>& linhas, double h, geo::Vec2 o);
  void rotuloCoordenada(geo::Vec2 alvo, geo::Vec2 posicao);
  void marcarAoLongo();
  void rotularSegmentos();
  void desenharFolha(geo::Vec2 cantoInferiorEsquerdo);
  void criarPonto(geo::Vec2 p, double z);
  void desenharNorte(geo::Vec2 p);
  void desenharEscalaGrafica(geo::Vec2 p);
  void hachurarSelecao();
  void gerarMemorial();
  bool ajustarSuperficie(const std::string& id, const std::vector<std::string>& args);
  void gerarSuperficie();
  void rotularPontos();
  void tabelaPontos();
  void gradeCoordenadas();
  bool ajustarHachura(const std::vector<std::string>& args);
  void aplicarEdicao(const doc::Afim& t, bool copiar, const char* nome);
  void pontoEdicao(geo::Vec2 p);
  std::optional<doc::Id> objetoEm(geo::Vec2 p) const;
  bool editavel(const doc::Entidade& e) const;
  void concluir();
  void encerrar();
  void escrever(std::string s) { msgs_.push_back(std::move(s)); }
  void pedir(Pedido p) { pedidos_.push_back(p); }
  void aceitarPonto(geo::Vec2 p);
  void relatarDistancia(geo::Vec2 a, geo::Vec2 b);
  bool ehCanto(const std::string& id) const;
  doc::Entidade novaEntidade() const;
  void renomearCamada(const std::vector<std::string>& orig);
  void comandoCamada(const std::vector<std::string>& args, const std::vector<std::string>& originais);
  void comandoCor(const std::vector<std::string>& args);
  void textoMatriz(const std::string& s, const std::string& opc);
  void aplicarMatriz();
  std::optional<std::pair<doc::Id, size_t>> alcaEm(geo::Vec2 p) const;
  void textoCanto(const std::string& s, const std::string& opc);
  void pontoCanto(geo::Vec2 p);

  doc::Documento& doc_;
  std::string atual_, ultimo_;
  std::vector<geo::Vec2> pts_;
  bool removendo_ = false;  ///< R na seleção: os cliques tiram da seleção em vez de pôr
  std::vector<doc::Id> selecaoAnterior_;  ///< a seleção do último comando de edição (P na seleção)
  std::optional<doc::Id> ultimaCriada_;
  Etapa etapa_ = Etapa::Pontos;
  bool deslocarApaga_ = false;  ///< DESLOCAR (O) com a opção A: apaga o original (fica valendo, como o OFFSETERASE)
  bool deslocarPassante_ = false;  ///< DESLOCAR (O) pela opção P: a cópia passa pelo ponto clicado
  bool copiaEdicao_ = false;  ///< GIRAR ou ESCALA com a opção C: gira ou escala uma cópia e mantém os originais
  bool arcoCentro_ = false;   ///< ARCO com a opção C: centro, início e fim
  bool plArco_ = false;             ///< POLILINHA no modo arco (opção A; L volta à linha)
  std::vector<double> plBulge_;     ///< bulge de cada trecho da polilinha em desenho (pts_[i] → pts_[i+1])
  int poligonoModo_ = 0;      ///< POLÍGONO: 0 = inscrito (vértice), 1 = circunscrito (meio do lado), 2 = pelo lado
  int circuloModo_ = 0;       ///< CÍRCULO: 0 = centro e raio, 2 = dois pontos do diâmetro, 3 = três pontos, 4 = TTR
  /// C TTR: os objetos tangentes já clicados (reta infinita ou circunferência) e onde foram clicados.
  std::vector<std::pair<geo::Vec2, std::variant<geo::Reta, geo::Circulo>>> tangentes_;
  /// C TTR: centro do círculo de raio r tangente aos dois objetos, a solução mais perto dos cliques.
  std::optional<geo::Vec2> centroTTR(double r) const;
  int escalaRef_ = 0;  ///< ESCALA ou GIRAR por referência: 1 = pedindo o valor atual, 2 = o novo
  double refComprimento_ = 0;  ///< comprimento (ESCALA) ou ângulo em graus (GIRAR) de referência
  std::vector<doc::Id> selecao_;
  std::optional<geo::Vec2> canto_;
  double distDeslocar_ = 0;
  std::optional<doc::Id> objDeslocar_;
  std::optional<std::pair<doc::Id, size_t>> alca_;
  std::optional<std::pair<geo::Vec2, double>> cotaCirculo_;  ///< DRA/DDI: centro e raio do objeto escolhido
  std::vector<doc::Id> lotesSobrepor_, referencias_;  ///< SOBREPOSICAO: áreas a conferir e contornos de referência
  std::optional<doc::Id> textoEditado_;  ///< ED: o texto escolhido, à espera do novo conteúdo
  std::vector<std::string> camadasIsoladas_;  ///< ISOLAR: as camadas que ele desligou (o DESISOLAR religa só essas)
  std::optional<std::string> substProcurar_;  ///< SUBSTITUIR: o trecho procurado, à espera do novo
  std::optional<double> textoLinhaAngulo_;  ///< TEXTOLINHA: o ângulo (graus) tirado da linha clicada
  std::string numerarPrefixo_;  ///< NUMERAR: o que vem antes do número
  long long numerarProximo_ = 1;  ///< NUMERAR: o próximo número
  std::string comodoNome_;  ///< COMODO: nome escrito no cômodo
  double comodoAltura_ = 0.20;  ///< COMODO: altura do texto do nome
  double aberturaLargura_ = 0.80;  ///< PORTA e JANELA: largura do vão
  double paredeEspessura_ = 0.15;  ///< PAREDE: espessura da parede
  int pavimento_ = 1;              ///< PAVIMENTO: andar em que PAREDE, LAJE e TELHADO trabalham (1 = térreo)
  double coberturaValor_ = 0.10;   ///< LAJE: espessura; TELHADO: inclinação (0,30 = 30 %)
  double caminhoDistancia_ = 10;  ///< MATRIZCAMINHO: espaçamento das cópias ao longo do caminho
  bool alinharTextosEmColuna_ = true;  ///< ALINHARTEXTOS: V (mesmo x) ou H (mesmo y)
  long long incrementarPor_ = 1;  ///< INCREMENTAR: quanto somar ao número dos textos
  double somaTextos_ = 0;  ///< SOMARTEXTOS: a soma, à espera do clique onde escrever
  double rotacaoTextoNova_ = 0;  ///< ROTACAOTEXTO: o ângulo (graus) pedido
  // Aparar, estender, concordar e chanfrar: primeira linha escolhida e medidas (guardadas entre usos).
  std::optional<doc::Id> objCanto_;
  geo::Vec2 cliqueCanto_;
  double raioConcordar_ = 0, chanfro1_ = 0, chanfro2_ = 0;
  std::vector<std::string> argsOriginais_;
  // Matriz (ARRAY): passo da pergunta e respostas (tipo e quantidades ficam como padrão do próximo uso;
  // os espaçamentos sugeridos são recalculados pelo tamanho da seleção).
  struct Matriz {
    bool polar = false;
    int passo = 0;
    int linhas = 2, colunas = 3, itens = 6;
    double dLinhas = 0, dColunas = 0, angulo = 360;
    geo::Vec2 centro;
  } matriz_;
  std::vector<std::string> msgs_;
  std::vector<Pedido> pedidos_;
};

/// Formata número no padrão brasileiro (vírgula decimal, ponto de milhar).
std::string nf(double v, int casas = 3);

}  // namespace alvs::cmd
