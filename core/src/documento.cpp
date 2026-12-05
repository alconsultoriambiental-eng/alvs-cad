#include "alvs/documento/documento.hpp"

#include <cmath>

namespace alvs::doc {
namespace {

template <class... Ts>
struct Visita : Ts... {
  using Ts::operator()...;
};
template <class... Ts>
Visita(Ts...) -> Visita<Ts...>;

/// O ângulo a (graus) está dentro do arco anti-horário de a0 a a1?
bool anguloNoArco(double a, double a0, double a1) {
  auto norm = [](double x) { x = std::fmod(x, 360.0); return x < 0 ? x + 360 : x; };
  a = norm(a); a0 = norm(a0); a1 = norm(a1);
  return a0 <= a1 ? (a >= a0 && a <= a1) : (a >= a0 || a <= a1);
}

}  // namespace

geo::Caixa caixa(const Geometria& g) {
  geo::Caixa c;
  std::visit(Visita{
                 [&](const Ponto& p) { c.incluir(p.p); },
                 [&](const Linha& l) { c.incluir(l.a); c.incluir(l.b); },
                 [&](const Polilinha& pl) {
                   for (auto& v : pl.v) c.incluir(v);
                   // Trechos curvos podem passar além dos vértices: inclui o círculo de cada um (aproximação segura).
                   for (size_t i = 0; i < pl.bulge.size() && i < pl.v.size(); ++i) {
                     if (pl.bulge[i] == 0) continue;
                     const size_t j = (i + 1) % pl.v.size();
                     if (j == 0 && !pl.fechada) continue;
                     const double corda = geo::distancia(pl.v[i], pl.v[j]);
                     const double sagitta = std::abs(pl.bulge[i]) * corda / 2;
                     const geo::Vec2 m = (pl.v[i] + pl.v[j]) * 0.5;
                     c.incluir(m - geo::Vec2{sagitta + corda / 2, sagitta + corda / 2});
                     c.incluir(m + geo::Vec2{sagitta + corda / 2, sagitta + corda / 2});
                   }
                 },
                 [&](const Circulo& ci) { c.incluir(ci.c - geo::Vec2{ci.r, ci.r}); c.incluir(ci.c + geo::Vec2{ci.r, ci.r}); },
                 [&](const Arco& a) {
                   auto pt = [&](double ang) { return a.c + geo::Vec2{std::cos(geo::rad(ang)), std::sin(geo::rad(ang))} * a.r; };
                   c.incluir(pt(a.anguloInicial));
                   c.incluir(pt(a.anguloFinal));
                   for (double q : {0.0, 90.0, 180.0, 270.0})
                     if (anguloNoArco(q, a.anguloInicial, a.anguloFinal)) c.incluir(pt(q));
                 },
                 [&](const Texto& t) {
                   // Estimativa: largura de 0,6 × altura por caractere, girada.
                   const double w = 0.6 * t.altura * double(t.conteudo.size());
                   const double r = geo::rad(t.rotacao);
                   for (geo::Vec2 q : {geo::Vec2{0, 0}, geo::Vec2{w, 0}, geo::Vec2{w, t.altura}, geo::Vec2{0, t.altura}})
                     c.incluir(t.p + geo::girar(q, r));
                 },
             },
             g);
  return c;
}

std::vector<geo::Vec2> pontosNotaveis(const Geometria& g) {
  std::vector<geo::Vec2> out;
  std::visit(Visita{
                 [&](const Ponto& p) { out.push_back(p.p); },
                 [&](const Linha& l) { out.push_back(l.a); out.push_back(l.b); out.push_back((l.a + l.b) * 0.5); },
                 [&](const Polilinha& pl) { out.insert(out.end(), pl.v.begin(), pl.v.end()); },
                 [&](const Circulo& ci) { out.push_back(ci.c); },
                 [&](const Arco& a) {
                   out.push_back(a.c);
                   out.push_back(a.c + geo::Vec2{std::cos(geo::rad(a.anguloInicial)), std::sin(geo::rad(a.anguloInicial))} * a.r);
                   out.push_back(a.c + geo::Vec2{std::cos(geo::rad(a.anguloFinal)), std::sin(geo::rad(a.anguloFinal))} * a.r);
                 },
                 [&](const Texto& t) { out.push_back(t.p); },
             },
             g);
  return out;
}

const char* nomeTipo(const Geometria& g) {
  static const char* nomes[] = {"Ponto", "Linha", "Polilinha", "Círculo", "Arco", "Texto"};
  return nomes[g.index()];
}

Documento::Documento() { camadas_["0"] = Camada{"0", 7, true, false}; }

const Entidade* Documento::procurar(Id id) const {
  auto it = indice_.find(id);
  return it == indice_.end() ? nullptr : &ents_[it->second];
}

const Camada* Documento::camada(const std::string& nome) const {
  auto it = camadas_.find(nome);
  return it == camadas_.end() ? nullptr : &it->second;
}

geo::Caixa Documento::extensao() const {
  geo::Caixa c;
  for (const auto& e : ents_) c.incluir(caixa(e.g));
  for (const auto& i : imagens_)
    if (i.visivel) c.incluir(i.extensao());
  return c;
}

void Documento::adicionarImagem(ImagemFundo i) {
  imagens_.push_back(std::move(i));
  ++revisao_;
}

bool Documento::removerImagem(size_t indice) {
  if (indice >= imagens_.size()) return false;
  imagens_.erase(imagens_.begin() + long(indice));
  ++revisao_;
  return true;
}

void Documento::prepararIndice() const {
  // Muitos objetos caíram na lista dos grandes (o desenho mudou de escala desde a construção): reconstrói.
  if (espacialOk_ && espacial_.grandes() > 1024 && espacial_.grandes() * 8 > espacial_.tamanho()) espacialOk_ = false;
  if (espacialOk_) return;
  std::vector<std::pair<Id, geo::Caixa>> objs;
  objs.reserve(ents_.size());
  for (const auto& e : ents_) objs.emplace_back(e.id, caixa(e.g));
  espacial_.construir(objs);
  espacialOk_ = true;
}

void Documento::naRegiao(const geo::Caixa& regiao, const std::function<void(const Entidade&)>& f) const {
  prepararIndice();
  espacial_.consultar(regiao, [&](IndiceEspacial::Id id) {
    if (const Entidade* e = procurar(id)) f(*e);
  });
}

void Documento::iniciar(std::string nome) {
  if (aberta_) confirmar();
  aberta_ = Transacao{std::move(nome), {}};
}

void Documento::confirmar() {
  if (!aberta_) return;
  if (!aberta_->mudancas.empty()) {
    feitas_.push_back(std::move(*aberta_));
    desfeitas_.clear();
    if (feitas_.size() > limite_) feitas_.erase(feitas_.begin(), feitas_.begin() + long(feitas_.size() - limite_));
  }
  aberta_.reset();
}

void Documento::cancelar() {
  if (!aberta_) return;
  for (auto it = aberta_->mudancas.rbegin(); it != aberta_->mudancas.rend(); ++it) aplicar(it->id, it->antes);
  aberta_.reset();
}

void Documento::garantirTransacao(bool& abriAqui, const char* nome) {
  abriAqui = !aberta_;
  if (abriAqui) iniciar(nome);
}

void Documento::registrar(Id id, std::optional<Entidade> antes, std::optional<Entidade> depois) {
  // Várias mudanças no mesmo objeto dentro da transação: guarda o primeiro "antes" e o último "depois".
  for (auto& m : aberta_->mudancas) {
    if (m.id == id) { m.depois = std::move(depois); return; }
  }
  aberta_->mudancas.push_back({id, std::move(antes), std::move(depois)});
}

void Documento::aplicar(Id id, const std::optional<Entidade>& estado) {
  ++revisao_;
  if (espacialOk_) {
    if (estado) espacial_.inserir(id, caixa(estado->g));  // inserir já tira a posição antiga
    else espacial_.remover(id);
  }
  // Desfazer pode trazer de volta um objeto de uma camada que foi limpa (LIMPARCAMADAS): ela volta a existir.
  if (estado && !camadas_.count(estado->camada)) camadas_[estado->camada] = Camada{estado->camada, 7, true, false};
  auto it = indice_.find(id);
  if (estado) {
    if (it != indice_.end()) {
      ents_[it->second] = *estado;
    } else {
      indice_[id] = ents_.size();
      ents_.push_back(*estado);
    }
  } else if (it != indice_.end()) {
    // Remoção em O(1): o último ocupa o lugar do removido.
    const size_t pos = it->second;
    indice_.erase(it);
    if (pos != ents_.size() - 1) {
      ents_[pos] = std::move(ents_.back());
      indice_[ents_[pos].id] = pos;
    }
    ents_.pop_back();
  }
}

Id Documento::adicionar(Entidade e) {
  bool abri;
  garantirTransacao(abri, "Adicionar");
  e.id = proximoId_++;
  if (!camadas_.count(e.camada)) camadas_[e.camada] = Camada{e.camada, 7, true, false};
  const Id id = e.id;
  registrar(id, std::nullopt, e);
  aplicar(id, e);
  if (abri) confirmar();
  return id;
}

Id Documento::carregar(Entidade e) {
  e.id = proximoId_++;
  if (!camadas_.count(e.camada)) camadas_[e.camada] = Camada{e.camada, 7, true, false};
  indice_[e.id] = ents_.size();
  ents_.push_back(std::move(e));
  ++revisao_;
  espacialOk_ = false;  // carga em massa: o índice é refeito de uma vez na próxima consulta
  return ents_.back().id;
}

bool Documento::remover(Id id) {
  const Entidade* atual = procurar(id);
  if (!atual) return false;
  bool abri;
  garantirTransacao(abri, "Apagar");
  registrar(id, *atual, std::nullopt);
  aplicar(id, std::nullopt);
  if (abri) confirmar();
  return true;
}

bool Documento::substituir(Id id, Geometria g) {
  const Entidade* atual = procurar(id);
  if (!atual) return false;
  bool abri;
  garantirTransacao(abri, "Alterar");
  Entidade novo = *atual;
  novo.g = std::move(g);
  registrar(id, *atual, novo);
  aplicar(id, novo);
  if (abri) confirmar();
  return true;
}

bool Documento::mudarPropriedades(Id id, const std::string& camada, int cor) {
  const Entidade* atual = procurar(id);
  if (!atual) return false;
  if (atual->camada == camada && atual->cor == cor) return true;
  bool abri;
  garantirTransacao(abri, "Propriedades");
  Entidade novo = *atual;
  novo.camada = camada;
  novo.cor = cor;
  if (!camadas_.count(camada)) camadas_[camada] = Camada{camada, 7, true, false};
  registrar(id, *atual, novo);
  aplicar(id, novo);
  if (abri) confirmar();
  return true;
}

void Documento::definirCamada(const Camada& c) {
  camadas_[c.nome] = c;
  ++revisao_;
}

bool Documento::removerCamada(const std::string& nome) {
  if (nome == "0" || !camadas_.count(nome)) return false;
  for (const auto& e : ents_)
    if (e.camada == nome) return false;
  camadas_.erase(nome);
  ++revisao_;
  return true;
}

void Documento::limpar() {
  ents_.clear();
  indice_.clear();
  camadas_.clear();
  imagens_.clear();
  camadas_["0"] = Camada{"0", 7, true, false};
  aberta_.reset();
  feitas_.clear();
  desfeitas_.clear();
  proximoId_ = 1;
  ++revisao_;
  espacial_.limpar();
  espacialOk_ = false;
}

std::string Documento::desfazer() {
  if (aberta_) cancelar();
  if (feitas_.empty()) return {};
  Transacao t = std::move(feitas_.back());
  feitas_.pop_back();
  for (auto it = t.mudancas.rbegin(); it != t.mudancas.rend(); ++it) aplicar(it->id, it->antes);
  std::string nome = t.nome;
  desfeitas_.push_back(std::move(t));
  return nome;
}

std::string Documento::refazer() {
  if (aberta_) cancelar();
  if (desfeitas_.empty()) return {};
  Transacao t = std::move(desfeitas_.back());
  desfeitas_.pop_back();
  for (const auto& m : t.mudancas) aplicar(m.id, m.depois);
  std::string nome = t.nome;
  feitas_.push_back(std::move(t));
  return nome;
}

}  // namespace alvs::doc
