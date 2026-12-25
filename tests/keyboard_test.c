/* SPDX-License-Identifier: MIT */
#include "recomp_input_keyboard.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
static unsigned seed = 1;
static unsigned roll(unsigned n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % n; }

/* Section A against its description, key by key. */
static void snapshot(void) {
    uint8_t held[256];
    ri_kbd_report r;
    ri_kbd_latch latch = {0, 0};
    unsigned round, u, n;
    for (round = 0; round < 20000; ++round) {
        const size_t count = round % 4 ? 256 : roll(257);
        const unsigned keys = roll(10);
        uint8_t expected[256], mods = 0;
        unsigned down = 0;
        memset(held, 0, sizeof(held));
        for (n = 0; n < keys; ++n) held[round % 3 ? roll(256) : 220 + roll(14)] = 1;
        for (u = 0; u < count; ++u) {
            if (!held[u]) continue;
            if (u >= 4 && u <= 223) expected[down++] = (uint8_t)u;
            if (u >= 224 && u <= 231) mods |= (uint8_t)(1u << (u - 224));
        }
        memset(&r, 0xaa, sizeof(r));
        CHECK(ri_kbd_snapshot(held, count, 1, &r) == (down || mods));
        CHECK(r.connected == 1 && r.modifiers == mods);
        for (n = 0; n < 6; ++n) CHECK(r.keys[n] == (down > 6 ? 1 : n < down ? expected[n] : 0));
        CHECK(!ri_kbd_snapshot(held, count, 0, &r) && !r.connected && !r.modifiers && !r.keys[0]);
    }
    CHECK(!ri_kbd_snapshot(NULL, 256, 1, &r) && r.connected && !r.modifiers && !r.keys[0]);
    ri_kbd_latch_held(&latch, 1); CHECK(!latch.captured);
    ri_kbd_latch_begin(&latch, 1); ri_kbd_latch_held(&latch, 0); CHECK(latch.captured);
    ri_kbd_latch_begin(&latch, 0); ri_kbd_latch_held(&latch, 1); CHECK(latch.captured);
    ri_kbd_latch_held(&latch, 0); CHECK(!latch.captured);
}

static ri_kbd_event got[RI_KBD_EVENTS + 1];
static size_t stamped(ri_kbd_host *h, uint64_t tick) { return ri_kbd_host_stamp(h, tick, got, RI_KBD_EVENTS + 1); }
static int is(size_t n, unsigned usage, int down, uint64_t tick) { return got[n].usage == usage && got[n].down == down && got[n].tick == tick; }
static void host(void) {
    ri_kbd_host *h = ri_kbd_host_create();
    unsigned n;
    CHECK(h);
    /* Nobody types: a key is the controls', and makes no event. No other number is a key. */
    CHECK(ri_kbd_host_key(h, 40, 1) == RI_KBD_CONTROLS && !stamped(h, 1));
    for (n = 0; n < 300; ++n)
        if (n < 4 || (n > 0xdd && n < 0xe0) || n > 0xe7) CHECK(ri_kbd_host_key(h, n, 1) == RI_KBD_NOBODY);
    /* The key that opened the keyboard is not typed, however long it is held. */
    ri_kbd_host_typing(h, 1, 0, RI_KBD_CAPS);
    CHECK(ri_kbd_host_key(h, 40, 1) == RI_KBD_CONTROLS && ri_kbd_host_key(h, 40, 0) == RI_KBD_CONTROLS);
    CHECK(ri_kbd_host_key(h, 40, 0) == RI_KBD_NOBODY && !stamped(h, 2));
    /* All of a poll, in order, with the tick of the stamp; repeats of the host add nothing. */
    CHECK(ri_kbd_host_key(h, 23, 1) == RI_KBD_TITLE && ri_kbd_host_key(h, 23, 1) == RI_KBD_TITLE);
    ri_kbd_host_key(h, 11, 1); ri_kbd_host_key(h, 23, 0); ri_kbd_host_key(h, 11, 0);
    CHECK(ri_kbd_host_stamp(h, 7, got, 1) == 1 && is(0, 23, 1, 7));
    CHECK(stamped(h, 8) == 3 && is(0, 11, 1, 8) && is(1, 23, 0, 8) && is(2, 11, 0, 8) && !stamped(h, 9));
    /* The key that closed it is no button. */
    ri_kbd_host_key(h, 40, 1); ri_kbd_host_typing(h, 0, 0, RI_KBD_CAPS);
    CHECK(ri_kbd_host_key(h, 40, 1) == RI_KBD_TITLE && ri_kbd_host_key(h, 40, 0) == RI_KBD_TITLE);
    CHECK(stamped(h, 10) == 2 && is(1, 40, 0, 10) && ri_kbd_host_key(h, 40, 1) == RI_KBD_CONTROLS);
    ri_kbd_host_let_go(h); CHECK(ri_kbd_host_key(h, 40, 0) == RI_KBD_NOBODY && !stamped(h, 11));
    /* Without the window every key of the title goes up. */
    ri_kbd_host_typing(h, 1, 0, 0); ri_kbd_host_key(h, 4, 1); ri_kbd_host_key(h, 0xe1, 1); stamped(h, 12);
    ri_kbd_host_let_go(h);
    CHECK(stamped(h, 13) == 2 && is(0, 4, 0, 13) && is(1, 0xe1, 0, 13));
    /* The locks that are followed are the host's when typing begins or the window is back. */
    ri_kbd_host_typing(h, 0, 0, 0); ri_kbd_host_locks(h, RI_KBD_CAPS | RI_KBD_NUM);
    ri_kbd_host_typing(h, 1, 0, RI_KBD_CAPS);
    CHECK(stamped(h, 14) == 2 && is(0, RI_KBD_USAGE_CAPS, 1, 14) && is(1, RI_KBD_USAGE_CAPS, 0, 14));
    ri_kbd_host_typing(h, 1, 0, RI_KBD_CAPS); CHECK(!stamped(h, 15)); /* only once */
    ri_kbd_host_let_go(h); ri_kbd_host_locks(h, 0); ri_kbd_host_typing(h, 1, RI_KBD_CAPS, RI_KBD_CAPS); CHECK(stamped(h, 16) == 2);
    ri_kbd_host_let_go(h); ri_kbd_host_typing(h, 1, 0, RI_KBD_CAPS); CHECK(!stamped(h, 17));
    /* Too much at once: what the title has down goes up, and nothing else comes of it. */
    ri_kbd_host_key(h, 5, 1); ri_kbd_host_key(h, 6, 1); CHECK(stamped(h, 18) == 2);
    for (n = 0; n < RI_KBD_EVENTS; ++n) CHECK(ri_kbd_host_key(h, 7, n % 2 == 0) == RI_KBD_TITLE);
    ri_kbd_host_key(h, 7, 1);
    CHECK(stamped(h, 19) == 2 && is(0, 5, 0, 19) && is(1, 6, 0, 19));
    CHECK(ri_kbd_host_key(h, 5, 0) == RI_KBD_NOBODY && ri_kbd_host_key(h, 5, 1) == RI_KBD_TITLE && stamped(h, 20) == 1);
    /* Another title has nothing of all that. */
    ri_kbd_host_key(h, 6, 1); ri_kbd_host_reset(h);
    CHECK(!stamped(h, 21) && ri_kbd_host_key(h, 6, 0) == RI_KBD_NOBODY && ri_kbd_host_key(h, 6, 1) == RI_KBD_CONTROLS);
    ri_kbd_host_destroy(h);
}

