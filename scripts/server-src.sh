#!/usr/bin/env bash
# server-src.sh -- the server's source files for every build that is not Bazel. The client's build uses it too: a client hosts its
# own games (apps/server/src/embed.h).
cat <<'L'
apps/server/src/arcade_server.c
apps/server/src/main.c
packages/arcade/arc_bots.c
packages/arcade/arc_sim.c
packages/simulation/arcade_bot_mod.c
packages/simulation/arcade_ctf_mod.c
packages/simulation/arcade_map_mod.c
packages/simulation/arcade_move_mod.c
packages/simulation/arcade_weapon_mod.c
packages/simulation/interact_falloff_mod.c
packages/simulation/inventory_mod.c
packages/simulation/item_drop_mod.c
packages/simulation/lan_mod.c
packages/simulation/level_mod.c
packages/simulation/paper_fragment_mod.c
packages/simulation/phone_mod.c
packages/simulation/pickup_mod.c
packages/simulation/slide_jump_mod.c
packages/simulation/stat_effects_mod.c
packages/simulation/talent_mod.c
packages/simulation/weapon_mod.c
packages/simulation/xp_award_mod.c
L
