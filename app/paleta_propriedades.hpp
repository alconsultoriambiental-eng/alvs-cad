#pragma once
// Paleta de Propriedades: tipo, camada, cor e medidas dos objetos selecionados (ou a camada e a cor
// atuais, sem seleção). Trocar camada ou cor vira um comando digitado (LA PARA, LA A, COR).

#include <QDockWidget>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/documento.hpp"

class QComboBox;
class QFormLayout;
class QLabel;

class PaletaPropriedades : public QDockWidget {
  Q_OBJECT
 public:
  PaletaPropriedades(const alvs::doc::Documento& doc, const alvs::cmd::Sessao& sessao, QWidget* pai = nullptr);
  void atualizar();

 signals:
  void comandoPedido(const QString& comando);

 private:
  const alvs::doc::Documento& doc_;
  const alvs::cmd::Sessao& sessao_;
  QLabel* titulo_ = nullptr;
  QComboBox* camada_ = nullptr;
  QComboBox* cor_ = nullptr;
  QFormLayout* medidas_ = nullptr;
  bool preenchendo_ = false;
};
