/* SPDX-License-Identifier: MIT */
#include "recomp_input_typing.h"
#include <stdlib.h>
#include <string.h>

enum {
    STEADY = 3,   /* Equal frames before a page counts as shown. */
    TURNING = 40, /* Frames for a page to change. */
    LOST = 30,    /* Frames without a keyboard before the queue is dropped. */
    RECENT = 8,   /* Frames for which a keyboard still counts as up. */
    TURNS = 4     /* Page changes for one character. */
};
typedef enum { IDLE, DOWN, UP, CHANGE } phase;
struct ri_typing {
    const ri_typing_layout *layouts;
    size_t layout_count;
    uint32_t queue[RI_TYPING_QUEUE];
    unsigned first, count;
    phase now;
    unsigned frames;           /* In this phase. */
    unsigned x, y, hold, gap;  /* Of the current tap. */
    int turning, once;         /* What the current tap does. */
    unsigned turns;            /* Taken for the first character. */
    int layout, page;          /* Shown now, or -1. */
    int last_layout, last_page;
    uint64_t face, last_face, before;
    unsigned steady, away;
    ri_typing_stats stats;
};

static int valid(const ri_typing_layout *l) {
    unsigned p, c, t;
    if (!l->pages || !l->page_count || l->page_count > RI_TYPING_MAX_PAGES ||
        (l->turn_count && !l->turns) || !l->hold || !l->gap)
        return 0;
    for (p = 0; p < l->page_count; ++p) {
        const ri_typing_page *page = &l->pages[p];
        unsigned plain[8] = {0}, lit[8] = {0};
        if (!page->caps || !page->cap_count || page->cap_count > RI_TYPING_MAX_CAPS)
            return 0;
        for (c = 0; c < page->cap_count; ++c) {
            const ri_typing_cap *cap = &page->caps[c];
            if (cap->group > 7 || cap->width < 6 || cap->height < 6 || !cap->x || !cap->y)
                return 0;
            ++(cap->lit ? lit : plain)[cap->group];
        }
        /* Of two different caps, either could be the lit one. */
        for (c = 0; c < 8; ++c)
            if (lit[c] && plain[c] < 2) return 0;
    }
    for (t = 0; t < l->turn_count; ++t)
        if (l->turns[t].from >= l->page_count || l->turns[t].to >= l->page_count ||
            l->turns[t].cap >= l->pages[l->turns[t].from].cap_count)
            return 0;
    return 1;
}

ri_typing *ri_typing_create(const ri_typing_layout *layouts, size_t count) {
    size_t i;
    ri_typing *t;
    if (!layouts || !count) return NULL;
    for (i = 0; i < count; ++i)
        if (!valid(&layouts[i])) return NULL;
    t = (ri_typing *)calloc(1, sizeof *t);
    if (!t) return NULL;
    t->layouts = layouts;
    t->layout_count = count;
    t->layout = t->page = t->last_layout = t->last_page = -1;
    t->away = LOST;
    return t;
}
void ri_typing_destroy(ri_typing *t) { free(t); }

static unsigned colour(const ri_typing_picture *s, unsigned x, unsigned y) {
    return s->pixels[(size_t)y * s->stride + x] & 0x7fffu;
}
static int alike(unsigned a, unsigned b, int shaded) {
    int shift;
    if (a == b) return 1;
    if (!shaded) return 0;
    for (shift = 0; shift < 15; shift += 5) {
        int d = (int)(a >> shift & 31) - (int)(b >> shift & 31);
        if (d < -2 || d > 2) return 0;
    }
    return 1;
}
/* The four corners, inside the rounding and clear of the character. */
static void corners(const ri_typing_picture *s, const ri_typing_cap *c, unsigned out[4]) {
    unsigned right = c->x + c->width - 3u, bottom = c->y + c->height - 2u;
    out[0] = colour(s, c->x + 2u, c->y + 1u);
    out[1] = colour(s, right, c->y + 1u);
    out[2] = colour(s, c->x + 2u, bottom);
    out[3] = colour(s, right, bottom);
}
/* Returns 0 if this page is not shown, 1 if it is, and 2 if one cap that types
 * looks different from its group, because it is being pressed. */
