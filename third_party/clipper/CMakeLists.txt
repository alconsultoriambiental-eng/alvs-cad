# Clipper 6.4.2 (Angus Johnson, Boost Software License 1.0): operações entre polígonos e offset.
# Compilado sem os avisos do projeto (o código é de terceiros e não se altera).

add_library(alvs_clipper STATIC clipper.cpp)
set_target_properties(alvs_clipper PROPERTIES COMPILE_OPTIONS "" POSITION_INDEPENDENT_CODE ON)
target_include_directories(alvs_clipper PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
  target_compile_options(alvs_clipper PRIVATE /w /utf-8)
else()
  target_compile_options(alvs_clipper PRIVATE -w)
endif()
