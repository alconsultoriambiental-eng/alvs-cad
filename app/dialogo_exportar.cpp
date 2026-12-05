#include "dialogo_exportar.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <cmath>

#include "alvs/comandos/sessao.hpp"

using namespace alvs;

DialogoExportar::DialogoExportar(const geo::Caixa& tudo, const geo::Caixa& vista, QWidget* pai)
    : QDialog(pai), tudo_(tudo), vista_(vista) {
  setWindowTitle("Exportar folha");
  formato_ = new QComboBox(this);
  formato_->addItems({"PDF (vetorial, para imprimir)", "SVG (vetorial, para editar)", "PNG (imagem)"});
  folha_ = new QComboBox(this);
  folha_->addItems({"A4", "A3", "A2", "A1", "A0"});
  folha_->setCurrentText("A3");
  orientacao_ = new QComboBox(this);
  orientacao_->addItems({"Automática", "Paisagem", "Retrato"});
  regiao_ = new QComboBox(this);
  regiao_->addItems({"Desenho inteiro", "O que está na tela"});
  ajustar_ = new QCheckBox("Ajustar à folha", this);
  ajustar_->setChecked(true);
  escala_ = new QDoubleSpinBox(this);
  escala_->setPrefix("1:");
  escala_->setDecimals(0);
  escala_->setRange(1, 10000000);
  escala_->setValue(500);
  escala_->setEnabled(false);
  dpi_ = new QSpinBox(this);
  dpi_->setRange(72, 1200);
  dpi_->setValue(200);
  dpi_->setSuffix(" dpi");
  resumo_ = new QLabel(this);
  resumo_->setWordWrap(true);

  auto* linhaEscala = new QWidget(this);
  auto* le = new QHBoxLayout(linhaEscala);
  le->setContentsMargins(0, 0, 0, 0);
  le->addWidget(ajustar_);
  le->addWidget(escala_, 1);

  auto* form = new QFormLayout;
  form->addRow("Formato:", formato_);
  form->addRow("Folha (NBR 10068):", folha_);
  form->addRow("Orientação:", orientacao_);
  form->addRow("Região:", regiao_);
  form->addRow("Escala (desenho em metros):", linhaEscala);
  form->addRow("Resolução do PNG:", dpi_);
  form->addRow(resumo_);

  auto* botoes = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  botoes->button(QDialogButtonBox::Ok)->setText("Exportar…");
  connect(botoes, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(botoes, &QDialogButtonBox::rejected, this, &QDialog::reject);

  auto* v = new QVBoxLayout(this);
  v->addLayout(form);
  v->addWidget(botoes);

  connect(ajustar_, &QCheckBox::toggled, this, [this](bool a) {
    escala_->setEnabled(!a);
    atualizarResumo();
  });
  for (auto* c : {formato_, folha_, orientacao_, regiao_})
    connect(c, &QComboBox::currentIndexChanged, this, [this] { atualizarResumo(); });
  connect(escala_, &QDoubleSpinBox::valueChanged, this, [this] { atualizarResumo(); });
  atualizarResumo();
}

saida::Formato DialogoExportar::formato() const {
  return formato_->currentIndex() == 1 ? saida::Formato::Svg : (formato_->currentIndex() == 2 ? saida::Formato::Png : saida::Formato::Pdf);
}

int DialogoExportar::dpi() const { return dpi_->value(); }

folha::Enquadramento DialogoExportar::enquadramento() const {
  const geo::Caixa& r = regiao_->currentIndex() == 1 ? vista_ : tudo_;
  const bool retrato = orientacao_->currentIndex() == 0 ? folha::melhorRetrato(r) : orientacao_->currentIndex() == 2;
  const auto f = folha::formatoA(folha_->currentText().toStdString(), retrato);
  return folha::enquadrar(r, f, ajustar_->isChecked() ? std::nullopt : std::optional<double>(escala_->value()));
}

void DialogoExportar::atualizarResumo() {
  dpi_->setEnabled(formato() == saida::Formato::Png);
  const auto e = enquadramento();
  QString t = QString("Folha %1 de %2 × %3 mm, escala 1:%4.")
                  .arg(QString::fromStdString(e.folha.nome))
                  .arg(e.folha.largura)
                  .arg(e.folha.altura)
                  .arg(QString::fromStdString(cmd::nf(e.escalaN(), e.escalaN() < 10 ? 2 : 0)));
  const geo::Caixa& r = regiao_->currentIndex() == 1 ? vista_ : tudo_;
  if (!r.vazia() && (r.largura() * e.mmPorUnidade > e.folha.largura - 2 * e.margem + 1e-6 ||
                     r.altura() * e.mmPorUnidade > e.folha.altura - 2 * e.margem + 1e-6))
    t += " Nesta escala o desenho não cabe inteiro na folha.";
  resumo_->setText(t);
}
