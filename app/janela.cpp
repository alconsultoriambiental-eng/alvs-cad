#include "janela.hpp"
#include "vista3d.hpp"

#include <QApplication>
#include <QCompleter>
#include <QToolButton>
#include <QCloseEvent>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QSaveFile>
#include <QShortcut>
#include <QSplitter>
#include <QStatusBar>
#include <QVBoxLayout>

#include "alvs/arquivos/dxf.hpp"
#include "alvs/comandos/entrada.hpp"
#include "alvs/documento/modelo3d.hpp"
#include "alvs/arquivos/projeto.hpp"
#include "alvs/gis/exportar.hpp"
#include "alvs/gis/importar.hpp"
#include "alvs/geodesia/utm.hpp"
#include "alvs/levantamento/pontos.hpp"
#include "alvs/superficie/landxml.hpp"
#include "alvs/superficie/tin.hpp"
#include "alvs/texto/texto.hpp"
#include "aprender.hpp"
#include "dialogo_exportar.hpp"
#include "exportar.hpp"
#include "faixa.hpp"
#include "paleta_camadas.hpp"
#include "paleta_propriedades.hpp"
#include "imagens.hpp"
#include "planta.hpp"

using namespace alvs;

Janela::Janela(QWidget* pai) : QMainWindow(pai) {
  planta_ = new Planta(doc_, sessao_, this);

  historico_ = new QPlainTextEdit(this);
  historico_->setReadOnly(true);
  historico_->setMaximumBlockCount(2000);
  const QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
  historico_->setFont(mono);
  historico_->setFocusPolicy(Qt::NoFocus);

  aviso_ = new QLabel(this);
  aviso_->setFont(mono);
  linha_ = new QLineEdit(this);
  linha_->setFont(mono);
  linha_->setPlaceholderText("Digite um comando (L, PL, C, M, CO, RO, O, E, Z E, U, ?) ou um ponto (x y, @dx dy, @dist<azimute)");

  auto* barraComando = new QWidget(this);
  auto* lc = new QHBoxLayout(barraComando);
  lc->setContentsMargins(6, 2, 6, 4);
  lc->addWidget(aviso_);
  lc->addWidget(linha_, 1);

  auto* inferior = new QWidget(this);
  auto* li = new QVBoxLayout(inferior);
  li->setContentsMargins(0, 0, 0, 0);
  li->setSpacing(0);
  li->addWidget(historico_, 1);
  li->addWidget(barraComando);

  auto* div = new QSplitter(Qt::Vertical, this);
  div->addWidget(planta_);
  div->addWidget(inferior);
  div->setStretchFactor(0, 5);
  div->setStretchFactor(1, 1);
  div->setSizes({640, 140});
  // Faixa de abas no alto; o clique num botão cancela o comando em curso e digita o do botão.
  auto* faixa = new Faixa(this);
  connect(faixa, &Faixa::comandoPedido, this, &Janela::pedirComando);
  auto* centro = new QWidget(this);
  auto* lcentro = new QVBoxLayout(centro);
  lcentro->setContentsMargins(0, 0, 0, 0);
  lcentro->setSpacing(0);
  lcentro->addWidget(faixa);
  lcentro->addWidget(div, 1);
  setCentralWidget(centro);

  coords_ = new QLabel(this);
  coords_->setFont(mono);
  modos_ = new QLabel(this);
  statusBar()->addWidget(coords_, 1);
  statusBar()->addPermanentWidget(modos_);
  // Botões de modo na barra de estado (ligam e desligam como F3 e F8).
  auto botaoModo = [this](const QString& nome, const QString& comando, const QString& dica) {
    auto* b = new QToolButton(this);
    b->setText(nome);
    b->setCheckable(true);
    b->setAutoRaise(true);
    b->setToolTip(dica);
    connect(b, &QToolButton::clicked, this, [this, comando] {
      executar(comando);
      linha_->setFocus();
    });
    statusBar()->addPermanentWidget(b);
    return b;
  };
  botaoAderencia_ = botaoModo("Aderência", "OSNAP", "Aderência a pontas, meios, centros e interseções (F3)");
  botaoOrto_ = botaoModo("Ortogonal", "ORTHO", "Só linhas na horizontal e na vertical (F8)");

  // Sugestões ao digitar: todos os nomes e apelidos de comando.
  QStringList nomes;
  for (const auto& c : cmd::comandos())
    for (const auto& a : c.apelidos) nomes << QString::fromStdString(a);
  nomes.removeDuplicates();
  nomes.sort(Qt::CaseInsensitive);
  auto* sugestoes = new QCompleter(nomes, this);
  sugestoes->setCaseSensitivity(Qt::CaseInsensitive);
  sugestoes->setMaxVisibleItems(12);
  linha_->setCompleter(sugestoes);

  camadas_ = new PaletaCamadas(doc_, sessao_, this);
  addDockWidget(Qt::RightDockWidgetArea, camadas_);
  connect(camadas_, &PaletaCamadas::comandoPedido, this, &Janela::pedirComando);
  connect(camadas_, &QDockWidget::visibilityChanged, this, [this](bool v) { if (v) camadas_->atualizar(); });
  propriedades_ = new PaletaPropriedades(doc_, sessao_, this);
  addDockWidget(Qt::RightDockWidgetArea, propriedades_);
  splitDockWidget(camadas_, propriedades_, Qt::Vertical);
  connect(propriedades_, &PaletaPropriedades::comandoPedido, this, &Janela::pedirComando);
  connect(propriedades_, &QDockWidget::visibilityChanged, this, [this](bool v) { if (v) propriedades_->atualizar(); });

  aprender_ = new PainelAprender(doc_, sessao_, this);
  addDockWidget(Qt::RightDockWidgetArea, aprender_);
  aprender_->hide();
  montarMenus();

  connect(linha_, &QLineEdit::returnPressed, this, [this] {
    const QString t = linha_->text();
    linha_->clear();
    executar(t);
  });
  connect(planta_, &Planta::pontoMarcado, this, [this](double x, double y) {
    sessao_.ponto({x, y});
    depoisDoComando();
  });
  connect(planta_, &Planta::cursorMudou, this, [this](double x, double y, bool aderido) {
    coords_->setText(QString("X %1   Y %2%3")
                         .arg(QString::fromStdString(cmd::nf(x, 3)), 14)
                         .arg(QString::fromStdString(cmd::nf(y, 3)), 14)
                         .arg(aderido ? "   (aderido)" : ""));
  });
  connect(planta_, &Planta::teclaDigitada, this, [this](const QString& t) {
    linha_->setFocus();
    linha_->insert(t);
  });

  escrever("ALVS CAD 0.1 — digite ? para ver os comandos. Esc cancela, Enter conclui ou repete o último comando.");
  depoisDoComando();
  atualizarTitulo();
}

