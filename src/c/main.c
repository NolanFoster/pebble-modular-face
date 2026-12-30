#include <pebble.h>
#include "layout.h"

#define PERSIST_KEY_CFG    1
#define PERSIST_KEY_PAGE0  2
#define PERSIST_KEY_PAGE1  3
#define PERSIST_VERSION    5
#define ICON_SIZE_MAX      48
#define FLICK_RETURN_MS    10000

typedef struct {
  uint8_t version;
  uint8_t theme;
  uint8_t layout;
  uint8_t date_fmt;
  uint8_t flick_mode;
  uint8_t page_trigger;
  uint8_t trigger_sens;
  uint8_t slot_modes[SLOT_COUNT];
  uint8_t slot_styles[SLOT_COUNT];
} PersistConfig;

_Static_assert(sizeof(PersistConfig) <= PERSIST_DATA_MAX_LENGTH, "PersistConfig exceeds 256B limit");
_Static_assert(sizeof(SlotData) * SLOTS_PER_PAGE <= PERSIST_DATA_MAX_LENGTH, "SlotData page exceeds 256B limit");

static Window      *s_window;
static Layer       *s_canvas;
static GFont        s_time_font;
static GBitmap     *s_slot_bitmaps[SLOT_COUNT];
static uint8_t      s_slot_mono[SLOT_COUNT];

static uint8_t      s_theme             = THEME_OBSIDIAN;
static uint8_t      s_layout            = LAYOUT_BENTO;
static uint8_t      s_date_fmt          = 0;
static uint8_t      s_flick_mode        = FLICK_AUTO_RETURN;
static uint8_t      s_page_trigger      = TRIGGER_SOFT_TAP;
static uint8_t      s_trigger_sens      = SENS_MEDIUM;
static uint8_t      s_active_accel_mode = TRIGGER_OFF;
static uint8_t      s_page              = 0;
static AppTimer    *s_page_timer        = NULL;
static GestureState s_gesture;

static uint8_t   s_slot_modes[SLOT_COUNT] = {
  SLOT_AUTO_PLUGIN, SLOT_AUTO_PLUGIN, SLOT_AUTO_PLUGIN,
  SLOT_AUTO_PLUGIN, SLOT_AUTO_PLUGIN, SLOT_AUTO_PLUGIN
};
static uint8_t   s_slot_styles[SLOT_COUNT] = {
  SLOT_STYLE_AUTO, SLOT_STYLE_AUTO, SLOT_STYLE_AUTO,
  SLOT_STYLE_AUTO, SLOT_STYLE_AUTO, SLOT_STYLE_AUTO
};
static SlotData  s_plugin_slots[SLOT_COUNT];

static int       s_battery          = 0;
static bool      s_battery_charging = false;
static bool      s_bt_connected = true;
static int       s_steps        = -1;
static int       s_hr           = -1;
static struct tm s_now;

typedef struct {
  GColor bg, fg, date, dim, track, rule, pill, pill_border;
  GColor accents[3];
} ThemePalette;

static ThemePalette get_palette(FaceTheme t) {
#if defined(PBL_COLOR)
  switch (t) {
    case THEME_ULTRA:
      return (ThemePalette){
        .bg = GColorBlack, .fg = GColorWhite, .date = GColorOrange,
        .dim = GColorLightGray, .track = GColorDarkGray, .rule = GColorDarkGray,
        .pill = GColorBulgarianRose, .pill_border = GColorRajah,
        .accents = { GColorOrange, GColorMalachite, GColorChromeYellow },
      };
    case THEME_CRIMSON:
      return (ThemePalette){
        .bg = GColorBlack, .fg = GColorWhite, .date = GColorFolly,
        .dim = GColorLightGray, .track = GColorDarkGray, .rule = GColorDarkGray,
        .pill = GColorOxfordBlue, .pill_border = GColorDarkCandyAppleRed,
        .accents = { GColorFolly, GColorMalachite, GColorPictonBlue },
      };
    case THEME_PAPER:
      return (ThemePalette){
        .bg = GColorWhite, .fg = GColorBlack, .date = GColorRed,
        .dim = GColorDarkGray, .track = GColorLightGray, .rule = GColorLightGray,
        .pill = GColorWhite, .pill_border = GColorDarkGray,
        .accents = { GColorCobaltBlue, GColorIslamicGreen, GColorWindsorTan },
      };
    case THEME_OBSIDIAN:
    default:
      return (ThemePalette){
        .bg = GColorBlack, .fg = GColorWhite, .date = GColorPictonBlue,
        .dim = GColorLightGray, .track = GColorDarkGray, .rule = GColorDarkGray,
        .pill = GColorOxfordBlue, .pill_border = GColorLiberty,
        .accents = { GColorPictonBlue, GColorMalachite, GColorChromeYellow },
      };
  }
#else
  if (t == THEME_PAPER) {
    return (ThemePalette){
      .bg = GColorWhite, .fg = GColorBlack, .date = GColorBlack,
      .dim = GColorBlack, .track = GColorWhite, .rule = GColorBlack,
      .pill = GColorWhite, .pill_border = GColorBlack,
      .accents = { GColorBlack, GColorBlack, GColorBlack },
    };
  }
  return (ThemePalette){
    .bg = GColorBlack, .fg = GColorWhite, .date = GColorWhite,
    .dim = GColorWhite, .track = GColorBlack, .rule = GColorWhite,
    .pill = GColorBlack, .pill_border = GColorWhite,
    .accents = { GColorWhite, GColorWhite, GColorWhite },
  };
#endif
}

static void clear_slot_bitmap(int idx) {
  if (idx < 0 || idx >= SLOT_COUNT) return;
  if (s_slot_bitmaps[idx]) {
    gbitmap_destroy(s_slot_bitmaps[idx]);
    s_slot_bitmaps[idx] = NULL;
  }
  s_slot_mono[idx] = 0;
}

static void set_slot_bitmap(int idx, const Tuple *width, const Tuple *height,
                            const Tuple *palette, const Tuple *pixels) {
  if (idx < 0 || idx >= SLOT_COUNT || !width || !height || !palette || !pixels) return;
  GSize size = GSize((int16_t)width->value->int32, (int16_t)height->value->int32);
  if (size.w <= 0 || size.h <= 0 || size.w > ICON_SIZE_MAX || size.h > ICON_SIZE_MAX) return;
  if (palette->length == 0 || palette->length > 16) return;

  clear_slot_bitmap(idx);
  uint8_t *owned_palette = malloc(palette->length);
  if (!owned_palette) return;
  memcpy(owned_palette, palette->value->data, palette->length);

  GBitmap *bitmap = gbitmap_create_blank_with_palette(size, GBitmapFormat4BitPalette,
                                                      (GColor *)owned_palette, true);
  if (!bitmap) {
    free(owned_palette);
    return;
  }

  uint16_t wire_stride = (uint16_t)((size.w + 1) / 2);
  uint16_t stride = gbitmap_get_bytes_per_row(bitmap);
  uint8_t *data = gbitmap_get_data(bitmap);
  for (int row = 0; row < size.h; row++) {
    uint32_t offset = (uint32_t)row * wire_stride;
    if (offset + wire_stride > pixels->length) break;
    memcpy(data + row * stride, pixels->value->data + offset, wire_stride);
  }
  s_slot_bitmaps[idx] = bitmap;
  s_slot_mono[idx] = (palette->length <= 2) ? (uint8_t)palette->length : 0;
}

static void send_icon_size(void) {
  if (!s_canvas) return;
  GRect b = layer_get_bounds(s_canvas);
  const bool is_round = PBL_IF_ROUND_ELSE(true, false);
  int size = compute_slot_icon_size(b.size.w, b.size.h, is_round, (FaceLayout)s_layout);
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) return;
  dict_write_int(out, MESSAGE_KEY_ICON_SIZE, &size, sizeof(int), true);
  app_message_outbox_send();
}

