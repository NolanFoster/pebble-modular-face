#include "layout.h"

#include <stdio.h>
#include <string.h>

static const char *const WDAYS[7] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
static const char *const MONS[12] = {
  "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
  "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"
};

uint8_t clamp_enum(int val, uint8_t max_val, uint8_t fallback) {
  if (val >= 0 && val <= (int)max_val) return (uint8_t)val;
  return fallback;
}

uint8_t next_flick_page(uint8_t current_page, FlickMode mode) {
  if (mode == FLICK_OFF || current_page >= PAGE_COUNT) return PAGE_SLOTS_1;
  return (uint8_t)((current_page + 1) % PAGE_COUNT);
}

static int iabs16(int v) {
  return (v < 0) ? -v : v;
}

void gesture_state_reset(GestureState *st) {
  if (!st) return;
  memset(st, 0, sizeof(*st));
}

bool gesture_process_sample(GestureState *st, PageTrigger trigger, TriggerSens sens,
                            int16_t x, int16_t y, int16_t z, bool did_vibrate,
                            uint64_t timestamp_ms) {
  if (!st || (trigger != TRIGGER_SOFT_TAP && trigger != TRIGGER_GENTLE_TILT)) {
    return false;
  }

  if (did_vibrate) {
    st->initialized = true;
    st->prev_x = x;
    st->prev_y = y;
    st->prev_z = z;
    st->tilt_state = 0;
    if (timestamp_ms + 500 > st->cooldown_until_ms) {
      st->cooldown_until_ms = timestamp_ms + 500;
    }
    return false;
  }

  if (!st->initialized) {
    st->initialized = true;
    st->prev_x = x;
    st->prev_y = y;
    st->prev_z = z;
    st->tilt_state = (z <= -650 && iabs16(x) < 420 && iabs16(y) < 420) ? 1 : 0;
    return false;
  }

  int dx = iabs16((int)x - (int)st->prev_x);
  int dy = iabs16((int)y - (int)st->prev_y);
  int dz = iabs16((int)z - (int)st->prev_z);
  st->prev_x = x;
  st->prev_y = y;
  st->prev_z = z;

  if (timestamp_ms < st->cooldown_until_ms) {
    return false;
  }

  if (trigger == TRIGGER_SOFT_TAP) {
    int th = (sens == SENS_LIGHT) ? 260 : (sens == SENS_FIRM) ? 600 : 400;
    if (dz >= th || (dx >= th + 80 && dy < th)) {
      st->cooldown_until_ms = timestamp_ms + 700;
      return true;
    }
    return false;
  }

  // TRIGGER_GENTLE_TILT: smooth LEVEL -> TILTED -> LEVEL roll
  int tilt_xy = (sens == SENS_LIGHT) ? 420 : (sens == SENS_FIRM) ? 720 : 580;
  int tilt_z  = (sens == SENS_LIGHT) ? -620 : (sens == SENS_FIRM) ? -350 : -500;
  bool is_level = (z <= -680 && iabs16(x) < 420 && iabs16(y) < 420);
  bool is_tilted = (iabs16(x) >= tilt_xy || iabs16(y) >= tilt_xy || z > tilt_z);

  if (st->tilt_state == 0) {
    if (is_level) st->tilt_state = 1;
  } else if (st->tilt_state == 1) {
    if (is_tilted) {
      st->tilt_state = 2;
      st->tilt_start_ms = timestamp_ms;
    }
  } else {
    uint64_t dt = (timestamp_ms >= st->tilt_start_ms) ? (timestamp_ms - st->tilt_start_ms) : 0;
    if (dt > 2000) {
      st->tilt_state = is_level ? 1 : 0;
    } else if (is_level) {
      st->tilt_state = 1;
      if (dt >= 150) {
        st->cooldown_until_ms = timestamp_ms + 900;
        return true;
      }
    }
  }
  return false;
}

