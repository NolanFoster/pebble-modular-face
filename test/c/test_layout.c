#include "unity.h"
#include "layout.h"

void setUp(void) {}
void tearDown(void) {}

void test_clamp_enum(void) {
  TEST_ASSERT_EQUAL_UINT8(0, clamp_enum(0, 3, 2));
  TEST_ASSERT_EQUAL_UINT8(3, clamp_enum(3, 3, 0));
  TEST_ASSERT_EQUAL_UINT8(1, clamp_enum(-1, 3, 1));
  TEST_ASSERT_EQUAL_UINT8(2, clamp_enum(99, 3, 2));
}

void test_next_flick_page(void) {
  // Auto-return and toggle both cycle Page 1 -> Page 2 -> Full-Screen Clock -> Page 1
  TEST_ASSERT_EQUAL_UINT8(PAGE_SLOTS_2, next_flick_page(PAGE_SLOTS_1, FLICK_AUTO_RETURN));
  TEST_ASSERT_EQUAL_UINT8(PAGE_FULL_CLOCK, next_flick_page(PAGE_SLOTS_2, FLICK_AUTO_RETURN));
  TEST_ASSERT_EQUAL_UINT8(PAGE_SLOTS_1, next_flick_page(PAGE_FULL_CLOCK, FLICK_AUTO_RETURN));

  TEST_ASSERT_EQUAL_UINT8(PAGE_SLOTS_2, next_flick_page(PAGE_SLOTS_1, FLICK_TOGGLE));
  TEST_ASSERT_EQUAL_UINT8(PAGE_FULL_CLOCK, next_flick_page(PAGE_SLOTS_2, FLICK_TOGGLE));
  TEST_ASSERT_EQUAL_UINT8(PAGE_SLOTS_1, next_flick_page(PAGE_FULL_CLOCK, FLICK_TOGGLE));

  // Flick off always resets to Page 1
  TEST_ASSERT_EQUAL_UINT8(PAGE_SLOTS_1, next_flick_page(PAGE_SLOTS_1, FLICK_OFF));
  TEST_ASSERT_EQUAL_UINT8(PAGE_SLOTS_1, next_flick_page(PAGE_SLOTS_2, FLICK_OFF));
  TEST_ASSERT_EQUAL_UINT8(PAGE_SLOTS_1, next_flick_page(PAGE_FULL_CLOCK, FLICK_OFF));

  // Out-of-range current page safely wraps to Page 1
  TEST_ASSERT_EQUAL_UINT8(PAGE_SLOTS_1, next_flick_page(99, FLICK_AUTO_RETURN));
}

void test_gesture_soft_tap(void) {
  GestureState st;

  // Light sensitivity triggers on 260 mG Z impulse; Medium requires 400 mG
  gesture_state_reset(&st);
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_LIGHT, 0, 0, -1000, false, 100));
  TEST_ASSERT_TRUE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_LIGHT, 0, 0, -720, false, 140));
  // Cooldown prevents double trigger within 700 ms
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_LIGHT, 0, 0, -1200, false, 400));
  TEST_ASSERT_TRUE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_LIGHT, 0, 0, -600, false, 900));

  // Medium rejects 280 mG, accepts 420 mG
  gesture_state_reset(&st);
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_MEDIUM, 0, 0, -1000, false, 100));
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_MEDIUM, 0, 0, -720, false, 140));
  TEST_ASSERT_TRUE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_MEDIUM, 0, 0, -300, false, 180));

  // Firm rejects 450 mG, accepts 650 mG
  gesture_state_reset(&st);
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_FIRM, 0, 0, -1000, false, 100));
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_FIRM, 0, 0, -550, false, 140));
  TEST_ASSERT_TRUE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_FIRM, 0, 0, 100, false, 180));

  // X-axis side-bezel tap triggers when Y delta stays calm
  gesture_state_reset(&st);
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_MEDIUM, 0, 0, -1000, false, 100));
  TEST_ASSERT_TRUE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_MEDIUM, 500, 40, -980, false, 140));

  // Vibration sample is ignored and pushes cooldown
  gesture_state_reset(&st);
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_LIGHT, 0, 0, -1000, false, 100));
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_LIGHT, 0, 0, 0, true, 140));
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_SOFT_TAP, SENS_LIGHT, 0, 0, -900, false, 300));
}

