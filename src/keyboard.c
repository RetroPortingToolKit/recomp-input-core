/* SPDX-License-Identifier: MIT */
#include "recomp_input_keyboard.h"
#include <stdlib.h>
#include <string.h>

static int modifier(unsigned usage) { return usage >= RI_KBD_MOD_FIRST && usage <= RI_KBD_MOD_LAST; }
static int valid(unsigned usage) { return (usage >= RI_KBD_FIRST && usage <= RI_KBD_LAST) || modifier(usage); }

/* The first six, or the error of a boot keyboard with more. */
static void place(ri_kbd_report *out, const uint8_t *keys, size_t count) {
    if (count > RI_KBD_KEYS) memset(out->keys, RI_KBD_ROLLOVER, RI_KBD_KEYS);
    else if (count) memcpy(out->keys, keys, count);
}

int ri_kbd_snapshot(const uint8_t *held, size_t count, int connected, ri_kbd_report *out) {
    uint8_t keys[RI_KBD_KEYS];
    size_t usage, down = 0;
    memset(out, 0, sizeof(*out));
    if (!connected) return 0;
    out->connected = 1;
    if (!held) return 0;
    for (usage = RI_KBD_FIRST; usage < count && usage < RI_KBD_MOD_FIRST; ++usage) {
        if (!held[usage]) continue;
        if (down < RI_KBD_KEYS) keys[down] = (uint8_t)usage;
        ++down;
    }
    for (usage = RI_KBD_MOD_FIRST; usage < count && usage <= RI_KBD_MOD_LAST; ++usage)
        if (held[usage]) out->modifiers |= (uint8_t)(1u << (usage - RI_KBD_MOD_FIRST));
    place(out, keys, down);
    return down || out->modifiers;
}
void ri_kbd_latch_begin(ri_kbd_latch *latch, int typing) {
    latch->typing = typing != 0;
    if (typing) latch->captured = 1;
}
void ri_kbd_latch_held(ri_kbd_latch *latch, int any_held) {
    if (!latch->typing && !any_held) latch->captured = 0;
}

struct ri_kbd_host {
    ri_kbd_event queue[RI_KBD_EVENTS];
    size_t first, count;
    uint8_t owner[256];
    uint8_t given[256]; /* down for the title, by what was stamped */
    unsigned locks;
    int typing, compare; /* compare: the locks, as soon as the title types */
};
ri_kbd_host *ri_kbd_host_create(void) { return (ri_kbd_host *)calloc(1, sizeof(ri_kbd_host)); }
void ri_kbd_host_destroy(ri_kbd_host *host) { free(host); }

static void push(ri_kbd_host *h, unsigned usage, int down) {
    ri_kbd_event *e;
    if (h->count == RI_KBD_EVENTS) {
        /* There are fewer usages than places, so this ends. */
        h->count = 0;
        for (unsigned u = 0; u < 256; ++u) {
            if (h->owner[u] == RI_KBD_TITLE) h->owner[u] = RI_KBD_NOBODY;
            if (h->given[u]) push(h, u, 0);
        }
        h->compare = 1;
        return;
    }
    e = &h->queue[(h->first + h->count++) % RI_KBD_EVENTS];
    e->tick = 0; e->usage = (uint8_t)usage; e->down = down != 0;
}
ri_kbd_owner ri_kbd_host_key(ri_kbd_host *h, unsigned usage, int down) {
    ri_kbd_owner owner;
    if (!valid(usage)) return RI_KBD_NOBODY;
    owner = (ri_kbd_owner)h->owner[usage];
    if (down) {
        if (owner != RI_KBD_NOBODY) return owner;
        owner = h->typing ? RI_KBD_TITLE : RI_KBD_CONTROLS;
        h->owner[usage] = (uint8_t)owner;
        if (owner == RI_KBD_TITLE) push(h, usage, 1);
    } else if (owner != RI_KBD_NOBODY) {
        h->owner[usage] = RI_KBD_NOBODY;
        if (owner == RI_KBD_TITLE) push(h, usage, 0);
    }
    return owner;
}
void ri_kbd_host_let_go(ri_kbd_host *h) {
    unsigned u;
    for (u = 0; u < 256; ++u) ri_kbd_host_key(h, u, 0);
    h->compare = 1;
}
void ri_kbd_host_locks(ri_kbd_host *h, unsigned locks) { h->locks = locks; }
void ri_kbd_host_typing(ri_kbd_host *h, int typing, unsigned title_locks, unsigned follow) {
    static const uint8_t keys[3][2] = {
        {RI_KBD_NUM, RI_KBD_USAGE_NUM}, {RI_KBD_CAPS, RI_KBD_USAGE_CAPS}, {RI_KBD_SCROLL, RI_KBD_USAGE_SCROLL}};
    const unsigned other = (h->locks ^ title_locks) & follow;
    unsigned n;
    typing = typing != 0;
    if (typing && !h->typing) h->compare = 1;
    h->typing = typing;
    /* With events on their way the title's locks are not yet what they will be. */
    if (!typing || !h->compare || h->count) return;
    h->compare = 0;
    for (n = 0; n < 3; ++n)
        if ((other & keys[n][0]) && h->owner[keys[n][1]] != RI_KBD_TITLE) {
            push(h, keys[n][1], 1);
            push(h, keys[n][1], 0);
        }
}
size_t ri_kbd_host_stamp(ri_kbd_host *h, uint64_t tick, ri_kbd_event *events, size_t room) {
    size_t n;
    for (n = 0; n < room && h->count; ++n) {
        events[n] = h->queue[h->first];
        events[n].tick = tick;
        h->given[events[n].usage] = events[n].down;
        h->first = (h->first + 1) % RI_KBD_EVENTS;
        --h->count;
    }
    return n;
}
void ri_kbd_host_reset(ri_kbd_host *h) {
    const unsigned locks = h->locks;
    memset(h, 0, sizeof(*h));
    h->locks = locks;
}