static int shows(const ri_typing_layout *l, const ri_typing_page *page,
                 const ri_typing_picture *s) {
    unsigned plain[8][3][4], count[8] = {0}, c, i, pressed = 0;
    for (c = 0; c < page->cap_count; ++c) {
        const ri_typing_cap *cap = &page->caps[c];
        const unsigned right = cap->x + (unsigned)cap->width, bottom = cap->y + (unsigned)cap->height;
        const unsigned middle = cap->x + cap->width / 2u, half = cap->y + cap->height / 2u;
        if (right >= s->width || bottom >= s->height) return 0;
        if ((l->framed >> cap->group & 1) &&
            (colour(s, cap->x - 1u, half) != l->board || colour(s, right, half) != l->board ||
             colour(s, middle, cap->y - 1u) != l->board || colour(s, middle, bottom) != l->board))
            return 0;
        if (!cap->lit && count[cap->group] < 3)
            corners(s, cap, plain[cap->group][count[cap->group]++]);
    }
    /* If the first cap of a group is the pressed one, the next two agree. */
    for (c = 0; c < 8; ++c)
        if (count[c] == 3 && !memcmp(plain[c][1], plain[c][2], sizeof plain[c][1]))
            memcpy(plain[c][0], plain[c][1], sizeof plain[c][0]);
    for (c = 0; c < page->cap_count; ++c) {
        const ri_typing_cap *cap = &page->caps[c];
        const int shaded = l->shading >> cap->group & 1;
        unsigned mine[4];
        int same = 1;
        corners(s, cap, mine);
        for (i = 0; i < 4; ++i) {
            if (mine[i] == l->board) return 0;
            /* An even cap is one colour throughout, lit or not. */
            if (!shaded && mine[i] != mine[0]) return 0;
            if (!alike(mine[i], plain[cap->group][0][i], shaded)) same = 0;
        }
        if (cap->lit ? same : !same)
            /* Among fewer than three caps, the odd one out is not certain. */
            if (cap->lit || !cap->character || count[cap->group] < 3 || pressed++) return 0;
    }
    return pressed ? 2 : 1;
}
/* What the caps that type look like. Two pages can differ in this alone while
 * the guest is still drawing the second one. */
static uint64_t face(const ri_typing_page *page, const ri_typing_picture *s) {
    uint64_t hash = UINT64_C(14695981039346656037);
    unsigned c, x, y;
    for (c = 0; c < page->cap_count; ++c) {
        const ri_typing_cap *cap = &page->caps[c];
        if (!cap->character) continue;
        for (y = cap->y; y < cap->y + (unsigned)cap->height; ++y)
            for (x = cap->x; x < cap->x + (unsigned)cap->width; ++x)
                hash = (hash ^ colour(s, x, y)) * UINT64_C(1099511628211);
    }
    return hash;
}
static void look(ri_typing *t, const ri_typing_picture *s) {
    size_t i;
    unsigned p;
    int shown = 0;
    t->last_layout = t->layout;
    t->last_page = t->page;
    t->last_face = t->face;
    t->layout = t->page = -1;
    if (s && s->pixels && s->stride >= s->width)
        for (i = 0; i < t->layout_count && t->page < 0; ++i)
            for (p = 0; p < t->layouts[i].page_count && t->page < 0; ++p)
                if ((shown = shows(&t->layouts[i], &t->layouts[i].pages[p], s)) != 0) {
                    t->layout = (int)i;
                    t->page = (int)p;
                }
    if (t->page < 0) {
        t->steady = 0;
        if (t->away < LOST) ++t->away;
        return;
    }
    t->away = 0;
    /* The caps are only compared while there is something to type. */
    t->face = t->count || t->now != IDLE ? face(&t->layouts[t->layout].pages[t->page], s) : 0;
    if (shown == 1 && t->layout == t->last_layout && t->page == t->last_page && t->face == t->last_face) {
        if (t->steady < STEADY) ++t->steady;
    } else {
        t->steady = 0;
    }
}