void test_gesture_gentle_tilt(void) {
  GestureState st;

  // Smooth LEVEL -> TILTED -> LEVEL over 600 ms triggers once
  gesture_state_reset(&st);
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_MEDIUM, 0, 0, -980, false, 1000));
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_MEDIUM, 650, 0, -450, false, 1300));
  TEST_ASSERT_TRUE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_MEDIUM, 100, 0, -950, false, 1600));

  // Cooldown suppresses immediate repeat within 900 ms
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_MEDIUM, 650, 0, -450, false, 1800));
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_MEDIUM, 100, 0, -950, false, 2000));

  // Timeout (> 2000 ms) does not trigger when arm returns down later
  gesture_state_reset(&st);
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_LIGHT, 0, 0, -980, false, 1000));
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_LIGHT, 500, 0, -550, false, 1200));
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_LIGHT, 0, 0, -980, false, 3500));

  // Firm ignores mild tilt (480) that Light accepts
  gesture_state_reset(&st);
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_FIRM, 0, 0, -980, false, 1000));
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_FIRM, 480, 0, -550, false, 1200));
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_FIRM, 0, 0, -980, false, 1500));

  // Vibration resets tilt state safely
  gesture_state_reset(&st);
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_LIGHT, 0, 0, -980, false, 1000));
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_LIGHT, 500, 0, -550, false, 1200));
  TEST_ASSERT_FALSE(gesture_process_sample(&st, TRIGGER_GENTLE_TILT, SENS_LIGHT, 0, 0, -980, true, 1500));
}

void test_compute_full_clock_geometry(void) {
  // Basalt/Diorite/Flint (144x168 rect)
  FullClockGeometry ba = compute_full_clock_geometry(144, 168, false);
  FaceGeometry ba_face = compute_face_geometry(144, 168, 168, false, LAYOUT_BENTO);
  TEST_ASSERT_TRUE(ba.band_top >= ba_face.date_rect.y + ba_face.date_rect.h);
  TEST_ASSERT_TRUE(ba.band_bot < ba.indicator_y);
  TEST_ASSERT_TRUE(ba.indicator_y < 168);
  TEST_ASSERT_TRUE(ba.max_time_h <= ba.band_bot - ba.band_top);
  TEST_ASSERT_TRUE(ba.scale_pct > 130);

  // Chalk (180x180 round)
  FullClockGeometry ch = compute_full_clock_geometry(180, 180, true);
  FaceGeometry ch_face = compute_face_geometry(180, 180, 180, true, LAYOUT_BENTO);
  TEST_ASSERT_TRUE(ch.band_top >= ch_face.date_rect.y + ch_face.date_rect.h);
  TEST_ASSERT_TRUE(ch.band_bot < ch.indicator_y);
  TEST_ASSERT_TRUE(ch.indicator_y < 180);
  TEST_ASSERT_TRUE(ch.max_time_h <= ch.band_bot - ch.band_top);
  TEST_ASSERT_TRUE(ch.scale_pct > 130);

  // Emery (200x228 rect)
  FullClockGeometry em = compute_full_clock_geometry(200, 228, false);
  FaceGeometry em_face = compute_face_geometry(200, 228, 228, false, LAYOUT_BENTO);
  TEST_ASSERT_TRUE(em.band_top >= em_face.date_rect.y + em_face.date_rect.h);
  TEST_ASSERT_TRUE(em.band_bot < em.indicator_y);
  TEST_ASSERT_TRUE(em.indicator_y < 228);
  TEST_ASSERT_TRUE(em.max_time_h >= 150);
  TEST_ASSERT_TRUE(em.max_time_h <= em.band_bot - em.band_top);
  TEST_ASSERT_TRUE(em.scale_pct > 130);

  // Gabbro (260x260 round)
  FullClockGeometry gb = compute_full_clock_geometry(260, 260, true);
  FaceGeometry gb_face = compute_face_geometry(260, 260, 260, true, LAYOUT_BENTO);
  TEST_ASSERT_TRUE(gb.band_top >= gb_face.date_rect.y + gb_face.date_rect.h);
  TEST_ASSERT_TRUE(gb.band_bot < gb.indicator_y);
  TEST_ASSERT_TRUE(gb.indicator_y < 260);
  TEST_ASSERT_TRUE(gb.max_time_h <= gb.band_bot - gb.band_top);
  TEST_ASSERT_TRUE(gb.max_time_h <= (260 * 56) / 100);
  TEST_ASSERT_TRUE(gb.scale_pct > 130);
}

