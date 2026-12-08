#pragma once
// Faixa de abas no alto da janela (estilo dos CADs de mercado, com ícones próprios do ALVS CAD).
// Cada botão só digita um comando que já existe na linha de comando.

#include <QIcon>
#include <QTabWidget>
#include <string>

class Faixa : public QTabWidget {
  Q_OBJECT
 public:
  explicit Faixa(QWidget* pai = nullptr);

 signals:
  /// O botão clicado pede este comando (como se fosse digitado).
  void comandoPedido(const QString& comando);
};

/// Ícone próprio do ALVS CAD para um comando (id da tabela de comandos), desenhado na hora.
QIcon iconeDoComando(const std::string& id);
