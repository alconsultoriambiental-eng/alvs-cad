#include "alvs/comandos/sessao.hpp"

#include <cmath>
#include <cstdio>

#include "alvs/comandos/entrada.hpp"
#include "alvs/geometria/poligono.hpp"
#include "alvs/texto/texto.hpp"

namespace alvs::cmd {

std::string nf(double v, int casas) {
  if (!std::isfinite(v)) return "–";
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.*f", casas, std::abs(v));
  std::string s(buf);
  for (auto& c : s) if (c == ',') c = '.';
  const size_t ponto = s.find('.');
  std::string inteiro = s.substr(0, ponto), frac = ponto == std::string::npos ? "" : s.substr(ponto + 1);
  std::string agrupado;
  for (size_t i = 0; i < inteiro.size(); ++i) {
    if (i && (inteiro.size() - i) % 3 == 0) agrupado += '.';
    agrupado += inteiro[i];
  }
  std::string r = (v < 0 && std::abs(v) >= 0.5 * std::pow(10.0, -casas) ? "-" : "") + agrupado;
  if (!frac.empty()) r += "," + frac;
  return r;
}

std::vector<std::string> Sessao::consumirMensagens() {
  std::vector<std::string> m;
  m.swap(msgs_);
  return m;
}

std::vector<Pedido> Sessao::consumirPedidos() {
  std::vector<Pedido> p;
  p.swap(pedidos_);
  return p;
}

std::string Sessao::aviso() const {
  const size_t n = pts_.size();
  if (atual_ == "linha") return n == 0 ? "Primeiro ponto:" : (n >= 3 ? "Próximo ponto ou [Fechar] (Enter conclui):" : "Próximo ponto (Enter conclui):");
  if (atual_ == "polilinha") return n == 0 ? "Primeiro ponto:" : (n >= 2 ? "Próximo ponto ou [Fechar] (Enter conclui):" : "Próximo ponto:");
  if (atual_ == "circulo") return n == 0 ? "Centro:" : "Raio (número ou ponto):";
  if (atual_ == "distancia") return n == 0 ? "Primeiro ponto:" : "Segundo ponto:";
  if (atual_ == "coordenada") return "Ponto:";
  if (atual_ == "area") return n < 3 ? "Ponto do contorno:" : "Próximo ponto (Enter calcula):";
  return "Comando:";
}

bool Sessao::mostraElastico() const {
  if (pts_.empty()) return false;
  return atual_ == "linha" || atual_ == "polilinha" || atual_ == "distancia" || atual_ == "area" || atual_ == "circulo";
}

void Sessao::cancelar() {
  if (atual_.empty()) return;
  if (atual_ == "polilinha" && pts_.size() >= 2) {
    escrever("*Cancelado* (a polilinha não foi criada)");
  } else {
    escrever("*Cancelado*");
  }
  encerrar();
}

void Sessao::encerrar() {
  if (!atual_.empty()) ultimo_ = atual_;
  atual_.clear();
  pts_.clear();
}

void Sessao::texto(const std::string& entrada) {
  const std::string s(texto::aparar(entrada));
  if (atual_.empty()) {
    if (s.empty()) {
      if (!ultimo_.empty()) iniciar(ultimo_, {});
      return;
    }
    auto c = resolverComando(s);
    if (!c) {
      escrever("Comando desconhecido: \"" + s + "\". Digite ? para ver a lista.");
      return;
    }
    iniciar(c->id, c->args);
    return;
  }

  if (s.empty()) {
    concluir();
    return;
  }
  const std::string opc = texto::maiusculaSemAcento(s);
  if ((atual_ == "linha" || atual_ == "polilinha") && (opc == "F" || opc == "FECHAR" || opc == "C" || opc == "CLOSE")) {
    if (atual_ == "linha" && pts_.size() >= 3) {
      doc::Entidade e;
      e.g = doc::Linha{pts_.back(), pts_.front()};
      doc_.iniciar("Linha");
      ultimaCriada_ = doc_.adicionar(e);
      doc_.confirmar();
      escrever("Linha fechada.");
      encerrar();
      return;
    }
    if (atual_ == "polilinha" && pts_.size() >= 3) {
      doc::Entidade e;
      e.g = doc::Polilinha{pts_, std::vector<double>(pts_.size(), 0.0), true, 0};
      doc_.iniciar("Polilinha");
      ultimaCriada_ = doc_.adicionar(e);
      doc_.confirmar();
      escrever("Polilinha fechada com " + std::to_string(pts_.size()) + " vértices; área " + nf(geo::area(pts_), 3) + ".");
      encerrar();
      return;
    }
    escrever("São precisos pelo menos 3 pontos para fechar.");
    return;
  }
  if (atual_ == "circulo" && pts_.size() == 1) {
    const double r = numeroDigitado(s);
    if (std::isfinite(r)) {
      if (!(r > 0)) { escrever("O raio precisa ser maior que zero."); return; }
      aceitarPonto(pts_[0] + geo::Vec2{r, 0});
      return;
    }
  }
  const std::optional<geo::Vec2> anterior = pts_.empty() ? std::nullopt : std::optional<geo::Vec2>(pts_.back());
  const auto p = interpretarPonto(s, anterior);
  if (!p.ok) {
    escrever(p.erro);
    return;
  }
  aceitarPonto(p.p);
}

void Sessao::ponto(geo::Vec2 p) {
  if (atual_.empty()) return;
  aceitarPonto(p);
}

void Sessao::iniciar(const std::string& id, const std::vector<std::string>& args) {
  pts_.clear();
  if (id == "zoom") {
    const std::string a = args.empty() ? "E" : args[0];
    if (a == "E" || a == "EXTENSAO" || a == "EXTENTS" || a == "T" || a == "TUDO") pedir(Pedido::ZoomExtensao);
    else if (a == "+") pedir(Pedido::ZoomMais);
    else if (a == "-") pedir(Pedido::ZoomMenos);
    else escrever("Use Z E (enquadrar tudo), Z + ou Z -.");
    ultimo_ = id;
    return;
  }
  if (id == "desfazer") {
    const auto nome = doc_.desfazer();
    escrever(nome.empty() ? "Nada para desfazer." : "Desfeito: " + nome);
    return;
  }
  if (id == "refazer") {
    const auto nome = doc_.refazer();
    escrever(nome.empty() ? "Nada para refazer." : "Refeito: " + nome);
    return;
  }
  if (id == "abrir") { pedir(Pedido::Abrir); return; }
  if (id == "salvar") { pedir(Pedido::Salvar); return; }
  if (id == "aderir") { aderencia = !aderencia; escrever(std::string("Aderência ") + (aderencia ? "ligada." : "desligada.")); return; }
  if (id == "orto") { orto = !orto; escrever(std::string("Modo ortogonal ") + (orto ? "ligado." : "desligado.")); return; }
  if (id == "ajuda") {
    escrever("Comandos:");
    for (const auto& c : comandos()) {
      std::string ap;
      for (const auto& a : c.apelidos) ap += (ap.empty() ? "" : ", ") + a;
      escrever("  " + ap + " — " + c.descricao);
    }
    escrever("Pontos: clique na planta, ou digite x y, @Δx Δy, ou @distância<azimute (ex.: @241,67<94°16'17\" ou @50<N 30° E).");
    return;
  }
  if (id == "apagar") {
    if (ultimaCriada_ && doc_.procurar(*ultimaCriada_)) {
      doc_.remover(*ultimaCriada_);
      ultimaCriada_.reset();
      escrever("Apagado o último objeto desenhado.");
    } else {
      escrever("Nada a apagar. (A seleção de objetos chega na próxima etapa.)");
    }
    return;
  }
  atual_ = id;
}

void Sessao::aceitarPonto(geo::Vec2 p) {
  if (orto && !pts_.empty() && atual_ != "circulo") p = ortogonal(pts_.back(), p);
  if (atual_ == "linha") {
    if (!pts_.empty()) {
      if (geo::quase(pts_.back(), p)) { escrever("O ponto coincide com o anterior."); return; }
      doc::Entidade e;
      e.g = doc::Linha{pts_.back(), p};
      doc_.iniciar("Linha");
      ultimaCriada_ = doc_.adicionar(e);
      doc_.confirmar();
    }
    pts_.push_back(p);
    return;
  }
  if (atual_ == "polilinha" || atual_ == "area") {
    if (!pts_.empty() && geo::quase(pts_.back(), p)) { escrever("O ponto coincide com o anterior."); return; }
    pts_.push_back(p);
    return;
  }
  if (atual_ == "circulo") {
    if (pts_.empty()) { pts_.push_back(p); return; }
    const double r = geo::distancia(pts_[0], p);
    if (!(r > 0)) { escrever("O raio precisa ser maior que zero."); return; }
    doc::Entidade e;
    e.g = doc::Circulo{pts_[0], r};
    doc_.iniciar("Círculo");
    ultimaCriada_ = doc_.adicionar(e);
    doc_.confirmar();
    escrever("Círculo de raio " + nf(r, 3) + ", área " + nf(geo::PI * r * r, 3) + ".");
    encerrar();
    return;
  }
  if (atual_ == "distancia") {
    if (pts_.empty()) { pts_.push_back(p); return; }
    relatarDistancia(pts_[0], p);
    encerrar();
    return;
  }
  if (atual_ == "coordenada") {
    escrever("X (Este) " + nf(p.x, 3) + "   Y (Norte) " + nf(p.y, 3));
    if (fuso) {
      const auto g = geodesia::utmParaGeo(p.x, p.y, *fuso, hemisferio);
      escrever("Latitude " + geo::gms(g.lat, 4) + "   Longitude " + geo::gms(g.lon, 4) + "   (SIRGAS 2000, fuso " + std::to_string(*fuso) + ")");
    }
    encerrar();
    return;
  }
}

void Sessao::relatarDistancia(geo::Vec2 a, geo::Vec2 b) {
  const auto m = medir(a, b);
  if (!(m.dist > 0.0005)) { escrever("Os dois pontos coincidem."); return; }
  const auto r = geo::rumoDe(m.azimute);
  escrever("Distância " + nf(m.dist, 3));
  escrever("Azimute " + geo::gms(m.azimute) + " · rumo " + geo::gms(r.angulo) + " " + r.quadrante);
  escrever("ΔX " + nf(m.dx, 3) + "   ΔY " + nf(m.dy, 3));
}

void Sessao::concluir() {
  if (atual_ == "polilinha") {
    if (pts_.size() >= 2) {
      doc::Entidade e;
      e.g = doc::Polilinha{pts_, std::vector<double>(pts_.size(), 0.0), false, 0};
      doc_.iniciar("Polilinha");
      ultimaCriada_ = doc_.adicionar(e);
      doc_.confirmar();
      escrever("Polilinha com " + std::to_string(pts_.size()) + " vértices, comprimento " + nf(geo::perimetro(pts_, false), 3) + ".");
    }
  } else if (atual_ == "area") {
    if (pts_.size() >= 3) {
      escrever("Área " + nf(geo::area(pts_), 3) + "   Perímetro " + nf(geo::perimetro(pts_), 3));
    } else {
      escrever("São precisos pelo menos 3 pontos para medir área.");
    }
  }
  encerrar();
}

}  // namespace alvs::cmd
