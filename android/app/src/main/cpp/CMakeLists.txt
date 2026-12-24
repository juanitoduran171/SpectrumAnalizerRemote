cmake_minimum_required (VERSION 3.18)
project (sevenphases C)
# La red y el dibujo son los mismos archivos que usa la app del iPad.
set (SHARED ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../ipad)
add_library (sevenphases SHARED jni.c ${SHARED}/server.c ${SHARED}/scene.c)
target_include_directories (sevenphases PRIVATE ${SHARED})
target_compile_options (sevenphases PRIVATE -Wall -O2)
target_link_libraries (sevenphases GLESv2 m)
