#!/usr/bin/env bash
# Builds the PengVIn version and tries it against a fake title
set -euo pipefail
cd -- "$(dirname -- "$0")"
./build.sh
mkdir -p build
g++ -std=c++20 -O1 -g -Wall -Wextra -Isource/pengvin -Isource/plugin source/tests/loadtest.cpp -o build/loadtest -ldl -pthread
./build/loadtest "$PWD/compiled/rtc/librtc.so"
