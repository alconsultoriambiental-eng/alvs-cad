#pragma once
// Pixels das imagens de fundo, carregados uma vez por caminho e guardados numa pirâmide de resoluções
// (cada nível com metade do anterior), para que a vista afastada não precise reduzir a imagem inteira a cada quadro.

#include <QImage>
#include <QString>
#include <map>
#include <string>
#include <vector>

class CacheImagens {
 public:
  struct Piramide {
    std::vector<QImage> niveis;  ///< nível 0 = resolução original
    QString erro;
  };

  static CacheImagens& global();
  const Piramide& obter(const std::string& caminho);
  void esquecer(const std::string& caminho) { cache_.erase(caminho); }

  /// Nível da pirâmide adequado quando um pixel original ocupa `pixelNaSaida` pixels (ou mm) na saída
  /// e se querem pelo menos `minimo` pixels da imagem por unidade de saída.
  static int nivelPara(const Piramide& p, double pixelNaSaida, double minimo = 1.0);

 private:
  std::map<std::string, Piramide> cache_;
};
