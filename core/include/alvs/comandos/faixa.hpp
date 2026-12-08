#pragma once
// Faixa de abas da interface (no alto da janela): abas, grupos e botões, cada botão ligado a um
// comando que já existe na linha de comando. Fica no núcleo para que um teste confira que todo
// botão chama um comando conhecido; o aplicativo só desenha.

#include <string>
#include <vector>

namespace alvs::cmd {

struct BotaoFaixa {
  std::string rotulo;   ///< texto do botão
  std::string comando;  ///< o que é digitado ao clicar (ex.: "L", "Z E")
  bool grande = false;  ///< botão grande (ícone em cima, texto embaixo) ou pequeno (texto ao lado)
};

struct GrupoFaixa {
  std::string nome;
  std::vector<BotaoFaixa> botoes;
};

struct AbaFaixa {
  std::string nome;
  std::vector<GrupoFaixa> grupos;
};

/// Abas da faixa, na ordem em que aparecem.
const std::vector<AbaFaixa>& faixaDeAbas();

}  // namespace alvs::cmd
