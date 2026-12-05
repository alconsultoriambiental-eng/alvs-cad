#include <QApplication>
#include <QTimer>
#include <clocale>

#include "janela.hpp"

// Uso: "ALVS CAD" [desenho.dxf] [--executar "L|0 0|@100 0|"] [--captura tela.png]
//   --executar  roda comandos separados por | como se fossem digitados (Enter vazio = item vazio)
//   --captura   salva a imagem da janela e fecha (teste de fumaça na integração contínua)
int main(int argc, char** argv) {
  QApplication app(argc, argv);
  // O núcleo formata números por conta própria; a localidade C evita surpresas em bibliotecas de terceiros.
  std::setlocale(LC_NUMERIC, "C");
  QApplication::setApplicationName("ALVS CAD");
  QApplication::setOrganizationName("ALVS");
  QApplication::setApplicationVersion("0.1.0");

  QString arquivo, roteiro, captura;
  const QStringList args = app.arguments();
  for (int i = 1; i < args.size(); ++i) {
    if (args[i] == "--executar" && i + 1 < args.size()) roteiro = args[++i];
    else if (args[i] == "--captura" && i + 1 < args.size()) captura = args[++i];
    else arquivo = args[i];
  }

  Janela j;
  j.resize(1280, 800);
  j.show();
  if (!arquivo.isEmpty()) j.abrirArquivo(arquivo);
  if (!roteiro.isEmpty()) j.executarRoteiro(roteiro.split('|'));
  if (!captura.isEmpty()) {
    QTimer::singleShot(300, &j, [&] {
      const bool ok = j.grab().save(captura);
      j.descartarAlteracoes();
      QApplication::exit(ok ? 0 : 2);
    });
  }
  return app.exec();
}