void Janela::montarMenus() {
  auto* arquivo = menuBar()->addMenu("&Arquivo");
  arquivo->addAction("&Novo", QKeySequence::New, this, [this] { novo(); });
  arquivo->addAction("&Abrir (projeto ou DXF)…", QKeySequence::Open, this, [this] { abrir(); });
  arquivo->addAction("&Salvar", QKeySequence::Save, this, [this] { salvar(); });
  arquivo->addAction("Salvar &como (projeto ou DXF)…", QKeySequence::SaveAs, this, [this] { salvarComo(); });
  arquivo->addAction("Inserir &imagem de fundo…", this, [this] { escolherImagem(); });
  arquivo->addAction("Importar &GIS (Shapefile, GeoPackage, GeoJSON, KML)…", this, [this] { escolherGis(); });
  arquivo->addAction("Exportar GIS (Shapefile, GeoPackage, GeoJSON, KML, pontos CSV)…", this, [this] { escolherExportarGis(); });
  arquivo->addAction("Exportar modelo 3D das paredes (OBJ)…", this, [this] { escolherExportarObj(); });
  arquivo->addAction("Vista 3D das paredes…", this, [this] { abrirVista3D(); });
  arquivo->addAction("&Exportar PDF, SVG ou PNG…", QKeySequence::Print, this, [this] { exportar(); });
  arquivo->addSeparator();
  arquivo->addAction("Sai&r", QKeySequence::Quit, this, [this] { close(); });

  auto* editar = menuBar()->addMenu("&Editar");
  editar->addAction("&Desfazer", QKeySequence::Undo, this, [this] { executar("U"); });
  editar->addAction("&Refazer", QKeySequence::Redo, this, [this] { executar("REDO"); });

  auto* exibir = menuBar()->addMenu("E&xibir");
  exibir->addAction(camadas_->toggleViewAction());
  exibir->addAction(propriedades_->toggleViewAction());
  exibir->addAction("Enquadrar &tudo", QKeySequence(Qt::Key_Home), this, [this] { planta_->enquadrar(); });
  exibir->addAction("A&derência (F3)", QKeySequence(Qt::Key_F3), this, [this] { executar("OSNAP"); });
  exibir->addAction("&Ortogonal (F8)", QKeySequence(Qt::Key_F8), this, [this] { executar("ORTHO"); });

  auto* ajuda = menuBar()->addMenu("Aj&uda");
  ajuda->addAction("&Aprender (lições)", QKeySequence(Qt::Key_F1), this, [this] { executar("APRENDER"); });
  ajuda->addAction("&Comandos", this, [this] { executar("?"); });
  ajuda->addAction("&Sobre o ALVS CAD", this, [this] {
    QMessageBox::about(this, "Sobre o ALVS CAD",
                       "ALVS CAD 0.1 — fase 1 (fundação e edição)\n\nNúcleo C++20 próprio, interface Qt 6.\n"
                       "Desenho 2D, DXF R12 a 2018, linha de comando com distância e azimute ou rumo.");
  });
}

