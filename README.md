# recomp-input-core

Current licensing and the grant for existing owner contributions are documented in [LICENSE-SCOPE.md](LICENSE-SCOPE.md).

Host controller selection, remapping and input policy extracted from shared
recomp-ui and Genesis runner code. It operates on caller-supplied standard
controller/keyboard snapshots; SDL2/SDL3 handles, event pumps, native device
names and gyro activation remain backend responsibilities.

Link `recomp-input::core` and include `recomp_input.h`. Create one context for
1-8 players and 1-32 logical actions. Publish a snapshot with `ri_update`, then
read independent per-player action masks with `ri_sample`. Every context owns
its settings, snapshots and capture state. Serialize access to one context;
different contexts have no shared mutable storage. No threads or disk I/O are
created by the service.

## Racing wheels

`recomp_input_wheel.h` recognises a racing wheel from its raw description and
writes a standard controller mapping for it. `recomp_input_sdl_wheel.h` is a
header-only SDL2/SDL3 adapter; the library itself still has no SDL dependency.
See [docs/WHEELS.md](docs/WHEELS.md).

## Existing contracts preserved

- The launcher button/axis/combo encoding is retained: 1 + button index,
  100 + axis index * 2 + direction, and 1000 + button mask. Indices are SDL
  standard game-controller indices. Action names and guest controller protocols
  remain console-owned.
- Genesis percentage deadzones use `pct * 32767 / 100` and strict comparisons.
  Keyboard and gamepad sources may be additive. Gameplay blocking returns no
  actions while preserving held physical inputs for normal resumption.
- Full-release detection uses recomp-ui's 8000 axis band. Capture waits for a
  release, then accepts a new button or an axis strictly beyond 20000.
- A deliberate controller assignment transfers that physical instance from a
  previous seat. Other controller assignments remain stable when devices
  disconnect. Duplicate enumeration rows with one live instance id are removed;
  two actual identical-model devices stay distinct.
- Friendly driver names and custom labels are retained; opaque GUIDs are never
  primary labels. Identical live names receive readable numbered list labels.

`RI_SOURCE_KEYBOARD` and `RI_SOURCE_GAMEPAD` are source bits; their OR means both.
Do not pass launcher mouse/GunCon source kinds 3/4 directly as this bitset. Those
native peripherals, touch and guest-specific analog conventions stay in the
console adapter. Gyro metadata is carried in device snapshots without polling
or enabling the sensor itself.

## Identity, hotplug and persistence

Live selection uses a backend instance id, including id zero. A GUID is a
model/profile key and may identify multiple physical controllers. Supply a
stable physical key from a serial/path when the backend has one; it is optional.
After disconnect, the service resolves an exact physical key, or an unambiguous
unclaimed matching GUID. Ambiguous identical-model reconnects remain disconnected
until explicitly selected, preserving input isolation rather than assigning an
unrelated controller. Saved/custom labels survive disconnects. Reuse of a live
id for a different physical key or model does not inherit the old seat.

Explicit edits go through a caller persistence callback before publication.
Return zero if saving fails; the entire edit, including a physical-seat transfer,
remains unapplied. Polling, sampling and ordinary reconnects do not write
settings. Read settings with `ri_get_player`, restore them through `ri_restore`,
and use existing engine/launcher file formats in the callback. There is no new
INI format or migration. The launcher adapter maps `player_key_bind`,
`player_pad_bind`, `player_gamepad_guid`, deadzone and friendly-name fields to
`ri_player`; its live `player_gamepad_instance` convention is id + 1 and must be
converted explicitly. Engines supply their own backend and persistence adapters.


## Action capacity and consumer rebuilds

`RI_MAX_ACTIONS` is 32, matching the width of `ri_sample`'s `uint32_t` mask.
Existing profiles keep their configured action count and existing bindings;
slots above that count are ignored. A Vita keyboard profile can use its existing
25 named actions without keeping a second mapping owner outside this core.

This extends the source API and changes the `ri_player` binary layout.
`ri_player` now contains 32 pad and key entries rather than 24: its binding
arrays grow by 48 bytes in total, the following identity/name fields move, and
the appended optional `deadzone_raw` adds another4 bytes (52 bytes total).
Rebuild the core and every consumer/callback using `ri_player` together on
re-pin; do not exchange raw structs with a binary built against the old header.
`ri_device`, binding encodings, context function signatures and the first 24
logical action numbers are unchanged.

`deadzone_raw=0` preserves the existing percentage policy. A host profile with
an exact legacy threshold may set1..32767 to retain that threshold without
rounding through a percentage; this value is validated before publication.