FaceGeometry compute_face_geometry(int w, int h, int uh, bool is_round, FaceLayout layout) {
  FaceGeometry g;
  memset(&g, 0, sizeof(g));
  g.is_round = is_round;
  if (uh <= 0 || uh > h) uh = h;
  g.quick_view = (uh < h - 24);

  bool compact = (w <= 160);
  int side_pad = is_round ? (w * 105) / 1000 : (compact ? 4 : 6);

  if (g.quick_view) {
    int date_y = is_round ? (uh * 16) / 100 : (uh * 10) / 100;
    int date_h = compact ? 16 : 20;
    g.date_rect = (FaceRect){ (int16_t)side_pad, (int16_t)date_y,
                              (int16_t)(w - side_pad * 2), (int16_t)date_h };
    int body_top = date_y + date_h;
    g.time_y = (int16_t)body_top;
    g.time_h = (int16_t)(uh - body_top - 4);
    return g;
  }

  // Date band at top
  int date_y = is_round ? (w >= 240 ? 22 : 16) : (compact ? 5 : 8);
  int date_h = is_round ? (w >= 240 ? 22 : 16) : (compact ? 16 : 20);
  g.date_rect = (FaceRect){ (int16_t)side_pad, (int16_t)date_y,
                            (int16_t)(w - side_pad * 2), (int16_t)date_h };

  // Bottom 3 complication slots
  int gap = is_round ? (w >= 240 ? 8 : 5) : (compact ? 3 : 4);
  int avail_w = w - side_pad * 2;
  int slot_w = (avail_w - gap * 2) / 3;
  if (layout == LAYOUT_HAIRLINE) {
    slot_w = avail_w / 3;
    gap = 0;
  }
  int total_w = slot_w * 3 + gap * 2;
  int start_x = (w - total_w) / 2;

  int slot_h;
  int slot_y;
  if (layout == LAYOUT_BENTO) {
    slot_h = is_round ? (w >= 240 ? 60 : 42) : (compact ? 44 : 62);
    slot_y = is_round ? (h * 635) / 1000 : (h - slot_h - (compact ? 4 : 6));
  } else if (layout == LAYOUT_CIRCULAR) {
    int max_d = (avail_w - gap * 2) / 3;
    int diam = is_round ? (w >= 240 ? 60 : 42) : (compact ? 40 : 56);
    if (diam > max_d) diam = max_d;
    slot_w = diam;
    total_w = slot_w * 3 + gap * 2;
    start_x = (w - total_w) / 2;
    slot_h = diam + (compact ? 14 : 16); // room for ring + label underneath
    slot_y = is_round ? (h * 635) / 1000 : (h - slot_h - (compact ? 4 : 6));
  } else {
    // LAYOUT_HAIRLINE
    slot_h = is_round ? (w >= 240 ? 52 : 38) : (compact ? 40 : 54);
    slot_y = is_round ? (h * 64) / 100 : (h - slot_h - (compact ? 6 : 10));
    g.rule_y = (int16_t)(slot_y - 4);
  }

  for (int i = 0; i < 3; i++) {
    int y = slot_y;
    if (is_round && layout != LAYOUT_HAIRLINE) {
      // Gently tuck outer slots upward to stay clear of the circular glass bezel
      y = slot_y + (i == 1 ? (w >= 240 ? 5 : 3) : -(w >= 240 ? 6 : 4));
    }
    g.slots[i] = (FaceRect){ (int16_t)(start_x + i * (slot_w + gap)),
                             (int16_t)y,
                             (int16_t)slot_w,
                             (int16_t)slot_h };
  }

  // Page 2: 2 centered slots matching slot_w and slot_h
  int gap2 = (layout == LAYOUT_HAIRLINE) ? 0 : (is_round ? (w >= 240 ? 10 : 8) : (compact ? 6 : 8));
  int total_w2 = slot_w * PAGE2_SLOT_COUNT + gap2;
  int start_x2 = (w - total_w2) / 2;
  for (int i = 0; i < PAGE2_SLOT_COUNT; i++) {
    g.page2_slots[i] = (FaceRect){ (int16_t)(start_x2 + i * (slot_w + gap2)),
                                   (int16_t)slot_y,
                                   (int16_t)slot_w,
                                   (int16_t)slot_h };
  }

  // Middle third hero time band spans cleanly between date bottom and top of slots
  int top_of_slots = slot_y;
  if (is_round && layout != LAYOUT_HAIRLINE) {
    top_of_slots = g.slots[0].y;
  } else if (layout == LAYOUT_HAIRLINE) {
    top_of_slots = g.rule_y;
  }
  int time_top = date_y + date_h;
  g.time_y = (int16_t)time_top;
  g.time_h = (int16_t)(top_of_slots - time_top);
  if (g.time_h < 20) g.time_h = 20;
  return g;
}

