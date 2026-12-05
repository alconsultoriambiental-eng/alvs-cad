#include "imagens.hpp"

#include <QImageReader>

CacheImagens& CacheImagens::global() {
  static CacheImagens c;
  return c;
}

const CacheImagens::Piramide& CacheImagens::obter(const std::string& caminho) {
  auto it = cache_.find(caminho);
  if (it != cache_.end()) return it->second;
  Piramide p;
  QImageReader r(QString::fromStdString(caminho));
  r.setAutoTransform(false);  // a georreferência vale para os pixels como estão gravados
  QImage img = r.read();
  if (img.isNull()) {
    p.erro = r.errorString();
  } else {
    p.niveis.push_back(img.convertToFormat(QImage::Format_ARGB32_Premultiplied));
    while (p.niveis.back().width() > 256 || p.niveis.back().height() > 256) {
      const QImage& u = p.niveis.back();
      p.niveis.push_back(u.scaled(std::max(1, (u.width() + 1) / 2), std::max(1, (u.height() + 1) / 2), Qt::IgnoreAspectRatio,
                                  Qt::SmoothTransformation));
    }
  }
  return cache_.emplace(caminho, std::move(p)).first->second;
}

int CacheImagens::nivelPara(const Piramide& p, double pixelNaSaida, double minimo) {
  int k = 0;
  while (k + 1 < int(p.niveis.size()) && pixelNaSaida * double(1 << (k + 1)) * minimo <= 1.0) ++k;
  return k;
}
