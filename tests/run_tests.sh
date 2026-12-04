#!/usr/bin/env bash
# Run every test: C unit tests for the reference, then the assembly tests
# (which run src/grid_popper.s on the MustyV core and save screenshots).
set -euo pipefail
cd "$(dirname "$0")/.."

CC="${CC:-$(command -v clang || command -v cc)}"
BUILD="$(mktemp -d)"
trap 'rm -rf "$BUILD"' EXIT

echo "== C unit tests (reference/grid.c) =="
"$CC" -std=c99 -Wall -Wextra -Werror -o "$BUILD/test_grid_reference" tests/c/test_grid_reference.c
"$BUILD/test_grid_reference"

echo
echo "== Assembly tests (src/grid_popper.s on the MustyV core) =="
node --test tests/asm/grid_popper.test.js
