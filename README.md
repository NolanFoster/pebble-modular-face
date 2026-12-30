# Simple Modular — Pebble Watchface

An Apple-Watch-inspired modular watchface for Pebble built with **extra-tall Antonio** typography and **PebbleOS Manifest v2 Plugins & Complications**.

## Highlights
- **Top:** Crisp date (`TUE · DEC 30`, 3 formats, customizable color) + subtle disconnected Bluetooth indicator.
- **Middle:** Extra-tall **4-level anti-aliased Antonio Regular** numerals with smooth hue-accurate curves and customizable **Clock Color** and **Colon Color**.
- **5 Configurable Complication Slots:**
  - **Page 1:** 3 complication slots.
  - **Page 2:** 2 centered complication slots (matching PebbleOS 2.0's 5-complication limit in *Settings → Plugins → Complications*).
  - **Page 3:** **Full-Screen Tall Clock** keeping the top date visible for maximum legibility.
- **Bottom Layouts:**
  - **Bento Pill Tiles** *(default)* — configurable **Outline Only**, **Borderless Clean**, or **Filled Card** tile backgrounds.
  - **Circular Gauges** — progress-ring dials.
  - **Swiss Hairline** — minimalist borderless columns.
- **State-Aware Icons:** **22 dynamic vector icons** (weather conditions, battery fill & charging bolt, locks, steps, heart rate, calendar, Bluetooth, music, finance trends, on/off) plus 4-bpp palettized plugin bitmaps.
- **Wrist-Friendly Page Switching:** Choose **Soft Finger Tap** *(default)*, **Gentle Wrist Tilt**, **Auto-Cycle Every Minute**, **Hardware Flick**, or **Off**, with Light / Medium / Firm sensitivity and Auto-return / Stay modes.
- **Themes & Custom Colors:** Obsidian Blue *(default)*, Ultra Orange, Tesla Crimson, and Daylight Paper, plus independent tappable color swatches for Clock, Colon, and Date.
- **Plugins & Fallbacks:** Auto-discovers installed Pebble Manifest v2 plugins (including *Tesla Complications*) via `Pebble.enumeratePlugins()` and `Pebble.subscribeToSource()`. Gracefully falls back to built-in Watch Battery, Steps, Heart Rate, Week #, and Bluetooth when offline or unconfigured.
- **Timeline Quick View:** Smoothly shifts date and time into `UnobstructedArea`.
- **Battery-smart:** `MINUTE_UNIT` redraws only + persistent cache.

## Supported Platforms
`basalt`, `chalk`, `diorite`, `emery`, `flint`, `gabbro`

## Development
```bash
npm install
npm run test:all          # Jest (JS) + Unity (C)
pebble build              # builds build/pebble-modular-face.pbw
pebble install --emulator emery
```

Regenerate launcher/store icons:
```bash
uv run --with Pillow python3 tools/gen_app_icon.py
```
