/* SPDX-License-Identifier: MIT */
/* An invented keyboard, drawn here, on a guest that polls the pen once per
 * frame and draws a few frames late. */
#include "recomp_input_typing.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)

enum { W = 200, H = 120, BOARD = 0x7bde, PLAIN = 0x4210, SIDE = 0x2d6b, LIT = 0x7c1f };
enum { LETTER, SPECIAL, TAB };
enum { LOWER, UPPER, SIGNS, PAGES };
/* Ten keys, shift, backspace, a key that does nothing and three tabs. */
enum { KEYS = 10, SHIFT = 10, BACK, OTHER, FIRST_TAB, SECOND_TAB, THIRD_TAB, CAPS };
static const char *const text[PAGES] = {"abcdefghi ", "ABCDEFGHI ", "0123456789"};
static ri_typing_cap caps[PAGES][CAPS];
static ri_typing_page pages[PAGES];
static const ri_typing_turn turns[] = {
    {LOWER, SHIFT, UPPER}, {UPPER, SHIFT, LOWER}, {LOWER, SECOND_TAB, SIGNS},
    {UPPER, SECOND_TAB, SIGNS}, {SIGNS, FIRST_TAB, LOWER}};
static ri_typing_layout layout;
static void prepare(void) {
    unsigned p, c;
    for (p = 0; p < PAGES; ++p) {
        for (c = 0; c < CAPS; ++c) {
            ri_typing_cap *cap = &caps[p][c];
            cap->width = 18; cap->height = 16;
            cap->x = (uint16_t)(5 + c % 5 * 20); cap->y = (uint16_t)(30 + c / 5 * 18);
            cap->group = LETTER;
            if (c < KEYS) cap->character = (uint8_t)text[p][c];
            else if (c < FIRST_TAB) { cap->group = SPECIAL; cap->lit = c == SHIFT && p == UPPER; }
            else {
                cap->group = TAB; cap->y = 5; cap->x = (uint16_t)(5 + (c - FIRST_TAB) * 30);
                cap->lit = c == (p == SIGNS ? SECOND_TAB : FIRST_TAB);
            }
            if (c == BACK) cap->character = 8;
        }
        pages[p].caps = caps[p];
        pages[p].cap_count = CAPS;
        pages[p].once = p == UPPER;
    }
    layout.pages = pages; layout.page_count = PAGES;
    layout.turns = turns; layout.turn_count = sizeof turns / sizeof *turns;
    layout.board = BOARD; layout.framed = 1 << LETTER | 1 << SPECIAL; layout.shading = 1 << TAB;
    layout.hold = 4; layout.gap = 2;
}

