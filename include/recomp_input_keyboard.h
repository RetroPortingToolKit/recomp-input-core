/* SPDX-License-Identifier: MIT */
#ifndef RECOMP_INPUT_KEYBOARD_H
#define RECOMP_INPUT_KEYBOARD_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* The keyboard of the host as a USB keyboard of a console. Usages are those of
 * page 7 of the USB HID usage tables; SDL scancodes 4 to 231 are the same
 * numbers. No SDL, thread, lock, clock or file. Serialize each object.
 *
 * PRIVATE: what passes through here can be a password. No function logs,
 * counts or hashes it, and callers must not do so either. */
enum {
    RI_KBD_KEYS = 6,          /* in one report */
    RI_KBD_ROLLOVER = 1,      /* in all six places: more keys than that are down */
    RI_KBD_FIRST = 4, RI_KBD_LAST = 0xdd,
    RI_KBD_MOD_FIRST = 0xe0, RI_KBD_MOD_LAST = 0xe7,
    RI_KBD_USAGE_CAPS = 0x39, RI_KBD_USAGE_NUM = 0x53, RI_KBD_USAGE_SCROLL = 0x47
};
enum { RI_KBD_NUM = 1, RI_KBD_CAPS = 2, RI_KBD_SCROLL = 4 }; /* locks, as in the LED report */
typedef struct {
    uint8_t connected, modifiers; /* bit n of modifiers: usage 0xe0 + n */
    uint8_t keys[RI_KBD_KEYS];    /* 0 for an empty place */
} ri_kbd_report;

/* A. For a host that looks at what is held. held[u] is not zero while usage u
 * is down; count may be shorter than the table, held may be null. Keys 4 to
 * 223 come in ascending order. Returns whether any key is held. */
int ri_kbd_snapshot(const uint8_t *held, size_t count, int connected, ri_kbd_report *out);
/* The keys stay taken from the controllers from the begin of typing until
 * typing is over and all of them are up. */
typedef struct { uint8_t typing, captured; } ri_kbd_latch;
void ri_kbd_latch_begin(ri_kbd_latch *latch, int typing);
void ri_kbd_latch_held(ri_kbd_latch *latch, int any_held);

/* B. For a host that says when a key goes down or up, in the order of the
 * calls, so that no tap is lost. Who gets a key is decided when it goes down
 * and stays so until it is up: the key that opened a keyboard on the screen is
 * not typed into it, and the one that closed it is no button as well. */
typedef struct { uint64_t tick; uint8_t usage, down; } ri_kbd_event;
enum { RI_KBD_EVENTS = 256 }; /* that a host or a device holds */
typedef enum { RI_KBD_NOBODY, RI_KBD_TITLE, RI_KBD_CONTROLS } ri_kbd_owner;
typedef struct ri_kbd_host ri_kbd_host;
ri_kbd_host *ri_kbd_host_create(void);
void ri_kbd_host_destroy(ri_kbd_host *host);
/* Returns whose key it is, for a release whose it was. NOBODY: no key of a
 * keyboard, or a release of one that is not down here. A press of a key that is
 * down changes nothing. More than RI_KBD_EVENTS between two stamps: every key of
 * the title goes up, and what was typed since the last stamp is lost. */
ri_kbd_owner ri_kbd_host_key(ri_kbd_host *host, unsigned usage, int down);
/* The window lost the keyboard: every key goes up. The caller hands over no
 * press until it is back. */
void ri_kbd_host_let_go(ri_kbd_host *host);
/* The locks that are on at the host, RI_KBD_NUM and so on. */
void ri_kbd_host_locks(ri_kbd_host *host, unsigned locks);
/* Whether the title takes keys now, at each sampling point. title_locks: the
 * locks that are on for the title. When typing begins, and after let_go, each of
 * `follow` that differs from the host's is tapped first, so that capital letters
 * are what the light on the host's keyboard says. */
void ri_kbd_host_typing(ri_kbd_host *host, int typing, unsigned title_locks, unsigned follow);
/* Moves up to `room` events of the title out, with this tick. The rest comes
 * next time. */
size_t ri_kbd_host_stamp(ri_kbd_host *host, uint64_t tick, ri_kbd_event *events, size_t room);
/* Another title: no events, no key is anybody's, nobody types. The locks stay. */
void ri_kbd_host_reset(ri_kbd_host *host);

/* C. A boot keyboard that makes reports of such events. What it answers follows
 * from its calls and their ticks alone, so a replay and a netplay peer agree. */
typedef struct ri_kbd_device ri_kbd_device;
/* report_ticks: the least time between two reports. */
ri_kbd_device *ri_kbd_device_create(uint64_t report_ticks);
void ri_kbd_device_destroy(ri_kbd_device *device);
/* Returns how many it took: fewer when it is full, or up to the first one that
 * is no key or goes back in time. */
size_t ri_kbd_device_feed(ri_kbd_device *device, const ri_kbd_event *events, size_t count);
/* The tick of the next report, UINT64_MAX without one. */
uint64_t ri_kbd_device_next(const ri_kbd_device *device);
/* Whether a report is due at this tick, and which. Each has exactly one event
 * more than the one before: a library that takes the releases of a report before
 * the presses would turn two of them around. Keys are in the order in which they
 * went down. However late it is asked for, a report counts from ri_kbd_device_next. */
int ri_kbd_device_report(ri_kbd_device *device, uint64_t tick, ri_kbd_report *out);

/* D. The character of a key on a US keyboard (ANSI INCITS 154), 0 for a key that
 * types none. The keypad is not in it: Num Lock and the console decide there. */
uint32_t ri_kbd_us_character(unsigned usage, int shift, int caps);

/* E. Repeat of the key that went down last, with the caller's times. All zero:
 * nothing repeats. */
typedef struct { uint64_t due; uint8_t usage, on; } ri_kbd_repeat;
/* repeats: whether this key does so; one that does not still ends the repeat of
 * another. A modifier neither repeats nor ends anything. */
void ri_kbd_repeat_event(ri_kbd_repeat *repeat, const ri_kbd_event *event, uint64_t delay, int repeats);
/* The usage that repeats at `due` if that is not after this tick, else 0; then
 * the next one is `interval` later. */
unsigned ri_kbd_repeat_due(ri_kbd_repeat *repeat, uint64_t tick, uint64_t interval);
#ifdef __cplusplus
}
#endif
#endif
