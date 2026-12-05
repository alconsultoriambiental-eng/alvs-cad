#include "exportar.hpp"

#include <QFileInfo>
#include <QImage>
#include <QPageSize>
#include <QPainter>
#include <QPainterPath>
#include <QPdfWriter>

#include "alvs/arquivos/svg.hpp"
#include "alvs/documento/cores.hpp"
#include "alvs/documento/operacoes.hpp"
#include "imagens.hpp"

using namespace alvs;

namespace saida {
namespace {

constexpr double ESPESSURA_MM = 0.25;

/// Desenha a folha com o pintor já em milímetros (1 unidade = 1 mm, origem no canto de cima).
void desenharFolha(QPainter& g, const doc::Documento& d, const folha::Enquadramento& e) {
  const double H = e.folha.altura;
  auto P = [&](geo::Vec2 p) {
    const geo::Vec2 q = e.papel(p);
    return QPointF(q.x, H - q.y);
  };
  g.fillRect(QRectF(0, 0, e.folha.largura, H), Qt::white);
  g.setRenderHint(QPainter::Antialiasing, true);

  // Imagens de fundo: resolução de até 10 pixels por mm (254 dpi), que basta para impressão.
  for (const auto& im : d.imagens()) {
    if (!im.visivel) continue;
    const auto& pir = CacheImagens::global().obter(im.caminho);
    if (pir.niveis.empty()) continue;
    const double k = e.mmPorUnidade;
    const int nv = CacheImagens::nivelPara(pir, im.geo.tamanhoPixel() * k, 10.0);
    const QImage& nivel = pir.niveis[size_t(nv)];
    const auto& G = im.geo;
    g.save();
    g.setTransform(QTransform(G.a * k, -G.d * k, G.b * k, -G.e * k, e.origem.x + (G.c - e.base.x) * k,
                              H - e.origem.y - (G.f - e.base.y) * k),
                   true);
    g.scale(double(im.largura) / nivel.width(), double(im.altura) / nivel.height());
    g.setRenderHint(QPainter::SmoothPixmapTransform, true);
    g.drawImage(QPointF(0, 0), nivel);
    g.restore();
  }
  QPen caneta;
  caneta.setWidthF(ESPESSURA_MM);
  caneta.setCapStyle(Qt::RoundCap);
  caneta.setJoinStyle(Qt::RoundJoin);
  QFont fonte("Arial");
  fonte.setPixelSize(100);  // o texto é escalado a partir de um tamanho fixo, para ter altura exata

  for (const auto& ent : d.entidades()) {
    const doc::Camada* cam = d.camada(ent.camada);
    if (cam && !cam->visivel) continue;
    const doc::Rgb c = doc::corAci(ent.cor == doc::COR_DA_CAMADA ? (cam ? cam->cor : 7) : ent.cor, true);
    const QColor cor(c.r, c.g, c.b);
    if (const auto* t = std::get_if<doc::Texto>(&ent.g)) {
      QPainterPath caminho;
      caminho.addText(0, 0, fonte, QString::fromStdString(t->conteudo));
      // Altura do DXF = altura das maiúsculas ≈ 0,72 do tamanho da fonte.
      const double s = t->altura * e.mmPorUnidade / 72.0;
      g.save();
      g.translate(P(t->p));
      g.rotate(-t->rotacao);
      g.scale(s, s);
      g.fillPath(caminho, cor);
      g.restore();
      continue;
    }
    caneta.setColor(cor);
    g.setPen(caneta);
    g.setBrush(Qt::NoBrush);
    if (const auto* ci = std::get_if<doc::Circulo>(&ent.g)) {
      const double r = ci->r * e.mmPorUnidade;
      g.drawEllipse(P(ci->c), r, r);
      continue;
    }
    if (const auto* p = std::get_if<doc::Ponto>(&ent.g)) {
      g.setBrush(cor);
      g.drawEllipse(P(p->p), ESPESSURA_MM, ESPESSURA_MM);
      continue;
    }
    for (const auto& parte : doc::tracado(ent.g)) {
      if (parte.size() < 2) continue;
      QPolygonF poli;
      poli.reserve(int(parte.size()));
      for (const auto& q : parte) poli << P(q);
      g.drawPolyline(poli);
    }
  }
}

}  // namespace

Formato formatoDe(const QString& caminho) {
  const QString ext = QFileInfo(caminho).suffix().toLower();
  if (ext == "svg") return Formato::Svg;
  if (ext == "png") return Formato::Png;
  return Formato::Pdf;
}

bool exportar(const QString& caminho, const doc::Documento& d, const folha::Enquadramento& e, Formato f, QString* erro,
              int dpi) {
  auto falha = [&](const QString& m) {
    if (erro) *erro = m;
    return false;
  };
  if (f == Formato::Svg) {
    std::string msg;
    if (!svg::gravarArquivo(caminho.toStdString(), d, e, {}, &msg)) return falha(QString::fromStdString(msg));
    return true;
  }
  if (f == Formato::Pdf) {
    QPdfWriter w(caminho);
    w.setCreator("ALVS CAD");
    w.setTitle(QFileInfo(caminho).completeBaseName());
    w.setResolution(1200);
    if (!w.setPageSize(QPageSize(QSizeF(e.folha.largura, e.folha.altura), QPageSize::Millimeter)))
      return falha("Tamanho de folha não aceito pelo PDF.");
    w.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
    QPainter g;
    if (!g.begin(&w)) return falha("Não foi possível criar " + caminho);
    g.scale(w.resolution() / 25.4, w.resolution() / 25.4);
    desenharFolha(g, d, e);
    g.end();
    return true;
  }
  const int largura = int(e.folha.largura * dpi / 25.4 + 0.5), altura = int(e.folha.altura * dpi / 25.4 + 0.5);
  QImage img(largura, altura, QImage::Format_RGB32);
  if (img.isNull()) return falha("Imagem grande demais para a memória; reduza a resolução ou a folha.");
  img.setDotsPerMeterX(int(dpi / 0.0254 + 0.5));
  img.setDotsPerMeterY(int(dpi / 0.0254 + 0.5));
  {
    QPainter g(&img);
    g.scale(dpi / 25.4, dpi / 25.4);
    desenharFolha(g, d, e);
  }
  if (!img.save(caminho, "PNG")) return falha("Não foi possível gravar " + caminho);
  return true;
}

}  // namespace saida
