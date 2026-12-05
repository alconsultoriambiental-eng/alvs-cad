#include "planta.hpp"

#include "alvs/comandos/entrada.hpp"
#include "alvs/documento/operacoes.hpp"
#include "imagens.hpp"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>
#include <cmath>
#include <unordered_set>

using namespace alvs;

namespace {

constexpr double RAIO_ADERENCIA_PX = 10;
constexpr double RAIO_SELECAO_PX = 6;

/// Cores ACI 1–9 (as mais usadas); as demais ficam em cinza claro.
QColor corAci(int i) {
  switch (i) {
    case 1: return QColor(255, 0, 0);
    case 2: return QColor(255, 255, 0);
    case 3: return QColor(0, 255, 0);
    case 4: return QColor(0, 255, 255);
    case 5: return QColor(0, 0, 255);
    case 6: return QColor(255, 0, 255);
    case 7: return QColor(235, 235, 235);  // branco/preto: claro sobre fundo escuro
    case 8: return QColor(128, 128, 128);
    case 9: return QColor(192, 192, 192);
    case 30: return QColor(255, 127, 0);
    default: return QColor(200, 200, 200);
  }
}

template <class... Ts>
struct Visita : Ts... {
  using Ts::operator()...;
};
template <class... Ts>
Visita(Ts...) -> Visita<Ts...>;

}  // namespace

Planta::Planta(doc::Documento& d, cmd::Sessao& s, QWidget* pai) : QWidget(pai), doc_(d), sessao_(s) {
  setMouseTracking(true);
  setFocusPolicy(Qt::StrongFocus);
  setCursor(Qt::CrossCursor);
  setAttribute(Qt::WA_OpaquePaintEvent);
  setMinimumSize(320, 240);
}

QPointF Planta::paraTela(geo::Vec2 p) const {
  return {width() / 2.0 + (p.x - centro_.x) * escala_, height() / 2.0 - (p.y - centro_.y) * escala_};
}

geo::Vec2 Planta::paraDesenho(QPointF t) const {
  return {centro_.x + (t.x() - width() / 2.0) / escala_, centro_.y - (t.y() - height() / 2.0) / escala_};
}

geo::Caixa Planta::janelaVisivel() const {
  geo::Caixa c;
  c.incluir(paraDesenho({0, 0}));
  c.incluir(paraDesenho({double(width()), double(height())}));
  return c;
}

void Planta::enquadrar() {
  auto ext = doc_.extensao();
  if (ext.vazia()) {
    centro_ = {0, 0};
    escala_ = 1;
  } else {
    centro_ = ext.centro();
    const double w = std::max(ext.largura(), 1e-6), h = std::max(ext.altura(), 1e-6);
    escala_ = 0.9 * std::min(width() / w, height() / h);
    if (!(escala_ > 0) || !std::isfinite(escala_)) escala_ = 1;
  }
  update();
}

void Planta::aproximar(double fator) {
  escala_ *= fator;
  update();
}

void Planta::resizeEvent(QResizeEvent*) {
  if (primeiraVez_) { primeiraVez_ = false; enquadrar(); }
}

