#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
command=${1:-}
preset=${2:-debug}
image=gatepost-build:current
case "$command" in
 build-image) docker build -f Dockerfile.build -t "$image" . ;;
 build|test|shell)
   docker image inspect "$image" >/dev/null 2>&1 || docker build -f Dockerfile.build -t "$image" .
   case "$command" in
     build)
       exec docker run --rm -v "$PWD:/src" -w /src "$image" sh -c \
         "cmake --preset $preset && cmake --build --preset $preset" ;;
     test)
       exec docker run --rm --security-opt seccomp=unconfined \
         -v "$PWD:/src" -w /src "$image" sh -c \
         "cmake --preset $preset && cmake --build --preset $preset && \
          ctest --preset $preset --output-on-failure" ;;
     shell)
       exec docker run --rm -it --cap-add=SYS_PTRACE \
         --security-opt seccomp=unconfined -v "$PWD:/src" -w /src "$image" sh ;;
   esac ;;
 *) echo 'usage: scripts/dev.sh build-image|build|test|shell [debug|release|asan|tsan]' >&2; exit 2 ;;
esac
