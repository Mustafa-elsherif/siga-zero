#!/bin/sh
# The engine for the browser: a WebAssembly file of its own, with no JavaScript around it. Needs `pip install ziglang`.
set -eu
cd "$(dirname "$0")"
python -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -mcpu=generic+simd128+bulk_memory -std=c++20 -O3 -ffast-math -fno-exceptions -fno-rtti \
  -Wno-psabi -Wl,--strip-all web.cpp -o "${1:-../web/public/engine.wasm}"
