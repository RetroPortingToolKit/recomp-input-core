/* SPDX-License-Identifier: MIT */
#ifndef RECOMP_INPUT_TYPING_H
#define RECOMP_INPUT_TYPING_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Types host text on a guest's on-screen keyboard by tapping its keys. It only
 * looks at the finished touch screen and answers with a pen position, so guest
 * code and memory stay untouched. The console supplies the layouts. They hold
 * positions and characters, never pictures of the keys.
 *
 * Call ri_typing_frame once per guest frame. Serialize access to one object. */
#define RI_TYPING_QUEUE 64
#define RI_TYPING_MAX_CAPS 80
#define RI_TYPING_MAX_PAGES 16

/* A 16-bit picture with five bits per colour in any order. Bit 15 is ignored. */
typedef struct {
    const uint16_t *pixels;
    unsigned width, height, stride; /* The stride counts pixels. */
} ri_typing_picture;

typedef struct {
    uint16_t x, y;
    uint8_t width, height;
    /* Caps of one group look alike, apart from what is printed on them. Their
     * corners must therefore match. Groups are numbered from 0 to 7. */
    uint8_t group;
    /* This page shows the cap highlighted, unlike the rest of its group. At
     * least two others have to be plain. */
    uint8_t lit;
    /* What a tap types. 0 types nothing. Backspace is 8. */
    uint32_t character;
} ri_typing_cap;

typedef struct {
    const ri_typing_cap *caps;
    unsigned cap_count;
    /* The keyboard leaves this page by itself after one character. */
    int once;
} ri_typing_page;

/* Tapping this cap on page `from` leads to page `to`. Earlier entries win. */
typedef struct { uint8_t from, cap, to; } ri_typing_turn;

typedef struct ri_typing_layout {
    const ri_typing_page *pages;
    unsigned page_count;
    const ri_typing_turn *turns;
    unsigned turn_count;
    uint16_t board;     /* The exact colour around the caps. */
    uint8_t framed;     /* Bit per group whose caps have board on all sides. */
    uint8_t shading;    /* Bit per group with dithered shading. */
    uint8_t hold, gap;  /* Frames down, and frames up before the next tap. */
} ri_typing_layout;

typedef struct {
    uint64_t typed;
    uint64_t missing;  /* The keyboard has no such character. */
    uint64_t failed;   /* A page did not change as expected. */
    uint64_t refused;  /* The queue was full or no keyboard was up. */
} ri_typing_stats;

typedef struct ri_typing ri_typing;
/* The layouts must outlive the object. Returns null for an invalid layout. */
ri_typing *ri_typing_create(const ri_typing_layout *layouts, size_t count);
void ri_typing_destroy(ri_typing *typing);
/* Look at the frame just finished. Returns 1 with a position while the pen has
 * to be down until the next call, 0 otherwise. A null picture means none. */
int ri_typing_frame(ri_typing *typing, const ri_typing_picture *screen,
                    unsigned *x, unsigned *y);
/* A known keyboard is up, or was until a moment ago. */
int ri_typing_visible(const ri_typing *typing);
/* Queue one Unicode character. Returns 0 if it is refused. */
int ri_typing_put(ri_typing *typing, uint32_t character);
unsigned ri_typing_pending(const ri_typing *typing);
/* Forget everything not typed yet, such as when the player takes the pen. */
void ri_typing_clear(ri_typing *typing);
void ri_typing_get_stats(const ri_typing *typing, ri_typing_stats *stats);
#ifdef __cplusplus
}
#endif
#endif
