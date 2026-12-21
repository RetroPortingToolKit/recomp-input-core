# Racing wheels

Wheels reach SDL as raw joysticks, so code that lists standard controllers never
sees them. `ri_wheel_mapping` turns one into a standard controller mapping:

| Wheel | Standard control |
|---|---|
| Steering | left stick X |
| Throttle / brake | right / left trigger |
| Clutch | right stick Y, positive half |
| Paddles | left / right shoulder |
| D-pad, face buttons, Start, Back | same names |

With SDL, include `recomp_input_sdl_wheel.h` after the SDL header and call
`ri_sdl_map_wheels()` before listing controllers and on every joystick-added
event. Mappings from SDL or the player always win. SDL2 sends no
controller-added event for a wheel mapped this way; SDL3 does. Read axes through
`ri_sdl_controller_axis` with one `ri_pedal_gate` per open wheel: a pedal that
has not reported yet can read as half pressed.

`ri_wheel_advice` names the player's next step for a wheel that exposes no
steering axis: the T300RS in PS4 mode, or a Thrustmaster base without its driver.

Force feedback is not implemented. Nothing here was checked on real hardware;
the layouts come from the sources below and were exercised with a simulated
DirectInput device.

## Layouts

Axis numbers are SDL's DirectInput numbers: rank among the axes present, in the
order X, Y, Z, Rx, Ry, Rz, Slider0, Slider1. "Rest max" pedals read +32767 when
released. CONFIRMED means two or more independent sources agree; INFERRED means
one source, or derived. Wheels without a row use their maker's row, or a generic
layout. Simagic has no row because its axis order is not known.

| Wheel (VID:PID) | axes / buttons / hats | steer | throttle | brake | clutch | pedal rest | status, sources |
|---|---|---|---|---|---|---|---|
| **T300RS PS3 mode 044f:b66e** | 4 / 13 / 1 | a0 X | **a2 Rz** | **a1 Y** | a3 Slider | max | CONFIRMED LMU, RW, BNG, MAC |
| T300RS PS3 advanced (F1 rim) 044f:b66f | 4 / 25 / 1 | a0 | a2 Rz | a1 Y | a3 | max | INFERRED (descriptor) TMFF |
| **T300RS PS4 mode 044f:b66d** | 6 / 14 / 1 (X,Y,Z,Rx,Ry,Rz) | unknown | unknown | unknown | unknown | - | see note 1. GIMX, TMFF |
| Thrustmaster start-up id 044f:b65d (no TM driver) | 4 / 13 / 1 | a0 X | not on any axis | not on any axis | - | - | INFERRED, note 2. MAC, RW |
| T150 044f:b677 | 4 / 13 / 1 | a0 | a2 Rz | a1 Y | a3 | max | CONFIRMED LMU, RW |
| TMX 044f:b67f | 4 / 13 / 1 | a0 | a2 Rz | a1 Y | a3 | max | INFERRED (one source) LMU |
| T500RS 044f:b65e | 4 / 13 / 1 | a0 | a2 Rz | a1 Y | a3 | max | CONFIRMED LMU, RW, BNG |
| TX 044f:b669 | 4 / 13 / 1 | a0 | a2 Rz | a1 Y | a3 | max | CONFIRMED LMU, BNG |
| T-GT / T-GT II 044f:b684 | 8 / 25 / 1 | a0 | **a5 Rz** | a1 Y | **a6** | max | axis kinds CONFIRMED LMU, BNG; index from "8 axes", INFERRED |
| T248 044f:b696 ("Advanced Mode Racer") | 10 in LMU / 26 / 1 | a0 | a5 Rz | a1 Y | a6 | max | kinds LMU; index INFERRED (Z,Rx,Ry also present) |
| **G29 046d:c24f** | 4 / 25 / 1 | a0 X | **a1 Y** | **a2 Rz** | a3 Slider0 | max | CONFIRMED LMU, BNG, ETS |
| **G920 046d:c262** | 4 / 18 / 1 | a0 | a1 Y | a2 Rz | a3 Slider0 | max | CONFIRMED LMU, BNG |
| G923 PS 046d:c266, Xbox 046d:c26e | count unstated | a0 | a1 Y | a2 Rz | a3 Slider0 | max | kinds CONFIRMED LMU, BNG; index assumes 4 axes like the G29 |
| **G27 046d:c29b**, G25 046d:c299 | **5** / 23, 19 / 1 | a0 | a1 Y | a2 Rz | **a4 Slider1** (a3 = unused/combined) | max | CONFIRMED LMU, BNG, ETS; count RW |
| Driving Force GT 046d:c29a | unknown / 21 / 1 | a0 | a1 Y | a2 Rz | none | max | CONFIRMED LMU, BNG, ETS |
| Logitech compatibility id 046d:c294 | 2 / 12 / 1 | a0 | a1 combined | a1 combined | - | centre | INFERRED RW |
| Fanatec CSL DD / GT DD Pro 0eb7:0020 | 8 / 108 / 1 | a0 | a1 Y | **a5 Rz** | a6 Slider0 | max | kinds CONFIRMED LMU, BNG; index from "8 axes" |
| Moza R5 346e:0004, R9 346e:0002 | 8 / 128 / 1 | a0 | **a2 Z** | a5 Rz | a6 Slider0 | **min** | kinds CONFIRMED LMU, BNG; index from "8 axes" |
| Simagic Alpha 0483:0522 | 7 / 116 / 1 | a0 | Slider0 = a5 or a6 | a1 Y | Rx = a2 or a3 | **min** | INFERRED LMU; which axis is missing is unknown |