void Planta::paintEvent(QPaintEvent*) {
  QPainter g(this);
  g.fillRect(rect(), QColor(30, 31, 34));
  g.setRenderHint(QPainter::Antialiasing, doc_.tamanho() < 50000);

  const geo::Caixa vis = janelaVisivel();
  const double umPixel = 1.0 / escala_;
  QPen caneta;
  caneta.setCosmetic(true);
  caneta.setWidthF(1.0);

  // Imagens de fundo, por baixo de tudo, no nível da pirâmide que basta para o zoom atual.
  for (const auto& im : doc_.imagens()) {
    if (!im.visivel || !im.extensao().cruza(vis)) continue;
    const auto& pir = CacheImagens::global().obter(im.caminho);
    if (pir.niveis.empty()) continue;
    const double pixelNaTela = im.geo.tamanhoPixel() * escala_;
    const int k = CacheImagens::nivelPara(pir, pixelNaTela);
    const QImage& nivel = pir.niveis[size_t(k)];
    const auto& G = im.geo;
    const double s = escala_;
    g.save();
    g.setTransform(QTransform(G.a * s, -G.d * s, G.b * s, -G.e * s, width() / 2.0 + (G.c - centro_.x) * s,
                              height() / 2.0 - (G.f - centro_.y) * s));
    g.scale(double(im.largura) / nivel.width(), double(im.altura) / nivel.height());
    // De perto, pixels nítidos (dá para ver cada um); de longe, suavizados.
    g.setRenderHint(QPainter::SmoothPixmapTransform, pixelNaTela < 4);
    g.drawImage(QPointF(0, 0), nivel);
    g.restore();
  }

  auto desenhar = [&](const doc::Geometria& geom) {
    const geo::Caixa cx = doc::caixa(geom);
    // Objeto menor que um pixel: um ponto basta (mantém a navegação fluida em desenhos densos).
    if (cx.largura() < umPixel && cx.altura() < umPixel && !std::holds_alternative<doc::Ponto>(geom)) {
      g.drawPoint(paraTela(cx.centro()));
      return;
    }
    std::visit(Visita{
                   [&](const doc::Ponto& p) {
                     const QPointF t = paraTela(p.p);
                     g.drawLine(t + QPointF(-3, 0), t + QPointF(3, 0));
                     g.drawLine(t + QPointF(0, -3), t + QPointF(0, 3));
                   },
                   [&](const doc::Linha& l) { g.drawLine(paraTela(l.a), paraTela(l.b)); },
                   [&](const doc::Polilinha& pl) {
                     if (pl.v.size() < 2) return;
                     QPainterPath path(paraTela(pl.v[0]));
                     const size_t n = pl.v.size(), trechos = pl.fechada ? n : n - 1;
                     for (size_t i = 0; i < trechos; ++i) {
                       const geo::Vec2 a = pl.v[i], b = pl.v[(i + 1) % n];
                       const double bulge = i < pl.bulge.size() ? pl.bulge[i] : 0;
                       if (bulge == 0) { path.lineTo(paraTela(b)); continue; }
                       // Trecho curvo: ângulo central = 4·atan(bulge); amostrado conforme o tamanho na tela.
                       const double ang = 4 * std::atan(bulge);
                       const double corda = geo::distancia(a, b);
                       const double r = corda / (2 * std::sin(std::abs(ang) / 2));
                       const geo::Vec2 meio = (a + b) * 0.5, dir = geo::unitario(b - a);
                       const double h = r * std::cos(std::abs(ang) / 2);
                       const geo::Vec2 c = meio + geo::perpendicular(dir) * (bulge > 0 ? h : -h);
                       const double a0 = std::atan2(a.y - c.y, a.x - c.x);
                       const int passos = std::clamp(int(std::abs(ang) * r * escala_ / 4), 4, 256);
                       for (int k = 1; k <= passos; ++k) {
                         const double t = a0 + ang * k / passos;
                         path.lineTo(paraTela(c + geo::Vec2{std::cos(t), std::sin(t)} * r));
                       }
                     }
                     g.drawPath(path);
                   },
                   [&](const doc::Circulo& c) {
                     const double r = c.r * escala_;
                     g.drawEllipse(paraTela(c.c), r, r);
                   },
                   [&](const doc::Arco& a) {
                     const double r = a.r * escala_;
                     const QPointF t = paraTela(a.c);
                     double var = a.anguloFinal - a.anguloInicial;
                     while (var <= 0) var += 360;
                     g.drawArc(QRectF(t.x() - r, t.y() - r, 2 * r, 2 * r), int(a.anguloInicial * 16), int(var * 16));
                   },
                   [&](const doc::Texto& t) {
                     const double hpx = t.altura * escala_;
                     if (hpx < 3) return;
                     g.save();
                     g.translate(paraTela(t.p));
                     g.rotate(-t.rotacao);
                     QFont f = g.font();
                     f.setPixelSize(std::max(1, int(hpx)));
                     g.setFont(f);
                     g.drawText(QPointF(0, 0), QString::fromStdString(t.conteudo));
                     g.restore();
                   },
               },
               geom);
  };

  // Só o que cruza a vista, pelo índice espacial.
  const auto& sel = sessao_.selecao();
  const std::unordered_set<doc::Id> selecionados(sel.begin(), sel.end());
  doc_.naRegiao(vis, [&](const doc::Entidade& e) {
    const doc::Camada* cam = doc_.camada(e.camada);
    if (cam && !cam->visivel) return;
    caneta.setColor(corAci(e.cor == doc::COR_DA_CAMADA ? (cam ? cam->cor : 7) : e.cor));
    caneta.setStyle(Qt::SolidLine);
    g.setPen(caneta);
    desenhar(e.g);
  });

  // Seleção: os objetos escolhidos ganham um contorno tracejado azul por cima da cor própria.
  if (!selecionados.empty()) {
    QPen s(QColor(90, 170, 255));
    s.setCosmetic(true);
    s.setWidthF(2.0);
    s.setStyle(Qt::DashLine);
    g.setPen(s);
    for (doc::Id id : sel)
      if (const doc::Entidade* e = doc_.procurar(id)) desenhar(e->g);
  }

  // Prévia do comando de edição: os objetos já na posição do cursor.
  if (cursor_) {
    if (auto t = sessao_.previa(*cursor_)) {
      QPen p(QColor(255, 255, 255, 150));
      p.setCosmetic(true);
      g.setPen(p);
      for (doc::Id id : sel)
        if (const doc::Entidade* e = doc_.procurar(id)) desenhar(doc::transformar(e->g, *t));
    }
  }

  // Prévia da cota na posição do cursor.
  if (cursor_) {
    const auto partes = sessao_.previaCota(*cursor_);
    if (!partes.empty()) {
      QPen p(QColor(255, 255, 255, 170));
      p.setCosmetic(true);
      g.setPen(p);
      for (const auto& gg : partes) desenhar(gg);
    }
  }

  // Alças dos selecionados: quadrados azuis; a que está sendo arrastada fica vermelha.
  if (sessao_.mostraAlcas()) {
    const auto ativa = sessao_.alcaAtiva();
    if (ativa && cursor_) {
      if (auto prev = sessao_.previaAlca(*cursor_)) {
        QPen p(QColor(255, 255, 255, 150));
        p.setCosmetic(true);
        g.setPen(p);
        desenhar(*prev);
      }
    }
    g.setPen(QPen(QColor(20, 40, 90), 1));
    for (doc::Id id : sel) {
      const doc::Entidade* e = doc_.procurar(id);
      if (!e) continue;
      const auto pts = doc::alcas(e->g);
      for (size_t i = 0; i < pts.size(); ++i) {
        const bool quente = ativa && ativa->first == id && ativa->second == i;
        g.setBrush(quente ? QColor(230, 60, 60) : QColor(60, 130, 255));
        const QPointF t = paraTela(pts[i]);
        g.drawRect(QRectF(t.x() - 4, t.y() - 4, 8, 8));
      }
    }
    g.setBrush(Qt::NoBrush);
  }

  // Janela de seleção: azul contínua (janela, da esquerda para a direita) ou verde tracejada (cruzamento).
  if (auto canto = sessao_.cantoJanela(); canto && cursor_) {
    const bool cruzando = cursor_->x < canto->x;
    QPen j(cruzando ? QColor(80, 220, 120) : QColor(90, 150, 255));
    j.setCosmetic(true);
    j.setStyle(cruzando ? Qt::DashLine : Qt::SolidLine);
    g.setPen(j);
    g.setBrush(cruzando ? QColor(80, 220, 120, 40) : QColor(90, 150, 255, 40));
    g.drawRect(QRectF(paraTela(*canto), paraTela(*cursor_)).normalized());
    g.setBrush(Qt::NoBrush);
  }

  // Elástico do comando em andamento.
  if (cursor_ && sessao_.mostraElastico()) {
    QPen el(QColor(120, 190, 255));
    el.setCosmetic(true);
    el.setStyle(Qt::DashLine);
    g.setPen(el);
    const auto& pts = sessao_.pontos();
    if (sessao_.elasticoCircular()) {
      const double r = geo::distancia(pts[0], *cursor_) * escala_;
      g.drawEllipse(paraTela(pts[0]), r, r);
      g.drawLine(paraTela(pts[0]), paraTela(*cursor_));
    } else if (const auto pl = sessao_.previaPolilinha(*cursor_)) {
      // Polilinha: os trechos já marcados e o que vai até o cursor, com os arcos (opção A) curvos.
      for (const auto& trecho : doc::tracado(*pl)) {
        QPolygonF poli;
        for (const auto& q : trecho) poli << paraTela(q);
        g.drawPolyline(poli);
      }
    } else {
      for (size_t i = 1; i < pts.size(); ++i)
        if (sessao_.comandoAtual() != "linha") g.drawLine(paraTela(pts[i - 1]), paraTela(pts[i]));
      g.drawLine(paraTela(pts.back()), paraTela(*cursor_));
      if (sessao_.comandoAtual() == "area" && pts.size() >= 2) g.drawLine(paraTela(*cursor_), paraTela(pts.front()));
    }
  }

  // Marcador de aderência em amarelo, com a forma de cada tipo (como no AutoCAD) e o nome ao lado.
  if (cursor_ && aderido_) {
    QPen m(QColor(255, 210, 0));
    m.setWidth(2);
    g.setPen(m);
    g.setBrush(Qt::NoBrush);
    const QPointF t = paraTela(*cursor_);
    const double r = 6;
    using T = doc::TipoAderencia;
    switch (tipoAderido_) {
      case T::Extremo: g.drawRect(QRectF(t.x() - r, t.y() - r, 2 * r, 2 * r)); break;
      case T::Meio: g.drawPolygon(QPolygonF({t + QPointF(0, -r), t + QPointF(r, r * 0.8), t + QPointF(-r, r * 0.8)})); break;
      case T::Centro: g.drawEllipse(t, r, r); break;
      case T::Quadrante: g.drawPolygon(QPolygonF({t + QPointF(0, -r), t + QPointF(r, 0), t + QPointF(0, r), t + QPointF(-r, 0)})); break;
      case T::Intersecao:
        g.drawLine(t + QPointF(-r, -r), t + QPointF(r, r));
        g.drawLine(t + QPointF(-r, r), t + QPointF(r, -r));
        break;
      case T::Perpendicular:
        g.drawLine(t + QPointF(-r, r), t + QPointF(r, r));
        g.drawLine(t + QPointF(-r, r), t + QPointF(-r, -r));
        g.drawLine(t + QPointF(-r, 0), t + QPointF(0, 0));
        g.drawLine(t + QPointF(0, 0), t + QPointF(0, r));
        break;
      case T::Tangente:
        g.drawEllipse(t, r * 0.7, r * 0.7);
        g.drawLine(t + QPointF(-r, -r * 0.7), t + QPointF(r, -r * 0.7));
        break;
      case T::Proximo:
        g.drawPolygon(QPolygonF({t + QPointF(-r, -r), t + QPointF(r, -r), t + QPointF(-r, r), t + QPointF(r, r)}));
        break;
      case T::No:
        g.drawEllipse(t, r, r);
        g.drawLine(t + QPointF(-r * 0.7, -r * 0.7), t + QPointF(r * 0.7, r * 0.7));
        g.drawLine(t + QPointF(-r * 0.7, r * 0.7), t + QPointF(r * 0.7, -r * 0.7));
        break;
      case T::Insercao:
        g.drawRect(QRectF(t.x() - r, t.y() - r, r, r));
        g.drawRect(QRectF(t.x(), t.y(), r, r));
        break;
    }
    g.setPen(QColor(255, 210, 0));
    g.drawText(t + QPointF(r + 6, r + 14), QString::fromUtf8(doc::nomeAderencia(tipoAderido_)));
  }
}

