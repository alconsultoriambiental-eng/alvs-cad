#pragma once
// Mini-estrutura de testes, sem dependências: TESTE("nome") { VERIFICA(...); PERTO(a, b, tol); }

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace teste {

struct Caso {
  const char* nome;
  std::function<void()> f;
};

inline std::vector<Caso>& casos() {
  static std::vector<Caso> v;
  return v;
}
inline int& falhas() {
  static int n = 0;
  return n;
}
inline int& verificacoes() {
  static int n = 0;
  return n;
}

struct Registro {
  Registro(const char* nome, std::function<void()> f) { casos().push_back({nome, std::move(f)}); }
};

inline void falhou(const char* arquivo, int linha, const std::string& msg) {
  ++falhas();
  std::printf("  FALHOU %s:%d  %s\n", arquivo, linha, msg.c_str());
}

inline int rodar() {
  for (auto& c : casos()) {
    const int antes = falhas();
    c.f();
    std::printf("%s %s\n", falhas() == antes ? "ok    " : "FALHOU", c.nome);
  }
  std::printf("\n%d casos, %d verificações, %d falhas\n", int(casos().size()), verificacoes(), falhas());
  return falhas() == 0 ? 0 : 1;
}

}  // namespace teste

#define TESTE_CONCAT2(a, b) a##b
#define TESTE_CONCAT(a, b) TESTE_CONCAT2(a, b)
#define TESTE(nome)                                                                              \
  static void TESTE_CONCAT(teste_fn_, __LINE__)();                                               \
  static teste::Registro TESTE_CONCAT(teste_reg_, __LINE__)(nome, TESTE_CONCAT(teste_fn_, __LINE__)); \
  static void TESTE_CONCAT(teste_fn_, __LINE__)()

#define VERIFICA(cond)                                             \
  do {                                                             \
    ++teste::verificacoes();                                       \
    if (!(cond)) teste::falhou(__FILE__, __LINE__, #cond);         \
  } while (0)

#define PERTO(a, b, tol)                                                                        \
  do {                                                                                          \
    ++teste::verificacoes();                                                                    \
    const double va_ = (a), vb_ = (b);                                                          \
    if (!(std::abs(va_ - vb_) <= (tol))) {                                                      \
      char m_[256];                                                                             \
      std::snprintf(m_, sizeof m_, "%s = %.12g, esperado %.12g (tol %g)", #a, va_, vb_, double(tol)); \
      teste::falhou(__FILE__, __LINE__, m_);                                                    \
    }                                                                                           \
  } while (0)