typedef struct {
    ri_typing *typing;
    uint16_t pixels[H][W + 8];
    char typed[256];
    unsigned length, capacity;
    int page, shown_page, held, shown_held, up;
    unsigned lag, due, stuck, taps, frame;
} guest;
static void box(guest *g, const ri_typing_cap *c, unsigned colour, unsigned glyph, int shaded) {
    unsigned x, y;
    for (y = 0; y < c->height; ++y)
        for (x = 0; x < c->width; ++x) {
            unsigned v = colour;
            if (shaded) v += (x + y) % 2 * 0x421u;
            /* A made-up mark in the middle. */
            if (x > 4 && x < 12 && y > 3 && y < 12 && (glyph * 2654435761u >> ((x * 5 + y * 3) & 31) & 1)) v = 0;
            g->pixels[c->y + y][c->x + x] = (uint16_t)(v | (g->frame & 1) << 15);
        }
}
static void draw(guest *g) {
    unsigned x, y, c;
    for (y = 0; y < H; ++y) for (x = 0; x < W + 8; ++x) g->pixels[y][x] = g->up ? BOARD : 0;
    if (!g->up) return;
    for (c = 0; c < CAPS; ++c) {
        const ri_typing_cap *cap = &caps[g->shown_page][c];
        const int lit = cap->lit || g->shown_held == (int)c;
        box(g, cap, lit ? LIT : cap->group == LETTER ? PLAIN : SIDE,
            cap->character ? cap->character : 200 + c, cap->group == TAB);
    }
}
static void press(guest *g, int c) {
    const uint32_t character = caps[g->page][c].character;
    unsigned i;
    ++g->taps;
    if (character == 8) { if (g->length) --g->length; }
    else if (character) {
        if (g->length < g->capacity) g->typed[g->length++] = (char)character;
        if (pages[g->page].once) g->page = LOWER;
    } else if (!g->stuck) {
        for (i = 0; i < layout.turn_count; ++i)
            if (turns[i].from == g->page && turns[i].cap == c) { g->page = turns[i].to; break; }
    }
    g->typed[g->length] = 0;
}
/* The guest draws, the core looks, and the guest sees the pen a frame later. */
static int step(guest *g) {
    ri_typing_picture s = {g->pixels[0], W, H, W + 8};
    unsigned x = 0, y = 0;
    int down, c, hit = -1;
    if (g->shown_page != g->page || g->shown_held != g->held) {
        if (g->due++ >= g->lag) { g->shown_page = g->page; g->shown_held = g->held; g->due = 0; }
    }
    ++g->frame;
    draw(g);
    down = ri_typing_frame(g->typing, &s, &x, &y);
    if (down && g->up)
        for (c = 0; c < CAPS; ++c) {
            const ri_typing_cap *cap = &caps[g->page][c];
            if (x >= cap->x && x < cap->x + (unsigned)cap->width && y >= cap->y &&
                y < cap->y + (unsigned)cap->height) hit = c;
        }
    if (g->held >= 0 && !down) press(g, g->held); /* It acts on release. */
    g->held = down ? hit : -1;
    return down;
}
static void run(guest *g, unsigned frames) { while (frames--) step(g); }
static guest start(unsigned lag) {
    guest g;
    memset(&g, 0, sizeof g);
    g.held = g.shown_held = -1; g.up = 1; g.lag = lag; g.capacity = 200;
    g.typing = ri_typing_create(&layout, 1);
    CHECK(g.typing);
    return g;
}
static void put(guest *g, const char *s) { while (*s) CHECK(ri_typing_put(g->typing, (uint8_t)*s++)); }
static ri_typing_stats stats(const guest *g) { ri_typing_stats s; ri_typing_get_stats(g->typing, &s); return s; }

