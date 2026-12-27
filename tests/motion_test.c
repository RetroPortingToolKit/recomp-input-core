/* SPDX-License-Identifier: MIT */
#include "recomp_input_motion.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
#define G 9.80665f
#define RADIAN 0.01745329f
static int near3(const double v[3], double x, double y, double z) {
    return fabs(v[0] - x) < 1e-4 && fabs(v[1] - y) < 1e-4 && fabs(v[2] - z) < 1e-4;
}
static ri_motion_sample turned(float x, float y, float z) {
    ri_motion m;
    ri_motion_sample s;
    const float rate[3] = {x, y, z};
    ri_motion_init(&m, RI_MOTION_USUAL);
    ri_motion_turn(&m, rate, 1);
    CHECK(ri_motion_take(&m, &s));
    return s;
}
static ri_motion_sample pushed(float x, float y, float z) {
    ri_motion m;
    ri_motion_sample s;
    const float force[3] = {x * G, y * G, z * G};
    ri_motion_init(&m, RI_MOTION_USUAL);
    ri_motion_force(&m, force);
    CHECK(ri_motion_take(&m, &s));
    return s;
}
static void axes(void) {
    ri_motion_sample s;
    s = turned(2, 0, 0); CHECK(near3(s.turn, -2, 0, 0) && near3(s.pull, 0, -1, 0)); /* the far edge comes up; no accelerometer: level at first */
    s = turned(0, 2, 0); CHECK(near3(s.turn, 0, 2, 0));   /* to the left */
    s = turned(0, 0, 2); CHECK(near3(s.turn, 0, 0, -2));  /* the right side comes up */
    s = pushed(0, 1, 0); CHECK(near3(s.pull, 0, -1, 0) && near3(s.turn, 0, 0, 0)); /* on a table */
    s = pushed(0, 0, -1); CHECK(near3(s.pull, 0, 0, -1)); /* the far edge is up: down is towards the player */
    s = pushed(1, 0, 0); CHECK(near3(s.pull, 1, 0, 0));   /* the right side is up: down is to the left */
    s = pushed(0, 4, 0); CHECK(near3(s.pull, 0, -4, 0));  /* a shake is no tilt, and it is told in full */
}
/* A turn that the gyroscope tells moves gravity as the accelerometer then has it. */
static void one_hand(void) {
    unsigned axis, i;
    for (axis = 0; axis < 3; axis += 2) {
        ri_motion m;
        ri_motion_sample s;
        float rate[3] = {0, 0, 0}, force[3];
        const double end = 0.6;
        rate[axis] = 1.0f;
        ri_motion_init(&m, RI_MOTION_USUAL);
        for (i = 0; i <= 60; ++i) ri_motion_turn(&m, rate, 1000000000u + i * 10000000u); /* it has no accelerometer */
        CHECK(ri_motion_take(&m, &s));
        /* What pushes up, in the axes of a controller that has turned by end. */
        force[0] = axis == 2 ? (float)sin(end) : 0.0f;
        force[1] = (float)cos(end);
        force[2] = axis == 0 ? (float)-sin(end) : 0.0f;
        {
            const ri_motion_sample told = pushed(force[0], force[1], force[2]);
            /* The way back to level takes a tenth a second. */
            for (i = 0; i < 3; ++i) CHECK(fabs(s.pull[i] - told.pull[i]) < 0.04);
            CHECK(told.pull[axis == 0 ? 2 : 0] * s.pull[axis == 0 ? 2 : 0] > 0.2);
        }
    }
}
static void samples(void) {
    ri_motion m;
    ri_motion_sample s, before;
    const float slow[3] = {0, 1, 0}, fast[3] = {0, 3, 0}, bad[3] = {0, (float)NAN, 0}, endless[3] = {(float)INFINITY, 0, 0};
    unsigned i;
    memset(&s, 0x55, sizeof(s));
    before = s;
    ri_motion_init(&m, RI_MOTION_USUAL);
    CHECK(!ri_motion_take(&m, &s) && !memcmp(&s, &before, sizeof(s)));
    ri_motion_turn(&m, bad, 5); ri_motion_force(&m, endless);
    CHECK(!ri_motion_take(&m, &s) && !memcmp(&s, &before, sizeof(s)));
    ri_motion_turn(&m, slow, 1000000u);
    ri_motion_turn(&m, fast, 5000000u);
    CHECK(ri_motion_take(&m, &s) && near3(s.turn, 0, 2, 0)); /* the mean: no turn is lost */
    for (i = 0; i < 10; ++i) CHECK(ri_motion_take(&m, &s) && near3(s.turn, 0, 2, 0));
    CHECK(ri_motion_take(&m, &s) && near3(s.turn, 0, 0, 0)); /* the controller went silent */
    ri_motion_turn(&m, slow, 9000000u);
    CHECK(ri_motion_take(&m, &s) && near3(s.turn, 0, 1, 0));
    ri_motion_init(&m, RI_MOTION_USUAL);
    CHECK(!ri_motion_take(&m, &s));
}
/* What a console's reader does with the samples, for pitch: it adds up the turns
 * and goes 3 percent of the way to what gravity says, with each sample. */
