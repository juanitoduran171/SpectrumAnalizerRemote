cmake_minimum_required (VERSION 3.18)
project (sevenphases C CXX)
# La red y el dibujo son los mismos archivos que usa la app del iPad; el
# análisis del micrófono, el mismo motor que usa el plugin.
set (REPO ${CMAKE_CURRENT_SOURCE_DIR}/../../../../..)
set (SHARED ${REPO}/ipad)
add_library (sevenphases SHARED jni.c mic.cpp ${SHARED}/server.c ${SHARED}/scene.c)
target_include_directories (sevenphases PRIVATE ${SHARED} ${REPO}/plugin/src)
target_compile_features (sevenphases PRIVATE cxx_std_17)
target_compile_options (sevenphases PRIVATE -Wall -O2)
target_link_libraries (sevenphases GLESv2 m)
