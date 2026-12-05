#pragma once
// Peças internas da importação e exportação de GIS, compartilhadas entre os formatos
// (Shapefile, GeoJSON, KML/KMZ e GeoPackage). Não faz parte da interface pública do núcleo.

#include <memory>
#include <string>
#include <vector>

#include "alvs/documento/documento.hpp"
#include "alvs/gis/exportar.hpp"
#include "alvs/gis/importar.hpp"

namespace alvs::gis::interno {

// ------------------------------------------------------------------ importação

/// Feição bruta, antes da conversão de coordenadas.
struct Feicao {
  enum Tipo { Ponto, Linha, Anel } tipo = Linha;  // Anel = contorno fechado de polígono
  std::vector<geo::Vec2> pts;
  double z = 0;
  const doc::Atributos* atributos = nullptr;  // compartilhado pelas partes de uma mesma feição
  std::string camada;                         // vazio = a camada do relatório
};

struct Coleta {
  std::vector<Feicao> partes;
  std::vector<std::unique_ptr<doc::Atributos>> atributos;
  size_t feicoes = 0, ignoradas = 0;
  const doc::Atributos* novos(doc::Atributos a) {
    atributos.push_back(std::make_unique<doc::Atributos>(std::move(a)));
    return atributos.back().get();
  }
};

enum class Sistema { Geografico, Projetado, Desconhecido };

/// Converte latitude e longitude para UTM (se for o caso) e anota no relatório o fuso usado.
void converter(Coleta& c, Sistema s, const Opcoes& o, Relatorio& r);
/// Cria os objetos no documento numa transação só.
void inserir(const Coleta& c, doc::Documento& d, Relatorio& r);
/// converter + inserir.
void gravar(Coleta& c, Sistema s, doc::Documento& d, const Opcoes& o, Relatorio& r);

// ------------------------------------------------------------------ exportação

/// Uma feição pronta para sair: tipo, partes (em UTM) e atributos (camada primeiro).
struct Saida {
  enum Tipo { Ponto, Linha, Poligono } tipo;
  std::vector<geo::Vec2> pts;
  double z = 0;
  doc::Atributos atr;
  std::string nome;
};

std::vector<Saida> coletar(const doc::Documento& d, const OpcoesExportacao& o, RelatorioExportacao& r);
/// WKT (ESRI/OGC 1) do SIRGAS 2000 / UTM.
std::string wktUtm(int fuso, geodesia::Hemisferio h);

}  // namespace alvs::gis::interno