FullClockGeometry compute_full_clock_geometry(int w, int h, bool is_round) {
  FullClockGeometry fg;
  memset(&fg, 0, sizeof(fg));

  bool compact = (w <= 160);
  int date_y = is_round ? (w >= 240 ? 22 : 16) : (compact ? 5 : 8);
  int date_h = is_round ? (w >= 240 ? 22 : 16) : (compact ? 16 : 20);
  int indicator_y = is_round ? (h - 15) : (h - 9);

  int band_top = date_y + date_h + (is_round ? 8 : 6);
  int band_bot = indicator_y - (is_round ? 10 : 8);
  int band_h = band_bot - band_top;
  if (band_h < 20) band_h = 20;

  int max_time_h = band_h - 8;
  if (is_round) {
    int chord_cap = (h * 56) / 100;
    if (chord_cap < max_time_h) max_time_h = chord_cap;
  }
  if (max_time_h < 20) max_time_h = 20;

  fg.band_top = (int16_t)band_top;
  fg.band_bot = (int16_t)band_bot;
  fg.max_time_h = (int16_t)max_time_h;
  fg.scale_pct = is_round ? 145 : 172;
  fg.indicator_y = (int16_t)indicator_y;
  return fg;
}

void fmt_date_string(int wday, int mon, int mday, int date_fmt, bool compact, char *out, size_t n) {
  if (!n) return;
  const char *wd = (wday >= 0 && wday < 7) ? WDAYS[wday] : "---";
  const char *mo = (mon >= 0 && mon < 12) ? MONS[mon] : "---";
  if (compact) {
    snprintf(out, n, "%s %d", wd, mday);
    return;
  }
  switch (date_fmt) {
    case 1:  snprintf(out, n, "%s %d", mo, mday); break;
    case 2:  snprintf(out, n, "%d %s", mday, mo); break;
    default: snprintf(out, n, "%s · %s %d", wd, mo, mday); break;
  }
}

void fmt_steps_short(int steps, char *out, size_t n) {
  if (!n) return;
  if (steps < 0) {
    snprintf(out, n, "—");
  } else if (steps >= 1000) {
    int whole = steps / 1000;
    int tenth = (steps % 1000) / 100;
    snprintf(out, n, "%d.%dk", whole, tenth);
  } else {
    snprintf(out, n, "%d", steps);
  }
}

int compute_slot_icon_size(int w, int h, bool is_round, FaceLayout layout) {
  (void)h;
  (void)is_round;
  (void)layout;
  return (w >= 200) ? 32 : 22;
}

static void copy_slot(SlotData *dst, const char *label, const char *val, int pct,
                      uint8_t is_image, uint8_t builtin_mode, uint8_t icon_id) {
  snprintf(dst->label, sizeof(dst->label), "%s", label ? label : "");
  snprintf(dst->value, sizeof(dst->value), "%s", val ? val : "—");
  if (pct < 0) dst->pct = -1;
  else if (pct > 100) dst->pct = 100;
  else dst->pct = (int8_t)pct;
  dst->is_image = is_image;
  dst->builtin_mode = builtin_mode;
  dst->icon_id = clamp_enum(icon_id, SLOT_ICON_MAX, ICON_NONE);
  dst->expires_at = 0;
}

