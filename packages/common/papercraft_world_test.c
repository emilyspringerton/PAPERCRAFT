/* papercraft_world_test.c -- pw_world_fill_construct (card #484): the CONSTRUCT level's slab + cube, hand-derived. */
#include <stdio.h>
#include "papercraft_world.h"

static int g_failures = 0;
static void check(int cond, const char *what) { printf("%s %s\n", cond ? "PASS" : "FAIL", what); if (!cond) g_failures++; }

static PwWorld w;

int main(void) {
    pw_world_fill_construct(&w);
    int all_loaded = 1;
    for (int i = 0; i < PW_GRID_CHUNKS; i++) all_loaded &= w.loaded[i];
    check(all_loaded, "every chunk of the 3x3 grid is loaded");
    check(w.chunks[pw_world_index(1, 1)].block_count == 256, "an outer chunk is a bare 16x16 slab (256 blocks)");
    check(w.chunks[pw_world_index(0, 0)].block_count == 256 + 8, "the origin chunk is the slab plus the 2x2x2 cube (8 blocks)");
    int y;
    check(pw_world_ground_height_at(&w, 8, 8, &y) && y == 65, "the server's spawn column (8,8) stands on Y 65, the city's own standing height");
    check(pw_world_ground_height_at(&w, -16, -16, &y) && y == 65, "far corner -16,-16 is ground");
    check(pw_world_ground_height_at(&w, 31, 31, &y) && y == 65, "far corner 31,31 is ground");
    check(!pw_world_ground_height_at(&w, 32, 0, &y), "past the grid there is no ground (same freeze-at-last-Y contract as the city)");
    check(pw_world_ground_height_at(&w, 0, 0, &y) && y == 67, "the cube's top is Y 67 (blocks at Y 65,66)");
    check(pw_world_ground_height_at(&w, 1, 1, &y) && y == 67, "the cube covers x/z 0..1");
    check(pw_world_ground_height_at(&w, 2, 0, &y) && y == 65, "x=2 is back to ground");
    check(pw_world_ground_height_at(&w, 4, 0, &y) && y == 65, "SHANKPIT's construct spawner column (4,0) is open ground");
    printf(g_failures ? "\n%d FAILED\n" : "\nAll world checks passed.\n", g_failures);
    return g_failures ? 1 : 0;
}