void test_compute_face_geometry_emery_and_round(void) {
  FaceGeometry em = compute_face_geometry(200, 228, 228, false, LAYOUT_BENTO);
  TEST_ASSERT_FALSE(em.quick_view);
  TEST_ASSERT_TRUE(em.time_h >= 120);
  TEST_ASSERT_TRUE(em.slots[0].w >= 60);
  TEST_ASSERT_EQUAL_INT(32, compute_slot_icon_size(200, 228, false, LAYOUT_BENTO));
  TEST_ASSERT_EQUAL_INT(32, compute_slot_icon_size(260, 260, true, LAYOUT_BENTO));
  TEST_ASSERT_EQUAL_INT(22, compute_slot_icon_size(144, 168, false, LAYOUT_BENTO));
  TEST_ASSERT_EQUAL_INT(22, compute_slot_icon_size(180, 180, true, LAYOUT_BENTO));
  for (int i = 0; i < 3; i++) {
    TEST_ASSERT_TRUE(em.slots[i].x >= 0);
    TEST_ASSERT_TRUE(em.slots[i].x + em.slots[i].w <= 200);
    TEST_ASSERT_TRUE(em.slots[i].y + em.slots[i].h <= 228);
    TEST_ASSERT_TRUE(em.slots[i].y >= em.time_y + em.time_h);
  }

  // Round outer slots tuck upward relative to center slot
  FaceGeometry gb = compute_face_geometry(260, 260, 260, true, LAYOUT_BENTO);
  TEST_ASSERT_TRUE(gb.is_round);
  TEST_ASSERT_TRUE(gb.slots[0].y < gb.slots[1].y);
  TEST_ASSERT_TRUE(gb.slots[2].y < gb.slots[1].y);

  // Page 2 centered 2-slot geometry on Emery (200x228 Bento)
  TEST_ASSERT_EQUAL_INT(em.slots[0].w, em.page2_slots[0].w);
  TEST_ASSERT_EQUAL_INT(em.page2_slots[0].w, em.page2_slots[1].w);
  TEST_ASSERT_TRUE(em.page2_slots[0].x + em.page2_slots[0].w < em.page2_slots[1].x);
  TEST_ASSERT_EQUAL_INT(em.page2_slots[0].y, em.page2_slots[1].y);
  TEST_ASSERT_TRUE(em.page2_slots[0].y >= em.time_y + em.time_h);
  TEST_ASSERT_TRUE(em.page2_slots[1].x + em.page2_slots[1].w <= 200);
  TEST_ASSERT_TRUE(em.page2_slots[0].y + em.page2_slots[0].h <= 228);
  int em_p2_left_margin = em.page2_slots[0].x;
  int em_p2_right_margin = 200 - (em.page2_slots[1].x + em.page2_slots[1].w);
  TEST_ASSERT_INT_WITHIN(1, em_p2_left_margin, em_p2_right_margin);

  // Page 2 centered 2-slot geometry on Gabbro (260x260 round Bento)
  TEST_ASSERT_EQUAL_INT(gb.slots[0].w, gb.page2_slots[0].w);
  TEST_ASSERT_EQUAL_INT(gb.page2_slots[0].w, gb.page2_slots[1].w);
  TEST_ASSERT_TRUE(gb.page2_slots[0].x + gb.page2_slots[0].w < gb.page2_slots[1].x);
  TEST_ASSERT_EQUAL_INT(gb.page2_slots[0].y, gb.page2_slots[1].y);
  TEST_ASSERT_TRUE(gb.page2_slots[0].x >= 0);
  TEST_ASSERT_TRUE(gb.page2_slots[1].x + gb.page2_slots[1].w <= 260);
  TEST_ASSERT_TRUE(gb.page2_slots[0].y + gb.page2_slots[0].h <= 260);
  int gb_p2_left_margin = gb.page2_slots[0].x;
  int gb_p2_right_margin = 260 - (gb.page2_slots[1].x + gb.page2_slots[1].w);
  TEST_ASSERT_INT_WITHIN(1, gb_p2_left_margin, gb_p2_right_margin);

  // Circular layout keeps slots inside bounds on compact Basalt
  FaceGeometry ba = compute_face_geometry(144, 168, 168, false, LAYOUT_CIRCULAR);
  TEST_ASSERT_EQUAL_INT(ba.slots[0].w, ba.slots[1].w);
  TEST_ASSERT_TRUE(ba.slots[2].x + ba.slots[2].w <= 144);
  TEST_ASSERT_EQUAL_INT(ba.slots[0].w, ba.page2_slots[0].w);
  TEST_ASSERT_TRUE(ba.page2_slots[0].x + ba.page2_slots[0].w < ba.page2_slots[1].x);
  TEST_ASSERT_TRUE(ba.page2_slots[1].x + ba.page2_slots[1].w <= 144);
  int ba_c_left = ba.page2_slots[0].x;
  int ba_c_right = 144 - (ba.page2_slots[1].x + ba.page2_slots[1].w);
  TEST_ASSERT_INT_WITHIN(1, ba_c_left, ba_c_right);

  // Hairline layout keeps Page 2 2 slots centered and non-overlapping on Basalt
  FaceGeometry ba_h = compute_face_geometry(144, 168, 168, false, LAYOUT_HAIRLINE);
  TEST_ASSERT_EQUAL_INT(ba_h.slots[0].w, ba_h.page2_slots[0].w);
  TEST_ASSERT_EQUAL_INT(ba_h.page2_slots[0].x + ba_h.page2_slots[0].w, ba_h.page2_slots[1].x);
  TEST_ASSERT_TRUE(ba_h.page2_slots[1].x + ba_h.page2_slots[1].w <= 144);
  int ba_h_left = ba_h.page2_slots[0].x;
  int ba_h_right = 144 - (ba_h.page2_slots[1].x + ba_h.page2_slots[1].w);
  TEST_ASSERT_INT_WITHIN(1, ba_h_left, ba_h_right);

  // Quick View collapses bottom band cleanly
  FaceGeometry qv = compute_face_geometry(200, 228, 150, false, LAYOUT_BENTO);
  TEST_ASSERT_TRUE(qv.quick_view);
  TEST_ASSERT_TRUE(qv.time_y + qv.time_h <= 150);
}

