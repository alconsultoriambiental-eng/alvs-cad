#pragma once

// Vista 3D das paredes: janela à parte, desenhada só com o QPainter (sem OpenGL), girando com o mouse.

#include <QWidget>

#include "alvs/documento/modelo3d.hpp"

class Vista3D : public QWidget {
 public:
  explicit Vista3D(QWidget* pai = nullptr);
  /// Troca o modelo mostrado (por exemplo depois de editar as paredes).
  void definirMalha(alvs::doc::Malha m);

 protected:
  void paintEvent(QPaintEvent*) override;
  void mousePressEvent(QMouseEvent* e) override;
  void mouseMoveEvent(QMouseEvent* e) override;
  void wheelEvent(QWheelEvent* e) override;
  void mouseDoubleClickEvent(QMouseEvent*) override;

 private:
  alvs::doc::Malha malha_;
  double azimute_ = 225;  // de sudoeste, como a vista isométrica comum
  double elevacao_ = 30;
  double zoom_ = 1;
  QPoint ultimo_;
};