std::optional<doc::Aderencia> Planta::aderir(QPointF tela) const {
  if (!sessao_.aderencia) return std::nullopt;
  const auto& pts = sessao_.pontos();
  const std::optional<geo::Vec2> anterior = pts.empty() ? std::nullopt : std::optional<geo::Vec2>(pts.back());
  return doc::aderir(doc_, paraDesenho(tela), RAIO_ADERENCIA_PX / escala_, anterior, sessao_.modos, pts);
}

void Planta::atualizarCursor(QPointF tela) {
  geo::Vec2 p = paraDesenho(tela);
  aderido_ = false;
  sessao_.tolerancia = RAIO_SELECAO_PX / escala_;
  if (sessao_.selecionando()) {
    // Escolhendo objetos: o clique vale onde está o mouse, sem aderência nem ortogonal.
  } else if (auto a = aderir(tela)) {
    p = a->p;
    aderido_ = true;
    tipoAderido_ = a->tipo;
  } else if (sessao_.orto && !sessao_.pontos().empty() && !sessao_.elasticoCircular()) {
    p = cmd::ortogonal(sessao_.pontos().back(), p);
  }
  cursor_ = p;
  emit cursorMudou(p.x, p.y, aderido_);
}

void Planta::mousePressEvent(QMouseEvent* ev) {
  setFocus();
  if (ev->button() == Qt::MiddleButton || ev->button() == Qt::RightButton ||
      (ev->button() == Qt::LeftButton && (ev->modifiers() & Qt::ShiftModifier))) {
    arrastando_ = true;
    ultimoMouse_ = ev->position();
    setCursor(Qt::ClosedHandCursor);
    return;
  }
  if (ev->button() == Qt::LeftButton) {
    atualizarCursor(ev->position());
    if (cursor_) emit pontoMarcado(cursor_->x, cursor_->y);
  }
}

