# Modular Bento — Pebble Watchface

An Apple-Watch-inspired modular watchface for Pebble built with **extra-tall Antonio** typography and **PebbleOS Manifest v2 Plugins & Complications**.

## Highlights
- **Top:** Crisp date (`TUE · DEC 30`, configurable) + subtle disconnected Bluetooth indicator.
- **Middle:** Extra-tall static **Antonio Regular** numerals with optically lifted accent-tinted colon.
- **Bottom:** 3 configurable complication slots:
  - **Bento Pill Tiles** *(default)* — rounded tiles with micro-label, bold value, and bottom progress bar.
  - **Circular Gauges** — progress-ring dials.
  - **Swiss Hairline** — minimalist borderless columns.
- **Themes:** Obsidian Blue *(default)*, Ultra Orange, Tesla Crimson, and Daylight Paper.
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
