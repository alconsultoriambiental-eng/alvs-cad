#include "vista3d.hpp"

#include <QImage>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <vector>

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
    g.drawText(rect(), Qt::AlignCenter, "Nada em 3D para mostrar.\nCrie com PAREDE, LAJE ou TELHADO (aba Edificação).");
    return;
  }
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const auto& t : tris)
    for (const auto& p : t.p) x0 = std::min(x0, p.x), y0 = std::min(y0, p.y), x1 = std::max(x1, p.x), y1 = std::max(y1, p.y);
  const double esc = zoom_ * 0.9 * std::min(width() / std::max(x1 - x0, 1e-9), height() / std::max(y1 - y0, 1e-9));
  const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
  auto tela = [&](const alvs::geo::Vec2& p) { return QPointF(width() / 2.0 + (p.x - cx) * esc, height() / 2.0 - (p.y - cy) * esc); };
  // Z-buffer por pixel: cada triângulo só pinta onde fica na frente, o que a ordem do pintor não garante
  // (telhado sobre parede, por exemplo).
  const int lw = width(), lh = height();
  QImage img(lw, lh, QImage::Format_ARGB32_Premultiplied);
  img.fill(Qt::transparent);
  std::vector<double> prof(size_t(lw) * size_t(lh), 1e300);
  const QColor cores[3] = {QColor(236, 228, 212), QColor(205, 205, 200), QColor(196, 110, 80)};  // parede, laje, telha
  for (const auto& t : tris) {
    QPointF q[3];
    for (int i = 0; i < 3; ++i) q[i] = tela(t.p[i]);
    const double area = (q[1].x() - q[0].x()) * (q[2].y() - q[0].y()) - (q[2].x() - q[0].x()) * (q[1].y() - q[0].y());
    if (std::abs(area) < 1e-9) continue;
    const QColor& b = cores[std::clamp(t.grupo, 0, 2)];
    const QRgb cor = qRgb(int(b.red() * t.luz), int(b.green() * t.luz), int(b.blue() * t.luz));
    const int x0 = std::max(0, int(std::floor(std::min({q[0].x(), q[1].x(), q[2].x()}))));
    const int x1 = std::min(lw - 1, int(std::ceil(std::max({q[0].x(), q[1].x(), q[2].x()}))));
    const int y0 = std::max(0, int(std::floor(std::min({q[0].y(), q[1].y(), q[2].y()}))));
    const int y1 = std::min(lh - 1, int(std::ceil(std::max({q[0].y(), q[1].y(), q[2].y()}))));
    for (int y = y0; y <= y1; ++y) {
      QRgb* linha = reinterpret_cast<QRgb*>(img.scanLine(y));
      for (int x = x0; x <= x1; ++x) {
        const double px = x + 0.5, py = y + 0.5;
        // Coordenadas baricêntricas; a pequena folga fecha as frestas entre triângulos vizinhos.
        const double w0 = ((q[1].x() - px) * (q[2].y() - py) - (q[2].x() - px) * (q[1].y() - py)) / area;
        const double w1 = ((q[2].x() - px) * (q[0].y() - py) - (q[0].x() - px) * (q[2].y() - py)) / area;
        const double w2 = 1 - w0 - w1;
        if (w0 < -1e-4 || w1 < -1e-4 || w2 < -1e-4) continue;
        const double z = w0 * t.z[0] + w1 * t.z[1] + w2 * t.z[2];
        double& d = prof[size_t(y) * size_t(lw) + size_t(x)];
        if (z < d) {
          d = z;
          linha[x] = cor;
        }
      }
    }
  }
  g.drawImage(0, 0, img);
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
