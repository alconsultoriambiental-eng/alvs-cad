# SQLite 3.53.2 (amálgama oficial, domínio público): base do GeoPackage.
# Compilado sem os avisos do projeto (o código é de terceiros e não se altera).

add_library(alvs_sqlite STATIC sqlite3.c)
set_target_properties(alvs_sqlite PROPERTIES COMPILE_OPTIONS "" POSITION_INDEPENDENT_CODE ON)
target_include_directories(alvs_sqlite PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(alvs_sqlite PRIVATE
  SQLITE_OMIT_LOAD_EXTENSION
  SQLITE_THREADSAFE=1
  SQLITE_DQS=0
  SQLITE_DEFAULT_MEMSTATUS=0
  SQLITE_OMIT_DEPRECATED
  SQLITE_ENABLE_RTREE)
if(MSVC)
  target_compile_options(alvs_sqlite PRIVATE /w /utf-8)
else()
  target_compile_options(alvs_sqlite PRIVATE -w)
endif()
find_package(Threads REQUIRED)
target_link_libraries(alvs_sqlite PUBLIC Threads::Threads)
if(UNIX)
  target_link_libraries(alvs_sqlite PUBLIC m)
endif()
