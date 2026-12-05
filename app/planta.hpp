#pragma once
// Planta: desenha o documento, faz zoom e deslocamento, aderência a pontos notáveis e o elástico dos comandos.
// Esta primeira versão desenha com QPainter (CPU). O renderizador em GPU (QRhi: Vulkan, Metal, Direct3D 12)
// entra no lugar dela na próxima etapa da fase 1, com a mesma interface.

#include <QWidget>
#include <optional>

#include "alvs/comandos/sessao.hpp"
#include "alvs/documento/documento.hpp"

class Planta : public QWidget {
  Q_OBJECT
 public:
  Planta(alvs::doc::Documento& d, alvs::cmd::Sessao& s, QWidget* pai = nullptr);

  void enquadrar();
  void aproximar(double fator);
  /// Região do desenho visível agora.
  alvs::geo::Caixa janelaVisivel() const;
  /// Ponto do desenho sob o cursor, já com aderência e modo ortogonal.
  std::optional<alvs::geo::Vec2> cursor() const { return cursor_; }

 signals:
  void cursorMudou(double x, double y, bool aderido);
  void pontoMarcado(double x, double y);
  /// Tecla digitada com a planta em foco: vai para a linha de comando.
  void teclaDigitada(QString texto);

 protected:
  void paintEvent(QPaintEvent*) override;
  void mousePressEvent(QMouseEvent*) override;
  void mouseMoveEvent(QMouseEvent*) override;
  void mouseReleaseEvent(QMouseEvent*) override;
  void wheelEvent(QWheelEvent*) override;
  void keyPressEvent(QKeyEvent*) override;
  void resizeEvent(QResizeEvent*) override;

 private:
  QPointF paraTela(alvs::geo::Vec2 p) const;
  alvs::geo::Vec2 paraDesenho(QPointF t) const;
  std::optional<alvs::doc::Aderencia> aderir(QPointF tela) const;
  void atualizarCursor(QPointF tela);

  alvs::doc::Documento& doc_;
  alvs::cmd::Sessao& sessao_;
  alvs::geo::Vec2 centro_{0, 0};
  double escala_ = 1;  ///< pixels por unidade do desenho
  bool arrastando_ = false;
  QPointF ultimoMouse_;
  std::optional<alvs::geo::Vec2> cursor_;
  bool aderido_ = false;
  alvs::doc::TipoAderencia tipoAderido_ = alvs::doc::TipoAderencia::Extremo;
  bool primeiraVez_ = true;
};
