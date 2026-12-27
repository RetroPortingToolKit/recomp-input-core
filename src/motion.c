/* SPDX-License-Identifier: MIT */
#include "recomp_input_motion.h"
#include <math.h>
#include <string.h>
#define GRAVITY 9.80665
/* A resting controller's noise, in rad/s. It must not tilt the console slowly. */
#define STILL 0.01
/* Takes without a word of the gyroscope after which a turn is over. */
#define QUIET 10u

static double length(const double v[3]) { return sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
static void towards(double from[3], const double to[3], double part) {
    double result[3], size;
    int i;
    for (i = 0; i < 3; ++i) result[i] = from[i] + part * (to[i] - from[i]);
    size = length(result);
    if (size < 0.001) return;
    for (i = 0; i < 3; ++i) from[i] = result[i] / size;
}
/* How a fixed direction moves for someone who turns by axis, in radians. */
static void seen_after(double v[3], const double axis[3]) {
    const double angle = length(axis);
    double k[3], across[3], along;
    int i;
    if (angle == 0.0) return;
    for (i = 0; i < 3; ++i) k[i] = axis[i] / angle;
    across[0] = k[1] * v[2] - k[2] * v[1];
    across[1] = k[2] * v[0] - k[0] * v[2];
    across[2] = k[0] * v[1] - k[1] * v[0];
    along = (k[0] * v[0] + k[1] * v[1] + k[2] * v[2]) * (1.0 - cos(angle));
    for (i = 0; i < 3; ++i) v[i] = v[i] * cos(angle) - across[i] * sin(angle) + k[i] * along;
}
static int numbers(const float v[3]) { return isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2]); }
static double least(double a, double b) { return b < a ? b : a; }

void ri_motion_init(ri_motion *m, int sensitivity) {
    memset(m, 0, sizeof *m);
    if (sensitivity < RI_MOTION_LEAST) sensitivity = RI_MOTION_LEAST;
    if (sensitivity > RI_MOTION_MOST) sensitivity = RI_MOTION_MOST;
    m->scale = (double)sensitivity / 100.0;
    m->down[1] = m->start[1] = m->last.pull[1] = -1.0; /* on a table */
}
void ri_motion_turn(ri_motion *m, const float rate[3], uint64_t time) {
    static const double level[3] = {0.0, -1.0, 0.0};
    double turn[3], by[3], speed, seconds;
    int i;
    if (!numbers(rate)) return;
    turn[0] = -rate[0]; turn[1] = rate[1]; turn[2] = -rate[2];
    speed = length(turn);
    seconds = m->time != 0u && time > m->time ? least((double)(time - m->time) / 1.0e9, 0.1) : 0.0;
    m->time = time;
    for (i = 0; i < 3; ++i) m->turned[i] += turn[i];
    ++m->turns;
    if (!m->weighs) towards(m->down, level, 0.1 * seconds); /* nothing else corrects it */
    if (speed < STILL) return;
    for (i = 0; i < 3; ++i) by[i] = turn[i] * seconds;
    seen_after(m->down, by);
    /* Only while the player turns, so that nothing creeps under a still aim. */
    towards(m->start, m->down, least(1.0, 0.2 * speed * seconds));
}
/* A game, or the console's library before it, corrects pitch and roll with
 * gravity. The controller's own gravity would pull a scaled turn back, so gravity
 * tilts as far as the game sees the turn. */
static void shown_down(const ri_motion *m, double out[3]) {
    const double along = m->start[0] * m->down[0] + m->start[1] * m->down[1] + m->start[2] * m->down[2];
    double across[3], size, angle;
    int i;
    for (i = 0; i < 3; ++i) across[i] = m->down[i] - along * m->start[i];
    size = length(across);
    if (size < 1.0e-6) { memcpy(out, m->down, sizeof m->down); return; }
    angle = m->scale * atan2(size, along);
    for (i = 0; i < 3; ++i) out[i] = m->start[i] * cos(angle) + across[i] / size * sin(angle);
}
void ri_motion_force(ri_motion *m, const float force[3]) {
    double pull[3], size;
    int i;
    if (!numbers(force)) return;
    /* The host's points away from the earth at rest, the console's towards it. */
    pull[0] = force[0] / GRAVITY; pull[1] = -force[1] / GRAVITY; pull[2] = force[2] / GRAVITY;
    size = length(pull);
    if (size > 0.6 && size < 1.4) {
        double unit[3];
        for (i = 0; i < 3; ++i) unit[i] = pull[i] / size;
        towards(m->down, unit, m->weighs ? 0.02 : 1.0);
        if (!m->weighs) memcpy(m->start, m->down, sizeof m->start);
        m->weighs = 1;
    }
    for (i = 0; i < 3; ++i) m->pulled[i] += pull[i];
    ++m->pulls;
}
int ri_motion_take(ri_motion *m, ri_motion_sample *out) {
    int i;
    m->heard = m->heard || m->turns || m->pulls;
    if (!m->heard) return 0;
    if (m->turns) {
        m->quiet = 0;
        for (i = 0; i < 3; ++i) m->last.turn[i] = m->turned[i] * (m->scale / m->turns);
    } else if (m->quiet >= QUIET) {
        for (i = 0; i < 3; ++i) m->last.turn[i] = 0.0;
    } else {
        ++m->quiet;
    }
    if (m->pulls) {
        double shown[3];
        shown_down(m, shown);
        for (i = 0; i < 3; ++i) {
            m->last.pull[i] = m->pulled[i] / m->pulls;
            if (m->scale != 1.0) m->last.pull[i] += shown[i] - m->down[i];
        }
    } else if (!m->weighs) {
        shown_down(m, m->last.pull);
    }
    for (i = 0; i < 3; ++i) m->turned[i] = m->pulled[i] = 0.0;
    m->turns = m->pulls = 0u;
    *out = m->last;
    return 1;
}