static void save_state(void) {
  PersistConfig pc = {
    .version = PERSIST_VERSION,
    .theme = s_theme,
    .layout = s_layout,
    .date_fmt = s_date_fmt,
    .flick_mode = s_flick_mode,
    .page_trigger = s_page_trigger,
    .trigger_sens = s_trigger_sens,
  };
  memcpy(pc.slot_modes, s_slot_modes, sizeof(s_slot_modes));
  memcpy(pc.slot_styles, s_slot_styles, sizeof(s_slot_styles));
  persist_write_data(PERSIST_KEY_CFG, &pc, sizeof(pc));
  persist_write_data(PERSIST_KEY_PAGE0, &s_plugin_slots[0], sizeof(SlotData) * SLOTS_PER_PAGE);
  persist_write_data(PERSIST_KEY_PAGE1, &s_plugin_slots[SLOTS_PER_PAGE], sizeof(SlotData) * SLOTS_PER_PAGE);
}

static void load_state(void) {
  memset(s_plugin_slots, 0, sizeof(s_plugin_slots));
  for (int i = 0; i < SLOT_COUNT; i++) s_plugin_slots[i].pct = -1;

  PersistConfig pc;
  if (persist_read_data(PERSIST_KEY_CFG, &pc, sizeof(pc)) == (int)sizeof(pc) &&
      pc.version == PERSIST_VERSION) {
    s_theme        = clamp_enum(pc.theme, THEME_MAX, THEME_OBSIDIAN);
    s_layout       = clamp_enum(pc.layout, LAYOUT_MAX, LAYOUT_BENTO);
    s_date_fmt     = clamp_enum(pc.date_fmt, 2, 0);
    s_flick_mode   = clamp_enum(pc.flick_mode, FLICK_MODE_MAX, FLICK_AUTO_RETURN);
    s_page_trigger = clamp_enum(pc.page_trigger, PAGE_TRIGGER_MAX, TRIGGER_SOFT_TAP);
    s_trigger_sens = clamp_enum(pc.trigger_sens, TRIGGER_SENS_MAX, SENS_MEDIUM);
    for (int i = 0; i < SLOT_COUNT; i++) {
      s_slot_modes[i]  = clamp_enum(pc.slot_modes[i], SLOT_MODE_MAX, SLOT_AUTO_PLUGIN);
      s_slot_styles[i] = clamp_enum(pc.slot_styles[i], SLOT_STYLE_MAX, SLOT_STYLE_AUTO);
    }

    SlotData page_buf[SLOTS_PER_PAGE];
    if (persist_read_data(PERSIST_KEY_PAGE0, page_buf, sizeof(page_buf)) == (int)sizeof(page_buf)) {
      memcpy(&s_plugin_slots[0], page_buf, sizeof(page_buf));
    }
    if (persist_read_data(PERSIST_KEY_PAGE1, page_buf, sizeof(page_buf)) == (int)sizeof(page_buf)) {
      memcpy(&s_plugin_slots[SLOTS_PER_PAGE], page_buf, sizeof(page_buf));
    }
    for (int i = 0; i < SLOT_COUNT; i++) {
      s_plugin_slots[i].label[sizeof(s_plugin_slots[i].label) - 1] = '\0';
      s_plugin_slots[i].value[sizeof(s_plugin_slots[i].value) - 1] = '\0';
    }
  }
}

static void refresh_health(void) {
#if defined(PBL_HEALTH)
  HealthServiceAccessibilityMask mask =
    health_service_metric_accessible(HealthMetricStepCount, time_start_of_today(), time(NULL));
  if (mask & HealthServiceAccessibilityMaskAvailable) {
    s_steps = (int)health_service_sum_today(HealthMetricStepCount);
  }
  HealthServiceAccessibilityMask hr_mask =
    health_service_metric_accessible(HealthMetricHeartRateBPM, time(NULL) - 3600, time(NULL));
  if (hr_mask & HealthServiceAccessibilityMaskAvailable) {
    s_hr = (int)health_service_peek_current_value(HealthMetricHeartRateBPM);
  }
#endif
}

static int current_week_number(const struct tm *tm) {
  char wk[8];
  strftime(wk, sizeof(wk), "%V", tm);
  int w = 0;
  for (int i = 0; wk[i]; i++) {
    if (wk[i] >= '0' && wk[i] <= '9') w = w * 10 + (wk[i] - '0');
  }
  return (w >= 1 && w <= 53) ? w : 1;
}

static void draw_tall_time(GContext *ctx, int w, int cy, GFont font,
                           const char *hh, const char *mm,
                           GColor fg, GColor colon_col) {
  GSize sh = graphics_text_layout_get_content_size(
    hh, font, GRect(0, 0, w, 160), GTextOverflowModeFill, GTextAlignmentLeft);
  GSize sc = graphics_text_layout_get_content_size(
    ":", font, GRect(0, 0, w, 160), GTextOverflowModeFill, GTextAlignmentLeft);
  GSize sm = graphics_text_layout_get_content_size(
    mm, font, GRect(0, 0, w, 160), GTextOverflowModeFill, GTextAlignmentLeft);

  int col_gap = (sc.w * 2) / 3;
  if (col_gap < 6) col_gap = 6;
  int total_w = sh.w + col_gap + sm.w;
  int x = (w - total_w) / 2;
  int y = cy - sh.h / 2 - (sh.h / 10);

  graphics_context_set_text_color(ctx, fg);
  graphics_draw_text(ctx, hh, font, GRect(x, y, sh.w + 8, sh.h + 24),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);
  x += sh.w;

  // Optically lifted, accent-tinted colon centered inside the tighter gap
  graphics_context_set_text_color(ctx, colon_col);
  int col_x = x + (col_gap - sc.w) / 2;
  graphics_draw_text(ctx, ":", font, GRect(col_x, y - (sh.h / 14), sc.w + 8, sc.h + 24),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);
  x += col_gap;

  graphics_context_set_text_color(ctx, fg);
  graphics_draw_text(ctx, mm, font, GRect(x, y, sm.w + 8, sm.h + 24),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);
}

static void draw_slot_bitmap(GContext *ctx, GRect box, GBitmap *bmp, uint8_t mono_entries, GColor fg) {
  if (!bmp) return;
  if (mono_entries > 0) {
    GColor *palette = gbitmap_get_palette(bmp);
    for (int i = 0; i < mono_entries; i++) {
      if (!gcolor_equal(palette[i], GColorClear)) {
        palette[i] = fg;
      }
    }
  }
  GSize size = gbitmap_get_bounds(bmp).size;
  GRect frame = GRect(box.origin.x + (box.size.w - size.w) / 2,
                      box.origin.y + (box.size.h - size.h) / 2,
                      size.w, size.h);
  graphics_context_set_compositing_mode(ctx, GCompOpSet);
  graphics_draw_bitmap_in_rect(ctx, bmp, frame);
  graphics_context_set_compositing_mode(ctx, GCompOpAssign);
}

static GColor slot_icon_color(SlotIcon icon, int8_t pct,
                              const ThemePalette *pal, GColor default_accent) {
#if defined(PBL_COLOR)
  bool light_bg = gcolor_equal(pal->bg, GColorWhite);
  switch (icon) {
    case ICON_BAT:
      if (pct >= 0 && pct <= 20) return light_bg ? GColorRed : GColorFolly;
      return default_accent;
    case ICON_BAT_CHARGING:
    case ICON_TREND_UP:
      return light_bg ? GColorIslamicGreen : GColorMalachite;
    case ICON_TREND_DOWN:
      return light_bg ? GColorRed : GColorFolly;
    case ICON_UNLOCKED:
    case ICON_WX_SUN:
      return light_bg ? GColorWindsorTan : GColorChromeYellow;
    case ICON_WX_RAIN:
    case ICON_WX_STORM:
      return light_bg ? GColorCobaltBlue : GColorPictonBlue;
    case ICON_BT_OFF:
    case ICON_STATE_OFF:
    case ICON_HR_IDLE:
      return pal->dim;
    default:
      return default_accent;
  }
#else
  (void)icon;
  (void)pct;
  (void)pal;
  return default_accent;
#endif
}

