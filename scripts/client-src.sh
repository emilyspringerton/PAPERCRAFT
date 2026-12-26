#!/usr/bin/env bash
# client-src.sh -- the native client's source files, one list for every build that is not Bazel (CI's gcc and mingw, and
# android/CMakeLists.txt). Paths are relative to the repo root; build with -DPC_SERVER_EMBED (the client hosts its own games, so the
# server is in it). Android adds its own platform files.
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
{ cat <<'L'
apps/client/src/arcade.c
apps/client/src/lan.c
apps/client/src/main.c
apps/client/src/menu.c
apps/client/src/touch.c
packages/arcade/arc_client.c
packages/simulation/touch_mod.c
L
bash "$here/server-src.sh"; } | sort -u
