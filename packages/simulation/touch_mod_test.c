/* touch_mod: every button is under its own middle, buttons do not overlap, the zones are where they should be, the stick is
 * dead in the middle, continuous at the edge of that, and odd. */
#include <assert.h>
#include <stdio.h>
int pc_touch_first_button(void); int pc_touch_last_button(void); int pc_touch_button_right(int); int pc_touch_button_bottom(int);
int pc_touch_button_radius(int); int pc_touch_region_at(int, int, int); int pc_touch_region_turns(int); int pc_touch_stick_radius_px(int);
int pc_touch_stick_axis_permille(int, int); int pc_touch_look_permille(int); int pc_touch_move(void); int pc_touch_look(void);
int main(void) {
    int a = pc_touch_first_button(), z = pc_touch_last_button();
    for (int i = a; i <= z; i++) {
        assert(pc_touch_region_at(pc_touch_button_right(i), pc_touch_button_bottom(i), 900) == i);
        assert(pc_touch_button_bottom(i) - pc_touch_button_radius(i) >= 0 && pc_touch_button_right(i) - pc_touch_button_radius(i) >= 0);
        for (int j = i + 1; j <= z; j++) {
            int dx = pc_touch_button_right(i) - pc_touch_button_right(j), dy = pc_touch_button_bottom(i) - pc_touch_button_bottom(j);
            int r = pc_touch_button_radius(i) + pc_touch_button_radius(j);
            assert(dx * dx + dy * dy >= r * r);
        }
    }
    assert(pc_touch_region_at(1700, 300, 100) == pc_touch_move());
    assert(pc_touch_region_at(900, 900, 600) == pc_touch_look());
    assert(pc_touch_region_turns(pc_touch_look()) && !pc_touch_region_turns(pc_touch_move()));
    assert(pc_touch_stick_radius_px(100) == 48 && pc_touch_stick_radius_px(1080) == 151);
    assert(pc_touch_stick_axis_permille(0, 150) == 0 && pc_touch_stick_axis_permille(17, 150) == 0);
    assert(pc_touch_stick_axis_permille(19, 150) > 0 && pc_touch_stick_axis_permille(19, 150) < 20);
    for (int d = 0; d < 400; d++) assert(pc_touch_stick_axis_permille(d, 150) == -pc_touch_stick_axis_permille(-d, 150));
    assert(pc_touch_stick_axis_permille(150, 150) == 1000 && pc_touch_stick_axis_permille(9999, 150) == 1000 && pc_touch_stick_axis_permille(5, 0) == 0);
    assert(pc_touch_look_permille(1080) > pc_touch_look_permille(1600) && pc_touch_look_permille(0) == 1400);
    printf("touch_mod_test: OK\n");
    return 0;
}
