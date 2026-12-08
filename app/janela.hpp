#pragma once
// Janela principal: planta, histórico e linha de comando, menus e barra de estado.

#include <QMainWindow>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/documento.hpp"

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QToolButton;
class Planta;
class PainelAprender;
class PaletaCamadas;
class PaletaPropriedades;
class Vista3D;

class Janela : public QMainWindow {
  Q_OBJECT
 public:
  explicit Janela(QWidget* pai = nullptr);
  void abrirArquivo(const QString& caminho);
  /// Executa comandos como se fossem digitados, um por item (item vazio = Enter).
  void executarRoteiro(const QStringList& itens);
  /// Onde gravar o memorial descritivo sem perguntar (linha de comando do sistema, --memorial).
  void definirMemorialEm(const QString& caminho) { memorialEm_ = caminho; }
  /// Fecha sem perguntar sobre alterações (usado pelo teste de fumaça).
  void descartarAlteracoes() { revisaoSalva_ = doc_.revisao(); }
  /// Exporta o desenho inteiro numa A3 ajustada, sem diálogo (formato pela extensão). Para a linha de comando do sistema.
  bool exportarDireto(const QString& caminho);
  /// Insere uma imagem de fundo, georreferenciada pelas tags GeoTIFF ou pelo arquivo de mundo ao lado.
  bool inserirImagem(const QString& caminho);
  /// Importa Shapefile, GeoJSON ou KML numa camada com o nome do arquivo.
  bool importarGis(const QString& caminho);
  /// Pontos de topografia em CSV ou TXT (PNEZD, PENZD, NEZD, ENZD), na camada PONTOS.
  bool importarPontos(const QString& caminho);
  bool importarLandXml(const QString& caminho);
  /// Exporta os selecionados (ou tudo) para Shapefile, GeoJSON ou KML, pelo tipo do arquivo.
  bool exportarGis(const QString& caminho);
  bool exportarLandXml(const QString& caminho);
  bool exportarPontosCsv(const QString& caminho);
  bool exportarObj(const QString& caminho);
  QWidget* vista3d() const;
  /// Grava no caminho (.alvs = projeto completo; .dxf = DXF R12) e passa a usá-lo como arquivo atual.
  bool gravarEm(const QString& caminho);

 protected:
  void keyPressEvent(QKeyEvent*) override;
  void closeEvent(QCloseEvent*) override;

 private:
  void montarMenus();
  void executar(const QString& texto);
  void pedirComando(const QString& comando);
  void depoisDoComando();
  void escrever(const QString& linha);
  void abrir();
  bool salvarComo();
  void salvarMemorial();
  /// Salva no arquivo atual (pergunta o nome só da primeira vez).
  bool salvar();
  void exportar();
  void escolherImagem();
  void escolherGis();
  void escolherExportarGis();
  void escolherExportarObj();
  void abrirVista3D();
  void novo();
  bool confirmarDescarte();
  void atualizarTitulo();
  void atualizarEstado();

  alvs::doc::Documento doc_;
  alvs::cmd::Sessao sessao_{doc_};
  Planta* planta_ = nullptr;
  PainelAprender* aprender_ = nullptr;
  Vista3D* vista3d_ = nullptr;
  PaletaCamadas* camadas_ = nullptr;
  PaletaPropriedades* propriedades_ = nullptr;
  QPlainTextEdit* historico_ = nullptr;
  QLabel* aviso_ = nullptr;
  QLineEdit* linha_ = nullptr;
  QLabel* coords_ = nullptr;
  QLabel* modos_ = nullptr;
  QToolButton* botaoAderencia_ = nullptr;
  QToolButton* botaoOrto_ = nullptr;
  QString arquivo_;
  QString memorialEm_;
  bool emRoteiro_ = false;  ///< comandos vindos de --executar: nada de diálogos
  bool dxfR12_ = false;  ///< salvar DXF em R12 (escolhido no Salvar como, ou o arquivo aberto era R12)
  std::uint64_t revisaoSalva_ = 0;  ///< revisão do documento quando foi aberto ou salvo
};
