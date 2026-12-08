# Núcleo do ALVS CAD: geometria, geodésia, entrada de comandos, documento e arquivos.
# Sem Qt e sem bibliotecas de sistema (só o SQLite embutido, para o GeoPackage):
# serve ao aplicativo, aos testes e às ferramentas.

add_library(alvs_core STATIC
  src/analitica.cpp
  src/poligono.cpp
  src/utm.cpp
  src/entrada.cpp
  src/sessao.cpp
  src/faixa.cpp
  src/edificacao.cpp
  src/modelo3d.cpp
  src/texto.cpp
  src/documento.cpp
  src/indice.cpp
  src/operacoes.cpp
  src/aparar.cpp
  src/hachura.cpp
  src/aderencia.cpp
  src/alcas.cpp
  src/cotas.cpp
  src/licoes.cpp
  src/cores.cpp
  src/folha.cpp
  src/svg.cpp
  src/georef.cpp
  src/json.cpp
  src/gis_importar.cpp
  src/gis_exportar.cpp
  src/gpkg.cpp
  src/zip.cpp
  src/projeto.cpp
  src/dxf.cpp
  src/memorial.cpp
  src/pontos.cpp
  src/tin.cpp
  src/landxml.cpp
  src/recorte.cpp
)

target_include_directories(alvs_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(alvs_core PUBLIC cxx_std_20)
set_target_properties(alvs_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(alvs_core PRIVATE alvs_sqlite alvs_clipper)