void Planta::mouseMoveEvent(QMouseEvent* ev) {
  if (arrastando_) {
    const QPointF d = ev->position() - ultimoMouse_;
    centro_ = centro_ - geo::Vec2{d.x() / escala_, -d.y() / escala_};
    ultimoMouse_ = ev->position();
  }
  atualizarCursor(ev->position());
  update();
}

void Planta::mouseReleaseEvent(QMouseEvent*) {
  if (arrastando_) {
    arrastando_ = false;
    setCursor(Qt::CrossCursor);
  }
}

void Planta::wheelEvent(QWheelEvent* ev) {
  // Zoom em torno do cursor: o ponto sob o mouse fica parado.
  const QPointF t = ev->position();
  const geo::Vec2 antes = paraDesenho(t);
  const double fator = std::pow(1.0015, ev->angleDelta().y());
  escala_ *= fator;
  const geo::Vec2 depois = paraDesenho(t);
  centro_ = centro_ + (antes - depois);
  atualizarCursor(t);
  update();
}

void Planta::keyPressEvent(QKeyEvent* ev) {
  const double passo = 60 / escala_;
  switch (ev->key()) {
    case Qt::Key_Left: centro_.x -= passo; update(); return;
    case Qt::Key_Right: centro_.x += passo; update(); return;
    case Qt::Key_Up: centro_.y += passo; update(); return;
    case Qt::Key_Down: centro_.y -= passo; update(); return;
    default: break;
  }
  if (!ev->text().isEmpty() && ev->text().at(0).isPrint()) {
    emit teclaDigitada(ev->text());
    return;
  }
  QWidget::keyPressEvent(ev);
}
