#include "vista3d.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

Vista3D::Vista3D(QWidget* pai) : QWidget(pai, Qt::Window) {
  setWindowTitle("Vista 3D");
  resize(720, 520);
  setMinimumSize(240, 180);
}

void Vista3D::definirMalha(alvs::doc::Malha m) {
  malha_ = std::move(m);
  update();
}

void Vista3D::paintEvent(QPaintEvent*) {
  QPainter g(this);
  g.setRenderHint(QPainter::Antialiasing);
  // Fundo em degradê, como céu sobre o chão.
  QLinearGradient fundo(0, 0, 0, height());
  fundo.setColorAt(0, QColor(214, 226, 240));
  fundo.setColorAt(1, QColor(246, 246, 242));
  g.fillRect(rect(), fundo);
  const auto tris = alvs::doc::vistaOrbital(malha_, azimute_, elevacao_);
  g.setPen(QColor(60, 60, 60));
  if (tris.empty()) {
    g.drawText(rect(), Qt::AlignCenter, "Sem paredes para mostrar.\nCrie com PAREDE (aba Edificação).");
    return;
  }
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const auto& t : tris)
    for (const auto& p : t.p) x0 = std::min(x0, p.x), y0 = std::min(y0, p.y), x1 = std::max(x1, p.x), y1 = std::max(y1, p.y);
  const double esc = zoom_ * 0.9 * std::min(width() / std::max(x1 - x0, 1e-9), height() / std::max(y1 - y0, 1e-9));
  const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
  auto tela = [&](const alvs::geo::Vec2& p) { return QPointF(width() / 2.0 + (p.x - cx) * esc, height() / 2.0 - (p.y - cy) * esc); };
  const QColor base(236, 228, 212);  // cor de parede rebocada
  for (const auto& t : tris) {
    QPainterPath c;
    c.moveTo(tela(t.p[0]));
    c.lineTo(tela(t.p[1]));
    c.lineTo(tela(t.p[2]));
    c.closeSubpath();
    const QColor cor(int(base.red() * t.luz), int(base.green() * t.luz), int(base.blue() * t.luz));
    g.setPen(QPen(cor, 0.8));  // contorno da mesma cor fecha as frestas entre triângulos
    g.setBrush(cor);
    g.drawPath(c);
  }
  g.setPen(QColor(70, 70, 70));
  g.drawText(QRect(8, 4, width() - 16, 20), Qt::AlignLeft,
             QString("Arraste para girar · roda para aproximar · duplo clique volta ao início   (azimute %1°, elevação %2°)")
                 .arg(std::lround(azimute_)).arg(std::lround(elevacao_)));
}

void Vista3D::mousePressEvent(QMouseEvent* e) { ultimo_ = e->position().toPoint(); }

void Vista3D::mouseMoveEvent(QMouseEvent* e) {
  if (!(e->buttons() & (Qt::LeftButton | Qt::MiddleButton))) return;
  const QPoint d = e->position().toPoint() - ultimo_;
  ultimo_ = e->position().toPoint();
  azimute_ = std::fmod(azimute_ - d.x() * 0.5 + 360, 360);
  elevacao_ = std::clamp(elevacao_ + d.y() * 0.5, -89.0, 89.0);
  update();
}

void Vista3D::wheelEvent(QWheelEvent* e) {
  zoom_ = std::clamp(zoom_ * std::pow(1.0015, e->angleDelta().y()), 0.1, 50.0);
  update();
}

void Vista3D::mouseDoubleClickEvent(QMouseEvent*) {
  azimute_ = 225;
  elevacao_ = 30;
  zoom_ = 1;
  update();
}
