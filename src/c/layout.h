// Pure host-testable layout & complication slot resolution for Simple Modular.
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
  TILE_BG_OUTLINE    = 0, // default: transparent (bg) fill + subtle DarkGray outline
  TILE_BG_BORDERLESS = 1, // transparent (bg) fill, no border
  TILE_BG_FILLED     = 2, // filled theme pill card + pill border
} TileBg;
#define TILE_BG_MAX TILE_BG_FILLED

typedef enum {
  COLOR_THEME_DEFAULT = 0,  // Auto (follows Color Theme)
  COLOR_WHITE         = 1,
  COLOR_LIGHT_GRAY    = 2,
  COLOR_DARK_GRAY     = 3,
  COLOR_BLACK         = 4,
  COLOR_SKY_BLUE      = 5,  // GColorPictonBlue
  COLOR_CERULEAN      = 6,  // GColorVividCerulean
  COLOR_EMERALD       = 7,  // GColorMalachite
  COLOR_MINT          = 8,  // GColorMediumAquamarine
  COLOR_AMBER         = 9,  // GColorChromeYellow
  COLOR_ORANGE        = 10, // GColorOrange
  COLOR_CRIMSON       = 11, // GColorFolly
  COLOR_VIOLET        = 12, // GColorLavenderIndigo
} ColorChoice;
#define COLOR_CHOICE_MAX COLOR_VIOLET

typedef enum {
  SLOT_AUTO_PLUGIN = 0, // use fresh plugin data when present, else fallback
  SLOT_WATCH_BAT   = 1,
  SLOT_STEPS       = 2,
  SLOT_HR          = 3,
  SLOT_WEEK        = 4,
  SLOT_BT          = 5,
} SlotMode;
#define SLOT_MODE_MAX SLOT_BT

#define SLOT_COUNT        5
#define PAGE1_SLOT_COUNT  3
#define PAGE2_SLOT_COUNT  2

#define PAGE_SLOTS_1    0
#define PAGE_SLOTS_2    1
#define PAGE_FULL_CLOCK 2
#define PAGE_COUNT      3

typedef enum {
  FLICK_AUTO_RETURN = 0, // flick cycles Page 1 -> Page 2 -> Full-Screen Clock, returning after 10s
  FLICK_TOGGLE      = 1, // flick cycles Page 1 -> Page 2 -> Full-Screen Clock and stays
  FLICK_OFF         = 2, // wrist flick disabled
} FlickMode;
#define FLICK_MODE_MAX FLICK_OFF

typedef enum {
  TRIGGER_SOFT_TAP       = 0, // gentle finger tap on glass or bezel (25Hz accel)
  TRIGGER_GENTLE_TILT    = 1, // smooth wrist roll level -> tilted -> level (10Hz accel)
  TRIGGER_AUTO_CYCLE     = 2, // auto-advance every minute (zero accel)
  TRIGGER_HARDWARE_FLICK = 3, // Pebble native accel_tap_service
  TRIGGER_OFF            = 4, // paging disabled (single page)
} PageTrigger;
#define PAGE_TRIGGER_MAX TRIGGER_OFF

typedef enum {
  SENS_LIGHT  = 0,
  SENS_MEDIUM = 1,
  SENS_FIRM   = 2,
} TriggerSens;
#define TRIGGER_SENS_MAX SENS_FIRM

typedef struct {
  bool     initialized;
  int16_t  prev_x;
  int16_t  prev_y;
  int16_t  prev_z;
  uint8_t  tilt_state;        // 0=init/unknown, 1=level, 2=tilted
  uint64_t tilt_start_ms;
  uint64_t cooldown_until_ms;
} GestureState;

typedef enum {
  SLOT_STYLE_AUTO = 0, // smart: plugin icon/image when visual, else value/text
  SLOT_STYLE_ICON = 1, // prefer plugin icon/image, or crisp built-in vector icon
  SLOT_STYLE_TEXT = 2, // always show text/value
} SlotStyle;
#define SLOT_STYLE_MAX SLOT_STYLE_TEXT

typedef enum {
  ICON_NONE         = 0,
  ICON_BAT          = 1,
  ICON_BAT_CHARGING = 2,
  ICON_WX_SUN       = 3,
  ICON_WX_PARTLY    = 4,
  ICON_WX_CLOUD     = 5,
  ICON_WX_RAIN      = 6,
  ICON_WX_SNOW      = 7,
  ICON_WX_STORM     = 8,
  ICON_BT_ON        = 9,
  ICON_BT_OFF       = 10,
  ICON_LOCKED       = 11,
  ICON_UNLOCKED     = 12,
  ICON_STEPS        = 13,
  ICON_HR_ACTIVE    = 14,
  ICON_HR_IDLE      = 15,
  ICON_CALENDAR     = 16,
  ICON_STATE_ON     = 17,
  ICON_STATE_OFF    = 18,
  ICON_MUSIC_PLAY   = 19,
  ICON_MUSIC_PAUSE  = 20,
  ICON_TREND_UP     = 21,
  ICON_TREND_DOWN   = 22,
} SlotIcon;
#define SLOT_ICON_MAX ICON_TREND_DOWN

typedef struct {
  char    label[12];    // short tag or caption
  char    value[28];    // readable text (supports 2-line wrap up to ~24 chars)
  int8_t  pct;          // 0..100 for bar/ring fill, or -1 for text-only (no bar!)
  uint8_t is_image;     // 1 when plugin bitmap icon/image is active for this slot
  uint8_t builtin_mode; // active SlotMode (SLOT_WATCH_BAT..SLOT_BT) when showing built-in, else 0
  uint8_t icon_id;      // SlotIcon state-aware vector icon id (fills existing padding byte)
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
  FaceRect slots[PAGE1_SLOT_COUNT];
  FaceRect page2_slots[PAGE2_SLOT_COUNT];
} FaceGeometry;

typedef struct {
  int16_t band_top;    // top of time region (below top date)
  int16_t band_bot;    // bottom of time region (above bottom page indicator)
  int16_t max_time_h;  // max stretched ink height (respects round bezel chord)
  int16_t scale_pct;   // vertical stretch factor in percent
  int16_t indicator_y; // y coordinate of 3-dot page indicator at bottom
} FullClockGeometry;

uint8_t clamp_enum(int val, uint8_t max_val, uint8_t fallback);
uint8_t next_flick_page(uint8_t current_page, FlickMode mode);

void gesture_state_reset(GestureState *st);
bool gesture_process_sample(GestureState *st, PageTrigger trigger, TriggerSens sens,
                            int16_t x, int16_t y, int16_t z, bool did_vibrate,
                            uint64_t timestamp_ms);

FaceGeometry compute_face_geometry(int w, int h, int uh, bool is_round, FaceLayout layout);
FullClockGeometry compute_full_clock_geometry(int w, int h, bool is_round);
int compute_slot_icon_size(int w, int h, bool is_round, FaceLayout layout);

void fmt_date_string(int wday, int mon, int mday, int date_fmt, bool compact, char *out, size_t n);
void fmt_steps_short(int steps, char *out, size_t n);

void resolve_slot_display(int slot_idx, SlotMode mode, const SlotData *plugin_data,
                          int32_t now_epoch, int watch_bat, bool watch_charging,
                          int steps, int hr, int week_num, bool bt_connected,
                          SlotData *out);

#endif // LAYOUT_H
