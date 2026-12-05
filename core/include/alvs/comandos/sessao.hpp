#pragma once
// Sessão da linha de comando: interpreta o que se digita ou clica e executa os comandos sobre o documento.
// Não depende de interface gráfica: a janela só repassa textos, cliques e Esc, e mostra as mensagens e o aviso.
// Assim o comportamento de cada comando é testado sem abrir janela nenhuma.

#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "alvs/documento/documento.hpp"
#include "alvs/geodesia/utm.hpp"

namespace alvs::cmd {

/// Pedidos que só a interface sabe atender (diálogos de arquivo, enquadramento da vista).
enum class Pedido { ZoomExtensao, ZoomMais, ZoomMenos, Abrir, Salvar };

class Sessao {
 public:
  explicit Sessao(doc::Documento& d) : doc_(d) {}

  /// Texto digitado e confirmado com Enter. Texto vazio = Enter sozinho (conclui o comando ou repete o último).
  void texto(const std::string& s);
  /// Ponto marcado na planta (já com aderência e modo ortogonal aplicados pela interface, se for o caso).
  void ponto(geo::Vec2 p);
  /// Esc: cancela o comando em andamento.
  void cancelar();

  /// Aviso da linha de comando ("Comando:", "Próximo ponto ou [Fechar]:"...).
  std::string aviso() const;
  bool emComando() const { return !atual_.empty(); }
  const std::string& comandoAtual() const { return atual_; }
  /// Pontos já marcados no comando em andamento (para a interface desenhar o elástico).
  const std::vector<geo::Vec2>& pontos() const { return pts_; }
  /// O elástico deve ligar o último ponto ao cursor?
  bool mostraElastico() const;
  /// Para o comando círculo: o elástico é um círculo com centro no primeiro ponto.
  bool elasticoCircular() const { return atual_ == "circulo" && pts_.size() == 1; }

  bool orto = false;
  bool aderencia = true;
  /// Fuso UTM do desenho, quando ele é georreferenciado: o ID passa a mostrar latitude e longitude.
  std::optional<int> fuso;
  geodesia::Hemisferio hemisferio = geodesia::Hemisferio::Sul;

  /// Mensagens novas para o histórico (a interface as consome).
  std::vector<std::string> consumirMensagens();
  std::vector<Pedido> consumirPedidos();

 private:
  void iniciar(const std::string& id, const std::vector<std::string>& args);
  void concluir();
  void encerrar();
  void escrever(std::string s) { msgs_.push_back(std::move(s)); }
  void pedir(Pedido p) { pedidos_.push_back(p); }
  void aceitarPonto(geo::Vec2 p);
  void relatarDistancia(geo::Vec2 a, geo::Vec2 b);

  doc::Documento& doc_;
  std::string atual_, ultimo_;
  std::vector<geo::Vec2> pts_;
  std::optional<doc::Id> ultimaCriada_;
  std::vector<std::string> msgs_;
  std::vector<Pedido> pedidos_;
};

/// Formata número no padrão brasileiro (vírgula decimal, ponto de milhar).
std::string nf(double v, int casas = 3);

}  // namespace alvs::cmd