void Janela::executarRoteiro(const QStringList& itens) {
  emRoteiro_ = true;
  for (const auto& t : itens) executar(t);
  emRoteiro_ = false;
  planta_->enquadrar();
}

void Janela::salvarMemorial() {
  QString c = memorialEm_;
  if (c.isEmpty()) {
    if (emRoteiro_) return;
    const QString pasta = arquivo_.isEmpty() ? QString() : QFileInfo(arquivo_).path() + "/";
    QString nome = QString::fromStdString(sessao_.memorialNome).trimmed();
    for (QChar& ch : nome)
      if (QString("\\/:*?\"<>|").contains(ch)) ch = '_';
    c = QFileDialog::getSaveFileName(this, "Salvar memorial descritivo", pasta + "Memorial " + nome + ".txt", "Texto (*.txt)");
    if (c.isEmpty()) return;
  }
  if (QFileInfo(c).suffix().toLower() != "txt") c += ".txt";
  const QString csv = QFileInfo(c).path() + "/" + QFileInfo(c).completeBaseName() + " - vértices.csv";
  auto gravar = [&](const QString& caminho, const std::string& conteudo, bool bom) {
    QFile f(caminho);
    if (!f.open(QIODevice::WriteOnly)) return false;
    if (bom) f.write("\xEF\xBB\xBF");
    f.write(conteudo.data(), qint64(conteudo.size()));
    return f.error() == QFileDevice::NoError;
  };
  // O quadro já vem com BOM; o memorial ganha um para o Bloco de Notas antigo reconhecer os acentos.
  if (!gravar(c, sessao_.memorialTexto, true) || !gravar(csv, sessao_.memorialQuadro, false)) {
    escrever("Não foi possível gravar o memorial em " + c);
    return;
  }
  escrever("Memorial salvo em " + c + " e quadro de vértices em " + csv + ".");
}

void Janela::escrever(const QString& linha) { historico_->appendPlainText(linha); }

void Janela::pedirComando(const QString& c) {
  // Botão ou paleta: cancela o comando em curso e digita o pedido.
  if (sessao_.emComando()) {
    linha_->clear();
    sessao_.cancelar();
    depoisDoComando();
  }
  executar(c);
  linha_->setFocus();
}

void Janela::executar(const QString& texto) {
  if (!texto.trimmed().isEmpty() || sessao_.emComando()) escrever(aviso_->text() + " " + texto);
  sessao_.texto(texto.toStdString());
  depoisDoComando();
}

void Janela::depoisDoComando() {
  for (const auto& m : sessao_.consumirMensagens()) escrever(QString::fromStdString(m));
  for (auto p : sessao_.consumirPedidos()) {
    switch (p) {
      case cmd::Pedido::ZoomExtensao: planta_->enquadrar(); break;
      case cmd::Pedido::ZoomMais: planta_->aproximar(2); break;
      case cmd::Pedido::ZoomMenos: planta_->aproximar(0.5); break;
      case cmd::Pedido::Abrir: abrir(); break;
      case cmd::Pedido::Salvar: salvar(); break;
      case cmd::Pedido::SalvarComo: salvarComo(); break;
      case cmd::Pedido::Exportar: exportar(); break;
      case cmd::Pedido::InserirImagem: escolherImagem(); break;
      case cmd::Pedido::Importar: escolherGis(); break;
      case cmd::Pedido::ExportarGis: escolherExportarGis(); break;
      case cmd::Pedido::SalvarMemorial: salvarMemorial(); break;
      case cmd::Pedido::Vista3D: abrirVista3D(); break;
      case cmd::Pedido::ExportarObj: escolherExportarObj(); break;
      case cmd::Pedido::Aprender:
        if (sessao_.licaoPedida > 0) aprender_->abrirLicao(sessao_.licaoPedida - 1);
        aprender_->show();
        aprender_->raise();
        break;
    }
  }
  aprender_->verificar();
  aviso_->setText(QString::fromStdString(sessao_.aviso()));
  atualizarEstado();
  atualizarTitulo();
  planta_->update();
}

void Janela::atualizarEstado() {
  if (vista3d_ && vista3d_->isVisible()) vista3d_->definirMalha(alvs::doc::modeloDasParedes(doc_, 2.80));
  const size_t nsel = sessao_.selecao().size();
  modos_->setText(QString("CAMADA %1   %2%3 objetos   ADERÊNCIA %4   ORTO %5")
                      .arg(QString::fromStdString(sessao_.camadaAtual))
                      .arg(nsel ? QString("%1 selecionados · ").arg(nsel) : QString())
                      .arg(doc_.tamanho())
                      .arg(sessao_.aderencia ? "lig" : "desl")
                      .arg(sessao_.orto ? "lig" : "desl"));
  camadas_->atualizar();
  propriedades_->atualizar();
  botaoAderencia_->setChecked(sessao_.aderencia);
  botaoOrto_->setChecked(sessao_.orto);
}

