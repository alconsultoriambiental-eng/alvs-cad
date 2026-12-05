#pragma once
// Leitor de JSON (RFC 8259) pequeno e sem dependências, suficiente para GeoJSON.
// Números viram double; textos ficam em UTF-8 (\uXXXX e pares substitutos convertidos).

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace alvs::json {

struct Valor;
using Lista = std::vector<Valor>;
using Objeto = std::vector<std::pair<std::string, Valor>>;  // mantém a ordem do arquivo

struct Valor {
  std::variant<std::nullptr_t, bool, double, std::string, std::shared_ptr<Lista>, std::shared_ptr<Objeto>> v = nullptr;

  bool nulo() const { return std::holds_alternative<std::nullptr_t>(v); }
  const double* numero() const { return std::get_if<double>(&v); }
  const std::string* texto() const { return std::get_if<std::string>(&v); }
  const bool* logico() const { return std::get_if<bool>(&v); }
  const Lista* lista() const;
  const Objeto* objeto() const;
  /// Membro de um objeto (nullptr se não for objeto ou não tiver o membro).
  const Valor* operator[](std::string_view chave) const;
  /// Valor escalar como texto (para atributos): números sem zeros sobrando, lógicos como true/false.
  std::string comoTexto() const;
};

struct Resultado {
  bool ok = false;
  std::string erro;  ///< com a posição (linha e coluna)
  Valor raiz;
};

Resultado ler(std::string_view texto);

}  // namespace alvs::json
