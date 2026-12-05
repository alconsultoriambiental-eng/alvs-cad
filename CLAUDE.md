# ALVS CAD: instruções para o Claude Code

CAD desktop (Windows e macOS) no estilo AutoCAD/Civil 3D, com civil, GIS e conferência no mesmo
programa. Leia o `README.md` para saber o que já existe antes de criar algo novo.

## Idioma

- Responda, comente o código e escreva commits e PRs **em português**, de forma simples: a dona
  do projeto não é programadora experiente.
- Nomes de funções, variáveis, arquivos e testes também em português (`adicionar`, `entidades`,
  `test_matriz.cpp`), seguindo o código existente.

## Estrutura

- `core/`: núcleo em C++20, **sem dependências externas** (só o SQLite embutido). Cabeçalhos em
  `core/include/alvs/<área>/`, código em `core/src/`. Toda lógica de desenho, geometria, arquivos e
  comandos fica aqui, para ser testável sem interface.
- `app/`: aplicativo Qt 6 (Widgets). Só interface: planta, janelas, exportação via Qt.
- `tests/`: testes do núcleo com o mini-framework próprio `tests/teste.hpp`
  (`TESTE("nome") { VERIFICA(cond); PERTO(a, b, tol); }`). Dados de exemplo em `tests/dados/`.
  Um arquivo novo de teste precisa entrar na lista de `tests/CMakeLists.txt`.
- `ferramentas/`: medição de desempenho (`alvs_bench`).
- `third_party/`: código de terceiros embutido, sem alterações.
- `.github/workflows/ci.yml`: compila e testa em Windows, macOS e Linux, e tem o teste de fumaça
  do aplicativo pela linha de comando (`--executar`, `--importar`, `--exportar`, `--salvar`).

## Compilar e testar

Só o núcleo e os testes (rápido, não precisa do Qt):

```bash
cmake -S . -B build -DALVS_APP=OFF -DALVS_FERRAMENTAS=OFF
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Tudo, com o aplicativo (precisa do Qt 6.4 ou mais novo instalado):

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

- Rode os testes antes de dizer que algo está pronto. Se falharem, diga isso com a saída.
- Comando novo do usuário: teste no núcleo (`tests/`) e, se usar o aplicativo, uma linha no teste
  de fumaça do `ci.yml`.
- Com `--executar`, `|` separa as entradas digitadas, `||` é Enter vazio, e `Z E` é um item só.

## Licenças (importante)

O ALVS CAD é **código fechado e comercial** (veja `LICENSE`).

- **Nunca** incorpore código ou bibliotecas com licença GPL ou AGPL (por exemplo QGIS, LibreDWG,
  LibreCAD, libdxfrw, CGAL-GPL). Nem copie trechos delas.
- Só entram licenças permissivas (MIT, BSD, Apache, ISC, MPL, domínio público) ou LGPL ligada
  dinamicamente (como o Qt).
- Toda dependência nova é registrada em `docs/licencas-terceiros.md` **antes** de entrar no código,
  com o aviso de licença quando ela exigir.
- DWG só por meio do ODA (Open Design Alliance, licença paga, ainda não comprada). Não implemente
  leitura ou gravação de DWG por outra via.

## Como trabalhar

- Etapas pequenas: um PR por funcionalidade, com testes, e o README atualizado em "O que já faz".
- Não altere o `LICENSE` nem os arquivos de `third_party/`.
- Os minutos do GitHub Actions são pagos: não dispare a CI sem necessidade (nada de commits vazios
  ou re-execuções só para ver de novo); teste localmente primeiro.
- Prefira mudanças que não reformatem arquivos inteiros: o repositório não tem `.clang-format`,
  então siga o estilo do arquivo que está editando (2 espaços, chaves na mesma linha).
