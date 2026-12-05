#include "alvs/arquivos/svg.hpp"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <vector>

#include "alvs/documento/cores.hpp"
#include "alvs/documento/operacoes.hpp"
#include "alvs/texto/texto.hpp"

namespace alvs::svg {
namespace {

std::string num(double v) { return texto::formatar(v, 3); }

std::string escapar(const std::string& s) {
  std::string r;
  r.reserve(s.size());
  for (char c : s) {
    switch (c) {
      case '&': r += "&amp;"; break;
      case '<': r += "&lt;"; break;
      case '>': r += "&gt;"; break;
      case '"': r += "&quot;"; break;
      default: r += c;
    }
  }
  return r;
}

std::string hex(doc::Rgb c) {
  char b[8];
  std::snprintf(b, sizeof b, "#%02x%02x%02x", c.r, c.g, c.b);
  return b;
}

}  // namespace

std::string gravar(const doc::Documento& d, const folha::Enquadramento& e, const Opcoes& o) {
  const double W = e.folha.largura, H = e.folha.altura;
  // No papel do SVG o y cresce para baixo: inverte em relação ao desenho.
  auto P = [&](geo::Vec2 p) {
    const geo::Vec2 q = e.papel(p);
    return geo::Vec2{q.x, H - q.y};
  };

  std::string s;
  s += "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
  s += "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + num(W) + "mm\" height=\"" + num(H) + "mm\" viewBox=\"0 0 " +
       num(W) + " " + num(H) + "\">\n";
  s += "<!-- ALVS CAD: folha " + e.folha.nome + ", escala 1:" + texto::formatar(e.escalaN(), 2) + " (desenho em metros) -->\n";
  if (o.fundoBranco) s += "<rect width=\"" + num(W) + "\" height=\"" + num(H) + "\" fill=\"#ffffff\"/>\n";

  // Agrupa por camada, na ordem alfabética das camadas e na ordem do documento dentro de cada uma.
  std::map<std::string, std::vector<const doc::Entidade*>> porCamada;
  for (const auto& ent : d.entidades()) porCamada[ent.camada].push_back(&ent);

  for (const auto& [nome, lista] : porCamada) {
    const doc::Camada* cam = d.camada(nome);
    if (cam && !cam->visivel) continue;
    s += "<g id=\"camada-" + escapar(nome) + "\" fill=\"none\" stroke-width=\"" + num(o.espessura) +
         "\" stroke-linecap=\"round\" stroke-linejoin=\"round\">\n";
    for (const doc::Entidade* ent : lista) {
      const int indice = ent->cor == doc::COR_DA_CAMADA ? (cam ? cam->cor : 7) : ent->cor;
      const std::string cor = hex(doc::corAci(indice, o.fundoBranco));
      if (const auto* t = std::get_if<doc::Texto>(&ent->g)) {
        const geo::Vec2 q = P(t->p);
        s += "<text x=\"" + num(q.x) + "\" y=\"" + num(q.y) + "\" font-family=\"Arial, Helvetica, sans-serif\" font-size=\"" +
             num(t->altura * e.mmPorUnidade * 1.4) + "\" fill=\"" + cor + "\" stroke=\"none\"";
        // Altura do DXF é a das maiúsculas; o tamanho da fonte é cerca de 1,4 vez maior.
        if (t->rotacao != 0) s += " transform=\"rotate(" + num(-t->rotacao) + " " + num(q.x) + " " + num(q.y) + ")\"";
        s += ">" + escapar(t->conteudo) + "</text>\n";
        continue;
      }
      if (const auto* c = std::get_if<doc::Circulo>(&ent->g)) {
        const geo::Vec2 q = P(c->c);
        s += "<circle cx=\"" + num(q.x) + "\" cy=\"" + num(q.y) + "\" r=\"" + num(c->r * e.mmPorUnidade) + "\" stroke=\"" + cor + "\"/>\n";
        continue;
      }
      if (const auto* p = std::get_if<doc::Ponto>(&ent->g)) {
        const geo::Vec2 q = P(p->p);
        s += "<circle cx=\"" + num(q.x) + "\" cy=\"" + num(q.y) + "\" r=\"" + num(o.espessura) + "\" fill=\"" + cor + "\" stroke=\"none\"/>\n";
        continue;
      }
      for (const auto& parte : doc::tracado(ent->g)) {
        if (parte.size() < 2) continue;
        s += "<polyline points=\"";
        for (size_t i = 0; i < parte.size(); ++i) {
          const geo::Vec2 q = P(parte[i]);
          if (i) s += ' ';
          s += num(q.x) + "," + num(q.y);
        }
        s += "\" stroke=\"" + cor + "\"/>\n";
      }
    }
    s += "</g>\n";
  }
  s += "</svg>\n";
  return s;
}

bool gravarArquivo(const std::string& caminho, const doc::Documento& d, const folha::Enquadramento& e, const Opcoes& o,
                   std::string* erro) {
  std::ofstream f(caminho, std::ios::binary);
  if (!f) {
    if (erro) *erro = "Não foi possível criar o arquivo " + caminho;
    return false;
  }
  const std::string s = gravar(d, e, o);
  f.write(s.data(), std::streamsize(s.size()));
  if (!f) {
    if (erro) *erro = "Falha ao gravar " + caminho;
    return false;
  }
  return true;
}

}  // namespace alvs::svg
