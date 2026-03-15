#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
# Compile this version with ThreadSanitizer or inspect signal-handler calls:
# printf takes stdio locks and is not permitted inside an async signal handler.
rg -n 'printf\("signal|on_signal' gated/main.c
