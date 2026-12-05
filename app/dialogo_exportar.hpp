#pragma once
// Diálogo de exportação: formato, folha, orientação, escala e região.

#include <QDialog>
#include <optional>

#include "alvs/arquivos/folha.hpp"
#include "exportar.hpp"

class QComboBox;
class QCheckBox;
class QDoubleSpinBox;
class QSpinBox;
class QLabel;

class DialogoExportar : public QDialog {
  Q_OBJECT
 public:
  /// `tudo` = extensão do desenho; `vista` = o que está na tela agora.
  DialogoExportar(const alvs::geo::Caixa& tudo, const alvs::geo::Caixa& vista, QWidget* pai = nullptr);

  saida::Formato formato() const;
  alvs::folha::Enquadramento enquadramento() const;
  int dpi() const;

 private:
  void atualizarResumo();

  alvs::geo::Caixa tudo_, vista_;
  QComboBox* formato_ = nullptr;
  QComboBox* folha_ = nullptr;
  QComboBox* orientacao_ = nullptr;
  QComboBox* regiao_ = nullptr;
  QCheckBox* ajustar_ = nullptr;
  QDoubleSpinBox* escala_ = nullptr;
  QSpinBox* dpi_ = nullptr;
  QLabel* resumo_ = nullptr;
};
