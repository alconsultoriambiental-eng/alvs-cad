---
name: testar
description: Compila o núcleo do ALVS CAD e roda os testes; use antes de dizer que uma mudança está pronta ou quando pedirem para testar.
---

# Testar o ALVS CAD

1. Compile só o núcleo e os testes (não precisa do Qt):

   ```bash
   cmake -S . -B build -DALVS_APP=OFF -DALVS_FERRAMENTAS=OFF
   cmake --build build --parallel
   ctest --test-dir build --output-on-failure
   ```

2. Se o Qt 6 estiver instalado e a mudança mexeu em `app/` ou em um comando do usuário, compile
   também o aplicativo (`cmake -S . -B build-app -DCMAKE_BUILD_TYPE=Release` e
   `cmake --build build-app --config Release --parallel`) e rode a linha do teste de fumaça do
   `.github/workflows/ci.yml` que cobre a mudança, com `QT_QPA_PLATFORM=offscreen`.

3. Responda em português simples: quantos testes passaram, e, se algo falhou, o nome do teste,
   a mensagem `FALHOU arquivo:linha` e o que provavelmente causou.

Não dispare a CI do GitHub só para testar: os minutos são pagos.
