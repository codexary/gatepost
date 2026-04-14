#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
cmake --preset debug
cmake --build --preset debug
valgrind --tool=helgrind --error-exitcode=42 build/debug/test_lock_order --order
