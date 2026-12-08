#include "paleta_camadas.hpp"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "alvs/documento/cores.hpp"

using namespace alvs;

namespace {
enum Coluna { Atual = 0, Nome, Cor, Visivel, Travada, Objetos, NColunas };
}

PaletaCamadas::PaletaCamadas(const doc::Documento& doc, const cmd::Sessao& sessao, QWidget* pai)
    : QDockWidget("Camadas", pai), doc_(doc), sessao_(sessao) {
  setObjectName("paletaCamadas");
  auto* corpo = new QWidget(this);
  auto* lv = new QVBoxLayout(corpo);
  lv->setContentsMargins(4, 4, 4, 4);

  auto* botoes = new QHBoxLayout;
  auto* nova = new QPushButton("Nova");
  auto* atual = new QPushButton("Tornar atual");
  auto* para = new QPushButton("Mover selecionados");
  nova->setToolTip("Cria uma camada (LA N nome)");
  atual->setToolTip("A camada marcada passa a receber os objetos novos (LA A nome)");
  para->setToolTip("Leva os objetos selecionados para a camada marcada (LA PARA nome)");
  botoes->addWidget(nova);
  botoes->addWidget(atual);
  botoes->addWidget(para);
  botoes->addStretch(1);
  lv->addLayout(botoes);

  tabela_ = new QTableWidget(0, NColunas, corpo);
  tabela_->setHorizontalHeaderLabels({"", "Nome", "Cor", "Lig.", "Trava", "Objetos"});
  tabela_->verticalHeader()->hide();
  tabela_->setSelectionBehavior(QAbstractItemView::SelectRows);
  tabela_->setSelectionMode(QAbstractItemView::SingleSelection);
  tabela_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  tabela_->horizontalHeader()->setSectionResizeMode(Nome, QHeaderView::Stretch);
  for (int c : {Atual, Cor, Visivel, Travada, Objetos}) tabela_->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
  lv->addWidget(tabela_, 1);
  setWidget(corpo);

  connect(nova, &QPushButton::clicked, this, [this] {
    bool ok = false;
    const QString n = QInputDialog::getText(this, "Nova camada", "Nome da camada:", QLineEdit::Normal, QString(), &ok).trimmed();
    if (ok && !n.isEmpty()) emit comandoPedido("LA N " + n);
  });
  connect(atual, &QPushButton::clicked, this, [this] {
    const QString n = nomeDaLinha(tabela_->currentRow());
    if (!n.isEmpty()) emit comandoPedido("LA A " + n);
  });
  connect(para, &QPushButton::clicked, this, [this] {
    const QString n = nomeDaLinha(tabela_->currentRow());
    if (!n.isEmpty()) emit comandoPedido("LA PARA " + n);
  });
  // Duplo clique no nome torna atual; na cor, pergunta o número da cor.
  connect(tabela_, &QTableWidget::cellDoubleClicked, this, [this](int linha, int coluna) {
    const QString n = nomeDaLinha(linha);
    if (n.isEmpty()) return;
    if (coluna == Cor) {
      const auto* c = doc_.camada(n.toStdString());
      bool ok = false;
      const int cor = QInputDialog::getInt(this, "Cor da camada", "Cor (1 a 255):", c ? c->cor : 7, 1, 255, 1, &ok);
      if (ok) emit comandoPedido(QString("LA COR %1 %2").arg(n).arg(cor));
    } else if (coluna == Atual || coluna == Nome || coluna == Objetos) {
      emit comandoPedido("LA A " + n);
    }
  });
  connect(tabela_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* it) {
    if (preenchendo_) return;
    const QString n = nomeDaLinha(it->row());
    if (n.isEmpty()) return;
    const bool marcado = it->checkState() == Qt::Checked;
    if (it->column() == Visivel) emit comandoPedido((marcado ? "LA LIG " : "LA DESL ") + n);
    if (it->column() == Travada) emit comandoPedido((marcado ? "LA TRAVA " : "LA DESTRAVA ") + n);
  });
}

QString PaletaCamadas::nomeDaLinha(int linha) const {
  if (linha < 0 || linha >= tabela_->rowCount()) return {};
  const auto* it = tabela_->item(linha, Nome);
  return it ? it->text() : QString();
}

void PaletaCamadas::atualizar() {
  if (!isVisible()) return;
  preenchendo_ = true;
  const QString marcada = nomeDaLinha(tabela_->currentRow());
  std::map<std::string, size_t> contagem;
  for (const auto& e : doc_.entidades()) ++contagem[e.camada];
  tabela_->setRowCount(int(doc_.camadas().size()));
  int linha = 0;
  for (const auto& [nome, c] : doc_.camadas()) {
    auto celula = [&](int coluna, const QString& texto) {
      auto* it = new QTableWidgetItem(texto);
      it->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
      tabela_->setItem(linha, coluna, it);
      return it;
    };
    celula(Atual, nome == sessao_.camadaAtual ? QString::fromUtf8("\xE2\x9C\x93") : QString());
    celula(Nome, QString::fromStdString(nome));
    const auto rgb = doc::corAci(c.cor);
    auto* cor = celula(Cor, QString::number(c.cor));
    cor->setIcon([&] {
      QPixmap px(12, 12);
      px.fill(QColor(rgb.r, rgb.g, rgb.b));
      return QIcon(px);
    }());
    auto* vis = celula(Visivel, QString());
    vis->setFlags(vis->flags() | Qt::ItemIsUserCheckable);
    vis->setCheckState(c.visivel ? Qt::Checked : Qt::Unchecked);
    auto* trv = celula(Travada, QString());
    trv->setFlags(trv->flags() | Qt::ItemIsUserCheckable);
    trv->setCheckState(c.travada ? Qt::Checked : Qt::Unchecked);
    celula(Objetos, QString::number(contagem[nome]))->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    if (QString::fromStdString(nome) == marcada) tabela_->setCurrentCell(linha, Nome);
    ++linha;
  }
  preenchendo_ = false;
}
