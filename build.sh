#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
compiler="${CXX:-c++}"
flags=(-std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 -Iinclude)
"$compiler" "${flags[@]}" src/core.cpp src/catalog.cpp src/inspect.cpp -o build/camo_inspect
"$compiler" "${flags[@]}" src/core.cpp src/catalog.cpp tests/core_tests.cpp -o build/camo_tests
./build/camo_tests