void Janela::atualizarTitulo() {
  const QString nome = arquivo_.isEmpty() ? "Sem título" : QFileInfo(arquivo_).fileName();
  setWindowTitle(QString("%1%2 — ALVS CAD").arg(nome, doc_.revisao() != revisaoSalva_ ? " *" : ""));
}

void Janela::keyPressEvent(QKeyEvent* ev) {
  if (ev->key() == Qt::Key_Escape) {
    linha_->clear();
    sessao_.cancelar();
    depoisDoComando();
    return;
  }
  QMainWindow::keyPressEvent(ev);
}

bool Janela::confirmarDescarte() {
  if (doc_.revisao() == revisaoSalva_) return true;
  const auto r = QMessageBox::question(this, "ALVS CAD", "O desenho tem alterações não salvas. Salvar antes?",
                                       QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
  if (r == QMessageBox::Save) return salvar();
  return r == QMessageBox::Discard;
}

void Janela::closeEvent(QCloseEvent* ev) {
  if (confirmarDescarte()) ev->accept();
  else ev->ignore();
}

void Janela::novo() {
  if (!confirmarDescarte()) return;
  sessao_.cancelar();
  sessao_.consumirMensagens();
  doc_.limpar();
  sessao_.limparSelecao();
  arquivo_.clear();
  revisaoSalva_ = doc_.revisao();
  planta_->enquadrar();
  depoisDoComando();
}

void Janela::abrir() {
  if (!confirmarDescarte()) return;
  const QString c = QFileDialog::getOpenFileName(this, "Abrir desenho", QString(), "Desenhos (*.alvs *.dxf);;Projeto ALVS (*.alvs);;DXF (*.dxf);;Todos os arquivos (*)");
  if (!c.isEmpty()) abrirArquivo(c);
}

void Janela::abrirArquivo(const QString& caminho) {
  sessao_.cancelar();
  sessao_.limparSelecao();
  sessao_.consumirMensagens();
  const bool projeto = QFileInfo(caminho).suffix().toLower() == "alvs";
  QApplication::setOverrideCursor(Qt::WaitCursor);
  bool ok = false;
  QString erro, resumo;
  QStringList avisos;
  if (projeto) {
    projeto::Extras x;
    const auto r = projeto::lerArquivo(caminho.toStdString(), doc_, x);
    ok = r.ok;
    erro = QString::fromStdString(r.erro);
    if (ok) {
      sessao_.fuso = x.fuso;
      sessao_.hemisferio = x.hemisferio;
      resumo = QString("projeto, %1 objetos, %2 imagens de fundo").arg(r.objetos).arg(r.imagens);
      for (const auto& a : r.avisos) avisos << QString::fromStdString(a);
      for (const auto& im : doc_.imagens())
        if (CacheImagens::global().obter(im.caminho).niveis.empty())
          avisos << "Imagem de fundo não encontrada: " + QString::fromStdString(im.caminho);
    }
  } else {
    const auto r = dxf::lerArquivo(caminho.toStdString(), doc_);
    ok = r.ok;
    erro = QString::fromStdString(r.erro);
    if (ok) {
      resumo = QString("%1, %2 objetos").arg(QString::fromStdString(r.versao)).arg(r.lidas);
      if (r.imagens) resumo += QString(", %1 imagens de fundo").arg(r.imagens);
      if (r.insercoes) resumo += QString(", %1 blocos explodidos").arg(r.insercoes);
      dxfR12_ = r.versao == "AC1009";
      for (const auto& im : doc_.imagens())
        if (CacheImagens::global().obter(im.caminho).niveis.empty())
          avisos << "Imagem de fundo não encontrada: " + QString::fromStdString(im.caminho);
      for (const auto& [tipo, n] : r.ignorados) avisos << QString("Ainda não lido nesta versão: %1 × %2").arg(QString::fromStdString(tipo)).arg(n);
    }
  }
  QApplication::restoreOverrideCursor();
  if (!ok) {
    QMessageBox::warning(this, "ALVS CAD", erro);
    escrever("Não foi possível abrir: " + erro);
    doc_.limpar();
  } else {
    arquivo_ = caminho;
    escrever(QString("Aberto %1 (%2).").arg(QFileInfo(caminho).fileName(), resumo));
    for (const auto& a : avisos) escrever("  " + a);
  }
  revisaoSalva_ = doc_.revisao();
  planta_->enquadrar();
  depoisDoComando();
}

bool Janela::salvar() {
  if (arquivo_.isEmpty()) return salvarComo();
  return gravarEm(arquivo_);
}

bool Janela::gravarEm(const QString& c) {
  std::string erro;
  const bool projeto = QFileInfo(c).suffix().toLower() == "alvs";
  bool ok;
  if (projeto) {
    ok = projeto::gravarArquivo(c.toStdString(), doc_, {sessao_.fuso, sessao_.hemisferio}, &erro);
  } else {
    ok = dxf::gravarArquivo(c.toStdString(), doc_, &erro, dxfR12_ ? dxf::Versao::R12 : dxf::Versao::R2000);
  }
  if (!ok) {
    QMessageBox::warning(this, "ALVS CAD", QString::fromStdString(erro));
    return false;
  }
  arquivo_ = c;
  revisaoSalva_ = doc_.revisao();
  escrever("Salvo em " + c);
  if (!projeto) {
    bool atributos = false;
    for (const auto& e : doc_.entidades())
      if (!e.atributos.empty()) { atributos = true; break; }
    if (atributos || (dxfR12_ && !doc_.imagens().empty()))
      escrever(dxfR12_ ? "Aviso: o DXF R12 não guarda imagens de fundo, atributos nem o fuso. Para guardar tudo, salve também como projeto (.alvs)."
                       : "Aviso: o DXF não guarda atributos nem o fuso. Para guardar tudo, salve também como projeto (.alvs).");
  }
  atualizarTitulo();
  return true;
}

bool Janela::salvarComo() {
  const QString f2000 = "DXF 2000, com imagens de fundo (*.dxf)", f12 = "DXF R12, para programas antigos (*.dxf)";
  QString filtro = QFileInfo(arquivo_).suffix().toLower() == "dxf" ? (dxfR12_ ? f12 : f2000) : "Projeto ALVS (*.alvs)";
  QString c = QFileDialog::getSaveFileName(this, "Salvar desenho", arquivo_, "Projeto ALVS (*.alvs);;" + f2000 + ";;" + f12, &filtro);
  if (c.isEmpty()) return false;
  dxfR12_ = filtro == f12;
  const QString ext = filtro.startsWith("DXF") ? "dxf" : "alvs";
  const QString atual = QFileInfo(c).suffix().toLower();
  if (atual != "dxf" && atual != "alvs") c += "." + ext;
  return gravarEm(c);
}

void Janela::exportar() {
  DialogoExportar dlg(doc_.extensao(), planta_->janelaVisivel(), this);
  if (dlg.exec() != QDialog::Accepted) return;
  const auto f = dlg.formato();
  const QString ext = f == saida::Formato::Svg ? "svg" : (f == saida::Formato::Png ? "png" : "pdf");
  const QString filtro = f == saida::Formato::Svg ? "SVG (*.svg)" : (f == saida::Formato::Png ? "Imagem PNG (*.png)" : "PDF (*.pdf)");
  QString sugestao = arquivo_.isEmpty() ? QString("desenho.%1").arg(ext) : QFileInfo(arquivo_).path() + "/" + QFileInfo(arquivo_).completeBaseName() + "." + ext;
  QString c = QFileDialog::getSaveFileName(this, "Exportar folha", sugestao, filtro);
  if (c.isEmpty()) return;
  if (!c.endsWith("." + ext, Qt::CaseInsensitive)) c += "." + ext;
  QString erro;
  QApplication::setOverrideCursor(Qt::WaitCursor);
  const bool ok = saida::exportar(c, doc_, dlg.enquadramento(), f, &erro, dlg.dpi());
  QApplication::restoreOverrideCursor();
  if (!ok) {
    QMessageBox::warning(this, "ALVS CAD", erro);
    return;
  }
  const auto e = dlg.enquadramento();
  escrever(QString("Exportado %1 (folha %2, escala 1:%3).")
               .arg(c, QString::fromStdString(e.folha.nome), QString::fromStdString(cmd::nf(e.escalaN(), e.escalaN() < 10 ? 2 : 0))));
}

bool Janela::exportarDireto(const QString& caminho) {
  const auto ext = doc_.extensao();
  const auto e = folha::enquadrar(ext, folha::formatoA("A3", folha::melhorRetrato(ext)));
  QString erro;
  const bool ok = saida::exportar(caminho, doc_, e, saida::formatoDe(caminho), &erro);
  if (!ok) escrever("Falha ao exportar: " + erro);
  return ok;
}

void Janela::escolherImagem() {
  const QString c = QFileDialog::getOpenFileName(this, "Inserir imagem de fundo", QFileInfo(arquivo_).path(),
                                                 "Imagens (*.tif *.tiff *.png *.jpg *.jpeg);;Todos os arquivos (*)");
  if (c.isEmpty()) return;
  if (inserirImagem(c)) planta_->enquadrar();
  depoisDoComando();
}

bool Janela::inserirImagem(const QString& caminho) {
  const std::string cam = caminho.toStdString();
  QApplication::setOverrideCursor(Qt::WaitCursor);
  const auto& pir = CacheImagens::global().obter(cam);
  QApplication::restoreOverrideCursor();
  if (pir.niveis.empty()) {
    escrever("Não foi possível ler a imagem: " + pir.erro);
    CacheImagens::global().esquecer(cam);
    return false;
  }
  doc::ImagemFundo im;
  im.caminho = cam;
  im.largura = pir.niveis[0].width();
  im.altura = pir.niveis[0].height();
  QString origem;
  const QString ext = QFileInfo(caminho).suffix().toLower();
  if (ext == "tif" || ext == "tiff") {
    const auto cab = raster::lerCabecalhoTiffArquivo(cam);
    if (cab.ok && cab.geo && cab.largura == im.largura && cab.altura == im.altura) {
      im.geo = *cab.geo;
      origem = "tags GeoTIFF";
    } else if (!cab.ok) {
      escrever("Aviso: " + QString::fromStdString(cab.erro));
    }
  }
  if (origem.isEmpty()) {
    if (auto g = raster::procurarArquivoDeMundo(cam)) {
      im.geo = *g;
      origem = "arquivo de mundo";
    }
  }
  if (origem.isEmpty()) im.geo = raster::semGeorreferencia(im.altura);
  doc_.adicionarImagem(im);

  QString msg = QString("Imagem %1: %2 × %3 pixels").arg(QFileInfo(caminho).fileName()).arg(im.largura).arg(im.altura);
  if (origem.isEmpty()) {
    msg += ", sem georreferência (1 pixel = 1 unidade, canto inferior esquerdo em 0,0).";
  } else {
    msg += QString(", georreferenciada por %1, pixel de %2").arg(origem, QString::fromStdString(cmd::nf(im.geo.tamanhoPixel(), 3)));
    if (im.geo.epsg) msg += QString(", EPSG %1").arg(*im.geo.epsg);
    msg += ".";
  }
  escrever(msg);
  if (im.geo.epsg && raster::epsgGeografico(*im.geo.epsg))
    escrever("Atenção: a imagem está em latitude e longitude (graus); o desenho em UTM não vai coincidir com ela.");
  escrever("A imagem de fundo ainda não é gravada no DXF; reinsira ao abrir o desenho.");
  return true;
}

void Janela::escolherGis() {
  const QString c = QFileDialog::getOpenFileName(this, "Importar GIS", QFileInfo(arquivo_).path(),
                                                 "Dados GIS e pontos (*.shp *.geojson *.json *.kml *.kmz *.gpkg *.csv *.txt *.xml);;"
                                                 "Pontos de topografia (*.csv *.txt);;LandXML (*.xml);;Todos os arquivos (*)");
  if (c.isEmpty()) return;
  if (importarGis(c)) planta_->enquadrar();
  depoisDoComando();
}

bool Janela::importarGis(const QString& caminho) {
  const QString ext = QFileInfo(caminho).suffix().toLower();
  if (ext == "csv" || ext == "txt") return importarPontos(caminho);
  if (ext == "xml") return importarLandXml(caminho);
  gis::Opcoes o;
  if (sessao_.fuso) {
    // O desenho já tem fuso: os dados em graus entram no mesmo fuso, para coincidirem.
    o.fuso = sessao_.fuso;
    o.hemisferio = sessao_.hemisferio;
  }
  QApplication::setOverrideCursor(Qt::WaitCursor);
  const auto r = gis::importarArquivo(caminho.toStdString(), doc_, o);
  QApplication::restoreOverrideCursor();
  if (!r.ok) {
    escrever("Não foi possível importar: " + QString::fromStdString(r.erro));
    return false;
  }
  QString msg = QString("%1 %2: %3 feições, %4 objetos na camada %5")
                    .arg(QString::fromStdString(r.formato), QFileInfo(caminho).fileName())
                    .arg(r.feicoes)
                    .arg(r.criadas)
                    .arg(QString::fromStdString(r.camada));
  if (r.ignoradas) msg += QString(" (%1 vazias ou de tipo não suportado)").arg(r.ignoradas);
  escrever(msg + ".");
  if (!r.sistema.empty()) escrever("Sistema de origem: " + QString::fromStdString(r.sistema));
  if (r.geograficas && r.fuso) {
    const bool sul = r.hemisferio == geodesia::Hemisferio::Sul;
    escrever(QString("Convertido de latitude/longitude para UTM SIRGAS 2000, fuso %1%2.").arg(*r.fuso).arg(sul ? "S" : "N"));
    sessao_.fuso = r.fuso;
    sessao_.hemisferio = r.hemisferio;
  }
  if (!r.geograficas && r.fuso && !sessao_.fuso) {
    // Dados já em UTM com o fuso declarado (EPSG): o desenho passa a usar esse fuso.
    sessao_.fuso = r.fuso;
    sessao_.hemisferio = r.hemisferio;
    escrever(QString("Fuso UTM do desenho: %1%2.").arg(*r.fuso).arg(r.hemisferio == geodesia::Hemisferio::Sul ? "S" : "N"));
  }
  for (const auto& a : r.avisos) escrever("Aviso: " + QString::fromStdString(a));
  escrever("Use LI (listar) para ver os atributos dos objetos selecionados.");
  return true;
}

bool Janela::importarPontos(const QString& caminho) {
  QFile f(caminho);
  if (!f.open(QIODevice::ReadOnly)) {
    escrever("Não foi possível abrir: " + caminho);
    return false;
  }
  QByteArray bytes = f.readAll();
  std::string conteudo(bytes.constData(), size_t(bytes.size()));
  if (conteudo.rfind("\xEF\xBB\xBF", 0) == 0) conteudo.erase(0, 3);
  if (!texto::utf8Valido(conteudo)) conteudo = texto::cp1252ParaUtf8(conteudo);  // planilhas antigas do Windows
  const auto r = levantamento::lerPontos(conteudo);
  if (r.pontos.empty()) {
    escrever("Nenhum ponto com Este, Norte e cota em " + QFileInfo(caminho).fileName() + ".");
    for (const auto& a : r.avisos) escrever("  " + QString::fromStdString(a));
    return false;
  }
  levantamento::inserirPontos(doc_, r.pontos);
  escrever(QString("Pontos de %1: %2 pontos na camada PONTOS (colunas %3, separador %4).")
               .arg(QFileInfo(caminho).fileName())
               .arg(r.pontos.size())
               .arg(levantamento::nomeFormato(r.formato), QString::fromStdString(r.separador)));
  for (const auto& a : r.avisos) escrever("Aviso: " + QString::fromStdString(a));
  if (!sessao_.fuso) escrever("Defina o fuso UTM dos pontos com FUSO (ex.: FUSO 23S) para latitude e longitude ficarem certas.");
  escrever("Use LI (listar) para ver o nome e a descrição de cada ponto.");
  return true;
}

bool Janela::importarLandXml(const QString& caminho) {
  QFile f(caminho);
  if (!f.open(QIODevice::ReadOnly)) {
    escrever("Não foi possível abrir: " + caminho);
    return false;
  }
  const QByteArray bytes = f.readAll();
  const auto r = superficie::lerLandXml(std::string_view(bytes.constData(), size_t(bytes.size())));
  if (!r.erro.empty()) {
    escrever(QString::fromStdString(r.erro));
    return false;
  }
  levantamento::inserirPontos(doc_, r.pontos);
  escrever(QString("LandXML %1: %2 pontos na camada PONTOS (%3 CgPoints, %4 vértices de %5 superfície(s)).")
               .arg(QFileInfo(caminho).fileName())
               .arg(r.pontos.size())
               .arg(r.cgPoints)
               .arg(r.verticesSuperficie)
               .arg(r.superficies.size()));
  for (const auto& a : r.avisos) escrever("Aviso: " + QString::fromStdString(a));
  if (r.epsg) escrever(QString("Sistema de coordenadas do arquivo: EPSG %1.").arg(*r.epsg));
  if (!sessao_.fuso) escrever("Defina o fuso UTM dos pontos com FUSO (ex.: FUSO 23S) para latitude e longitude ficarem certas.");
  escrever("Use CURVAS, TIN ou VOLUME com os pontos selecionados para refazer a superfície.");
  return true;
}

bool Janela::exportarLandXml(const QString& caminho) {
  const auto pontos = levantamento::pontosDoDesenho(doc_, sessao_.selecao());
  if (pontos.empty()) {
    escrever("Não há pontos com cota para o LandXML (importe com IMPORTAR um .csv de pontos).");
    return false;
  }
  std::vector<geo::Vec2> p;
  std::vector<double> z;
  for (const auto& q : pontos) { p.push_back({q.e, q.n}); z.push_back(q.z); }
  const auto tin = superficie::triangular(p, z, sessao_.tinArestaMaxima);
  superficie::DadosLandXml d;
  d.nomeSuperficie = QFileInfo(caminho).completeBaseName().toStdString();
  if (sessao_.fuso) d.epsg = geodesia::epsgSirgas(*sessao_.fuso, sessao_.hemisferio);
  const QDateTime agora = QDateTime::currentDateTime();
  d.data = agora.toString("yyyy-MM-dd").toStdString();
  d.hora = agora.toString("HH:mm:ss").toStdString();
  QSaveFile f(caminho);
  const std::string xml = superficie::gravarLandXml(pontos, tin, d);
  if (!f.open(QIODevice::WriteOnly) || f.write(xml.data(), qint64(xml.size())) != qint64(xml.size()) || !f.commit()) {
    escrever("Não foi possível gravar " + caminho);
    return false;
  }
  escrever(QString("LandXML gravado em %1: %2 pontos e a superfície com %3 triângulos.").arg(caminho).arg(pontos.size()).arg(tin.t.size()));
  return true;
}

void Janela::escolherExportarGis() {
  QString filtro;
  const QString sugestao = arquivo_.isEmpty() ? "desenho.shp" : QFileInfo(arquivo_).path() + "/" + QFileInfo(arquivo_).completeBaseName() + ".shp";
  QString c = QFileDialog::getSaveFileName(this, "Exportar GIS", sugestao, "Shapefile (*.shp);;GeoPackage (*.gpkg);;GeoJSON (*.geojson);;KML (*.kml);;LandXML: pontos e superfície (*.xml);;Pontos PNEZD (*.csv)", &filtro);
  if (c.isEmpty()) return;
  const QString ext = filtro.startsWith("GeoJSON")      ? "geojson"
                      : filtro.startsWith("KML")        ? "kml"
                      : filtro.startsWith("GeoPackage") ? "gpkg"
                      : filtro.startsWith("LandXML")    ? "xml"
                      : filtro.startsWith("Pontos")     ? "csv"
                                                        : "shp";
  if (QFileInfo(c).suffix().isEmpty()) c += "." + ext;
  exportarGis(c);
  depoisDoComando();
}

QWidget* Janela::vista3d() const { return vista3d_; }

void Janela::abrirVista3D() {
  if (!vista3d_) vista3d_ = new Vista3D(this);
  vista3d_->definirMalha(alvs::doc::modeloDasParedes(doc_, 2.80));
  vista3d_->show();
  vista3d_->raise();
}

void Janela::escolherExportarObj() {
  const QString c = QFileDialog::getSaveFileName(this, "Exportar modelo 3D", "paredes.obj", "Wavefront OBJ (*.obj)");
  if (!c.isEmpty()) exportarObj(c);
}

bool Janela::exportarObj(const QString& caminho) {
  // Paredes da camada PAREDES levantadas com pé-direito de 2,80 m; o OBJ abre no SketchUp, Blender e afins.
  const auto m = doc::modeloDasParedes(doc_, 2.80);
  if (m.f.empty()) {
    escrever("Não há paredes para exportar (crie com PAREDE).");
    return false;
  }
  QSaveFile f(caminho);
  const std::string obj = doc::gravarObj(m);
  if (!f.open(QIODevice::WriteOnly) || f.write(obj.data(), qint64(obj.size())) != qint64(obj.size()) || !f.commit()) {
    escrever("Não foi possível gravar " + caminho);
    return false;
  }
  escrever(QString("Modelo 3D gravado em %1 (%2 triângulos, volume %3 m³).").arg(caminho).arg(m.f.size()).arg(m.volume(), 0, 'f', 2));
  return true;
}

bool Janela::exportarPontosCsv(const QString& caminho) {
  // PNEZD com vírgula separadora e ponto decimal (o que o Civil 3D, coletoras e GPS de RTK leem).
  const auto pontos = levantamento::pontosDoDesenho(doc_, sessao_.selecao());
  if (pontos.empty()) {
    escrever("Não há pontos para exportar (crie com PONTO, VERTICES ou importe um .csv de pontos).");
    return false;
  }
  QSaveFile f(caminho);
  const std::string csv = levantamento::pontosParaCsv(pontos);
  if (!f.open(QIODevice::WriteOnly) || f.write(csv.data(), qint64(csv.size())) != qint64(csv.size()) || !f.commit()) {
    escrever("Não foi possível gravar " + caminho);
    return false;
  }
  escrever(QString("%1 pontos gravados em %2 (PNEZD: ponto, norte, este, cota, descrição).").arg(pontos.size()).arg(caminho));
  return true;
}

bool Janela::exportarGis(const QString& caminho) {
  const QString sufixo = QFileInfo(caminho).suffix().toLower();
  if (sufixo == "xml") return exportarLandXml(caminho);
  if (sufixo == "csv" || sufixo == "txt") return exportarPontosCsv(caminho);
  gis::OpcoesExportacao o;
  o.fuso = sessao_.fuso;
  o.hemisferio = sessao_.hemisferio;
  o.ids = sessao_.selecao();
  const auto r = gis::exportarArquivo(caminho.toStdString(), doc_, o);
  if (!r.ok) {
    escrever("Não foi possível exportar: " + QString::fromStdString(r.erro));
    return false;
  }
  escrever(QString("Exportados %1 objetos%2 em %3 arquivo(s):").arg(r.gravados).arg(o.ids.empty() ? "" : " selecionados").arg(r.arquivos.size()));
  for (const auto& a : r.arquivos) escrever("  " + QString::fromStdString(a));
  if (r.ignorados) escrever(QString("  %1 objetos sem geometria exportável ficaram de fora.").arg(r.ignorados));
  for (const auto& a : r.avisos) escrever("Aviso: " + QString::fromStdString(a));
  return true;
}
