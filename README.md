# Turing

A **Pebble Time 2** (platform `emery`, 200×228) and **Pebble Round 2** (platform
`gabbro`, 260×260) watchface: four columns of scrambled sliding digits with the
current time highlighted in a red bar (12 or 24-hour, as set on the watch),
pared back toward a focused "Slides of Time" look and built on the Enigma+
sliding-digit engine.

![Turing on the Pebble Round 2 and the Pebble Time 2](images/turing.png)

This is a fork of [DonOregano/pebble-turing](https://github.com/DonOregano/pebble-turing),
the original watchface by Lars Hagström. It adds:

- Pebble Round 2 support
- 12-hour time, if that is what the watch is set to
- Fahrenheit
- A color picker for the time bar
- A style for the temperature (a block or colored digits), so it's easy to tell
  from the battery

> **Compatibility:** Turing targets the **Pebble Time 2 (`emery`)** and the
> **Pebble Round 2 (`gabbro`)**. Its layout is hand-tuned for these displays, so
> it is not built for — and will not look right on — other Pebble models.

## Features

- Four columns of sliding digits; the current time rolls into a red highlight bar.
- **Configurable rows** around the time — Top and Bottom, plus Outer Top and
  Outer Bottom in touch (watchapp) builds — each split into a left and right
  two-digit field. Each field can show: day, month, ISO week number, battery %,
  temperature (°C or °F), rain risk % (12 h), rain amount mm (12 h), or random
  digits. A left field can instead be a **wide** four-digit value (year or step
  count) that fills the whole row. The outer rows are drag-revealed, so they
  only appear in the config of touch builds.
- **Weather** from your phone's location via PebbleKit JS ([Open-Meteo](https://open-meteo.com/)).
  A weather field shows `EE` if the fetch can't complete.
- The temperature can stand out from the other numbers: on a block or with digits
  in the color of the time bar.
- Sub-zero temperatures are shown in blue (the number font has no minus glyph).
- Digit weight (normal / faux-bold / bold), the colour of the time bar, and
  optional colour inversion when the phone connection is lost.
- **Low-power options** — turn off the per-minute sliding animation (digits then
  snap into place), either always or only below 15% battery, to extend battery life.
- Settings via [Clay](https://github.com/pebble/clay), including a
  "reset to defaults" button.
- **Optional touch** (drag to reveal the outer rows) in watchapp builds — see below.

## Install

Download `turing.pbw` from the
[latest release](https://github.com/MrL0/pebble-turing/releases/latest) on your
phone and open it with the Pebble app (or `pebble install --cloudpebble` /
`pebble install --phone <ip>`). It isn't in the Pebble store, so it doesn't
update by itself. It replaces the original Turing if you have it, and keeps your
settings.

## Building

Building needs a working modern Pebble SDK (Rebble / Core Devices) with the
`emery` and `gabbro` platforms. On NixOS, where the official SDK installer does
not work, get the toolchain (the `pebble` tool, emulator and ARM compiler) via
[pebble.nix](https://github.com/pebble-dev/pebble.nix).

With the `pebble` tool on your PATH, run from the repo root:

```sh
pebble build
pebble install --emulator emery       # or gabbro, --phone <ip> / --cloudpebble for a watch
```

CI (GitHub Actions, `.github/workflows/build.yml`) builds the watchface on every
push and pull request. Pushing a `v*` tag also publishes a Release with the
`.pbw` attached:

```sh
git tag v1.2.3 && git push origin v1.2.3
```

## Watchface vs. watchapp (touch)

By default the project builds as a **watchface**, and no touch code is compiled
in. On current Pebble Time 2 firmware, raw touch is delivered to *watchapps*
only (not watchfaces), so touch would do nothing in a watchface anyway — and
keeping it out avoids ever enabling the touch sensor there.

To build the experimental **interactive watchapp** with drag-to-reveal touch,
set `"watchapp": { "watchface": false }` in `package.json` and rebuild.
The `wscript` then defines `ENABLE_TOUCH` and the touch code in `src/c/turing.c`
(all guarded by `#ifdef ENABLE_TOUCH`) is included. Launch it from the app menu
and drag vertically to peek at the rows above/below the time.

## Credits & attribution

- The **sliding-digit rendering engine** at the heart of this watchface is
  adapted from **[Enigma+](https://github.com/sdneon/Enigma-plus)** by
  [@sdneon](https://github.com/sdneon), which is itself derived from
  [@chadheim](https://github.com/chadheim)'s
  [pebble-watchface-slider](https://github.com/chadheim/pebble-watchface-slider).
  Neither upstream carries an explicit license; this project reuses and builds
  on that work with attribution and gratitude. If you are an upstream author
  and have any concerns, please open an issue.
- The overall look is inspired by the closed-source **Slides of Time** watchface.
  No code or assets from it are used or included here — it is a visual reference
  only.
- Digits and letters are rendered with Pebble's built-in **LECO** system font
  (`FONT_KEY_LECO_60_NUMBERS_AM_PM`) via the SDK; no font files are redistributed.
- Weather data from **[Open-Meteo](https://open-meteo.com/)**
  (data licensed CC BY 4.0; free for non-commercial use).
- Settings UI built with **[Clay](https://github.com/pebble/clay)** (MIT).
- Toolchain via **[pebble.nix](https://github.com/pebble-dev/pebble.nix)**.

## License

This project's own code is released under the [MIT License](LICENSE)
(© 2026 Lars Hagström). Portions derived from Enigma+ / pebble-watchface-slider
remain the work of their respective authors (see Credits above); those upstreams
are unlicensed, and this project redistributes and adapts them with attribution.
