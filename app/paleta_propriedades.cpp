#include "paleta_propriedades.hpp"

#include <cmath>
#include <set>

#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "alvs/documento/cores.hpp"
#include "alvs/documento/hachura.hpp"
#include "alvs/documento/operacoes.hpp"

using namespace alvs;

namespace {
const QString VARIAS = "(várias)";

QIcon amostra(int cor) {
  QPixmap px(12, 12);
  const auto rgb = doc::corAci(cor);
  px.fill(QColor(rgb.r, rgb.g, rgb.b));
  return QIcon(px);
}
QString n3(double v) { return QString::fromStdString(cmd::nf(v, 3)); }
}  // namespace

PaletaPropriedades::PaletaPropriedades(const doc::Documento& doc, const cmd::Sessao& sessao, QWidget* pai)
    : QDockWidget("Propriedades", pai), doc_(doc), sessao_(sessao) {
  setObjectName("paletaPropriedades");
  auto* corpo = new QWidget(this);
  auto* lv = new QVBoxLayout(corpo);
  lv->setContentsMargins(6, 6, 6, 6);
  titulo_ = new QLabel(corpo);
  titulo_->setStyleSheet("font-weight: 600;");
  lv->addWidget(titulo_);
  auto* geral = new QFormLayout;
  camada_ = new QComboBox(corpo);
  cor_ = new QComboBox(corpo);
  cor_->addItem("Da camada", doc::COR_DA_CAMADA);
  for (int i = 1; i <= 255; ++i) cor_->addItem(amostra(i), QString::number(i), i);
  geral->addRow("Camada", camada_);
  geral->addRow("Cor", cor_);
  lv->addLayout(geral);
  medidas_ = new QFormLayout;
  lv->addLayout(medidas_);
  lv->addStretch(1);
  setWidget(corpo);

  connect(camada_, &QComboBox::currentTextChanged, this, [this](const QString& nome) {
    if (preenchendo_ || nome.isEmpty() || nome == VARIAS) return;
    emit comandoPedido((sessao_.selecao().empty() ? "LA A " : "LA PARA ") + nome);
  });
  connect(cor_, &QComboBox::currentIndexChanged, this, [this](int i) {
    if (preenchendo_ || i < 0) return;
    const int cor = cor_->itemData(i).toInt();
    if (cor <= 0) return;
    emit comandoPedido(cor == doc::COR_DA_CAMADA ? QString("COR DACAMADA") : QString("COR %1").arg(cor));
  });
}

void PaletaPropriedades::atualizar() {
  if (!isVisible()) return;
  preenchendo_ = true;
  while (medidas_->rowCount() > 0) medidas_->removeRow(0);

  std::vector<const doc::Entidade*> sel;
  for (doc::Id id : sessao_.selecao())
    if (const auto* e = doc_.procurar(id)) sel.push_back(e);

  std::set<std::string> camadas, tipos;
  std::set<int> cores;
  for (const auto* e : sel) {
    camadas.insert(e->camada);
    tipos.insert(doc::nomeTipo(e->g));
    cores.insert(e->cor);
  }
  camada_->clear();
  for (const auto& [nome, c] : doc_.camadas()) camada_->addItem(amostra(c.cor), QString::fromStdString(nome));
  cor_->removeItem(cor_->findText(VARIAS));

  if (sel.empty()) {
    titulo_->setText("Nada selecionado: camada e cor dos objetos novos");
    camada_->setCurrentText(QString::fromStdString(sessao_.camadaAtual));
    cor_->setCurrentIndex(cor_->findData(sessao_.corAtual));
  } else {
    titulo_->setText(sel.size() == 1 ? QString::fromUtf8(doc::nomeTipo(sel[0]->g))
                                     : QString("%1 objetos (%2 tipos)").arg(sel.size()).arg(tipos.size()));
    if (camadas.size() == 1) camada_->setCurrentText(QString::fromStdString(*camadas.begin()));
    else { camada_->addItem(VARIAS); camada_->setCurrentText(VARIAS); }
    if (cores.size() == 1) cor_->setCurrentIndex(cor_->findData(*cores.begin()));
    else { cor_->addItem(VARIAS, 0); cor_->setCurrentIndex(cor_->count() - 1); }

    double comp = 0, area = 0;
    for (const auto* e : sel) {
      comp += doc::comprimento(e->g);
      if (doc::contornoFechado(e->g)) area += std::abs(doc::areaDe(e->g));
    }
    if (comp > 0) medidas_->addRow(sel.size() == 1 ? "Comprimento" : "Comprimento total", new QLabel(n3(comp)));
    if (area > 0) medidas_->addRow(sel.size() == 1 ? "Área" : "Área total", new QLabel(n3(area)));
    if (sel.size() == 1) {
      const auto& g = sel[0]->g;
      if (const auto* l = std::get_if<doc::Linha>(&g)) {
        medidas_->addRow("Início", new QLabel(n3(l->a.x) + "  " + n3(l->a.y)));
        medidas_->addRow("Fim", new QLabel(n3(l->b.x) + "  " + n3(l->b.y)));
      } else if (const auto* c = std::get_if<doc::Circulo>(&g)) {
        medidas_->addRow("Centro", new QLabel(n3(c->c.x) + "  " + n3(c->c.y)));
        medidas_->addRow("Raio", new QLabel(n3(c->r)));
      } else if (const auto* a = std::get_if<doc::Arco>(&g)) {
        medidas_->addRow("Raio", new QLabel(n3(a->r)));
      } else if (const auto* p = std::get_if<doc::Polilinha>(&g)) {
        medidas_->addRow("Vértices", new QLabel(QString::number(p->v.size())));
        medidas_->addRow("Fechada", new QLabel(p->fechada ? "sim" : "não"));
      } else if (const auto* p = std::get_if<doc::Ponto>(&g)) {
        medidas_->addRow("X Y", new QLabel(n3(p->p.x) + "  " + n3(p->p.y)));
        medidas_->addRow("Z", new QLabel(n3(p->z)));
      }
      for (const auto& [k, v] : sel[0]->atributos) {
        auto* val = new QLabel(QString::fromStdString(v));
        val->setTextInteractionFlags(Qt::TextSelectableByMouse);
        val->setWordWrap(true);
        medidas_->addRow(QString::fromStdString(k), val);
      }
    }
  }
  preenchendo_ = false;
}
