/* lan_mod: private networks may walk in without an account and nobody else may; the four ports are distinct and start at 7799. */
#include <assert.h>
#include <stdio.h>
int on_papercraft_lan_address_allowed(int a, int b); int on_papercraft_lan_port(int); int on_papercraft_lan_port_count(void);
int on_papercraft_lan_scan_every_ms(void); int on_papercraft_lan_forget_after_ms(void);
int main(void) {
    int allowed = 0;
    for (int a = 0; a < 256; a++) for (int b = 0; b < 256; b++) {
        int want = a == 127 || a == 10 || (a == 192 && b == 168) || (a == 172 && b >= 16 && b <= 31) || (a == 169 && b == 254);
        assert(!on_papercraft_lan_address_allowed(a, b) == !want);
        allowed += want;
    }
    assert(allowed == 256 + 256 + 1 + 16 + 1);
    assert(!on_papercraft_lan_address_allowed(100, 64) && !on_papercraft_lan_address_allowed(8, 8));
    for (int i = 0; i < on_papercraft_lan_port_count(); i++) assert(on_papercraft_lan_port(i) == 7799 + i);
    assert(on_papercraft_lan_forget_after_ms() > 2 * on_papercraft_lan_scan_every_ms());   /* one lost answer is not a lost game */
    printf("lan_mod_test: OK\n");
    return 0;
}
