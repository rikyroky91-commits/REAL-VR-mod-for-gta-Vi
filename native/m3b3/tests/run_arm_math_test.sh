#!/bin/bash
# Host test of the VR hands (sense.inc's gestures, ik.inc's arms). Needs a C++17 compiler: CXX, else c++.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
${CXX:-c++} -std=c++17 -O2 -mavx2 -Wall -Wextra -Wno-unused-function -Wno-unused-variable -Wno-unused-parameter \
  -Wno-missing-field-initializers -o "$B/t" "$HERE/arm_math_test.cpp"
"$B/t"
