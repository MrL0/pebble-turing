# AGENTS.md

Guidance for coding agents (and humans) working on this repo. Keep this file up
to date when you change the build, structure, or the rendering engine.

## What this is

**Turing** — a watchface for the **Pebble Time 2** (platform `emery`, 200×228)
on the modern Pebble SDK. Four columns of scrambled sliding digits; the current
24-hour time rolls into a red highlight bar. The repo root *is* the Pebble
project (flattened — there is no `turing/` subdirectory).

## Repo layout

```
package.json        app metadata: UUID, displayName, targetPlatforms (emery only),
                    messageKeys, watchapp.watchface flag, pebble-clay dependency
wscript             waf build; derives ENABLE_TOUCH from the watchface flag (see below)
src/c/turing.c      the whole watchface (single file): render engine + config + weather
src/pkjs/
  index.js          PebbleKit JS: weather fetch (Open-Meteo) + Clay bootstrap
  config.js         Clay settings schema
  custom-clay.js    Clay custom fn: wide-field right-disable + reset button
flake.nix/.lock     Nix flake: full Pebble toolchain via pebble.nix
.envrc              direnv: `use flake`
reference/          GIT-IGNORED, local-only. Enigma+ clone + Slides.of.Time.pbw.
                    Do NOT publish or `git add -f` these (the .pbw is proprietary).
```

Git-ignored / regenerated: `build/`, `node_modules/`, `.direnv/`,
`.lock-waf_linux_build`, `pebble_screenshot_*.png`. A clean checkout rebuilds
fully (the build runs `npm install` to fetch pebble-clay).

## Dev environment & commands