void test_fmt_date_and_steps(void) {
  char buf[32];
  fmt_date_string(2, 11, 30, 0, false, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("TUE · DEC 30", buf);
  fmt_date_string(2, 11, 30, 1, false, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("DEC 30", buf);
  fmt_date_string(2, 11, 30, 2, false, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("30 DEC", buf);
  fmt_date_string(2, 11, 30, 0, true, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("TUE 30", buf);

  fmt_steps_short(6842, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("6.8k", buf);
  fmt_steps_short(842, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("842", buf);
  fmt_steps_short(-1, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("—", buf);
}

void test_resolve_slot_display_plugin_and_fallback(void) {
  SlotData plugin = { .label = "EV", .value = "84%", .pct = 84, .icon_id = ICON_BAT_CHARGING, .expires_at = 2000 };
  SlotData out;

  // Fresh plugin wins in auto mode and preserves state-aware icon_id
  resolve_slot_display(0, SLOT_AUTO_PLUGIN, &plugin, 1500, 92, false, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("EV", out.label);
  TEST_ASSERT_EQUAL_STRING("84%", out.value);
  TEST_ASSERT_EQUAL_INT(84, out.pct);
  TEST_ASSERT_EQUAL_UINT8(0, out.is_image);
  TEST_ASSERT_EQUAL_UINT8(0, out.builtin_mode);
  TEST_ASSERT_EQUAL_UINT8(ICON_BAT_CHARGING, out.icon_id);

  // Plugin with long 24-char text and 4-bpp bitmap icon is preserved
  SlotData wx = { .label = "WX", .value = "Partly cloudy", .pct = -1, .is_image = 1, .expires_at = 2000 };
  resolve_slot_display(1, SLOT_AUTO_PLUGIN, &wx, 1500, 92, false, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("WX", out.label);
  TEST_ASSERT_EQUAL_STRING("Partly cloudy", out.value);
  TEST_ASSERT_EQUAL_INT(-1, out.pct);
  TEST_ASSERT_EQUAL_UINT8(1, out.is_image);
  TEST_ASSERT_EQUAL_UINT8(0, out.builtin_mode);

  // Expired plugin gracefully falls back to built-in default per slot index
  resolve_slot_display(0, SLOT_AUTO_PLUGIN, &plugin, 2500, 92, false, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("BAT", out.label);
  TEST_ASSERT_EQUAL_STRING("92%", out.value);
  TEST_ASSERT_EQUAL_INT(92, out.pct);
  TEST_ASSERT_EQUAL_UINT8(SLOT_WATCH_BAT, out.builtin_mode);
  TEST_ASSERT_EQUAL_UINT8(ICON_BAT, out.icon_id);

  // Charging watch battery selects ICON_BAT_CHARGING
  resolve_slot_display(0, SLOT_WATCH_BAT, NULL, 2500, 92, true, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_UINT8(ICON_BAT_CHARGING, out.icon_id);

  resolve_slot_display(1, SLOT_AUTO_PLUGIN, NULL, 2500, 92, false, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("STP", out.label);
  TEST_ASSERT_EQUAL_STRING("6.8k", out.value);
  TEST_ASSERT_EQUAL_UINT8(SLOT_STEPS, out.builtin_mode);
  TEST_ASSERT_EQUAL_UINT8(ICON_STEPS, out.icon_id);

  resolve_slot_display(2, SLOT_AUTO_PLUGIN, NULL, 2500, 92, false, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("WK", out.label);
  TEST_ASSERT_EQUAL_STRING("W52", out.value);
  TEST_ASSERT_EQUAL_UINT8(SLOT_WEEK, out.builtin_mode);
  TEST_ASSERT_EQUAL_UINT8(ICON_CALENDAR, out.icon_id);

  // Page 2 (slots 3..4) offline auto fallbacks with state-aware icons
  resolve_slot_display(3, SLOT_AUTO_PLUGIN, NULL, 2500, 92, false, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("BPM", out.label);
  TEST_ASSERT_EQUAL_STRING("68", out.value);
  TEST_ASSERT_EQUAL_UINT8(SLOT_HR, out.builtin_mode);
  TEST_ASSERT_EQUAL_UINT8(ICON_HR_ACTIVE, out.icon_id);

  resolve_slot_display(3, SLOT_HR, NULL, 2500, 92, false, 6800, -1, 52, true, &out);
  TEST_ASSERT_EQUAL_UINT8(ICON_HR_IDLE, out.icon_id);

  resolve_slot_display(4, SLOT_AUTO_PLUGIN, NULL, 2500, 92, false, 6800, 68, 52, false, &out);
  TEST_ASSERT_EQUAL_STRING("BT", out.label);
  TEST_ASSERT_EQUAL_STRING("OFF", out.value);
  TEST_ASSERT_EQUAL_UINT8(SLOT_BT, out.builtin_mode);
  TEST_ASSERT_EQUAL_UINT8(ICON_BT_OFF, out.icon_id);

  resolve_slot_display(4, SLOT_BT, NULL, 2500, 92, false, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_UINT8(ICON_BT_ON, out.icon_id);

  // Page 2 fresh plugin data overrides fallback
  resolve_slot_display(3, SLOT_AUTO_PLUGIN, &wx, 1500, 92, false, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("WX", out.label);
  TEST_ASSERT_EQUAL_STRING("Partly cloudy", out.value);
  TEST_ASSERT_EQUAL_UINT8(1, out.is_image);
  TEST_ASSERT_EQUAL_UINT8(0, out.builtin_mode);

  // Explicit built-in modes ignore plugin payload
  resolve_slot_display(0, SLOT_HR, &plugin, 1500, 92, false, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("BPM", out.label);
  TEST_ASSERT_EQUAL_STRING("68", out.value);
  TEST_ASSERT_EQUAL_UINT8(SLOT_HR, out.builtin_mode);
  TEST_ASSERT_EQUAL_UINT8(ICON_HR_ACTIVE, out.icon_id);

  resolve_slot_display(0, SLOT_BT, &plugin, 1500, 92, false, 6800, 68, 52, false, &out);
  TEST_ASSERT_EQUAL_STRING("BT", out.label);
  TEST_ASSERT_EQUAL_STRING("OFF", out.value);
  TEST_ASSERT_EQUAL_INT(0, out.pct);
  TEST_ASSERT_EQUAL_UINT8(SLOT_BT, out.builtin_mode);
  TEST_ASSERT_EQUAL_UINT8(ICON_BT_OFF, out.icon_id);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_clamp_enum);
  RUN_TEST(test_next_flick_page);
  RUN_TEST(test_gesture_soft_tap);
  RUN_TEST(test_gesture_gentle_tilt);
  RUN_TEST(test_compute_full_clock_geometry);
  RUN_TEST(test_compute_face_geometry_emery_and_round);
  RUN_TEST(test_fmt_date_and_steps);
  RUN_TEST(test_resolve_slot_display_plugin_and_fallback);
  return UNITY_END();
}
