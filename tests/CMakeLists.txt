add_executable(alvs_testes
  main.cpp
  test_analitica.cpp
  test_poligono.cpp
  test_utm.cpp
  test_entrada.cpp
  test_sessao.cpp
  test_texto.cpp
  test_documento.cpp
  test_dxf.cpp
  test_operacoes.cpp
  test_edicao.cpp
  test_saida.cpp
  test_georef.cpp
  test_gis.cpp
  test_gis_exportar.cpp
  test_zip.cpp
  test_projeto.cpp
  test_aparar.cpp
  test_gpkg.cpp
  test_aderencia.cpp
  test_licoes.cpp
  test_alcas.cpp
  test_camadas.cpp
  test_matriz.cpp
  test_cotas.cpp
  test_quebrar.cpp
  test_hachura.cpp
  test_cantos_pl.cpp
  test_memorial.cpp
  test_pontos.cpp
  test_tin.cpp
  test_landxml.cpp
  test_dxf_hachura.cpp
)
target_link_libraries(alvs_testes PRIVATE alvs_core)
target_compile_definitions(alvs_testes PRIVATE ALVS_DADOS_TESTE="${CMAKE_CURRENT_SOURCE_DIR}/dados")
add_test(NAME nucleo COMMAND alvs_testes)
