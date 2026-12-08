#include "faixa.hpp"

#include <cmath>
#include <numbers>

#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include "alvs/comandos/entrada.hpp"
#include "alvs/comandos/faixa.hpp"

namespace {

// Desenha o ícone num quadro de 32 × 32. Traços simples, na cor do texto da interface.
void desenhar(QPainter& p, const std::string& id, const QColor& tinta, const QColor& destaque) {
  QPen caneta(tinta, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
  QPen marca(destaque, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
  p.setPen(caneta);
  p.setBrush(Qt::NoBrush);
  auto vertice = [&](QPointF c) {
    p.save();
    p.setPen(QPen(destaque, 1.5));
    p.setBrush(destaque);
    p.drawRect(QRectF(c.x() - 2.5, c.y() - 2.5, 5, 5));
    p.restore();
  };
  auto seta = [&](QPointF a, QPointF b) {
    p.drawLine(a, b);
    const QLineF l(b, a);
    QLineF s1 = l, s2 = l;
    s1.setLength(6);
    s2.setLength(6);
    s1.setAngle(l.angle() + 30);
    s2.setAngle(l.angle() - 30);
    p.drawLine(s1);
    p.drawLine(s2);
  };
  if (id == "linha") {
    p.drawLine(QPointF(6, 26), QPointF(26, 6));
    vertice({6, 26});
    vertice({26, 6});
  } else if (id == "polilinha") {
    const QPointF pts[] = {{4, 24}, {12, 8}, {20, 22}, {28, 8}};
    p.drawPolyline(pts, 4);
    for (auto q : pts) vertice(q);
  } else if (id == "circulo") {
    p.drawEllipse(QPointF(16, 16), 11, 11);
    vertice({16, 16});
  } else if (id == "arco") {
    p.drawArc(QRectF(5, 7, 22, 22), 0, 180 * 16);
    vertice({5, 18});
    vertice({27, 18});
    vertice({16, 7});
  } else if (id == "retangulo") {
    p.drawRect(QRectF(5, 8, 22, 16));
    vertice({5, 24});
    vertice({27, 8});
  } else if (id == "poligono") {
    QPolygonF h;
    for (int i = 0; i < 6; ++i) h << QPointF(16 + 11 * std::cos(i * std::numbers::pi / 3), 16 + 11 * std::sin(i * std::numbers::pi / 3));
    p.drawPolygon(h);
  } else if (id == "elipse") {
    p.drawEllipse(QPointF(16, 16), 12, 7);
  } else if (id == "hachura") {
    p.drawRect(QRectF(5, 5, 22, 22));
    p.setClipRect(QRectF(5, 5, 22, 22));
    p.setPen(marca);
    for (int k = -20; k < 32; k += 6) p.drawLine(QPointF(k, 32), QPointF(k + 27, 5));
  } else if (id == "ponto") {
    p.drawLine(QPointF(10, 16), QPointF(22, 16));
    p.drawLine(QPointF(16, 10), QPointF(16, 22));
    p.drawEllipse(QPointF(16, 16), 3, 3);
  } else if (id == "mover") {
    seta({16, 16}, {16, 4});
    seta({16, 16}, {16, 28});
    seta({16, 16}, {4, 16});
    seta({16, 16}, {28, 16});
  } else if (id == "copiar") {
    p.drawRect(QRectF(4, 4, 15, 15));
    p.setPen(marca);
    p.drawRect(QRectF(13, 13, 15, 15));
  } else if (id == "girar") {
    p.drawArc(QRectF(6, 6, 20, 20), 30 * 16, 270 * 16);
    seta({24, 9}, {25, 3});
    vertice({16, 16});
  } else if (id == "escala") {
    p.drawRect(QRectF(4, 16, 10, 10));
    p.setPen(marca);
    p.drawRect(QRectF(4, 6, 20, 20));
    seta({12, 18}, {26, 4});
  } else if (id == "espelhar") {
    p.setPen(QPen(tinta, 1.4, Qt::DashLine));
    p.drawLine(QPointF(16, 3), QPointF(16, 29));
    p.setPen(caneta);
    p.drawPolygon(QPolygonF({QPointF(13, 8), QPointF(13, 24), QPointF(4, 24)}));
    p.setPen(marca);
    p.drawPolygon(QPolygonF({QPointF(19, 8), QPointF(19, 24), QPointF(28, 24)}));
  } else if (id == "deslocar") {
    p.drawArc(QRectF(4, 10, 24, 30), 20 * 16, 140 * 16);
    p.setPen(marca);
    p.drawArc(QRectF(10, 17, 12, 18), 20 * 16, 140 * 16);
  } else if (id == "aparar") {
    p.drawLine(QPointF(16, 4), QPointF(16, 28));
    p.drawLine(QPointF(4, 16), QPointF(16, 16));
    p.setPen(QPen(destaque, 1.6, Qt::DashLine));
    p.drawLine(QPointF(16, 16), QPointF(28, 16));
  } else if (id == "estender") {
    p.drawLine(QPointF(26, 4), QPointF(26, 28));
    p.drawLine(QPointF(4, 16), QPointF(14, 16));
    p.setPen(marca);
    seta({14, 16}, {25, 16});
  } else if (id == "concordar") {
    p.drawLine(QPointF(6, 28), QPointF(6, 16));
    p.drawLine(QPointF(16, 6), QPointF(28, 6));
    p.setPen(marca);
    p.drawArc(QRectF(6, 6, 20, 20), 90 * 16, 90 * 16);
  } else if (id == "chanfrar") {
    p.drawLine(QPointF(6, 28), QPointF(6, 14));
    p.drawLine(QPointF(14, 6), QPointF(28, 6));
    p.setPen(marca);
    p.drawLine(QPointF(6, 14), QPointF(14, 6));
  } else if (id == "matriz") {
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) p.drawRect(QRectF(4 + 9.5 * i, 4 + 9.5 * j, 6, 6));
  } else if (id == "estirar") {
    p.drawRect(QRectF(4, 10, 10, 12));
    p.setPen(marca);
    p.drawRect(QRectF(4, 10, 24, 12));
    seta({14, 16}, {27, 16});
  } else if (id == "explodir") {
    seta({16, 16}, {5, 5});
    seta({16, 16}, {27, 5});
    seta({16, 16}, {5, 27});
    seta({16, 16}, {27, 27});
  } else if (id == "unir") {
    p.drawLine(QPointF(4, 20), QPointF(14, 12));
    p.drawLine(QPointF(18, 12), QPointF(28, 20));
    p.setPen(marca);
    p.drawLine(QPointF(14, 12), QPointF(18, 12));
  } else if (id == "quebrar") {
    p.drawLine(QPointF(4, 16), QPointF(12, 16));
    p.drawLine(QPointF(20, 16), QPointF(28, 16));
    vertice({12, 16});
    vertice({20, 16});
  } else if (id == "apagar") {
    p.setPen(QPen(destaque, 3, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(8, 8), QPointF(24, 24));
    p.drawLine(QPointF(24, 8), QPointF(8, 24));
  } else if (id == "texto" || id == "editartexto") {
    QFont f = p.font();
    f.setPixelSize(22);
    f.setBold(true);
    p.setFont(f);
    p.drawText(QRectF(0, 0, 32, 32), Qt::AlignCenter, "A");
    if (id == "editartexto") {
      p.setPen(marca);
      p.drawLine(QPointF(22, 28), QPointF(30, 20));
    }
  } else if (id.rfind("cota", 0) == 0) {
    if (id == "cotaraio" || id == "cotadiametro") {
      p.drawEllipse(QPointF(16, 16), 11, 11);
      p.setPen(marca);
      if (id == "cotaraio") seta({16, 16}, {24, 8});
      else seta({8, 24}, {24, 8});
    } else if (id == "cotaangular") {
      p.drawLine(QPointF(4, 28), QPointF(28, 28));
      p.drawLine(QPointF(4, 28), QPointF(24, 6));
      p.setPen(marca);
      p.drawArc(QRectF(-12, 12, 32, 32), 0, 48 * 16);
    } else {
      const bool alinhada = id == "cotaalinhada";
      p.save();
      if (alinhada) {
        p.translate(16, 16);
        p.rotate(-30);
        p.translate(-16, -16);
      }
      p.drawLine(QPointF(5, 22), QPointF(5, 8));
      p.drawLine(QPointF(27, 22), QPointF(27, 8));
      p.setPen(marca);
      seta({16, 13}, {5, 13});
      seta({16, 13}, {27, 13});
      p.restore();
    }
  } else if (id == "chamada") {
    p.setPen(marca);
    seta({18, 12}, {5, 26});
    p.setPen(caneta);
    p.drawLine(QPointF(18, 12), QPointF(28, 12));
    p.drawLine(QPointF(20, 6), QPointF(28, 6));
  } else if (id == "nuvem") {
    for (int i = 0; i < 4; ++i) p.drawArc(QRectF(3 + 6.5 * i, 8, 8, 8), 0, 180 * 16);
    for (int i = 0; i < 4; ++i) p.drawArc(QRectF(3 + 6.5 * i, 16, 8, 8), 180 * 16, 180 * 16);
  } else if (id == "camada" || id == "camadaobj" || id == "isolar" || id == "desisolar" || id == "desligarcamada" ||
             id == "travarcamada" || id == "ligarcamadas") {
    for (int i = 0; i < 3; ++i) {
      p.setPen(i == 0 ? marca : caneta);
      const double y = 8 + 7 * i;
      p.drawPolygon(QPolygonF({QPointF(4, y), QPointF(16, y - 5), QPointF(28, y), QPointF(16, y + 5)}));
    }
    p.setPen(QPen(destaque, 2.4));
    if (id == "travarcamada") p.drawRect(QRectF(21, 21, 8, 7));
    if (id == "desligarcamada") p.drawLine(QPointF(4, 28), QPointF(28, 4));
    if (id == "isolar") p.drawEllipse(QPointF(16, 8), 4, 2);
  } else if (id == "copiarprop") {
    p.drawRect(QRectF(6, 4, 20, 10));
    p.setPen(marca);
    p.drawLine(QPointF(16, 14), QPointF(16, 28));
  } else if (id == "distancia") {
    p.drawRect(QRectF(3, 12, 26, 9));
    for (int x = 7; x < 29; x += 5) p.drawLine(QPointF(x, 12), QPointF(x, 16));
  } else if (id == "area") {
    p.setPen(marca);
    p.setBrush(QColor(destaque.red(), destaque.green(), destaque.blue(), 60));
    p.drawPolygon(QPolygonF({QPointF(4, 26), QPointF(8, 6), QPointF(26, 10), QPointF(28, 26)}));
  } else if (id == "coordenada") {
    p.drawLine(QPointF(6, 4), QPointF(6, 26));
    p.drawLine(QPointF(6, 26), QPointF(28, 26));
    vertice({20, 12});
  } else if (id == "listar") {
    for (int i = 0; i < 4; ++i) p.drawLine(QPointF(6, 7 + 6 * i), QPointF(26, 7 + 6 * i));
  } else if (id == "contar" || id == "semelhantes") {
    for (int i = 0; i < 3; ++i) p.drawEllipse(QPointF(8 + 8 * i, 16), 3.5, 3.5);
    p.setPen(marca);
    p.drawRect(QRectF(3, 9, 26, 14));
  } else if (id == "parede") {
    p.drawRect(QRectF(4, 10, 24, 12));
    p.setClipRect(QRectF(4, 10, 24, 12));
    p.setPen(marca);
    for (int k = -12; k < 32; k += 5) p.drawLine(QPointF(k, 22), QPointF(k + 12, 10));
  } else if (id == "porta") {
    p.drawLine(QPointF(4, 26), QPointF(8, 26));
    p.drawLine(QPointF(24, 26), QPointF(28, 26));
    p.setPen(marca);
    p.drawLine(QPointF(8, 26), QPointF(8, 10));
    p.drawArc(QRectF(-8, 10, 32, 32), 0, 90 * 16);
  } else if (id == "janela") {
    p.drawLine(QPointF(4, 16), QPointF(8, 16));
    p.drawLine(QPointF(24, 16), QPointF(28, 16));
    p.setPen(marca);
    p.drawRect(QRectF(8, 11, 16, 10));
    p.drawLine(QPointF(8, 16), QPointF(24, 16));
  } else if (id == "zoom") {
    p.drawRect(QRectF(4, 4, 24, 24));
    p.setPen(marca);
    seta({16, 16}, {6, 6});
    seta({16, 16}, {26, 26});
  } else {
    // Sem desenho próprio ainda: as primeiras letras do comando num quadro.
    p.drawRoundedRect(QRectF(3, 6, 26, 20), 4, 4);
    QFont f = p.font();
    f.setPixelSize(11);
    f.setBold(true);
    p.setFont(f);
    p.drawText(QRectF(3, 6, 26, 20), Qt::AlignCenter, QString::fromStdString(id.substr(0, 3)).toUpper());
  }
}

}  // namespace

QIcon iconeDoComando(const std::string& id) {
  QIcon icone;
  for (int lado : {32, 64}) {
    QPixmap px(lado, lado);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(lado / 32.0, lado / 32.0);
    desenhar(p, id, QColor(0x44, 0x4b, 0x55), QColor(0x1f, 0x77, 0xd0));
    p.end();
    icone.addPixmap(px);
  }
  return icone;
}

Faixa::Faixa(QWidget* pai) : QTabWidget(pai) {
  setDocumentMode(true);
  for (const auto& aba : alvs::cmd::faixaDeAbas()) {
    auto* faixa = new QWidget;
    auto* lf = new QHBoxLayout(faixa);
    lf->setContentsMargins(4, 2, 4, 2);
    lf->setSpacing(6);
    for (const auto& grupo : aba.grupos) {
      auto* caixa = new QWidget;
      auto* lv = new QVBoxLayout(caixa);
      lv->setContentsMargins(2, 0, 2, 0);
      lv->setSpacing(0);
      auto* botoes = new QWidget;
      auto* lb = new QHBoxLayout(botoes);
      lb->setContentsMargins(0, 0, 0, 0);
      lb->setSpacing(2);
      QGridLayout* pequenos = nullptr;
      int n = 0;
      for (const auto& b : grupo.botoes) {
        const auto cmd = alvs::cmd::resolverComando(b.comando);
        auto* bt = new QToolButton;
        bt->setAutoRaise(true);
        bt->setIcon(iconeDoComando(cmd ? cmd->id : std::string()));
        bt->setText(QString::fromStdString(b.rotulo));
        bt->setToolTip(QString::fromStdString(b.rotulo + " (" + b.comando + ")"));
        const QString comando = QString::fromStdString(b.comando);
        connect(bt, &QToolButton::clicked, this, [this, comando] { emit comandoPedido(comando); });
        if (b.grande) {
          bt->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
          {
            QString t = bt->text();  // rótulo de várias palavras em duas linhas
            const int i = t.indexOf(' ');
            if (i > 0) t[i] = '\n';
            bt->setText(t);
          }
          bt->setIconSize(QSize(32, 32));
          bt->setMinimumWidth(56);
          lb->addWidget(bt);
        } else {
          bt->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
          bt->setIconSize(QSize(16, 16));
          if (!pequenos) {
            pequenos = new QGridLayout;
            pequenos->setSpacing(0);
            lb->addLayout(pequenos);
          }
          pequenos->addWidget(bt, n % 3, n / 3, Qt::AlignLeft);
          ++n;
        }
      }
      lv->addWidget(botoes, 1);
      auto* nome = new QLabel(QString::fromStdString(grupo.nome));
      nome->setAlignment(Qt::AlignCenter);
      nome->setStyleSheet("color: palette(mid); font-size: 11px;");
      lv->addWidget(nome);
      lf->addWidget(caixa);
      auto* divisoria = new QFrame;
      divisoria->setFrameShape(QFrame::VLine);
      divisoria->setFrameShadow(QFrame::Sunken);
      lf->addWidget(divisoria);
    }
    lf->addStretch(1);
    auto* rolagem = new QScrollArea;
    rolagem->setWidget(faixa);
    rolagem->setWidgetResizable(true);
    rolagem->setFrameShape(QFrame::NoFrame);
    rolagem->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    rolagem->setFixedHeight(faixa->sizeHint().height() + 14);
    addTab(rolagem, QString::fromStdString(aba.nome));
  }
}
