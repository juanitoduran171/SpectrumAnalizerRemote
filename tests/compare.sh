#!/bin/sh
# Necesita clang: el código original usa extensiones de MSVC.
set -e
cd "$(dirname "$0")"
out=$(mktemp -d)
clang++ -std=c++17 -O2 -w -fms-extensions -fdelayed-template-parsing \
    -Ishim -Ioriginal compare.cpp -o "$out/compare"
"$out/compare"
