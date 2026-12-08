set(CMAKE_AUTOMOC ON)

qt_add_executable(alvs_cad
  main.cpp
  janela.cpp
  janela.hpp
  planta.cpp
  planta.hpp
  exportar.cpp
  exportar.hpp
  dialogo_exportar.cpp
  dialogo_exportar.hpp
  imagens.cpp
  imagens.hpp
  aprender.cpp
  aprender.hpp
  faixa.cpp
  faixa.hpp
  paleta_camadas.cpp
  vista3d.cpp
  vista3d.hpp
  paleta_camadas.hpp
  paleta_propriedades.cpp
  paleta_propriedades.hpp
)

target_link_libraries(alvs_cad PRIVATE alvs_core Qt6::Widgets)

set_target_properties(alvs_cad PROPERTIES
  OUTPUT_NAME "ALVS CAD"
  WIN32_EXECUTABLE ON
  MACOSX_BUNDLE ON
  MACOSX_BUNDLE_BUNDLE_NAME "ALVS CAD"
  MACOSX_BUNDLE_GUI_IDENTIFIER "br.com.alvs.cad"
  MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)

install(TARGETS alvs_cad
  BUNDLE DESTINATION .
  RUNTIME DESTINATION bin)