static double view_after(int percent, int corrected) {
    ri_motion m;
    double view = 0;
    uint64_t time = 1000000000u;
    int i;
    ri_motion_init(&m, percent);
    for (i = 0; i < 500; ++i) { /* 20 degrees up in half a second, and then still */
        const float pitch = (float)(i < 50 ? i : 50) * 0.4f * RADIAN;
        float rate[3] = {0, 0, 0}, force[3] = {0, 0, 0};
        ri_motion_sample s;
        rate[0] = i < 50 ? 40 * RADIAN : 0.0f;
        force[1] = G * (float)cos(pitch); force[2] = -G * (float)sin(pitch);
        ri_motion_force(&m, force);
        ri_motion_turn(&m, rate, time += 10000000u);
        CHECK(ri_motion_take(&m, &s));
        view += -s.turn[0] / RADIAN * 0.01;
        if (corrected) view += 0.03 * (atan2(-s.pull[2], -s.pull[1]) / RADIAN - view);
    }
    return view;
}
static void sensitivity(void) {
    static const int percents[] = {25, 50, 100, 200, 400};
    const float noise[3] = {RADIAN, -RADIAN, RADIAN}, rest[3] = {0, G, 0}, rate[3] = {0, 1, 0};
    ri_motion m;
    ri_motion_sample s;
    unsigned i;
    for (i = 0; i < 5; ++i) {
        const double wanted = 20.0 * percents[i] / 100.0;
        CHECK(fabs(view_after(percents[i], 0) - wanted) < 0.2);
        CHECK(fabs(view_after(percents[i], 1) - wanted) <= 0.08 * wanted + 0.5);
    }
    /* A gyroscope that is a degree a second off tilts nothing on a table, however long it lies there. */
    ri_motion_init(&m, RI_MOTION_MOST);
    for (i = 1; i < 100000u; ++i) {
        ri_motion_force(&m, rest);
        ri_motion_turn(&m, noise, i * (uint64_t)4000000u);
    }
    CHECK(ri_motion_take(&m, &s) && fabs(s.pull[0]) < 0.024 && s.pull[1] < -0.976 && fabs(s.pull[2]) < 0.024);
    /* Outside of the range is its nearest end. */
    ri_motion_init(&m, 1); ri_motion_turn(&m, rate, 1); CHECK(ri_motion_take(&m, &s) && near3(s.turn, 0, 0.25, 0));
    ri_motion_init(&m, 9999); ri_motion_turn(&m, rate, 1); CHECK(ri_motion_take(&m, &s) && near3(s.turn, 0, 4, 0));
}
int main(void) {
    axes();
    one_hand();
    samples();
    sensitivity();
    puts("motion: axes, units, mean, silence and sensitivity");
    return 0;
}