static ri_kbd_event event(uint64_t tick, unsigned usage, int down) {
    ri_kbd_event e; e.tick = tick; e.usage = (uint8_t)usage; e.down = (uint8_t)down; return e;
}
static void device(void) {
    ri_kbd_device *d = ri_kbd_device_create(8), *late = ri_kbd_device_create(8);
    ri_kbd_report r, s;
    ri_kbd_event e[RI_KBD_EVENTS + 1];
    unsigned n;
    CHECK(d && late && ri_kbd_device_next(d) == UINT64_MAX && !ri_kbd_device_report(d, UINT64_MAX, &r));
    /* t, h and Shift in one poll: a report for each, 8 ticks apart. */
    e[0] = event(100, 23, 1); e[1] = event(100, 11, 1); e[2] = event(100, 0xe1, 1); e[3] = event(100, 23, 0);
    CHECK(ri_kbd_device_feed(d, e, 4) == 4 && ri_kbd_device_next(d) == 100 && !ri_kbd_device_report(d, 99, &r));
    CHECK(ri_kbd_device_report(d, 100, &r) && r.connected && !r.modifiers && r.keys[0] == 23 && !r.keys[1]);
    CHECK(ri_kbd_device_next(d) == 108 && !ri_kbd_device_report(d, 107, &r));
    CHECK(ri_kbd_device_report(d, 108, &r) && r.keys[0] == 23 && r.keys[1] == 11 && !r.keys[2]);
    /* Asked late, the next ones still count from when they were due. */
    CHECK(ri_kbd_device_report(d, 500, &r) && r.modifiers == 2 && r.keys[1] == 11 && ri_kbd_device_next(d) == 124);
    CHECK(ri_kbd_device_report(d, 500, &r) && r.modifiers == 2 && r.keys[0] == 11 && !r.keys[1] && ri_kbd_device_next(d) == UINT64_MAX);
    /* No key, and no way back. */
    e[0] = event(100, 11, 0); e[1] = event(100, 3, 1); CHECK(ri_kbd_device_feed(d, e, 2) == 1);
    e[0] = event(99, 11, 0); CHECK(!ri_kbd_device_feed(d, e, 1));
    e[0] = event(200, 0xe1, 0); CHECK(ri_kbd_device_feed(d, e, 1) == 1);
    CHECK(ri_kbd_device_report(d, 500, &r) && ri_kbd_device_report(d, 500, &r) && !r.modifiers && !r.keys[0] && !ri_kbd_device_report(d, 500, &r));
    /* Seven keys, and six again in the order in which they went down. */
    for (n = 0; n < 7; ++n) e[n] = event(1000, 10 - n, 1);
    e[7] = event(1000, 9, 0);
    CHECK(ri_kbd_device_feed(d, e, 8) == 8);
    for (n = 0; n < 7; ++n) CHECK(ri_kbd_device_report(d, 2000, &r));
    for (n = 0; n < 6; ++n) CHECK(r.keys[n] == RI_KBD_ROLLOVER);
    CHECK(ri_kbd_device_report(d, 2000, &r) && r.keys[0] == 10 && r.keys[1] == 8 && r.keys[5] == 4);
    /* It is full once. */
    for (n = 0; n <= RI_KBD_EVENTS; ++n) e[n] = event(3000, 0xe0, n % 2 == 0);
    CHECK(ri_kbd_device_feed(d, e, RI_KBD_EVENTS + 1) == RI_KBD_EVENTS);
    ri_kbd_device_destroy(d);
    /* The same events give the same reports at the same ticks, whenever somebody asks. */
    d = ri_kbd_device_create(8); CHECK(d);
    for (n = 0; n < 200; ++n) e[n] = event(10 * (n / 5), roll(20) ? 4 + roll(12) : 0xe0 + roll(8), (int)roll(2));
    CHECK(ri_kbd_device_feed(d, e, 200) == 200 && ri_kbd_device_feed(late, e, 200) == 200);
    for (n = 0; n < 200; ++n) {
        const uint64_t at = ri_kbd_device_next(d);
        CHECK(at == ri_kbd_device_next(late) && ri_kbd_device_report(d, at, &r) && ri_kbd_device_report(late, 1000000, &s) && !memcmp(&r, &s, sizeof(r)));
    }
    ri_kbd_device_destroy(d); ri_kbd_device_destroy(late);
}