static int cap_for(const ri_typing_page *page, uint32_t character) {
    unsigned c;
    for (c = 0; c < page->cap_count; ++c)
        if (page->caps[c].character == character) return (int)c;
    return -1;
}
/* The first tap of the shortest way to a page with this character. */
static int turn_for(const ri_typing_layout *l, int page, uint32_t character) {
    int first[RI_TYPING_MAX_PAGES], order[RI_TYPING_MAX_PAGES];
    unsigned head = 0, tail = 0, i;
    for (i = 0; i < RI_TYPING_MAX_PAGES; ++i) first[i] = -2;
    first[page] = -1;
    order[tail++] = page;
    while (head < tail) {
        const int at = order[head++];
        for (i = 0; i < l->turn_count; ++i) {
            const ri_typing_turn *turn = &l->turns[i];
            if (turn->from != at || first[turn->to] != -2) continue;
            first[turn->to] = first[at] < 0 ? (int)turn->cap : first[at];
            if (cap_for(&l->pages[turn->to], character) >= 0) return first[turn->to];
            order[tail++] = turn->to;
        }
    }
    return -1;
}
static void enter(ri_typing *t, phase next) { t->now = next; t->frames = 0; }
static void drop(ri_typing *t) {
    t->first = (t->first + 1) % RI_TYPING_QUEUE;
    --t->count;
    t->turns = 0;
}
static void tap(ri_typing *t, int cap, int turning) {
    const ri_typing_page *page = &t->layouts[t->layout].pages[t->page];
    t->x = page->caps[cap].x + page->caps[cap].width / 2u;
    t->y = page->caps[cap].y + page->caps[cap].height / 2u;
    t->hold = t->layouts[t->layout].hold;
    t->gap = t->layouts[t->layout].gap;
    t->turning = turning;
    t->once = page->once;
    t->before = t->face;
    enter(t, DOWN);
}
static void next(ri_typing *t) {
    while (t->count) {
        const ri_typing_layout *l = &t->layouts[t->layout];
        const uint32_t character = t->queue[t->first];
        int cap = cap_for(&l->pages[t->page], character);
        if (cap >= 0) {
            tap(t, cap, 0);
            drop(t);
            ++t->stats.typed;
            return;
        }
        cap = turn_for(l, t->page, character);
        if (cap >= 0 && t->turns < TURNS) {
            ++t->turns;
            tap(t, cap, 1);
            return;
        }
        if (cap >= 0) ++t->stats.failed;
        else ++t->stats.missing;
        drop(t);
    }
}

int ri_typing_frame(ri_typing *t, const ri_typing_picture *screen, unsigned *x, unsigned *y) {
    if (!t) return 0;
    look(t, screen);
    ++t->frames;
    if (t->away >= LOST) t->count = t->turns = 0;
    switch (t->now) {
    case DOWN:
        if (t->frames < t->hold) break;
        enter(t, t->turning || t->once ? CHANGE : UP);
        break;
    case CHANGE:
        /* The caps have to be drawn anew and then keep still. */
        if (t->page >= 0 && t->steady >= STEADY && t->face != t->before) {
            enter(t, IDLE);
        } else if (t->frames >= TURNING) {
            if (t->turning && t->count) {
                ++t->stats.failed;
                drop(t);
            }
            enter(t, IDLE);
        }
        break;
    case UP:
        /* The page stays, so a quick typist need not wait for steady caps.
         * A page change does. Its look before the tap must be the plain one. */
        if (t->frames < t->gap) break;
        enter(t, IDLE);
        if (t->page >= 0 && t->count &&
            cap_for(&t->layouts[t->layout].pages[t->page], t->queue[t->first]) >= 0)
            next(t);
        break;
    case IDLE:
        break;
    }
    if (t->now == IDLE && t->page >= 0 && t->steady >= STEADY) next(t);
    if (t->now != DOWN) return 0;
    *x = t->x;
    *y = t->y;
    return 1;
}
int ri_typing_visible(const ri_typing *t) { return t && t->away < RECENT; }
int ri_typing_put(ri_typing *t, uint32_t character) {
    if (!t || !character) return 0;
    if (!ri_typing_visible(t) || t->count == RI_TYPING_QUEUE) {
        ++t->stats.refused;
        return 0;
    }
    t->queue[(t->first + t->count++) % RI_TYPING_QUEUE] = character;
    return 1;
}
unsigned ri_typing_pending(const ri_typing *t) { return t ? t->count : 0; }
void ri_typing_clear(ri_typing *t) {
    if (!t) return;
    t->count = t->turns = 0;
    enter(t, IDLE);
}
void ri_typing_get_stats(const ri_typing *t, ri_typing_stats *stats) {
    if (t) *stats = t->stats;
}
