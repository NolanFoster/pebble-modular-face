#include <pebble.h>
#include "layout.h"

#define PERSIST_KEY     1
#define PERSIST_VERSION 1

typedef struct {
  uint8_t  version;
  uint8_t  theme;
  uint8_t  layout;
  uint8_t  date_fmt;
  uint8_t  slot_modes[3];
  SlotData plugin_slots[3];
} PersistState;

static Window *s_window;
static Layer  *s_canvas;
static GFont   s_time_font;

static uint8_t  s_theme    = THEME_OBSIDIAN;
static uint8_t  s_layout   = LAYOUT_BENTO;
static uint8_t  s_date_fmt = 0;
static uint8_t  s_slot_modes[3] = { SLOT_AUTO_PLUGIN, SLOT_AUTO_PLUGIN, SLOT_AUTO_PLUGIN };
static SlotData s_plugin_slots[3];

static int       s_battery      = 0;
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

static void save_state(void) {
  PersistState ps = {
    .version = PERSIST_VERSION,
    .theme = s_theme,
    .layout = s_layout,
    .date_fmt = s_date_fmt,
  };
  memcpy(ps.slot_modes, s_slot_modes, sizeof(s_slot_modes));
  memcpy(ps.plugin_slots, s_plugin_slots, sizeof(s_plugin_slots));
  persist_write_data(PERSIST_KEY, &ps, sizeof(ps));
}