static void draw_slot_icon(GContext *ctx, int cx, int cy, SlotIcon icon,
                           int8_t pct, GColor col, GColor bg) {
  graphics_context_set_stroke_color(ctx, col);
  graphics_context_set_fill_color(ctx, col);
  graphics_context_set_stroke_width(ctx, 1);

  switch (icon) {
    case ICON_BAT: {
      graphics_draw_rect(ctx, GRect(cx - 6, cy - 3, 12, 7));
      graphics_fill_rect(ctx, GRect(cx + 6, cy - 1, 2, 3), 0, GCornerNone);
      int fill_w = (pct < 0) ? 5 : ((pct * 8 + 50) / 100);
      if (fill_w < 1 && pct > 0) fill_w = 1;
      if (fill_w > 8) fill_w = 8;
      if (fill_w > 0) {
        graphics_fill_rect(ctx, GRect(cx - 4, cy - 1, fill_w, 3), 0, GCornerNone);
      }
      break;
    }
    case ICON_BAT_CHARGING:
      graphics_draw_rect(ctx, GRect(cx - 6, cy - 3, 12, 7));
      graphics_fill_rect(ctx, GRect(cx + 6, cy - 1, 2, 3), 0, GCornerNone);
      graphics_draw_line(ctx, GPoint(cx + 1, cy - 4), GPoint(cx - 2, cy));
      graphics_draw_line(ctx, GPoint(cx - 2, cy), GPoint(cx + 1, cy));
      graphics_draw_line(ctx, GPoint(cx + 1, cy), GPoint(cx - 1, cy + 4));
      break;
    case ICON_WX_SUN:
      graphics_fill_circle(ctx, GPoint(cx, cy), 3);
      graphics_draw_pixel(ctx, GPoint(cx, cy - 5));
      graphics_draw_pixel(ctx, GPoint(cx, cy + 5));
      graphics_draw_pixel(ctx, GPoint(cx - 5, cy));
      graphics_draw_pixel(ctx, GPoint(cx + 5, cy));
      graphics_draw_pixel(ctx, GPoint(cx - 4, cy - 4));
      graphics_draw_pixel(ctx, GPoint(cx + 4, cy - 4));
      graphics_draw_pixel(ctx, GPoint(cx - 4, cy + 4));
      graphics_draw_pixel(ctx, GPoint(cx + 4, cy + 4));
      break;
    case ICON_WX_PARTLY:
      // Sun peeking top-right with crisp background separation behind cloud
      graphics_fill_circle(ctx, GPoint(cx + 3, cy - 2), 2);
      graphics_draw_pixel(ctx, GPoint(cx + 3, cy - 5));
      graphics_draw_pixel(ctx, GPoint(cx + 6, cy - 2));
      graphics_draw_pixel(ctx, GPoint(cx + 5, cy - 4));
      graphics_context_set_fill_color(ctx, bg);
      graphics_fill_circle(ctx, GPoint(cx - 2, cy + 1), 3);
      graphics_fill_circle(ctx, GPoint(cx + 1, cy + 1), 3);
      graphics_context_set_fill_color(ctx, col);
      graphics_fill_circle(ctx, GPoint(cx - 2, cy + 1), 2);
      graphics_fill_circle(ctx, GPoint(cx + 1, cy + 1), 2);
      graphics_fill_rect(ctx, GRect(cx - 4, cy + 1, 7, 3), 0, GCornerNone);
      break;
    case ICON_WX_CLOUD:
      graphics_fill_circle(ctx, GPoint(cx - 2, cy), 3);
      graphics_fill_circle(ctx, GPoint(cx + 2, cy + 1), 2);
      graphics_fill_rect(ctx, GRect(cx - 5, cy + 1, 10, 3), 0, GCornerNone);
      break;
    case ICON_WX_RAIN:
      graphics_fill_circle(ctx, GPoint(cx - 2, cy - 2), 2);
      graphics_fill_circle(ctx, GPoint(cx + 2, cy - 2), 2);
      graphics_fill_rect(ctx, GRect(cx - 4, cy - 2, 8, 3), 0, GCornerNone);
      graphics_draw_line(ctx, GPoint(cx - 3, cy + 2), GPoint(cx - 4, cy + 4));
      graphics_draw_line(ctx, GPoint(cx,     cy + 2), GPoint(cx - 1, cy + 4));
      graphics_draw_line(ctx, GPoint(cx + 3, cy + 2), GPoint(cx + 2, cy + 4));
      break;
    case ICON_WX_SNOW:
      graphics_draw_line(ctx, GPoint(cx, cy - 4), GPoint(cx, cy + 4));
      graphics_draw_line(ctx, GPoint(cx - 4, cy), GPoint(cx + 4, cy));
      graphics_draw_line(ctx, GPoint(cx - 3, cy - 3), GPoint(cx + 3, cy + 3));
      graphics_draw_line(ctx, GPoint(cx - 3, cy + 3), GPoint(cx + 3, cy - 3));
      break;
    case ICON_WX_STORM:
      graphics_fill_circle(ctx, GPoint(cx - 2, cy - 2), 2);
      graphics_fill_circle(ctx, GPoint(cx + 2, cy - 2), 2);
      graphics_fill_rect(ctx, GRect(cx - 4, cy - 2, 8, 3), 0, GCornerNone);
      graphics_draw_line(ctx, GPoint(cx + 1, cy + 1), GPoint(cx - 2, cy + 3));
      graphics_draw_line(ctx, GPoint(cx - 2, cy + 3), GPoint(cx + 1, cy + 3));
      graphics_draw_line(ctx, GPoint(cx + 1, cy + 3), GPoint(cx - 1, cy + 5));
      break;
    case ICON_BT_ON:
      graphics_draw_line(ctx, GPoint(cx, cy - 4), GPoint(cx, cy + 4));
      graphics_draw_line(ctx, GPoint(cx, cy - 4), GPoint(cx + 3, cy - 2));
      graphics_draw_line(ctx, GPoint(cx + 3, cy - 2), GPoint(cx - 3, cy + 2));
      graphics_draw_line(ctx, GPoint(cx, cy + 4), GPoint(cx + 3, cy + 2));
      graphics_draw_line(ctx, GPoint(cx + 3, cy + 2), GPoint(cx - 3, cy - 2));
      break;
    case ICON_BT_OFF:
      graphics_draw_line(ctx, GPoint(cx, cy - 4), GPoint(cx, cy + 4));
      graphics_draw_line(ctx, GPoint(cx, cy - 4), GPoint(cx + 3, cy - 2));
      graphics_draw_line(ctx, GPoint(cx + 3, cy - 2), GPoint(cx - 1, cy + 1));
      graphics_draw_line(ctx, GPoint(cx, cy + 4), GPoint(cx + 3, cy + 2));
      graphics_draw_line(ctx, GPoint(cx - 5, cy - 4), GPoint(cx + 5, cy + 4));
      break;
    case ICON_LOCKED:
      graphics_fill_rect(ctx, GRect(cx - 4, cy - 1, 9, 6), 1, GCornersAll);
      graphics_draw_line(ctx, GPoint(cx - 2, cy - 1), GPoint(cx - 2, cy - 3));
      graphics_draw_line(ctx, GPoint(cx + 2, cy - 1), GPoint(cx + 2, cy - 3));
      graphics_draw_line(ctx, GPoint(cx - 2, cy - 4), GPoint(cx + 2, cy - 4));
      break;
    case ICON_UNLOCKED:
      graphics_fill_rect(ctx, GRect(cx - 5, cy - 1, 9, 6), 1, GCornersAll);
      graphics_draw_line(ctx, GPoint(cx + 1, cy - 1), GPoint(cx + 1, cy - 3));
      graphics_draw_line(ctx, GPoint(cx + 1, cy - 4), GPoint(cx + 4, cy - 4));
      graphics_draw_line(ctx, GPoint(cx + 4, cy - 4), GPoint(cx + 4, cy - 2));
      break;
    case ICON_STEPS:
      if (pct >= 1 || pct < 0) graphics_fill_rect(ctx, GRect(cx - 5, cy + 1, 3, 3), 0, GCornerNone);
      else graphics_draw_rect(ctx, GRect(cx - 5, cy + 1, 3, 3));
      if (pct >= 34 || pct < 0) graphics_fill_rect(ctx, GRect(cx - 1, cy - 2, 3, 6), 0, GCornerNone);
      else graphics_draw_rect(ctx, GRect(cx - 1, cy - 2, 3, 6));
      if (pct >= 67) graphics_fill_rect(ctx, GRect(cx + 3, cy - 5, 3, 9), 0, GCornerNone);
      else graphics_draw_rect(ctx, GRect(cx + 3, cy - 5, 3, 9));
      break;
    case ICON_HR_ACTIVE:
      graphics_fill_circle(ctx, GPoint(cx - 2, cy - 1), 2);
      graphics_fill_circle(ctx, GPoint(cx + 2, cy - 1), 2);
      graphics_draw_line(ctx, GPoint(cx - 4, cy), GPoint(cx, cy + 4));
      graphics_draw_line(ctx, GPoint(cx + 4, cy), GPoint(cx, cy + 4));
      graphics_draw_line(ctx, GPoint(cx - 3, cy), GPoint(cx + 3, cy));
      graphics_draw_line(ctx, GPoint(cx - 2, cy + 1), GPoint(cx + 2, cy + 1));
      graphics_draw_line(ctx, GPoint(cx - 1, cy + 2), GPoint(cx + 1, cy + 2));
      break;
    case ICON_HR_IDLE:
      graphics_draw_circle(ctx, GPoint(cx - 2, cy - 1), 2);
      graphics_draw_circle(ctx, GPoint(cx + 2, cy - 1), 2);
      graphics_draw_line(ctx, GPoint(cx - 4, cy), GPoint(cx, cy + 4));
      graphics_draw_line(ctx, GPoint(cx + 4, cy), GPoint(cx, cy + 4));
      break;
    case ICON_CALENDAR:
      graphics_draw_rect(ctx, GRect(cx - 5, cy - 4, 10, 9));
      graphics_fill_rect(ctx, GRect(cx - 5, cy - 4, 10, 3), 0, GCornerNone);
      graphics_fill_rect(ctx, GRect(cx - 3, cy + 1, 2, 2), 0, GCornerNone);
      graphics_fill_rect(ctx, GRect(cx + 1, cy + 1, 2, 2), 0, GCornerNone);
      break;
    case ICON_STATE_ON:
      graphics_fill_circle(ctx, GPoint(cx, cy), 4);
      graphics_context_set_stroke_color(ctx, bg);
      graphics_draw_line(ctx, GPoint(cx - 2, cy), GPoint(cx - 1, cy + 2));
      graphics_draw_line(ctx, GPoint(cx - 1, cy + 2), GPoint(cx + 2, cy - 2));
      break;
    case ICON_STATE_OFF:
      graphics_draw_circle(ctx, GPoint(cx, cy), 4);
      break;
    case ICON_MUSIC_PLAY:
      for (int i = 0; i <= 3; i++) {
        graphics_draw_line(ctx, GPoint(cx - 3 + i * 2, cy - 3 + i), GPoint(cx - 3 + i * 2, cy + 3 - i));
        if (i < 3) {
          graphics_draw_line(ctx, GPoint(cx - 2 + i * 2, cy - 3 + i), GPoint(cx - 2 + i * 2, cy + 3 - i));
        }
      }
      break;
    case ICON_MUSIC_PAUSE:
      graphics_fill_rect(ctx, GRect(cx - 3, cy - 3, 2, 7), 0, GCornerNone);
      graphics_fill_rect(ctx, GRect(cx + 1, cy - 3, 2, 7), 0, GCornerNone);
      break;
    case ICON_TREND_UP:
      graphics_draw_line(ctx, GPoint(cx, cy - 3), GPoint(cx, cy + 3));
      graphics_draw_line(ctx, GPoint(cx, cy - 3), GPoint(cx - 3, cy));
      graphics_draw_line(ctx, GPoint(cx, cy - 3), GPoint(cx + 3, cy));
      break;
    case ICON_TREND_DOWN:
      graphics_draw_line(ctx, GPoint(cx, cy - 3), GPoint(cx, cy + 3));
      graphics_draw_line(ctx, GPoint(cx, cy + 3), GPoint(cx - 3, cy));
      graphics_draw_line(ctx, GPoint(cx, cy + 3), GPoint(cx + 3, cy));
      break;
    default:
      graphics_fill_circle(ctx, GPoint(cx, cy), 2);
      break;
  }
}

