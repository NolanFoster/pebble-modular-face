// Pure host-testable layout & complication slot resolution for Modular Bento.
// Deliberately does NOT include <pebble.h> so it runs under Unity on the host.

#ifndef LAYOUT_H
#define LAYOUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
  THEME_OBSIDIAN = 0, // default: black bg + cyan/green/amber accents
  THEME_ULTRA    = 1, // black bg + orange/green/yellow accents
  THEME_CRIMSON  = 2, // black bg + red/green/cyan accents
  THEME_PAPER    = 3, // white light e-paper bg + high-contrast accents
} FaceTheme;
#define THEME_MAX THEME_PAPER

typedef enum {
  LAYOUT_BENTO    = 0, // default: 3 rounded pill tiles + bottom progress bar
  LAYOUT_CIRCULAR = 1, // 3 circular gauge rings
  LAYOUT_HAIRLINE = 2, // Swiss hairline columns
} FaceLayout;
#define LAYOUT_MAX LAYOUT_HAIRLINE

typedef enum {
  SLOT_AUTO_PLUGIN = 0, // use fresh plugin data when present, else fallback
  SLOT_WATCH_BAT   = 1,
  SLOT_STEPS       = 2,
  SLOT_HR          = 3,
  SLOT_WEEK        = 4,
  SLOT_BT          = 5,
} SlotMode;
#define SLOT_MODE_MAX SLOT_BT

typedef struct {
  char    label[8];     // short uppercase tag: "WX", "EV", "STP", "BAT", ...
  char    value[12];    // short display value: "72°", "84%", "6.8k", ...
  int8_t  pct;          // 0..100 for bar/ring fill, or -1 for text-only
  int32_t expires_at;   // unix epoch seconds, or 0 for no expiration
} SlotData;

typedef struct {
  int16_t x, y, w, h;
} FaceRect;

typedef struct {
  bool     is_round;
  bool     quick_view;
  FaceRect date_rect;
  int16_t  time_y;
  int16_t  time_h;
  int16_t  rule_y;
  FaceRect slots[3];
} FaceGeometry;

uint8_t clamp_enum(int val, uint8_t max_val, uint8_t fallback);

FaceGeometry compute_face_geometry(int w, int h, int uh, bool is_round, FaceLayout layout);

void fmt_date_string(int wday, int mon, int mday, int date_fmt, bool compact, char *out, size_t n);
void fmt_steps_short(int steps, char *out, size_t n);

void resolve_slot_display(int slot_idx, SlotMode mode, const SlotData *plugin_data,
                          int32_t now_epoch, int watch_bat, int steps, int hr,
                          int week_num, bool bt_connected, SlotData *out);

#endif // LAYOUT_H
