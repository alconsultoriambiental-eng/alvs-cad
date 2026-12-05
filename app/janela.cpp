#include "janela.hpp"

#include <QApplication>
#include <QCloseEvent>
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
#include <QShortcut>
#include <QSplitter>
#include <QStatusBar>
#include <QVBoxLayout>

#include "alvs/arquivos/dxf.hpp"
#include "dialogo_exportar.hpp"
#include "exportar.hpp"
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
  setCentralWidget(div);

  coords_ = new QLabel(this);
  coords_->setFont(mono);
  modos_ = new QLabel(this);
  statusBar()->addWidget(coords_, 1);
  statusBar()->addPermanentWidget(modos_);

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
  arquivo->addAction("&Abrir DXF…", QKeySequence::Open, this, [this] { abrir(); });
  arquivo->addAction("&Salvar como DXF…", QKeySequence::Save, this, [this] { salvarComo(); });
  arquivo->addAction("&Exportar PDF, SVG ou PNG…", QKeySequence::Print, this, [this] { exportar(); });
  arquivo->addSeparator();
  arquivo->addAction("Sai&r", QKeySequence::Quit, this, [this] { close(); });

  auto* editar = menuBar()->addMenu("&Editar");
  editar->addAction("&Desfazer", QKeySequence::Undo, this, [this] { executar("U"); });
  editar->addAction("&Refazer", QKeySequence::Redo, this, [this] { executar("REDO"); });

  auto* exibir = menuBar()->addMenu("E&xibir");
  exibir->addAction("Enquadrar &tudo", QKeySequence(Qt::Key_Home), this, [this] { planta_->enquadrar(); });
  exibir->addAction("A&derência (F3)", QKeySequence(Qt::Key_F3), this, [this] { executar("OSNAP"); });
  exibir->addAction("&Ortogonal (F8)", QKeySequence(Qt::Key_F8), this, [this] { executar("ORTHO"); });

  auto* ajuda = menuBar()->addMenu("Aj&uda");
  ajuda->addAction("&Comandos", this, [this] { executar("?"); });
  ajuda->addAction("&Sobre o ALVS CAD", this, [this] {
    QMessageBox::about(this, "Sobre o ALVS CAD",
                       "ALVS CAD 0.1 — fase 1 (fundação e edição)\n\nNúcleo C++20 próprio, interface Qt 6.\n"
                       "Desenho 2D, DXF R12 a 2018, linha de comando com distância e azimute ou rumo.");
  });
}

void Janela::executarRoteiro(const QStringList& itens) {
  for (const auto& t : itens) executar(t);
  planta_->enquadrar();
}

void Janela::escrever(const QString& linha) { historico_->appendPlainText(linha); }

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
      case cmd::Pedido::Salvar: salvarComo(); break;
      case cmd::Pedido::Exportar: exportar(); break;
    }
  }
  aviso_->setText(QString::fromStdString(sessao_.aviso()));
  atualizarEstado();
  atualizarTitulo();
  planta_->update();
}

void Janela::atualizarEstado() {
  const size_t nsel = sessao_.selecao().size();
  modos_->setText(QString("%1%2 objetos   ADERÊNCIA %3   ORTO %4")
                      .arg(nsel ? QString("%1 selecionados · ").arg(nsel) : QString())
                      .arg(doc_.tamanho())
                      .arg(sessao_.aderencia ? "lig" : "desl")
                      .arg(sessao_.orto ? "lig" : "desl"));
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
  if (r == QMessageBox::Save) return salvarComo();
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
  const QString c = QFileDialog::getOpenFileName(this, "Abrir desenho", QString(), "Desenhos DXF (*.dxf);;Todos os arquivos (*)");
  if (!c.isEmpty()) abrirArquivo(c);
}

void Janela::abrirArquivo(const QString& caminho) {
  sessao_.cancelar();
  sessao_.limparSelecao();
  sessao_.consumirMensagens();
  QApplication::setOverrideCursor(Qt::WaitCursor);
  const auto r = dxf::lerArquivo(caminho.toStdString(), doc_);
  QApplication::restoreOverrideCursor();
  if (!r.ok) {
    QMessageBox::warning(this, "ALVS CAD", QString::fromStdString(r.erro));
    escrever("Não foi possível abrir: " + QString::fromStdString(r.erro));
    doc_.limpar();
  } else {
    arquivo_ = caminho;
    escrever(QString("Aberto %1 (%2): %3 objetos.").arg(QFileInfo(caminho).fileName(), QString::fromStdString(r.versao)).arg(r.lidas));
    for (const auto& [tipo, n] : r.ignorados)
      escrever(QString("  Ainda não lido nesta versão: %1 × %2").arg(QString::fromStdString(tipo)).arg(n));
  }
  revisaoSalva_ = doc_.revisao();
  planta_->enquadrar();
  depoisDoComando();
}

bool Janela::salvarComo() {
  QString c = QFileDialog::getSaveFileName(this, "Salvar desenho", arquivo_, "DXF R12 (*.dxf)");
  if (c.isEmpty()) return false;
  if (!c.endsWith(".dxf", Qt::CaseInsensitive)) c += ".dxf";
  std::string erro;
  if (!dxf::gravarArquivo(c.toStdString(), doc_, &erro)) {
    QMessageBox::warning(this, "ALVS CAD", QString::fromStdString(erro));
    return false;
  }
  arquivo_ = c;
  revisaoSalva_ = doc_.revisao();
  escrever("Salvo em " + c);
  atualizarTitulo();
  return true;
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