static void draw_adaptive_value(GContext *ctx, GRect box, const char *text, GColor fg, bool compact) {
  if (!text || text[0] == '\0') return;
  graphics_context_set_text_color(ctx, fg);

  const char *ladder[3];
  int count = 0;
  if (!compact) ladder[count++] = FONT_KEY_GOTHIC_18_BOLD;
  ladder[count++] = FONT_KEY_GOTHIC_14_BOLD;
  ladder[count++] = FONT_KEY_GOTHIC_14;

  // Try single-line fit from largest crisp font downward
  for (int i = 0; i < count; i++) {
    GFont f = fonts_get_system_font(ladder[i]);
    GSize sz = graphics_text_layout_get_content_size(
      text, f, GRect(0, 0, 220, 40), GTextOverflowModeFill, GTextAlignmentCenter);
    if (sz.w <= box.size.w) {
      int y = box.origin.y + (box.size.h - sz.h) / 2 - 2;
      if (y < box.origin.y - 2) y = box.origin.y - 2;
      graphics_draw_text(ctx, text, f,
                         GRect(box.origin.x, y, box.size.w, sz.h + 6),
                         GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
      return;
    }
  }

  // Fallback: vertically centered 2-line wrap in GOTHIC_14
  GFont f_wrap = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  GSize wrapped = graphics_text_layout_get_content_size(
    text, f_wrap, GRect(0, 0, box.size.w, box.size.h + 8),
    GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter);
  int h = wrapped.h;
  if (h > box.size.h) h = box.size.h;
  int y = box.origin.y + (box.size.h - h) / 2 - 1;
  if (y < box.origin.y - 1) y = box.origin.y - 1;
  graphics_draw_text(ctx, text, f_wrap,
                     GRect(box.origin.x, y, box.size.w, h + 4),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

static void draw_slot_bento(GContext *ctx, int idx, FaceRect r, const SlotData *sd,
                            SlotStyle style, const ThemePalette *pal, GColor accent, bool compact) {
  GRect box = GRect(r.x, r.y, r.w, r.h);
  int rad = compact ? 6 : 9;
#if defined(PBL_COLOR)
  graphics_context_set_fill_color(ctx, pal->pill);
  graphics_fill_rect(ctx, box, rad, GCornersAll);
  graphics_context_set_stroke_color(ctx, pal->pill_border);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_round_rect(ctx, box, rad);
#else
  graphics_context_set_fill_color(ctx, pal->bg);
  graphics_fill_rect(ctx, box, rad, GCornersAll);
  graphics_context_set_stroke_color(ctx, pal->fg);
  graphics_draw_round_rect(ctx, box, rad);
#endif

  // Header band: state-aware vector icon in Auto/Icon styles, else micro-label
  bool show_header_icon = (sd->icon_id != ICON_NONE && style != SLOT_STYLE_TEXT && !sd->is_image);
  GColor state_col = show_header_icon
    ? slot_icon_color((SlotIcon)sd->icon_id, sd->pct, pal, accent)
    : accent;
  GColor tile_bg = PBL_IF_COLOR_ELSE(pal->pill, pal->bg);

  if (show_header_icon) {
    draw_slot_icon(ctx, r.x + r.w / 2, r.y + (compact ? 8 : 9),
                   (SlotIcon)sd->icon_id, sd->pct, state_col, tile_bg);
  } else {
    graphics_context_set_text_color(ctx, accent);
    GFont f_lbl = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
    graphics_draw_text(ctx, sd->label, f_lbl,
                       GRect(r.x + 2, r.y + (compact ? 0 : 2), r.w - 4, 15),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }

  // Only draw progress bar when real percentage data is present (and not an image slot)
  bool has_bar = (sd->pct >= 0 && !sd->is_image);
  int bar_h = compact ? 3 : 4;
  int bar_y = r.y + r.h - bar_h - (compact ? 4 : 5);
  if (has_bar) {
    int pad = compact ? 5 : 7;
    int bar_w = r.w - pad * 2;
    if (bar_w > 6) {
#if defined(PBL_COLOR)
      graphics_context_set_fill_color(ctx, pal->track);
      graphics_fill_rect(ctx, GRect(r.x + pad, bar_y, bar_w, bar_h), 1, GCornersAll);
#else
      graphics_context_set_stroke_color(ctx, pal->fg);
      graphics_draw_rect(ctx, GRect(r.x + pad, bar_y, bar_w, bar_h));
#endif
      int pct = sd->pct;
      int fill_w = (bar_w * pct) / 100;
      if (fill_w < 2 && pct > 0) fill_w = 2;
      if (fill_w > 0) {
        graphics_context_set_fill_color(ctx, state_col);
        graphics_fill_rect(ctx, GRect(r.x + pad, bar_y, fill_w, bar_h), 1, GCornersAll);
      }
    }
  }

  int content_top = r.y + (compact ? 14 : 16);
  int content_bot = has_bar ? (bar_y - 2) : (r.y + r.h - 3);
  int content_h = content_bot - content_top;
  if (content_h < 14) content_h = 14;
  GRect content = GRect(r.x + 2, content_top, r.w - 4, content_h);

  if (sd->is_image && s_slot_bitmaps[idx]) {
    draw_slot_bitmap(ctx, content, s_slot_bitmaps[idx], s_slot_mono[idx], pal->fg);
  } else {
    draw_adaptive_value(ctx, content, sd->value, pal->fg, compact);
  }
}

static void draw_slot_circular(GContext *ctx, int idx, FaceRect r, const SlotData *sd,
                               SlotStyle style, const ThemePalette *pal, GColor accent, bool compact) {
  (void)compact;
  int diam = r.w;
  int thick = (diam <= 44) ? 3 : 5;
  GRect ring = GRect(r.x, r.y, diam, diam);
  int32_t start = DEG_TO_TRIGANGLE(225);
  int32_t sweep = DEG_TO_TRIGANGLE(270);

  bool show_header_icon = (sd->icon_id != ICON_NONE && style != SLOT_STYLE_TEXT && !sd->is_image);
  GColor state_col = show_header_icon
    ? slot_icon_color((SlotIcon)sd->icon_id, sd->pct, pal, accent)
    : accent;

  if (sd->pct >= 0 && !sd->is_image) {
#if defined(PBL_COLOR)
    graphics_context_set_fill_color(ctx, pal->track);
    graphics_fill_radial(ctx, ring, GOvalScaleModeFitCircle, thick, start, start + sweep);
#else
    graphics_context_set_fill_color(ctx, pal->fg);
    graphics_fill_radial(ctx, ring, GOvalScaleModeFitCircle, 1, start, start + sweep);
#endif
    int32_t end = start + (sweep * sd->pct) / 100;
    graphics_context_set_fill_color(ctx, state_col);
    graphics_fill_radial(ctx, ring, GOvalScaleModeFitCircle, thick, start, end);
  } else {
    graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(pal->pill_border, pal->fg));
    graphics_context_set_stroke_width(ctx, 1);
    graphics_draw_circle(ctx, GPoint(r.x + diam / 2, r.y + diam / 2), diam / 2 - 1);
  }

  GRect inner = grect_inset(ring, GEdgeInsets(thick + 2));
  if (sd->is_image && s_slot_bitmaps[idx]) {
    draw_slot_bitmap(ctx, inner, s_slot_bitmaps[idx], s_slot_mono[idx], pal->fg);
  } else {
    draw_adaptive_value(ctx, inner, sd->value, pal->fg, true);
  }

  if (show_header_icon) {
    draw_slot_icon(ctx, r.x + diam / 2, r.y + diam + 6,
                   (SlotIcon)sd->icon_id, sd->pct, state_col, pal->bg);
  } else {
    graphics_context_set_text_color(ctx, accent);
    GFont f_lbl = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
    graphics_draw_text(ctx, sd->label, f_lbl,
                       GRect(r.x - 2, r.y + diam - 2, diam + 4, 15),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
}

static void draw_slot_hairline(GContext *ctx, int slot_idx, int col, FaceRect r, const SlotData *sd,
                               SlotStyle style, const ThemePalette *pal, GColor accent, bool compact) {
  if (col > 0) {
    graphics_context_set_fill_color(ctx, pal->rule);
    graphics_fill_rect(ctx, GRect(r.x, r.y + 4, 1, r.h - 10), 0, GCornerNone);
  }
  bool show_header_icon = (sd->icon_id != ICON_NONE && style != SLOT_STYLE_TEXT && !sd->is_image);
  if (show_header_icon) {
    GColor state_col = slot_icon_color((SlotIcon)sd->icon_id, sd->pct, pal, accent);
    draw_slot_icon(ctx, r.x + r.w / 2, r.y + 8,
                   (SlotIcon)sd->icon_id, sd->pct, state_col, pal->bg);
  } else {
    graphics_context_set_text_color(ctx, accent);
    GFont f_lbl = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
    graphics_draw_text(ctx, sd->label, f_lbl,
                       GRect(r.x + 2, r.y + 1, r.w - 4, 15),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }
  int content_top = r.y + 16;
  int content_h = r.h - 18;
  if (content_h < 14) content_h = 14;
  GRect content = GRect(r.x + 2, content_top, r.w - 4, content_h);
  if (sd->is_image && s_slot_bitmaps[slot_idx]) {
    draw_slot_bitmap(ctx, content, s_slot_bitmaps[slot_idx], s_slot_mono[slot_idx], pal->fg);
  } else {
    draw_adaptive_value(ctx, content, sd->value, pal->fg, compact);
  }
}

static void draw_page_indicator(GContext *ctx, int cx, int y, uint8_t page, const ThemePalette *pal) {
  const int pill_w = 14;
  const int dot_w  = 3;
  const int h      = 3;
  const int gap    = 4;
  const int total  = pill_w + (PAGE_COUNT - 1) * dot_w + (PAGE_COUNT - 1) * gap;
  int x            = cx - total / 2;
  GColor inactive  = PBL_IF_COLOR_ELSE(pal->dim, pal->fg);

  for (uint8_t i = 0; i < PAGE_COUNT; i++) {
    int seg_w = (i == page) ? pill_w : dot_w;
    graphics_context_set_fill_color(ctx, (i == page) ? pal->date : inactive);
    graphics_fill_rect(ctx, GRect(x, y, seg_w, h), 1, GCornersAll);
    x += seg_w + gap;
  }
}

static bool paging_enabled(void) {
  return s_page_trigger != TRIGGER_OFF;
}

static void draw_top_date(GContext *ctx, int w, bool is_round,
                          const FaceGeometry *geo, const ThemePalette *pal) {
  char date_buf[24];
  fmt_date_string(s_now.tm_wday, s_now.tm_mon, s_now.tm_mday,
                  s_date_fmt, geo->quick_view, date_buf, sizeof(date_buf));
  GFont f_date = fonts_get_system_font(
    (is_round && w >= 240) ? FONT_KEY_GOTHIC_18_BOLD : FONT_KEY_GOTHIC_14_BOLD);
  graphics_context_set_text_color(ctx, pal->date);
  graphics_draw_text(ctx, date_buf, f_date,
                     GRect(geo->date_rect.x, geo->date_rect.y, geo->date_rect.w, geo->date_rect.h),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  if (!s_bt_connected && !is_round) {
    graphics_context_set_stroke_color(ctx, pal->date);
    graphics_draw_circle(ctx, GPoint(w - 10, geo->date_rect.y + 8), 3);
  }
}

static bool fb_pixel_is_fg(const GBitmapDataRowInfo *row, int x, GColor fg) {
  if (x < row->min_x || x > row->max_x) return false;
#if defined(PBL_COLOR)
  return row->data[x] == fg.argb;
#else
  bool bit = ((row->data[x >> 3] >> (x & 7)) & 1) != 0;
  return bit == gcolor_equal(fg, GColorWhite);
#endif
}

static void fb_set_pixel(const GBitmapDataRowInfo *row, int x, GColor col) {
  if (x < row->min_x || x > row->max_x) return;
#if defined(PBL_COLOR)
  row->data[x] = col.argb;
#else
  uint8_t mask = (uint8_t)(1 << (x & 7));
  if (gcolor_equal(col, GColorWhite)) row->data[x >> 3] |= mask;
  else row->data[x >> 3] &= (uint8_t)~mask;
#endif
}

// Draws Page 3 using the EXACT same Antonio-Regular font as Pages 1 & 2,
// vertically stretched cleanly via framebuffer capture to fill the full height
// between the top date and bottom page indicator. Must be called BEFORE
// drawing the top date or decorative round ring so the scan only sees hh/mm.
static void draw_full_screen_time(GContext *ctx, int w, int h, bool is_round,
                                  GFont font, const char *hh, const char *mm,
                                  const FullClockGeometry *fg,
                                  const ThemePalette *pal) {
  GSize sh = graphics_text_layout_get_content_size(
    hh, font, GRect(0, 0, w, 160), GTextOverflowModeFill, GTextAlignmentLeft);
  GSize sc = graphics_text_layout_get_content_size(
    ":", font, GRect(0, 0, w, 160), GTextOverflowModeFill, GTextAlignmentLeft);
  GSize sm = graphics_text_layout_get_content_size(
    mm, font, GRect(0, 0, w, 160), GTextOverflowModeFill, GTextAlignmentLeft);

  int col_gap = (sc.w * 2) / 3;
  if (col_gap < 6) col_gap = 6;
  int total_w = sh.w + col_gap + sm.w;
  int x_hh = (w - total_w) / 2;
  int x_col = x_hh + sh.w;
  int x_mm = x_col + col_gap;
  int src_y = fg->band_top;

  // Step A: render ONLY hh and mm in pal->fg
  graphics_context_set_text_color(ctx, pal->fg);
  graphics_draw_text(ctx, hh, font, GRect(x_hh, src_y, sh.w + 8, sh.h + 24),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);
  graphics_draw_text(ctx, mm, font, GRect(x_mm, src_y, sm.w + 8, sm.h + 24),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);

  int dst_top = src_y;
  int dst_h = sh.h;

  // Step B: vertically stretch tight ink bounding box via framebuffer capture
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (fb) {
    int ink_top = h;
    int ink_bot = -1;
    int ink_left = w;
    int ink_right = -1;

    for (int y = 0; y < h; y++) {
      GBitmapDataRowInfo row = gbitmap_get_data_row_info(fb, (uint16_t)y);
      int x0 = (row.min_x > 0) ? row.min_x : 0;
      int x1 = (row.max_x < w - 1) ? row.max_x : (w - 1);
      for (int x = x0; x <= x1; x++) {
        if (fb_pixel_is_fg(&row, x, pal->fg)) {
          if (y < ink_top) ink_top = y;
          if (y > ink_bot) ink_bot = y;
          if (x < ink_left) ink_left = x;
          if (x > ink_right) ink_right = x;
        }
      }
    }

    if (ink_top <= ink_bot && ink_left <= ink_right) {
      int ink_h = ink_bot - ink_top + 1;
      int ink_w = ink_right - ink_left + 1;
      int scaled_h = (ink_h * fg->scale_pct) / 100;
      if (scaled_h > fg->max_time_h) scaled_h = fg->max_time_h;
      if (scaled_h < ink_h) scaled_h = ink_h;

      int scaled_top = fg->band_top + ((fg->band_bot - fg->band_top) - scaled_h) / 2;
      if (scaled_top < 0) scaled_top = 0;
      if (scaled_top + scaled_h > h) scaled_top = h - scaled_h;

      int row_bytes = (ink_w + 7) / 8;
      uint8_t *snap = calloc((size_t)ink_h, (size_t)row_bytes);
      if (snap) {
        for (int sy = 0; sy < ink_h; sy++) {
          GBitmapDataRowInfo srow = gbitmap_get_data_row_info(fb, (uint16_t)(ink_top + sy));
          for (int sx = 0; sx < ink_w; sx++) {
            int px = ink_left + sx;
            if (fb_pixel_is_fg(&srow, px, pal->fg)) {
              snap[sy * row_bytes + (sx >> 3)] |= (uint8_t)(1 << (sx & 7));
              fb_set_pixel(&srow, px, pal->bg);
            }
          }
        }

        for (int dy = 0; dy < scaled_h; dy++) {
          int sy = (dy * ink_h) / scaled_h;
          const uint8_t *src_bits = &snap[sy * row_bytes];
          GBitmapDataRowInfo drow = gbitmap_get_data_row_info(fb, (uint16_t)(scaled_top + dy));
          for (int dx = 0; dx < ink_w; dx++) {
            if ((src_bits[dx >> 3] >> (dx & 7)) & 1) {
              fb_set_pixel(&drow, ink_left + dx, pal->fg);
            }
          }
        }

        free(snap);
        dst_top = scaled_top;
        dst_h = scaled_h;
      } else {
        dst_top = ink_top;
        dst_h = ink_h;
      }
    }

    graphics_release_frame_buffer(ctx, fb);
  }

  // Step C: crisp unstretched accent-colored square colon centered inside the gap
  int dot_sz = (w >= 200) ? 11 : 7;
  int col_cx = x_col + col_gap / 2;
  int dot_y1 = dst_top + (dst_h * 34) / 100;
  int dot_y2 = dst_top + (dst_h * 66) / 100;
  graphics_context_set_fill_color(ctx, pal->date);
  graphics_fill_rect(ctx, GRect(col_cx - dot_sz / 2, dot_y1 - dot_sz / 2, dot_sz, dot_sz), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(col_cx - dot_sz / 2, dot_y2 - dot_sz / 2, dot_sz, dot_sz), 0, GCornerNone);
}

static void canvas_update_proc(Layer *layer, GContext *ctx) {
  GRect full = layer_get_bounds(layer);
  GRect unob = layer_get_unobstructed_bounds(layer);
  const bool is_round = PBL_IF_ROUND_ELSE(true, false);
  const bool compact = (full.size.w <= 160);
  const ThemePalette pal = get_palette((FaceTheme)s_theme);

  graphics_context_set_fill_color(ctx, pal.bg);
  graphics_fill_rect(ctx, full, 0, GCornerNone);

  FaceGeometry geo = compute_face_geometry(
    full.size.w, full.size.h, unob.size.h, is_round, (FaceLayout)s_layout);

  char hh[4], mm[4];
  int hr = s_now.tm_hour;
  if (!clock_is_24h_style()) {
    hr = hr % 12;
    if (hr == 0) hr = 12;
  }
  snprintf(hh, sizeof(hh), clock_is_24h_style() ? "%02d" : "%d", hr);
  snprintf(mm, sizeof(mm), "%02d", s_now.tm_min);

  // Page 3: Full-screen tall Antonio clock (keeps top date & bottom page indicator)
  if (!geo.quick_view && s_page == PAGE_FULL_CLOCK) {
    FullClockGeometry fg = compute_full_clock_geometry(full.size.w, full.size.h, is_round);
    // Draw digits FIRST so the framebuffer stretch scan only sees hh/mm
    draw_full_screen_time(ctx, full.size.w, full.size.h, is_round, s_time_font, hh, mm, &fg, &pal);
#if defined(PBL_ROUND) && defined(PBL_COLOR)
    graphics_context_set_fill_color(ctx, pal.track);
    graphics_fill_radial(ctx, grect_inset(full, GEdgeInsets(3)), GOvalScaleModeFitCircle, 1, 0, TRIG_MAX_ANGLE);
#endif
    draw_top_date(ctx, full.size.w, is_round, &geo, &pal);
    if (paging_enabled()) {
      draw_page_indicator(ctx, full.size.w / 2, fg.indicator_y, s_page, &pal);
    }
    return;
  }

  // Decorative subtle ring on round displays
#if defined(PBL_ROUND) && defined(PBL_COLOR)
  graphics_context_set_fill_color(ctx, pal.track);
  graphics_fill_radial(ctx, grect_inset(full, GEdgeInsets(3)), GOvalScaleModeFitCircle, 1, 0, TRIG_MAX_ANGLE);
#endif

  // 1. Top Date
  draw_top_date(ctx, full.size.w, is_round, &geo, &pal);

  // 2. Middle Extra-Tall Antonio Time
  int time_cy = geo.time_y + geo.time_h / 2;
  draw_tall_time(ctx, full.size.w, time_cy, s_time_font, hh, mm, pal.fg, pal.date);

  if (geo.quick_view) return;

  // Subtle page indicator (when paging is enabled) or accent bar
  if (s_layout == LAYOUT_HAIRLINE) {
    int pad = is_round ? 22 : (compact ? 6 : 8);
    graphics_context_set_fill_color(ctx, pal.rule);
    graphics_fill_rect(ctx, GRect(pad, geo.rule_y, full.size.w - pad * 2, 1), 0, GCornerNone);
    if (paging_enabled()) {
      draw_page_indicator(ctx, full.size.w / 2, geo.rule_y - 6, s_page, &pal);
    }
  } else if (paging_enabled()) {
    draw_page_indicator(ctx, full.size.w / 2, geo.slots[1].y - 6, s_page, &pal);
  } else if (s_layout == LAYOUT_BENTO) {
    int bw = full.size.w / 6;
    graphics_context_set_fill_color(ctx, pal.date);
    graphics_fill_rect(ctx, GRect((full.size.w - bw) / 2, geo.slots[1].y - 6, bw, 2), 0, GCornerNone);
  }

  // 3. Bottom 3 Complication Slots (active page)
  int32_t now_epoch = (int32_t)time(NULL);
  int week_num = current_week_number(&s_now);
  uint8_t slot_page = (s_page < 2) ? s_page : 0;
  for (int i = 0; i < SLOTS_PER_PAGE; i++) {
    int slot_idx = slot_page * SLOTS_PER_PAGE + i;
    SlotData sd;
    resolve_slot_display(slot_idx, (SlotMode)s_slot_modes[slot_idx], &s_plugin_slots[slot_idx],
                         now_epoch, s_battery, s_battery_charging, s_steps, s_hr, week_num,
                         s_bt_connected, &sd);
    if (s_layout == LAYOUT_BENTO) {
      draw_slot_bento(ctx, slot_idx, geo.slots[i], &sd, (SlotStyle)s_slot_styles[slot_idx], &pal, pal.accents[i], compact);
    } else if (s_layout == LAYOUT_CIRCULAR) {
      draw_slot_circular(ctx, slot_idx, geo.slots[i], &sd, (SlotStyle)s_slot_styles[slot_idx], &pal, pal.accents[i], compact);
    } else {
      draw_slot_hairline(ctx, slot_idx, i, geo.slots[i], &sd, (SlotStyle)s_slot_styles[slot_idx], &pal, pal.accents[i], compact);
    }
  }
}

static void cancel_page_timer(void) {
  if (s_page_timer) {
    app_timer_cancel(s_page_timer);
    s_page_timer = NULL;
  }
}

static void page_return_timer_cb(void *ctx) {
  (void)ctx;
  s_page_timer = NULL;
  if (s_page != 0) {
    s_page = 0;
    if (s_canvas) layer_mark_dirty(s_canvas);
  }
}

static void advance_page(bool allow_auto_return) {
  if (!paging_enabled()) return;
  cancel_page_timer();
  s_page = next_flick_page(s_page, FLICK_TOGGLE);
  if (allow_auto_return && s_page != PAGE_SLOTS_1 && s_flick_mode == FLICK_AUTO_RETURN) {
    s_page_timer = app_timer_register(FLICK_RETURN_MS, page_return_timer_cb, NULL);
  }
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void accel_tap_handler(AccelAxisType axis, int32_t direction) {
  (void)axis;
  (void)direction;
  advance_page(true);
}

static void accel_data_handler(AccelData *data, uint32_t num_samples) {
  for (uint32_t i = 0; i < num_samples; i++) {
    if (gesture_process_sample(&s_gesture, (PageTrigger)s_page_trigger,
                               (TriggerSens)s_trigger_sens,
                               data[i].x, data[i].y, data[i].z,
                               data[i].did_vibrate, data[i].timestamp)) {
      advance_page(true);
      break;
    }
  }
}

static void sync_trigger_subscription(void) {
  uint8_t desired = (s_page_trigger == TRIGGER_SOFT_TAP ||
                     s_page_trigger == TRIGGER_GENTLE_TILT ||
                     s_page_trigger == TRIGGER_HARDWARE_FLICK)
                      ? s_page_trigger
                      : TRIGGER_OFF;

  if (desired != s_active_accel_mode) {
    if (s_active_accel_mode == TRIGGER_HARDWARE_FLICK) {
      accel_tap_service_unsubscribe();
    } else if (s_active_accel_mode == TRIGGER_SOFT_TAP ||
               s_active_accel_mode == TRIGGER_GENTLE_TILT) {
      accel_data_service_unsubscribe();
    }
    s_active_accel_mode = desired;
    gesture_state_reset(&s_gesture);

    if (desired == TRIGGER_SOFT_TAP) {
      accel_data_service_subscribe(5, accel_data_handler);
      accel_service_set_sampling_rate(ACCEL_SAMPLING_25HZ);
    } else if (desired == TRIGGER_GENTLE_TILT) {
      accel_data_service_subscribe(5, accel_data_handler);
      accel_service_set_sampling_rate(ACCEL_SAMPLING_10HZ);
    } else if (desired == TRIGGER_HARDWARE_FLICK) {
      accel_tap_service_subscribe(accel_tap_handler);
    }
  }

  if (!paging_enabled()) {
    cancel_page_timer();
    s_page = PAGE_SLOTS_1;
  } else if (s_page_trigger == TRIGGER_AUTO_CYCLE) {
    cancel_page_timer();
  }
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  s_now = *tick_time;
  refresh_health();
  if (s_page_trigger == TRIGGER_AUTO_CYCLE) {
    advance_page(false);
  }
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void battery_handler(BatteryChargeState st) {
  s_battery = st.charge_percent;
  s_battery_charging = st.is_charging;
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void bt_handler(bool connected) {
  s_bt_connected = connected;
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void unobstructed_change(AnimationProgress progress, void *ctx) {
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void read_slot_tuple(DictionaryIterator *it, int idx,
                            uint32_t k_lbl, uint32_t k_val,
                            uint32_t k_pct, uint32_t k_exp,
                            uint32_t k_icon, bool *dirty) {
  Tuple *t;
  if ((t = dict_find(it, k_lbl))) {
    strncpy(s_plugin_slots[idx].label, t->value->cstring, sizeof(s_plugin_slots[idx].label) - 1);
    s_plugin_slots[idx].label[sizeof(s_plugin_slots[idx].label) - 1] = '\0';
    *dirty = true;
  }
  if ((t = dict_find(it, k_val))) {
    strncpy(s_plugin_slots[idx].value, t->value->cstring, sizeof(s_plugin_slots[idx].value) - 1);
    s_plugin_slots[idx].value[sizeof(s_plugin_slots[idx].value) - 1] = '\0';
    s_plugin_slots[idx].is_image = 0;
    clear_slot_bitmap(idx);
    *dirty = true;
  }
  if ((t = dict_find(it, k_pct))) {
    int v = (int)t->value->int32;
    s_plugin_slots[idx].pct = (v < 0) ? -1 : (v > 100 ? 100 : (int8_t)v);
    *dirty = true;
  }
  if ((t = dict_find(it, k_exp))) {
    s_plugin_slots[idx].expires_at = (int32_t)t->value->int32;
    *dirty = true;
  }
  if ((t = dict_find(it, k_icon))) {
    s_plugin_slots[idx].icon_id = clamp_enum(t->value->int32, SLOT_ICON_MAX, ICON_NONE);
    *dirty = true;
  }
}

static void inbox_received(DictionaryIterator *it, void *ctx) {
  if (dict_find(it, MESSAGE_KEY_HELLO)) {
    send_icon_size();
    return;
  }

  bool dirty = false;
  Tuple *t;

  // Handle incoming 4-bpp palettized plugin bitmap
  Tuple *img_slot_t = dict_find(it, MESSAGE_KEY_IMG_SLOT);
  if (img_slot_t) {
    int idx = (int)img_slot_t->value->int32;
    if (idx >= 0 && idx < SLOT_COUNT) {
      Tuple *w_t   = dict_find(it, MESSAGE_KEY_IMG_WIDTH);
      Tuple *h_t   = dict_find(it, MESSAGE_KEY_IMG_HEIGHT);
      Tuple *pal_t = dict_find(it, MESSAGE_KEY_IMG_PALETTE);
      Tuple *px_t  = dict_find(it, MESSAGE_KEY_IMG_PIXELS);
      if (w_t && h_t && pal_t && px_t) {
        set_slot_bitmap(idx, w_t, h_t, pal_t, px_t);
        s_plugin_slots[idx].is_image = s_slot_bitmaps[idx] ? 1 : 0;
        s_plugin_slots[idx].pct = -1;
      }
      if ((t = dict_find(it, MESSAGE_KEY_IMG_LABEL))) {
        strncpy(s_plugin_slots[idx].label, t->value->cstring, sizeof(s_plugin_slots[idx].label) - 1);
        s_plugin_slots[idx].label[sizeof(s_plugin_slots[idx].label) - 1] = '\0';
      }
      if ((t = dict_find(it, MESSAGE_KEY_IMG_FALLBACK))) {
        strncpy(s_plugin_slots[idx].value, t->value->cstring, sizeof(s_plugin_slots[idx].value) - 1);
        s_plugin_slots[idx].value[sizeof(s_plugin_slots[idx].value) - 1] = '\0';
      }
      if ((t = dict_find(it, MESSAGE_KEY_IMG_EXPIRES))) {
        s_plugin_slots[idx].expires_at = (int32_t)t->value->int32;
      }
      dirty = true;
    }
  }

  // Handle indexed text/numeric plugin slot update
  Tuple *slot_idx_t = dict_find(it, MESSAGE_KEY_SLOT_IDX);
  if (slot_idx_t) {
    int idx = (int)slot_idx_t->value->int32;
    if (idx >= 0 && idx < SLOT_COUNT) {
      read_slot_tuple(it, idx, MESSAGE_KEY_SLOT_LABEL, MESSAGE_KEY_SLOT_VALUE,
                      MESSAGE_KEY_SLOT_PCT, MESSAGE_KEY_SLOT_EXPIRES,
                      MESSAGE_KEY_SLOT_ICON, &dirty);
    }
  }

  if ((t = dict_find(it, MESSAGE_KEY_THEME)))       { s_theme = clamp_enum(t->value->int32, THEME_MAX, THEME_OBSIDIAN); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_LAYOUT)))      { s_layout = clamp_enum(t->value->int32, LAYOUT_MAX, LAYOUT_BENTO); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_DATE_FMT)))    { s_date_fmt = clamp_enum(t->value->int32, 2, 0); dirty = true; }
  bool trigger_dirty = false;
  Tuple *pt_t = dict_find(it, MESSAGE_KEY_PAGE_TRIGGER);
  Tuple *ts_t = dict_find(it, MESSAGE_KEY_TRIGGER_SENS);
  Tuple *fm_t = dict_find(it, MESSAGE_KEY_FLICK_MODE);

  if (pt_t) {
    s_page_trigger = clamp_enum(pt_t->value->int32, PAGE_TRIGGER_MAX, TRIGGER_SOFT_TAP);
    trigger_dirty = true;
    dirty = true;
  }
  if (ts_t) {
    s_trigger_sens = clamp_enum(ts_t->value->int32, TRIGGER_SENS_MAX, SENS_MEDIUM);
    gesture_state_reset(&s_gesture);
    dirty = true;
  }
  if (fm_t) {
    s_flick_mode = clamp_enum(fm_t->value->int32, FLICK_MODE_MAX, FLICK_AUTO_RETURN);
    if (!pt_t && s_flick_mode == FLICK_OFF) {
      s_page_trigger = TRIGGER_OFF;
    }
    trigger_dirty = true;
    dirty = true;
  }
  if (trigger_dirty) {
    sync_trigger_subscription();
  }

  if ((t = dict_find(it, MESSAGE_KEY_SLOT0_MODE)))  { s_slot_modes[0] = clamp_enum(t->value->int32, SLOT_MODE_MAX, SLOT_AUTO_PLUGIN); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT1_MODE)))  { s_slot_modes[1] = clamp_enum(t->value->int32, SLOT_MODE_MAX, SLOT_AUTO_PLUGIN); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT2_MODE)))  { s_slot_modes[2] = clamp_enum(t->value->int32, SLOT_MODE_MAX, SLOT_AUTO_PLUGIN); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT3_MODE)))  { s_slot_modes[3] = clamp_enum(t->value->int32, SLOT_MODE_MAX, SLOT_AUTO_PLUGIN); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT4_MODE)))  { s_slot_modes[4] = clamp_enum(t->value->int32, SLOT_MODE_MAX, SLOT_AUTO_PLUGIN); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT5_MODE)))  { s_slot_modes[5] = clamp_enum(t->value->int32, SLOT_MODE_MAX, SLOT_AUTO_PLUGIN); dirty = true; }

  if ((t = dict_find(it, MESSAGE_KEY_SLOT0_STYLE))) { s_slot_styles[0] = clamp_enum(t->value->int32, SLOT_STYLE_MAX, SLOT_STYLE_AUTO); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT1_STYLE))) { s_slot_styles[1] = clamp_enum(t->value->int32, SLOT_STYLE_MAX, SLOT_STYLE_AUTO); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT2_STYLE))) { s_slot_styles[2] = clamp_enum(t->value->int32, SLOT_STYLE_MAX, SLOT_STYLE_AUTO); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT3_STYLE))) { s_slot_styles[3] = clamp_enum(t->value->int32, SLOT_STYLE_MAX, SLOT_STYLE_AUTO); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT4_STYLE))) { s_slot_styles[4] = clamp_enum(t->value->int32, SLOT_STYLE_MAX, SLOT_STYLE_AUTO); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT5_STYLE))) { s_slot_styles[5] = clamp_enum(t->value->int32, SLOT_STYLE_MAX, SLOT_STYLE_AUTO); dirty = true; }

  if (dirty) {
    save_state();
    if (s_canvas) layer_mark_dirty(s_canvas);
  }
}