struct ri_kbd_device {
    ri_kbd_event queue[RI_KBD_EVENTS];
    size_t first, count, held;
    uint64_t period, ready, last;
    uint8_t keys[256], modifiers; /* keys: those that are down, in that order */
};
ri_kbd_device *ri_kbd_device_create(uint64_t report_ticks) {
    ri_kbd_device *d = (ri_kbd_device *)calloc(1, sizeof(*d));
    if (d) d->period = report_ticks;
    return d;
}
void ri_kbd_device_destroy(ri_kbd_device *device) { free(device); }
size_t ri_kbd_device_feed(ri_kbd_device *d, const ri_kbd_event *events, size_t count) {
    size_t n;
    for (n = 0; n < count && d->count < RI_KBD_EVENTS; ++n) {
        if (!valid(events[n].usage) || events[n].tick < d->last) break;
        d->last = events[n].tick;
        d->queue[(d->first + d->count++) % RI_KBD_EVENTS] = events[n];
    }
    return n;
}
uint64_t ri_kbd_device_next(const ri_kbd_device *d) {
    if (!d->count) return UINT64_MAX;
    return d->queue[d->first].tick > d->ready ? d->queue[d->first].tick : d->ready;
}
int ri_kbd_device_report(ri_kbd_device *d, uint64_t tick, ri_kbd_report *out) {
    const uint64_t at = ri_kbd_device_next(d);
    const ri_kbd_event *e;
    size_t n;
    if (!d->count || at > tick) return 0;
    e = &d->queue[d->first];
    if (modifier(e->usage)) {
        const uint8_t bit = (uint8_t)(1u << (e->usage - RI_KBD_MOD_FIRST));
        d->modifiers = (uint8_t)(e->down ? d->modifiers | bit : d->modifiers & ~bit);
    } else {
        for (n = 0; n < d->held && d->keys[n] != e->usage; ++n) {}
        if (e->down && n == d->held) d->keys[d->held++] = e->usage;
        if (!e->down && n < d->held) {
            --d->held;
            memmove(d->keys + n, d->keys + n + 1, d->held - n);
        }
    }
    d->first = (d->first + 1) % RI_KBD_EVENTS;
    --d->count;
    d->ready = at + d->period;
    memset(out, 0, sizeof(*out));
    out->connected = 1;
    out->modifiers = d->modifiers;
    place(out, d->keys, d->held);
    return 1;
}

uint32_t ri_kbd_us_character(unsigned usage, int shift, int caps) {
    /* From usage 0x1e on; a blank is a key that types nothing. */
    static const char plain[] = "1234567890    \x01-=[]\\ ;'`,./", shifted[] = "!@#$%^&*()    \x01_+{}| :\"~<>?";
    char c;
    if (usage >= 4 && usage < 0x1e) return (uint32_t)(usage - 4) + (!shift != !caps ? 'A' : 'a');
    if (usage < 0x1e || usage >= 0x1e + sizeof(plain) - 1) return 0;
    c = (shift ? shifted : plain)[usage - 0x1e];
    return c == 1 ? ' ' : c == ' ' ? 0 : (uint32_t)c;
}

void ri_kbd_repeat_event(ri_kbd_repeat *r, const ri_kbd_event *e, uint64_t delay, int repeats) {
    if (modifier(e->usage)) return;
    if (!e->down) {
        if (e->usage == r->usage) r->on = 0;
        return;
    }
    r->on = 0;
    if (!repeats) return;
    r->on = 1; r->usage = e->usage; r->due = e->tick + delay;
}
unsigned ri_kbd_repeat_due(ri_kbd_repeat *r, uint64_t tick, uint64_t interval) {
    if (!r->on || r->due > tick) return 0;
    r->due += interval;
    return r->usage;
}
