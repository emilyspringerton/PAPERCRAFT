#!/usr/bin/env bash
# fetch_deps.sh -- pinned third-party sources for the Android build (cloned, never committed). SDL2 brings its own activity, the
# only Java in the APK; gl4es turns the client's fixed-function GL into GLES2. The same pins as SHANKPIT/android-og.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p third_party/inc/SDL2
[ -d third_party/SDL2 ] || git clone -q --depth 1 --branch release-2.30.9 https://github.com/libsdl-org/SDL.git third_party/SDL2
if [ ! -d third_party/gl4es ]; then
    git clone -q https://github.com/ptitSeb/gl4es.git third_party/gl4es
    git -C third_party/gl4es checkout -q 8b1a3da5d2331d0f88b70be25963182d46eed857
fi
cp -f third_party/SDL2/include/*.h third_party/inc/SDL2/     # the client includes <SDL2/SDL.h>
echo "deps ready in $(pwd)/third_party"
