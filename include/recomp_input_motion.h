/* SPDX-License-Identifier: MIT */
#ifndef RECOMP_INPUT_MOTION_H
#define RECOMP_INPUT_MOTION_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* The motion sensors of the host's controller as those of a console that is held
 * the same way. No SDL, thread, lock, clock or file. Serialize each object.
 *
 * What goes in is as SDL gives it: x right, y out of the controller's face, z
 * towards the player; turns in rad/s, counterclockwise is positive; force in m/s^2,
 * which reads +g along y at rest.
 *
 * What comes out has the axes of Nintendo's consoles: x left, y out of the face, z
 * away from the player, turns in rad/s, and the pull of gravity in g, so that rest
 * is 0 -1 0. Both sets are right-handed and half a turn about y apart: for a console
 * with the axes of SDL negate x and z of both. The caller has the console's units,
 * its rounding and its limits. */
enum { RI_MOTION_LEAST = 25, RI_MOTION_USUAL = 100, RI_MOTION_MOST = 400 }; /* sensitivity, in percent */
typedef struct { double turn[3], pull[3]; } ri_motion_sample;
typedef struct {
    double scale;
    uint64_t time;
    double down[3], start[3];     /* where gravity pulls now, and where a scaled tilt starts */
    double turned[3], pulled[3];  /* sums since the last take */
    unsigned turns, pulls, quiet;
    uint8_t weighs, heard;        /* it has an accelerometer too; a sensor has said something */
    ri_motion_sample last;
} ri_motion;
/* sensitivity: how far the console turns for a turn of the controller, 100 is as
 * far. Outside of the range above it is the nearest end. Also to begin anew, after
 * a time in which the sensors were not heard or did not count. */
void ri_motion_init(ri_motion *motion, int sensitivity);
/* What a sensor says, each time that it says it. time: the sensor's own, in
 * nanoseconds. What is no number is left out. */
void ri_motion_turn(ri_motion *motion, const float rate[3], uint64_t time);
void ri_motion_force(ri_motion *motion, const float force[3]);
/* The mean since the last take, so that no turn is lost between two of them.
 * Without anything new it is the last one again, but no turn goes on for long
 * without news. 0, and nothing is written, until a sensor has said something. */
int ri_motion_take(ri_motion *motion, ri_motion_sample *out);
#ifdef __cplusplus
}
#endif
#endif
