#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
cmake --preset tsan
cmake --build --preset tsan
TSAN_OPTIONS="halt_on_error=1" build/tsan/test_admission