The core owns no saved-binding file format. Existing field-based native/launcher
settings keep their names and values, and consumers restore their existing
configured action count. Zero-initialize added slots when extending a profile.
Hosts that chose to store raw `ri_player` bytes must decode their own historical
record layout explicitly rather than reinterpret it using the new `sizeof`.
This does not change or migrate any native save data.
## Component checks

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure --timeout 0
```

Tests compile the unchanged pinned launcher_input.c against a deterministic SDL2
snapshot backend and compile the exact pinned Genesis deadzone/bind helpers.
They compare release bands and binding decisions over six axes, both signs,
four deadzones and all important extreme/threshold values. Realistic fixtures
exercise two same-model controllers, per-player button/key isolation, custom
labels, physical transfer, failed persistence, optional physical-key reconnect,
ambiguous GUIDs, instance-id reuse, capture, invalid records and settings restore.
This validates service policy; actual SDL2/SDL3 hardware, native peripherals,
launcher UI and gameplay integration remain later checks.

## Provenance

`PROVENANCE.json` records donor revisions and source hashes. The frozen launcher
oracle retains its MIT license under `licenses/`. Owner contributions are also
available under MIT as documented in `LICENSE-SCOPE.md`; historical donor
notices remain available. No game files, profiles, owner device data or captured
input is included.

## Analog profiles and finite haptics

`recomp_input_effects.h` adds native axis shaping and a serialized haptic owner.
The byte rescale, clipped pointer, and half-axis profiles preserve their
individual deadbands, signed endpoints, centres, and integer rounding. They do
not change stored bindings or guest pad layouts.

The haptic context combines two sources per player, routes their maximum motor
strengths to physical device IDs, expires frame or millisecond sources, renews
finite effects, and stops devices on transfer or release. Its backend callback
only applies the resulting motor command. Use the existing input owner or lock;
callbacks must not reenter that context. Release each device before closing its
handle, then destroy the context after its callers stop. Frame lifetimes use
unsigned 32-bit subtraction. Millisecond timestamps use one monotonic clock.
No worker, lock, SDL dependency, handle ownership, or hardware capabilities are
added by the provider.

## Host keyboard

`recomp_input_keyboard.h` makes a USB boot keyboard of a console out of the host's.
Usages are those of the USB HID tables, which SDL scancodes share. It has no lock,
clock, thread or file, and nothing in it may be logged, counted or hashed: what is
typed can be a password.

- A host that looks at what is held uses `ri_kbd_snapshot` and the latch, which keeps
  the keys from the controllers until all of them are up again.
- A host that gets events uses `ri_kbd_host`. It keeps the order, loses no tap, and
  decides at the press whether a key is typed or is a control. Call
  `ri_kbd_host_typing` and `ri_kbd_host_stamp` at each sampling point. The stamped
  events are what a recording keeps and a netplay peer sends.
- `ri_kbd_device` turns such events into reports, one event more in each. The tick of
  a report follows from the events alone, so it does not matter when it is asked for.
- `ri_kbd_us_character` and `ri_kbd_repeat` are for consoles whose keyboard library is
  host code. There is one layout, written from the US standard.

The unit was written for this repository. Section A behaves as the host half of wiillr's
`src/keyboard.c` (lines 33-53 at `e264f32`, Matthew Stanley), which has not moved here yet.

## Controller motion

`recomp_input_motion.h` turns the gyroscope and the accelerometer of the host's
controller into those of a console: the axes of Nintendo's consoles, turns in rad/s and
the pull of gravity in g. Units, rounding and limits of the console stay with the
consumer, and so does switching the sensors on. There is one `ri_motion` for each
controller, and it is not shared between threads.

- Between two samples of the console it takes the mean, so that no turn is lost.
- `sensitivity` is in percent, 25 to 400. Gravity tilts as far as the scaled turn, or a
  game that corrects its aim with gravity would pull it back.
- Without an accelerometer gravity follows the turns and goes back to level slowly.

It was moved here from `apps/ctr_motion.cpp` of a 3DS engine by the same author, which is not public (Matthew Stanley, given under MIT).

## Used by

Public repositories that pin this core as a submodule today:

- [ndsrecomp](https://github.com/RetroPortingToolKit/ndsrecomp) — Nintendo DS
- [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp) — Sony PlayStation
- [snesrecomp](https://github.com/RetroPortingToolKit/snesrecomp) — Super Nintendo
- [cdirecomp](https://github.com/mstan/cdirecomp) — Philips CD-i
- [gbarecomp](https://github.com/mstan/gbarecomp) — Game Boy Advance
- [nesrecomp](https://github.com/mstan/nesrecomp) — NES
- [segagenesisrecomp](https://github.com/mstan/segagenesisrecomp) — Sega Genesis / Mega Drive
- [smsggrecomp](https://github.com/mstan/smsggrecomp) — Sega Master System / Game Gear
- [vbrecomp](https://github.com/mstan/vbrecomp) — Virtual Boy
- [wiillr](https://github.com/mstan/wiillr) — Nintendo Wii

---

<p align="center">
  <sub><b>R.A.I.D. — Retro AI Development</b> · a Discord for AI-assisted retro reverse-engineering, decomp &amp; recomp</sub>
</p>

<p align="center">
  <a href="https://discord.gg/Ad9BwSzctP"><img src=".github/raid-discord.png" alt="Join the Retro AI Development (R.A.I.D.) Discord" width="200"></a>
</p>
`ri_player_device_id` exposes the selected live backend ID for handle-owning adapters; it distinguishes disconnect from a valid ID of zero and does not choose or own a device.

## Typing on an on-screen keyboard

`recomp_input_typing.h` lets a player type on a guest's own on-screen keyboard.
It reads the finished touch screen once per frame, recognises a known keyboard
and answers with a pen position that taps the keys. It never reads or writes
guest code or memory. The host decides where characters come from, applies the
pen and gives the player's own pen priority with `ri_typing_clear`.

The console supplies each layout as data: the rectangle, group and character of
every key on every page, which keys the page shows highlighted, and which key
leads to which page. A layout holds positions and characters, never pictures or
their hashes. A page is shown if every key stands on the exact board colour,
keys of one group look alike at their corners, and exactly the expected ones are
highlighted, in whatever colour. One pressed key may differ. Checking stops at
the first difference.

A character missing on the current page is reached by the shortest known way. A
page counts as changed only when its keys were drawn anew and then kept still
for three frames, so a highlighted shift key alone does not count. If that takes
over 40 frames the character is given up instead of typing a wrong one. The
queue holds 64 characters and is dropped when the keyboard has been away for 30
frames. `tests/typing_test.c` uses an invented keyboard on a guest that draws
up to eight frames late.
