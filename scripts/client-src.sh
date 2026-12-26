#!/usr/bin/env bash
# client-src.sh -- the native client's source files, one list for every build that is not Bazel (CI's gcc and mingw, and
# android/CMakeLists.txt). Paths are relative to the repo root. Android adds its own platform files.
cat <<'L'
apps/client/src/main.c
apps/client/src/touch.c
packages/simulation/paper_fragment_mod.c
packages/simulation/touch_mod.c
L