The toolchain comes from the Nix flake ([pebble.nix](https://github.com/pebble-dev/pebble.nix)) —
the official Pebble SDK installer does not work on NixOS. Enter the dev shell
with direnv (`direnv allow`) or `nix develop`, then run from the repo root:

```sh
pebble build                                   # build (emery)
pebble install --emulator emery                # run in the emulator
pebble install --emulator emery --logs         # + stream APP_LOG (reliable)
pebble screenshot --emulator emery --no-open   # capture a screenshot
pebble install --cloudpebble                   # install to a physical watch
```

When scripting outside an interactive shell, wrap commands:
`direnv exec . bash -c 'pebble build'`.

- Build output is named after the repo **directory** (e.g. `build/turing.pbw`
  if the dir is `turing`), NOT `package.json`'s `name`.
- The emulator **cannot inject touch events** — verify touch on physical
  hardware only. Everything else renders fine in the emulator; a screenshot is
  the quickest correctness check for layout changes.

## Watchface vs. watchapp (ENABLE_TOUCH)

`package.json` `pebble.watchapp.watchface` is the single toggle:

- `true` (default) → a **watchface**. `wscript` does NOT define `ENABLE_TOUCH`,
  so all touch/drag code (guarded by `#ifdef ENABLE_TOUCH` in `turing.c`) is
  compiled out and the touch sensor is never enabled.
- `false` → a **watchapp**. `wscript` defines `ENABLE_TOUCH`; the drag-to-reveal
  touch UI is included. Launch from the app menu.

Rationale: on current PT2 firmware raw touch is delivered to **watchapps only**,
never to a frontmost watchface (the firmware `sys_app_is_watchface()` gate makes
`touch_service_subscribe()` a no-op there — `touch_service_is_enabled()` can
still return true, but no events arrive). So touch has to live in a watchapp
build, and gating it keeps the watchface build from touching the sensor at all.
The `s_dragging` / `s_update_pending` / `s_suppress_roll` flags stay defined in
both modes (always false when touch is off) so the shared render code compiles
unchanged.

## Rendering engine (the valuable core)

Adapted from Enigma+ (see Attribution). Each of the 4 columns is a tall
`TextLayer` holding a vertical ribbon of digits; the layer's `frame.origin.y` is
animated so the selected digit sits in the time bar.

- The ribbon is a `"<digit>\n"` string, `digits[4][40]`, **18 rows**: the 10
  shuffled digits 0-9 occupy rows 4-13, with a **4-row wrap pad** at each end
  (rows 0-3 duplicate rows 10-13, rows 14-17 duplicate rows 4-7). It is periodic
  mod 10 rows so the roll animation and drag never expose blanks. `fill_order`
  Fisher-Yates-shuffles each column; `fill_digits` writes the ribbon;
  `fill_offsets` maps a digit value to its ribbon row. Column layer height is
  1280px (must exceed 18×~64px or the text engine truncates with an ellipsis).
- `change_digit(col, ref, num, off)` overwrites the digit `off` char-positions
  (2 per row) from the centred digit. `num == GLYPH_E` (14) writes the letter
  `'E'`; `num < 0` leaves the scrambled digit. `put_char` keeps the wrap pads in
  sync. `set_digit` positions/animates the column (1000ms roll).
- **Rows around the time** (`change_digits` places all four via `off`):
  line 2 outer-top `off=-4`, line 3 top `-2`, line 4 TIME, line 5 bottom `+2`,
  line 6 outer-bottom `+4`. The red bar (`time_box_layer`) is drawn at centre.
- Geometry constants: `DIGIT_ROW_H 60` (row step), `DIGIT_CENTER_OFF 40`,
  `TIME_BAR_HALF 30` (bar half-height), `BOLD_OFFSET 2` (faux-bold shadow x).

`display_time()` is the single reflow: restore scrambled ribbon, `compute_row`
each configurable row, `change_digits` per column. Called on minute tick and
config/weather updates.

## Configurable fields & rows

Four half-row fields per row, left+right; values (must match `config.js` and the
`FIELD_*` defines): `0` random, `1` day, `2` month, `3` ISO week, `4` battery %,
`7` temp °C, `8` rain risk %, `9` rain mm. Left fields also offer **wide**
(fills the whole row, disables the right field): `5` year, `6` steps.
`compute_row`/`compute_half`/`compute_wide` produce the digits; `field_is_wide`.

## Config, message keys, persistence

Settings via [Clay](https://github.com/pebble/clay). Message keys (in
`package.json` and read in `inbox_received`): `OUTER_TOP_{LEFT,RIGHT}`,
`TOP_{LEFT,RIGHT}`, `BOTTOM_{LEFT,RIGHT}`, `OUTER_BOTTOM_{LEFT,RIGHT}`,
`FONT_WEIGHT`, `BT_INVERT`, `TEMP_NEG_BLUE`, and the JS→watch
`WEATHER_{TEMP,PRECIP_PCT,PRECIP_MM}`. Each user setting persists under a
`PERSIST_*` key (1-14). `config.js` builds per-row sections via a `rowSection`
helper; `custom-clay.js` disables a row's right select when its left is wide and
wires the "reset to defaults" button (resets all fields in the form, then Save
sends defaults to the watch — no watch-side reset code needed).

**Gotcha:** `clay.getSettings()` is Clay's parser for the `webviewclosed`
response, NOT a getter — calling it with no args throws. To read stored
settings, read `localStorage['clay-settings']` (see `weatherNeeded()`).

## Weather

`index.js` fetches from [Open-Meteo](https://open-meteo.com/) using the phone's
geolocation, only when a weather field is configured, and pushes
temp/rain%/rain-mm to the watch. On **any** failure (no location, network/timeout,
or bad response) it sends the sentinel `999` for all three; the watch renders a
weather field whose value is `WEATHER_ERR` (999) as **"EE"** (via `GLYPH_E`)
rather than scrambled digits. Sub-zero temps render blue (`weather_layer` /
`draw_blue_temp`) because the font has no minus glyph.

## Fonts

Digits/letters use the Pebble **system** font `FONT_KEY_LECO_60_NUMBERS_AM_PM`
(bold variant for `WEIGHT_BOLD`). Verified: it contains uppercase **letters**
(not just digits) but has **no minus glyph**. No font files are bundled or
redistributed (`resources.media` is empty).

## Conventions & gotchas

- Keep everything gated properly: any new touch code goes inside
  `#ifdef ENABLE_TOUCH`; anything the shared render path reads must stay defined
  in both modes.
- Match existing style: single-file C, terse comments, `s_`-prefixed file-scope
  statics, message-key/persist-key pairs added in lockstep across `package.json`,
  `config.js`, `inbox_received`, and `load_config`.
- After layout changes, screenshot the emulator to confirm no truncation and
  correct row placement. Touch behaviour: physical watch only.
- App identity is the `uuid` in `package.json` (distinct from Enigma+'s) — do
  not change it, or installs will fork into a second app.

## Attribution & licensing

MIT (see `LICENSE`), © 2026 Lars Hagström. The sliding-digit engine in
`turing.c` is adapted from **[Enigma+](https://github.com/sdneon/Enigma-plus)**
(@sdneon), itself from **@chadheim**'s
[pebble-watchface-slider](https://github.com/chadheim/pebble-watchface-slider) —
both unlicensed upstream, reused with attribution. **Slides of Time** is visual
inspiration only (no code/assets used; its `.pbw` in `reference/` is proprietary
and must never be published). See `README.md` for the full credits.