static void load_state(void) {
  memset(s_plugin_slots, 0, sizeof(s_plugin_slots));
  for (int i = 0; i < 3; i++) s_plugin_slots[i].pct = -1;
  PersistState ps;
  if (persist_read_data(PERSIST_KEY, &ps, sizeof(ps)) == (int)sizeof(ps) &&
      ps.version == PERSIST_VERSION) {
    s_theme    = clamp_enum(ps.theme, THEME_MAX, THEME_OBSIDIAN);
    s_layout   = clamp_enum(ps.layout, LAYOUT_MAX, LAYOUT_BENTO);
    s_date_fmt = clamp_enum(ps.date_fmt, 2, 0);
    for (int i = 0; i < 3; i++) {
      s_slot_modes[i] = clamp_enum(ps.slot_modes[i], SLOT_MODE_MAX, SLOT_AUTO_PLUGIN);
      s_plugin_slots[i] = ps.plugin_slots[i];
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

static void draw_slot_bento(GContext *ctx, FaceRect r, const SlotData *sd,
                            const ThemePalette *pal, GColor accent, bool compact) {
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

  // Colored micro-label top
  graphics_context_set_text_color(ctx, accent);
  GFont f_lbl = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  graphics_draw_text(ctx, sd->label, f_lbl,
                     GRect(r.x + 2, r.y + (compact ? 1 : 3), r.w - 4, 15),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  // Value centered
  graphics_context_set_text_color(ctx, pal->fg);
  GFont f_val = fonts_get_system_font(compact ? FONT_KEY_GOTHIC_14_BOLD : FONT_KEY_GOTHIC_18_BOLD);
  int val_y = r.y + (compact ? 14 : 18);
  graphics_draw_text(ctx, sd->value, f_val,
                     GRect(r.x + 2, val_y, r.w - 4, compact ? 16 : 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  // Thin progress bar along bottom edge
  int pad = compact ? 5 : 7;
  int bar_w = r.w - pad * 2;
  int bar_h = compact ? 3 : 4;
  int bar_y = r.y + r.h - bar_h - (compact ? 4 : 6);
  if (bar_w > 6) {
#if defined(PBL_COLOR)
    graphics_context_set_fill_color(ctx, pal->track);
    graphics_fill_rect(ctx, GRect(r.x + pad, bar_y, bar_w, bar_h), 1, GCornersAll);
#else
    graphics_context_set_stroke_color(ctx, pal->fg);
    graphics_draw_rect(ctx, GRect(r.x + pad, bar_y, bar_w, bar_h));
#endif
    int pct = (sd->pct >= 0) ? sd->pct : 100;
    int fill_w = (bar_w * pct) / 100;
    if (fill_w < 2 && pct > 0) fill_w = 2;
    if (fill_w > 0) {
      graphics_context_set_fill_color(ctx, accent);
      graphics_fill_rect(ctx, GRect(r.x + pad, bar_y, fill_w, bar_h), 1, GCornersAll);
    }
  }
}

static void draw_slot_circular(GContext *ctx, FaceRect r, const SlotData *sd,
                               const ThemePalette *pal, GColor accent, bool compact) {
  int diam = r.w;
  int thick = compact ? 3 : 5;
  GRect ring = GRect(r.x, r.y, diam, diam);
  int32_t start = DEG_TO_TRIGANGLE(225);
  int32_t sweep = DEG_TO_TRIGANGLE(270);

#if defined(PBL_COLOR)
  graphics_context_set_fill_color(ctx, pal->track);
  graphics_fill_radial(ctx, ring, GOvalScaleModeFitCircle, thick, start, start + sweep);
#else
  graphics_context_set_fill_color(ctx, pal->fg);
  graphics_fill_radial(ctx, ring, GOvalScaleModeFitCircle, 1, start, start + sweep);
#endif

  int pct = (sd->pct >= 0) ? sd->pct : 100;
  int32_t end = start + (sweep * pct) / 100;
  graphics_context_set_fill_color(ctx, accent);
  graphics_fill_radial(ctx, ring, GOvalScaleModeFitCircle, thick, start, end);

  graphics_context_set_text_color(ctx, pal->fg);
  GFont f_val = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  graphics_draw_text(ctx, sd->value, f_val,
                     GRect(r.x + 2, r.y + diam / 2 - 9, diam - 4, 18),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  graphics_context_set_text_color(ctx, accent);
  graphics_draw_text(ctx, sd->label, f_val,
                     GRect(r.x, r.y + diam - 2, diam, 15),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

static void draw_slot_hairline(GContext *ctx, FaceRect r, int idx, const SlotData *sd,
                               const ThemePalette *pal, GColor accent, bool compact) {
  if (idx > 0) {
    graphics_context_set_fill_color(ctx, pal->rule);
    graphics_fill_rect(ctx, GRect(r.x, r.y + 4, 1, r.h - 10), 0, GCornerNone);
  }
  graphics_context_set_text_color(ctx, accent);
  GFont f_lbl = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  graphics_draw_text(ctx, sd->label, f_lbl,
                     GRect(r.x + 2, r.y + 2, r.w - 4, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  graphics_context_set_text_color(ctx, pal->fg);
  GFont f_val = fonts_get_system_font(compact ? FONT_KEY_GOTHIC_14_BOLD : FONT_KEY_GOTHIC_18_BOLD);
  graphics_draw_text(ctx, sd->value, f_val,
                     GRect(r.x + 2, r.y + (compact ? 18 : 20), r.w - 4, compact ? 18 : 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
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

  // Decorative subtle ring on round displays
#if defined(PBL_ROUND) && defined(PBL_COLOR)
  graphics_context_set_fill_color(ctx, pal.track);
  graphics_fill_radial(ctx, grect_inset(full, GEdgeInsets(3)), GOvalScaleModeFitCircle, 1, 0, TRIG_MAX_ANGLE);
#endif

  // 1. Top Date
  char date_buf[24];
  fmt_date_string(s_now.tm_wday, s_now.tm_mon, s_now.tm_mday,
                  s_date_fmt, geo.quick_view, date_buf, sizeof(date_buf));
  GFont f_date = fonts_get_system_font(
    (is_round && full.size.w >= 240) ? FONT_KEY_GOTHIC_18_BOLD : FONT_KEY_GOTHIC_14_BOLD);
  graphics_context_set_text_color(ctx, pal.date);
  graphics_draw_text(ctx, date_buf, f_date,
                     GRect(geo.date_rect.x, geo.date_rect.y, geo.date_rect.w, geo.date_rect.h),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  // Subtle BT indicator when disconnected
  if (!s_bt_connected && !is_round) {
    graphics_context_set_stroke_color(ctx, pal.date);
    graphics_draw_circle(ctx, GPoint(full.size.w - 10, geo.date_rect.y + 8), 3);
  }

  // 2. Middle Extra-Tall Antonio Time
  char hh[4], mm[4];
  int hr = s_now.tm_hour;
  if (!clock_is_24h_style()) {
    hr = hr % 12;
    if (hr == 0) hr = 12;
  }
  snprintf(hh, sizeof(hh), clock_is_24h_style() ? "%02d" : "%d", hr);
  snprintf(mm, sizeof(mm), "%02d", s_now.tm_min);
  int time_cy = geo.time_y + geo.time_h / 2;
  draw_tall_time(ctx, full.size.w, time_cy, s_time_font, hh, mm, pal.fg, pal.date);

  if (geo.quick_view) return;

  // Subtle accent bar under time in Bento mode
  if (s_layout == LAYOUT_BENTO) {
    int bw = full.size.w / 6;
    graphics_context_set_fill_color(ctx, pal.date);
    graphics_fill_rect(ctx, GRect((full.size.w - bw) / 2, geo.slots[1].y - 6, bw, 2), 0, GCornerNone);
  } else if (s_layout == LAYOUT_HAIRLINE) {
    int pad = is_round ? 22 : (compact ? 6 : 8);
    graphics_context_set_fill_color(ctx, pal.rule);
    graphics_fill_rect(ctx, GRect(pad, geo.rule_y, full.size.w - pad * 2, 1), 0, GCornerNone);
  }

  // 3. Bottom 3 Complication Slots
  int32_t now_epoch = (int32_t)time(NULL);
  int week_num = current_week_number(&s_now);
  for (int i = 0; i < 3; i++) {
    SlotData sd;
    resolve_slot_display(i, (SlotMode)s_slot_modes[i], &s_plugin_slots[i],
                         now_epoch, s_battery, s_steps, s_hr, week_num,
                         s_bt_connected, &sd);
    if (s_layout == LAYOUT_BENTO) {
      draw_slot_bento(ctx, geo.slots[i], &sd, &pal, pal.accents[i], compact);
    } else if (s_layout == LAYOUT_CIRCULAR) {
      draw_slot_circular(ctx, geo.slots[i], &sd, &pal, pal.accents[i], compact);
    } else {
      draw_slot_hairline(ctx, geo.slots[i], i, &sd, &pal, pal.accents[i], compact);
    }
  }
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  s_now = *tick_time;
  refresh_health();
  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void battery_handler(BatteryChargeState st) {
  s_battery = st.charge_percent;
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
                            uint32_t k_pct, uint32_t k_exp, bool *dirty) {
  Tuple *t;
  if ((t = dict_find(it, k_lbl))) {
    strncpy(s_plugin_slots[idx].label, t->value->cstring, sizeof(s_plugin_slots[idx].label) - 1);
    s_plugin_slots[idx].label[sizeof(s_plugin_slots[idx].label) - 1] = '\0';
    *dirty = true;
  }
  if ((t = dict_find(it, k_val))) {
    strncpy(s_plugin_slots[idx].value, t->value->cstring, sizeof(s_plugin_slots[idx].value) - 1);
    s_plugin_slots[idx].value[sizeof(s_plugin_slots[idx].value) - 1] = '\0';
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
}

static void inbox_received(DictionaryIterator *it, void *ctx) {
  bool dirty = false;
  Tuple *t;
  if ((t = dict_find(it, MESSAGE_KEY_THEME)))      { s_theme = clamp_enum(t->value->int32, THEME_MAX, THEME_OBSIDIAN); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_LAYOUT)))     { s_layout = clamp_enum(t->value->int32, LAYOUT_MAX, LAYOUT_BENTO); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_DATE_FMT)))   { s_date_fmt = clamp_enum(t->value->int32, 2, 0); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT0_MODE))) { s_slot_modes[0] = clamp_enum(t->value->int32, SLOT_MODE_MAX, SLOT_AUTO_PLUGIN); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT1_MODE))) { s_slot_modes[1] = clamp_enum(t->value->int32, SLOT_MODE_MAX, SLOT_AUTO_PLUGIN); dirty = true; }
  if ((t = dict_find(it, MESSAGE_KEY_SLOT2_MODE))) { s_slot_modes[2] = clamp_enum(t->value->int32, SLOT_MODE_MAX, SLOT_AUTO_PLUGIN); dirty = true; }

  read_slot_tuple(it, 0, MESSAGE_KEY_SLOT0_LABEL, MESSAGE_KEY_SLOT0_VALUE,
                  MESSAGE_KEY_SLOT0_PCT, MESSAGE_KEY_SLOT0_EXPIRES, &dirty);
  read_slot_tuple(it, 1, MESSAGE_KEY_SLOT1_LABEL, MESSAGE_KEY_SLOT1_VALUE,
                  MESSAGE_KEY_SLOT1_PCT, MESSAGE_KEY_SLOT1_EXPIRES, &dirty);
  read_slot_tuple(it, 2, MESSAGE_KEY_SLOT2_LABEL, MESSAGE_KEY_SLOT2_VALUE,
                  MESSAGE_KEY_SLOT2_PCT, MESSAGE_KEY_SLOT2_EXPIRES, &dirty);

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
}

static void window_unload(Window *w) {
  unobstructed_area_service_unsubscribe();
  layer_destroy(s_canvas);
  s_canvas = NULL;
  fonts_unload_custom_font(s_time_font);
  s_time_font = NULL;
}

static void init(void) {
  load_state();
  time_t now = time(NULL);
  s_now = *localtime(&now);
  s_battery = battery_state_service_peek().charge_percent;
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

  app_message_register_inbox_received(inbox_received);
  app_message_open(512, 64);
}

static void deinit(void) {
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
