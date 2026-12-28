#ifndef RECOMP_INPUT_WHEEL_H
#define RECOMP_INPUT_WHEEL_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Racing wheels reach the host as raw joysticks: DirectInput and evdev report
 * axes and buttons without saying what they do, so a backend that only offers
 * standard controllers never lists them. This turns a raw description into a
 * standard controller mapping. No backend dependency; the SDL2/SDL3 adapter is
 * recomp_input_sdl_wheel.h. */
#define RI_RAW_MAX_AXES 16
/* Where the raw axis and button numbers come from; the orders differ. */
#define RI_RAW_DIRECTINPUT 0
#define RI_RAW_EVDEV 1
#define RI_RAW_OTHER 2
typedef struct {
 uint16_t vendor,product;
 int backend;              /* RI_RAW_* */
 int reported_wheel;       /* the backend itself classifies it as a wheel */
 unsigned axes,buttons,hats;
 char name[64],guid[40];
 /* Resting positions, when read. Zero means unknown: many wheels report
  * centre for a pedal until it is first touched. */
 int16_t rest[RI_RAW_MAX_AXES];
} ri_raw_device;
/* A steering wheel, as opposed to a pad, a stick, or loose pedals/shifters. */
int ri_is_wheel(const ri_raw_device *device);
/* What the player must do before a recognised wheel can be used, or NULL. Such
 * a wheel gets no mapping: it would be listed but could not steer. */
const char *ri_wheel_advice(const ri_raw_device *device);
/* Write a standard mapping ("guid,name,leftx:a0,...") for a wheel: steering on
 * leftx, throttle and brake on the right and left triggers, any clutch on the
 * positive half of righty. Returns zero, with
 * an empty string, if it is not a wheel or cannot be expressed. */
int ri_wheel_mapping(const ri_raw_device *device,char *out,size_t capacity);

/* A full-travel pedal that has not reported yet reads as half pressed. Hold it
 * released until it reports any other position. One gate per opened device. */
#define RI_GATE_AXES 6
typedef struct {
 uint8_t moved;
} ri_pedal_gate;
int16_t ri_pedal_value(ri_pedal_gate *gate,unsigned axis,int16_t value);
#ifdef __cplusplus
}
#endif
#endif
