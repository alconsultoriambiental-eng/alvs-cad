#pragma once
// Paleta de Camadas: lista das camadas com cor, ligar e desligar, travar e camada atual.
// Cada mudança vira um comando LA digitado, para valer o mesmo que a linha de comando.

#include <QDockWidget>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/documento.hpp"

class QTableWidget;

class PaletaCamadas : public QDockWidget {
  Q_OBJECT
 public:
  PaletaCamadas(const alvs::doc::Documento& doc, const alvs::cmd::Sessao& sessao, QWidget* pai = nullptr);
  /// Relê as camadas do documento (chamado depois de cada comando).
  void atualizar();

 signals:
  void comandoPedido(const QString& comando);

 private:
  QString nomeDaLinha(int linha) const;
  const alvs::doc::Documento& doc_;
  const alvs::cmd::Sessao& sessao_;
  QTableWidget* tabela_ = nullptr;
  bool preenchendo_ = false;
};