static void characters(void) {
    /* As printed on the keys, row by row, with the usage of the first key of each run. */
    static const struct { unsigned first; const char *plain, *shifted; } rows[] = {
        {0x04, "abcdefghijklmnopqrstuvwxyz", "ABCDEFGHIJKLMNOPQRSTUVWXYZ"}, {0x1e, "1234567890", "!@#$%^&*()"},
        {0x2c, " -=[]\\", " _+{}|"}, {0x33, ";'`,./", ":\"~<>?"}};
    unsigned n, k, types = 0;
    for (n = 0; n < 4; ++n)
        for (k = 0; rows[n].plain[k]; ++k, ++types) {
            const unsigned u = rows[n].first + k;
            const uint32_t plain = (uint32_t)rows[n].plain[k], shifted = (uint32_t)rows[n].shifted[k];
            CHECK(ri_kbd_us_character(u, 0, 0) == plain && ri_kbd_us_character(u, 1, 0) == shifted);
            CHECK(ri_kbd_us_character(u, 0, 1) == (n ? plain : shifted) && ri_kbd_us_character(u, 1, 1) == (n ? shifted : plain));
        }
    for (n = 0; n < 300; ++n) types -= ri_kbd_us_character(n, 0, 0) != 0;
    CHECK(!types); /* and no other key types anything */
}
static void repeat(void) {
    ri_kbd_repeat r;
    ri_kbd_event e = event(1000, 4, 1);
    memset(&r, 0, sizeof(r));
    CHECK(!ri_kbd_repeat_due(&r, UINT64_MAX, 33));
    ri_kbd_repeat_event(&r, &e, 500, 1);
    CHECK(!ri_kbd_repeat_due(&r, 1499, 33) && ri_kbd_repeat_due(&r, 1500, 33) == 4 && !ri_kbd_repeat_due(&r, 1532, 33) && ri_kbd_repeat_due(&r, 1533, 33) == 4);
    /* A modifier changes nothing, nor does the release of another key. */
    e = event(1540, 0xe1, 1); ri_kbd_repeat_event(&r, &e, 500, 1); e = event(1541, 5, 0); ri_kbd_repeat_event(&r, &e, 500, 1);
    CHECK(ri_kbd_repeat_due(&r, 1566, 33) == 4);
    e = event(1567, 5, 1); ri_kbd_repeat_event(&r, &e, 500, 1); CHECK(!ri_kbd_repeat_due(&r, 2066, 33) && ri_kbd_repeat_due(&r, 2067, 33) == 5);
    e = event(2070, 5, 0); ri_kbd_repeat_event(&r, &e, 500, 1); CHECK(!ri_kbd_repeat_due(&r, 9000, 33));
    e = event(3000, 4, 1); ri_kbd_repeat_event(&r, &e, 500, 1); e = event(3001, 0x39, 1); ri_kbd_repeat_event(&r, &e, 500, 0);
    CHECK(!ri_kbd_repeat_due(&r, 9000, 33));
}
int main(void) { snapshot(); host(); device(); characters(); repeat(); puts("keyboard contract passed"); return 0; }
