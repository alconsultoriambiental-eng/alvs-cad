cmake_minimum_required(VERSION 3.21)

project(ALVS_CAD
  VERSION 0.1.0
  DESCRIPTION "ALVS CAD: CAD desktop com civil, GIS e conferência"
  LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de compilação" FORCE)
endif()

option(ALVS_TESTES "Compilar os testes do núcleo" ON)
option(ALVS_APP "Compilar o aplicativo desktop (precisa do Qt 6)" ON)
option(ALVS_FERRAMENTAS "Compilar as ferramentas de medição de desempenho" ON)

if(MSVC)
  add_compile_options(/W4 /utf-8 /permissive-)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_subdirectory(third_party/sqlite)
add_subdirectory(third_party/clipper)
add_subdirectory(core)

if(ALVS_TESTES)
  enable_testing()
  add_subdirectory(tests)
endif()

if(ALVS_FERRAMENTAS)
  add_subdirectory(ferramentas)
endif()

if(ALVS_APP)
  find_package(Qt6 6.4 QUIET COMPONENTS Widgets)
  if(Qt6_FOUND)
    add_subdirectory(app)
  else()
    message(STATUS "Qt 6 não encontrado: o aplicativo não será compilado (o núcleo e os testes sim).")
  endif()
endif()
