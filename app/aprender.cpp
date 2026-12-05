#include "aprender.hpp"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>

#include "alvs/aprender/licoes.hpp"

using namespace alvs;

namespace {
/// Texto da lição em HTML simples: parágrafos separados por linha em branco; linhas com • viram itens.
QString paraHtml(const std::string& s) {
  QString html;
  for (const QString& par : QString::fromStdString(s).split("\n\n")) {
    QStringList linhas = par.split('\n');
    QString p;
    for (const QString& l : linhas) p += (p.isEmpty() ? "" : "<br>") + l.toHtmlEscaped();
    html += "<p style='margin: 0 0 10px 0'>" + p + "</p>";
  }
  return html;
}
}  // namespace

PainelAprender::PainelAprender(const doc::Documento& d, const cmd::Sessao& s, QWidget* pai)
    : QDockWidget("Aprender", pai), doc_(d), sessao_(s) {
  setObjectName("painelAprender");
  auto* corpo = new QWidget;
  auto* v = new QVBoxLayout(corpo);
  lista_ = new QComboBox;
  int i = 1;
  for (const auto& l : aprender::licoes())
    lista_->addItem(QString("%1. %2 — %3").arg(i++).arg(QString::fromStdString(l.titulo), QString::fromStdString(l.assunto)));
  progresso_ = new QLabel;
  texto_ = new QTextBrowser;
  texto_->setOpenLinks(false);
  texto_->setMinimumWidth(320);
  situacao_ = new QLabel;
  situacao_->setWordWrap(true);
  anterior_ = new QPushButton("◀ Anterior");
  proximo_ = new QPushButton("Próximo ▶");
  auto* botoes = new QHBoxLayout;
  botoes->addWidget(anterior_);
  botoes->addStretch();
  botoes->addWidget(proximo_);
  v->addWidget(lista_);
  v->addWidget(progresso_);
  v->addWidget(texto_, 1);
  v->addWidget(situacao_);
  v->addLayout(botoes);
  setWidget(corpo);

  connect(lista_, &QComboBox::currentIndexChanged, this, [this](int k) { if (k >= 0 && k != licao_) abrirLicao(k); });
  connect(anterior_, &QPushButton::clicked, this, [this] { irPara(passo_ - 1); });
  connect(proximo_, &QPushButton::clicked, this, [this] {
    const auto& passos = aprender::licoes()[size_t(licao_)].passos;
    if (passo_ + 1 < int(passos.size())) irPara(passo_ + 1);
    else if (licao_ + 1 < int(aprender::licoes().size())) abrirLicao(licao_ + 1);
  });

  abrirLicao(QSettings().value("aprender/licao", 0).toInt());
}

void PainelAprender::abrirLicao(int indice) {
  const int n = int(aprender::licoes().size());
  licao_ = indice < 0 || indice >= n ? 0 : indice;
  QSettings().setValue("aprender/licao", licao_);
  lista_->blockSignals(true);
  lista_->setCurrentIndex(licao_);
  lista_->blockSignals(false);
  irPara(0);
}

void PainelAprender::irPara(int passo) {
  const auto& passos = aprender::licoes()[size_t(licao_)].passos;
  passo_ = std::clamp(passo, 0, int(passos.size()) - 1);
  feito_ = false;
  mostrar();
  verificar();
}

void PainelAprender::mostrar() {
  const auto& l = aprender::licoes()[size_t(licao_)];
  const auto& p = l.passos[size_t(passo_)];
  progresso_->setText(QString("<b>%1</b> · passo %2 de %3").arg(QString::fromStdString(l.titulo)).arg(passo_ + 1).arg(l.passos.size()));
  texto_->setHtml(paraHtml(p.texto));
  if (!p.tarefa()) situacao_->setText("Leia e siga com Próximo.");
  else if (feito_) situacao_->setText("<span style='color:#2e9e44'><b>✓ Feito!</b></span> Seguindo para o próximo passo…");
  else situacao_->setText("<i>Faça no desenho: o passo avança sozinho quando a tarefa estiver feita.</i>");
  anterior_->setEnabled(passo_ > 0);
  const bool ultimo = passo_ + 1 >= int(l.passos.size());
  const bool ultimaLicao = licao_ + 1 >= int(aprender::licoes().size());
  proximo_->setText(ultimo ? (ultimaLicao ? "Fim" : "Próxima lição ▶") : (p.tarefa() && !feito_ ? "Pular ▶" : "Próximo ▶"));
  proximo_->setEnabled(!(ultimo && ultimaLicao));
}

void PainelAprender::verificar() {
  const auto& passos = aprender::licoes()[size_t(licao_)].passos;
  const auto& p = passos[size_t(passo_)];
  if (!p.tarefa() || feito_ || !p.feito(doc_, sessao_)) return;
  feito_ = true;
  mostrar();
  const int licao = licao_, passo = passo_;
  QTimer::singleShot(900, this, [this, licao, passo] {
    if (licao_ == licao && passo_ == passo && passo_ + 1 < int(aprender::licoes()[size_t(licao_)].passos.size())) irPara(passo_ + 1);
  });
}