static void fill_builtin(SlotMode mode, int watch_bat, bool watch_charging,
                         int steps, int hr, int week_num, bool bt_connected,
                         SlotData *out) {
  char buf[16];
  switch (mode) {
    case SLOT_WATCH_BAT:
      snprintf(buf, sizeof(buf), "%d%%", watch_bat);
      copy_slot(out, "BAT", buf, watch_bat, 0, (uint8_t)SLOT_WATCH_BAT,
                watch_charging ? (uint8_t)ICON_BAT_CHARGING : (uint8_t)ICON_BAT);
      break;
    case SLOT_STEPS: {
      fmt_steps_short(steps, buf, sizeof(buf));
      int pct = (steps >= 0) ? (steps * 100) / 10000 : -1;
      if (pct > 100) pct = 100;
      copy_slot(out, "STP", buf, pct, 0, (uint8_t)SLOT_STEPS, (uint8_t)ICON_STEPS);
      break;
    }
    case SLOT_HR:
      if (hr > 0) {
        snprintf(buf, sizeof(buf), "%d", hr);
        int pct = ((hr - 40) * 100) / 100;
        if (pct < 5) pct = 5;
        if (pct > 100) pct = 100;
        copy_slot(out, "BPM", buf, pct, 0, (uint8_t)SLOT_HR, (uint8_t)ICON_HR_ACTIVE);
      } else {
        copy_slot(out, "BPM", "—", -1, 0, (uint8_t)SLOT_HR, (uint8_t)ICON_HR_IDLE);
      }
      break;
    case SLOT_WEEK:
      snprintf(buf, sizeof(buf), "W%02d", week_num);
      copy_slot(out, "WK", buf, (week_num * 100) / 52, 0, (uint8_t)SLOT_WEEK, (uint8_t)ICON_CALENDAR);
      break;
    case SLOT_BT:
      copy_slot(out, "BT", bt_connected ? "ON" : "OFF", bt_connected ? 100 : 0,
                0, (uint8_t)SLOT_BT,
                bt_connected ? (uint8_t)ICON_BT_ON : (uint8_t)ICON_BT_OFF);
      break;
    default:
      copy_slot(out, "BAT", "—", -1, 0, (uint8_t)SLOT_WATCH_BAT, (uint8_t)ICON_BAT);
      break;
  }
}

void resolve_slot_display(int slot_idx, SlotMode mode, const SlotData *plugin_data,
                          int32_t now_epoch, int watch_bat, bool watch_charging,
                          int steps, int hr, int week_num, bool bt_connected,
                          SlotData *out) {
  if (!out) return;
  if (mode == SLOT_AUTO_PLUGIN && plugin_data &&
      (plugin_data->value[0] != '\0' || plugin_data->is_image)) {
    bool fresh = (plugin_data->expires_at == 0) ||
                 (now_epoch <= 0) ||
                 (now_epoch <= plugin_data->expires_at);
    if (fresh) {
      copy_slot(out, plugin_data->label[0] ? plugin_data->label : "PLG",
                plugin_data->value, plugin_data->pct, plugin_data->is_image, 0,
                plugin_data->icon_id);
      out->expires_at = plugin_data->expires_at;
      return;
    }
  }
  if (mode != SLOT_AUTO_PLUGIN) {
    fill_builtin(mode, watch_bat, watch_charging, steps, hr, week_num, bt_connected, out);
    return;
  }
  // Sensible zero-config defaults when no plugin data has arrived yet (or expired)
  SlotMode fb;
  switch (slot_idx) {
    case 0:  fb = SLOT_WATCH_BAT; break;
    case 1:  fb = SLOT_STEPS;     break;
    case 2:  fb = SLOT_WEEK;      break;
    case 3:  fb = SLOT_HR;        break;
    case 4:  fb = SLOT_BT;        break;
    default: fb = SLOT_WATCH_BAT; break;
  }
  fill_builtin(fb, watch_bat, watch_charging, steps, hr, week_num, bt_connected, out);
}