static uint32_t time_font_resource_id(void) {
#if defined(PBL_PLATFORM_EMERY)
  return RESOURCE_ID_FONT_TIME_104;
#elif defined(PBL_PLATFORM_GABBRO)
  return RESOURCE_ID_FONT_TIME_108;
#elif defined(PBL_PLATFORM_CHALK)
  return RESOURCE_ID_FONT_TIME_68;
#else
  return RESOURCE_ID_FONT_TIME_64;
#endif
}

static void window_load(Window *w) {
  Layer *root = window_get_root_layer(w);
  GRect b = layer_get_bounds(root);
  s_time_font = fonts_load_custom_font(resource_get_handle(time_font_resource_id()));
  s_canvas = layer_create(b);
  layer_set_update_proc(s_canvas, canvas_update_proc);
  layer_add_child(root, s_canvas);
  unobstructed_area_service_subscribe((UnobstructedAreaHandlers){
    .change = unobstructed_change,
  }, NULL);
  send_icon_size();
}

static void window_unload(Window *w) {
  unobstructed_area_service_unsubscribe();
  layer_destroy(s_canvas);
  s_canvas = NULL;
  fonts_unload_custom_font(s_time_font);
  s_time_font = NULL;
  for (int i = 0; i < SLOT_COUNT; i++) clear_slot_bitmap(i);
}

static void init(void) {
  load_state();
  time_t now = time(NULL);
  s_now = *localtime(&now);
  BatteryChargeState bst = battery_state_service_peek();
  s_battery = bst.charge_percent;
  s_battery_charging = bst.is_charging;
  s_bt_connected = connection_service_peek_pebble_app_connection();
  refresh_health();

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = window_load,
    .unload = window_unload,
  });
  window_stack_push(s_window, true);

  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
  battery_state_service_subscribe(battery_handler);
  connection_service_subscribe((ConnectionHandlers){
    .pebble_app_connection_handler = bt_handler,
  });
  sync_trigger_subscription();

  app_message_register_inbox_received(inbox_received);
  app_message_open(app_message_inbox_size_maximum(), 64);
}

static void deinit(void) {
  cancel_page_timer();
  s_page_trigger = TRIGGER_OFF;
  sync_trigger_subscription();
  tick_timer_service_unsubscribe();
  battery_state_service_unsubscribe();
  connection_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