1. **b66d (T300RS, PS4 switch position)**: a DualShock-4-shaped report. The declared axes X,Y,Z,Rz sit at 0x80 and Rx/Ry are
   unused; steering and pedals are in vendor bytes 43-50 that DirectInput does not expose. So expect six idle axes and
   working buttons only (INFERRED from GIMX and hid-tmff2; no Windows capture found). Do not guess an axis map for it;
   tell the player to use the PS3 position. SDL's HIDAPI PS4 driver does NOT take it: Thrustmaster is excluded
   (SDL2 `SDL_hidapijoystick.c:199-206`), checked because it looked likely.
2. **b65d**: a Thrustmaster base before its driver switches it. Pedals are vendor-page bytes. Fix is the Thrustmaster driver.
3. **Logitech axes above assume G HUB / LGS is installed**, whose OEM mapping renames the axes (LIB line 358). Raw HID for
   G29, G923 PS, G25, G27 is Y=clutch, Z=throttle, Rz=brake, i.e. a1 clutch, a2 throttle, a3 brake (HM descriptors).
   Seeing that on Windows without G HUB is INFERRED. G920 is a1/a2/a3 = throttle/brake/clutch both ways.
4. **"Combined pedals"** in the Logitech software leaves Y and Rz at centre and puts both pedals on a slider (ETS has a
   detection rule for exactly this: `gte(max(abs(y),abs(rz)),0.25)` means separate). A `~` trigger mapping then reads half-pressed.

## Buttons (0-based SDL index)

| | T300RS b66e, T150, T500RS | G29, G923 PS | G920 | G27 | DFGT | b65d start-up (PS3-pad order) |
|---|---|---|---|---|---|---|
| left paddle / right paddle | **0 / 1** | **5 / 4** | **5 / 4** | **5 / 4** | 5 / 4 | 4 / 5 |
| Cross or A | 5 | 0 | 0 | red 1-4 = 0-3 | 0 | 1 |
| Circle or B | 4 | 2 | 1 | - | 2 | 2 |
| Square or X | 3 | 1 | 2 | - | 1 | 0 |
| Triangle or Y | 2 | 3 | 3 | - | 3 | 3 |
| Select/Share/View | 6 | 8 | 6 or 7 (sources conflict) | - | 8 | 8 |
| Start/Options/Menu | 7 | 9 | 7 or 6 (sources conflict) | - | 9 | 9 |
| L2 / R2 | 9 / 8 | 7 / 6 | none | L1,R1 = 7,6 | 7 / 6 | 6 / 7 |
| L3 / R3 | 10 / 11 | 11 / 10 | LSB 9, RSB 8 | L2,R2 = 20,19; L3,R3 = 22,21 | 11 / 10 | 10 / 11 |
| PS / Xbox | 12 | 24 | 10 | - | 20 | 12 |
| D-pad | hat 0 | hat 0 | hat 0 | hat 0 (on the shifter) | hat 0 | hat 0 |
| H-shifter 1-6, R | separate device | 12-17, 18 | 12-17, 11 | 8-13, 14 | - | - |

