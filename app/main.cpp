#include <QApplication>
#include <QFileInfo>
#include <QImageReader>
#include <QTimer>
#include <clocale>
#include <cstdio>

#include "janela.hpp"

// Uso: "ALVS CAD" [desenho.dxf] [--executar "L|0 0|@100 0|"] [--captura tela.png]
//   --executar  roda comandos separados por | como se fossem digitados (Enter vazio = item vazio)
//   --captura   salva a imagem da janela e fecha (teste de fumaça na integração contínua); com VISTA3D no
//               roteiro, salva também a vista 3D ao lado (tela.png e tela-3d.png)
//   --salvar    grava o desenho (.alvs ou .dxf) depois do roteiro
//   --memorial  onde gravar o memorial descritivo (.txt, e o quadro de vértices .csv ao lado) do comando MEMORIAL
//   --importar  importa Shapefile, GeoJSON ou KML antes do roteiro
//   --imagem    insere uma imagem de fundo (TIFF, GeoTIFF, PNG, JPG) antes do roteiro
//   --exportar  grava o desenho numa folha A3 em PDF, SVG ou PNG, em DXF ou .alvs, ou em Shapefile, GeoPackage,
//               GeoJSON, KML, LandXML (.xml) ou pontos PNEZD (.csv), ou o modelo 3D
//               das paredes em OBJ (.obj) (pela extensão), e fecha; outra extensão dá
//               erro, em vez de virar PDF
int main(int argc, char** argv) {
  QApplication app(argc, argv);
  // O núcleo formata números por conta própria; a localidade C evita surpresas em bibliotecas de terceiros.
  std::setlocale(LC_NUMERIC, "C");
  QApplication::setApplicationName("ALVS CAD");
  QApplication::setOrganizationName("ALVS");
  QApplication::setApplicationVersion("0.1.0");
  // Ortofotos passam fácil dos 256 MB que o Qt aceita por padrão numa imagem.
  QImageReader::setAllocationLimit(4096);

  QString arquivo, roteiro, captura, exportacao, imagem, gisArq, salvarEm, memorial;
  const QStringList args = app.arguments();
  for (int i = 1; i < args.size(); ++i) {
    if (args[i] == "--executar" && i + 1 < args.size()) roteiro = args[++i];
    else if (args[i] == "--captura" && i + 1 < args.size()) captura = args[++i];
    else if (args[i] == "--exportar" && i + 1 < args.size()) exportacao = args[++i];
    else if (args[i] == "--imagem" && i + 1 < args.size()) imagem = args[++i];
    else if (args[i] == "--importar" && i + 1 < args.size()) gisArq = args[++i];
    else if (args[i] == "--salvar" && i + 1 < args.size()) salvarEm = args[++i];
    else if (args[i] == "--memorial" && i + 1 < args.size()) memorial = args[++i];
    else arquivo = args[i];
  }

  Janela j;
  j.resize(1280, 800);
  j.show();
  if (!arquivo.isEmpty()) j.abrirArquivo(arquivo);
  if (!imagem.isEmpty() && !j.inserirImagem(imagem)) return 4;
  if (!gisArq.isEmpty() && !j.importarGis(gisArq)) return 5;
  if (!memorial.isEmpty()) j.definirMemorialEm(memorial);
  if (!roteiro.isEmpty()) j.executarRoteiro(roteiro.split('|'));
  if (!memorial.isEmpty() && exportacao.isEmpty() && captura.isEmpty() && salvarEm.isEmpty()) {
    j.descartarAlteracoes();
    return QFileInfo::exists(memorial) ? 0 : 7;
  }
  if (!salvarEm.isEmpty()) {
    if (!j.gravarEm(salvarEm)) return 6;
    if (exportacao.isEmpty() && captura.isEmpty()) return 0;  // só gravar: fecha
  }
  if (!exportacao.isEmpty()) {
    const QString ext = QFileInfo(exportacao).suffix().toLower();
    const bool gis = ext == "shp" || ext == "geojson" || ext == "kml" || ext == "gpkg" || ext == "xml" || ext == "csv";
    const bool folha = ext == "pdf" || ext == "svg" || ext == "png";
    const bool desenho = ext == "dxf" || ext == "alvs";  // o mesmo que --salvar
    const bool obj = ext == "obj";
    bool ok = false;
    if (gis) ok = j.exportarGis(exportacao);
    else if (folha) ok = j.exportarDireto(exportacao);
    else if (desenho) ok = j.gravarEm(exportacao);
    else if (obj) ok = j.exportarObj(exportacao);
    else std::fprintf(stderr, "Formato de exportação não reconhecido: .%s\n", qPrintable(ext));
    if (captura.isEmpty()) {
      j.descartarAlteracoes();
      return ok ? 0 : 3;
    }
  }
  if (!captura.isEmpty()) {
    QTimer::singleShot(300, &j, [&] {
      bool ok = j.grab().save(captura);
      // Com a vista 3D aberta, a imagem dela vai ao lado: tela.png -> tela-3d.png.
      if (QWidget* v = j.vista3d(); v && v->isVisible()) {
        const QFileInfo fi(captura);
        ok = v->grab().save(fi.path() + "/" + fi.completeBaseName() + "-3d." + fi.suffix()) && ok;
      }
      j.descartarAlteracoes();
      QApplication::exit(ok ? 0 : 2);
    });
  }
  return app.exec();
}