static void types(unsigned lag) {
    guest g = start(lag);
    CHECK(!ri_typing_visible(g.typing));
    CHECK(!ri_typing_put(g.typing, 'a') && stats(&g).refused == 1);
    run(&g, 5);
    CHECK(ri_typing_visible(g.typing) && !g.taps);
    put(&g, "aa Bad 19 CAB\b0i");
    run(&g, 1200);
    CHECK(!strcmp(g.typed, "aa Bad 19 CA0i"));
    CHECK(stats(&g).typed == 16 && !stats(&g).failed && !stats(&g).missing);
    /* The keyboard has no such character. The next one is still typed. */
    CHECK(ri_typing_put(g.typing, 0x20ac)); put(&g, "b"); run(&g, 200);
    CHECK(!strcmp(g.typed, "aa Bad 19 CA0ib") && stats(&g).missing == 1);
    ri_typing_destroy(g.typing);
}
static void failures(unsigned lag) {
    guest g = start(lag);
    unsigned i;
    run(&g, 5);
    /* Shift does nothing. Neither a wrong case nor an endless wait. */
    g.stuck = 1; put(&g, "aBc"); run(&g, 400);
    CHECK(!strcmp(g.typed, "ac") && stats(&g).failed == 1 && !ri_typing_pending(g.typing));
    /* The queue is bounded, and clearing it lifts the pen. */
    g.stuck = 0;
    for (i = 0; i < RI_TYPING_QUEUE; ++i) CHECK(ri_typing_put(g.typing, 'a'));
    CHECK(!ri_typing_put(g.typing, 'a'));
    while (!step(&g)) {}
    ri_typing_clear(g.typing);
    CHECK(!step(&g) && !ri_typing_pending(g.typing));
    run(&g, 20);
    /* The keyboard goes away with text left. Nothing taps what comes next. */
    put(&g, "abcabc"); run(&g, 12); g.up = 0;
    while (step(&g)) {}
    i = g.taps; run(&g, 100);
    CHECK(g.taps == i && !ri_typing_pending(g.typing) && !ri_typing_visible(g.typing));
    g.up = 1; run(&g, 100);
    CHECK(g.taps == i && ri_typing_visible(g.typing));
    ri_typing_destroy(g.typing);
}
static void recognition(void) {
    guest g = start(0);
    ri_typing_picture s = {g.pixels[0], W, H, W + 8};
    unsigned x, y, i;
    /* Only this exact arrangement counts. Every cap matters. */
    for (i = 0; i < CAPS; ++i) {
        ri_typing *t = ri_typing_create(&layout, 1);
        const ri_typing_cap *c = &caps[LOWER][i];
        draw(&g);
        ri_typing_frame(t, &s, &x, &y);
        CHECK(ri_typing_visible(t));
        ri_typing_destroy(t);
        t = ri_typing_create(&layout, 1);
        for (y = 0; y < c->height; ++y) for (x = 0; x < c->width; ++x)
            g.pixels[c->y + y][c->x + x] = BOARD;
        ri_typing_frame(t, &s, &x, &y);
        CHECK(!ri_typing_visible(t));
        ri_typing_destroy(t);
    }
    /* Dimmed, blank, striped, too small and absent pictures. */
    draw(&g);
    for (y = 0; y < H; ++y) for (x = 0; x < W; ++x) g.pixels[y][x] = g.pixels[y][x] >> 1 & 0x3def;
    CHECK(!ri_typing_frame(g.typing, &s, &x, &y) && !ri_typing_visible(g.typing));
    for (i = 0; i < 0x8000; i += 0x1111) {
        for (y = 0; y < H; ++y) for (x = 0; x < W; ++x) g.pixels[y][x] = (uint16_t)(i + x / 20 * (i & 7));
        ri_typing_frame(g.typing, &s, &x, &y);
        CHECK(!ri_typing_visible(g.typing));
    }
    draw(&g);
    s.height = 40; ri_typing_frame(g.typing, &s, &x, &y); CHECK(!ri_typing_visible(g.typing));
    ri_typing_frame(g.typing, NULL, &x, &y); CHECK(!ri_typing_visible(g.typing));
    s.height = H; ri_typing_frame(g.typing, &s, &x, &y); CHECK(ri_typing_visible(g.typing));
    ri_typing_destroy(g.typing);
}
static void layouts(void) {
    ri_typing_layout bad = layout;
    ri_typing_turn turn = {LOWER, CAPS, UPPER};
    ri_typing_page one = pages[0];
    CHECK(!ri_typing_create(NULL, 1) && !ri_typing_create(&layout, 0));
    bad.turns = &turn; bad.turn_count = 1; CHECK(!ri_typing_create(&bad, 1));
    bad = layout; bad.hold = 0; CHECK(!ri_typing_create(&bad, 1));
    bad = layout; bad.pages = &one; bad.page_count = 1; bad.turn_count = 0;
    one.cap_count = 0; CHECK(!ri_typing_create(&bad, 1));
    one.cap_count = THIRD_TAB; CHECK(!ri_typing_create(&bad, 1));
    one.cap_count = CAPS; CHECK(ri_typing_create(&bad, 1));
}
int main(void) {
    unsigned lag;
    prepare();
    layouts();
    recognition();
    for (lag = 0; lag < 9; ++lag) types(lag);
    for (lag = 0; lag < 9; ++lag) failures(lag);
    puts("PASS typing");
    return 0;
}