Status: T300RS/T150/T500RS CONFIRMED (RW, LIB; paddles also LMU, BNG). G29 CONFIRMED (RW, LIB, LMU, BNG). G920 CONFIRMED except
View/Menu (RW says View 6, Menu 7; LIB's hardware capture says Menu 6, View 7). G27 paddles CONFIRMED, rest RW + LIB. DFGT paddles
CONFIRMED, rest INFERRED (LIB). TX (Xbox rim): paddles 0/1 CONFIRMED (LMU, BNG); its face-button labels unknown.
T-GT: paddles 0/1 CONFIRMED; others unknown. T248: paddles 0/1, Triangle/Square/Circle/Cross 2/3/4/5, 6/7, R2/L2 8/9, PS 12,
**L3/R3 21/22** INFERRED (LIB). Fanatec and Moza buttons belong to the rim: paddles down/up = Fanatec 5/4, Moza 12/13 (LMU, BNG),
everything else is rim-specific.

## Linux evdev differences (SDL index = ascending ABS code; hats are hats, not axes)

| Setup | a0 | a1 | a2 | a3 | source |
|---|---|---|---|---|---|
| T300RS b66e, kernel generic driver | steer | brake | throttle | clutch | same as Windows. MAC descriptor, LIB lines 63-69 |
| T300RS b66e, hid-tmff2 | steer | **clutch** | throttle | **brake** | TMFF rewrites the descriptor, `hid-tmt300rs.c:87-110` |
| G29, G27, G25 (hid-lg4ff) | steer | **clutch** | **throttle** | **brake** | HM descriptors, LIB. DFGT: Y throttle, Z brake (a1, a2) |
| G920 | steer | throttle | brake | clutch | RW, LIB |

SDL3's own LG4FF HIDAPI driver gives G29/G27/G25 this same Linux order (`SDL3 SDL_hidapi_lg4ff.c:686-700`); it is off by default on
Windows (same file, 113-122). Buttons on Linux: G29 same as Windows (RW). T300RS on Linux: not independently confirmed.

## Sources
- LMU: Le Mans Ultimate factory DirectInput presets: https://github.com/MCheli/RigReady/tree/main/fixtures/rigs/mark-full/files/Program%20Files%20(x86)/Steam/steamapps/common/Le%20Mans%20Ultimate/UserData/Controller/Presets
  (the id-to-axis numbering is my decoding: 0-15 = X+,X-,Y+,Y-,...,S1-; 16-19 hat; 32+ = buttons. It agrees with every other source.)
- RW: Rewired hardware maps: https://github.com/SnowDayTeam/SnowDay/tree/master/Assets/Tools/Rewired/Internal/Data/Controllers/HardwareMaps/Joysticks (files LogitechG25/G27/G29/G920, ThrustMasterT150, ThrustmasterT500RS, ThrustmasterT300RS_PS3, ThrustmasterFFBWheel)
- BNG: table generated from BeamNG's factory input maps: https://github.com/dubrovskiy-yevhen-stakelogic/gt-2-pc/blob/main/src/platform/input/wheel_profiles_data.h
- ETS: SCS default input setup: https://github.com/IDeserveToBeWrited/defATS/blob/master/def/def/default_input_setup.sii
- MAC: T300RS macOS driver, reads the raw descriptor: https://github.com/Akellacom/thrustmaster_t300rs_gt_macos_driver/blob/main/Sources/ThrustmasterWheel/ReportTranslator.swift
- TMFF: Linux T300RS driver: https://github.com/Kimplul/hid-tmff2/blob/master/src/tmt300rs/hid-tmt300rs.c
- GIMX: T300RS PS4 report: https://github.com/matlo/GIMX/blob/master/shared/gimxcontroller/include/t300rs_ps4.h and .../src/t300rs_ps4.c
- HM: descriptor collection: https://github.com/hifihedgehog/HIDMaestro/tree/master/profiles
- LIB: https://github.com/librecorsa/librecorsa/blob/main/docs/WHEEL-HARDWARE.md (browser axis numbers differ from SDL's; its button numbers do not)
- SDL: https://github.com/libsdl-org/SDL/tree/release-2.32.10/src/joystick and https://github.com/libsdl-org/SDL/tree/release-3.4.14/src/joystick
- DB: https://github.com/mdqinc/SDL_GameControllerDB/blob/master/gamecontrollerdb.txt
