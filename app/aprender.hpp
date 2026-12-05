#pragma once
// Painel do modo de aprendizado: mostra a lição, um passo por vez, e avança sozinho quando a tarefa
// do passo aparece feita no desenho.

#include <QDockWidget>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/documento.hpp"

class QComboBox;
class QLabel;
class QPushButton;
class QTextBrowser;

class PainelAprender : public QDockWidget {
  Q_OBJECT
 public:
  PainelAprender(const alvs::doc::Documento& d, const alvs::cmd::Sessao& s, QWidget* pai = nullptr);
  /// Abre a lição (0 = a primeira) no primeiro passo.
  void abrirLicao(int indice);
  /// Chamado depois de cada comando: confere a tarefa do passo atual.
  void verificar();

 private:
  void mostrar();
  void irPara(int passo);

  const alvs::doc::Documento& doc_;
  const alvs::cmd::Sessao& sessao_;
  QComboBox* lista_ = nullptr;
  QLabel* progresso_ = nullptr;
  QTextBrowser* texto_ = nullptr;
  QLabel* situacao_ = nullptr;
  QPushButton* anterior_ = nullptr;
  QPushButton* proximo_ = nullptr;
  int licao_ = 0, passo_ = 0;
  bool feito_ = false;
};
