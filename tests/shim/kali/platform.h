// Lo mínimo para compilar el analizador original con clang en Linux.
#pragma once
#include <cstddef>
#include <cstdlib>
#include <cstring>
#define inline_ inline
#define restrict_ __restrict
#define noalias_
#define align_(x) __attribute__ ((aligned (x)))
