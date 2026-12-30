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

  // Circular layout keeps slots inside bounds on compact Basalt
  FaceGeometry ba = compute_face_geometry(144, 168, 168, false, LAYOUT_CIRCULAR);
  TEST_ASSERT_EQUAL_INT(ba.slots[0].w, ba.slots[1].w);
  TEST_ASSERT_TRUE(ba.slots[2].x + ba.slots[2].w <= 144);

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
  SlotData plugin = { .label = "EV", .value = "84%", .pct = 84, .expires_at = 2000 };
  SlotData out;

  // Fresh plugin wins in auto mode
  resolve_slot_display(0, SLOT_AUTO_PLUGIN, &plugin, 1500, 92, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("EV", out.label);
  TEST_ASSERT_EQUAL_STRING("84%", out.value);
  TEST_ASSERT_EQUAL_INT(84, out.pct);
  TEST_ASSERT_EQUAL_UINT8(0, out.is_image);
  TEST_ASSERT_EQUAL_UINT8(0, out.builtin_mode);

  // Plugin with long 24-char text and 4-bpp bitmap icon is preserved
  SlotData wx = { .label = "WX", .value = "Partly cloudy", .pct = -1, .is_image = 1, .expires_at = 2000 };
  resolve_slot_display(1, SLOT_AUTO_PLUGIN, &wx, 1500, 92, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("WX", out.label);
  TEST_ASSERT_EQUAL_STRING("Partly cloudy", out.value);
  TEST_ASSERT_EQUAL_INT(-1, out.pct);
  TEST_ASSERT_EQUAL_UINT8(1, out.is_image);
  TEST_ASSERT_EQUAL_UINT8(0, out.builtin_mode);

  // Expired plugin gracefully falls back to built-in default per slot index
  resolve_slot_display(0, SLOT_AUTO_PLUGIN, &plugin, 2500, 92, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("BAT", out.label);
  TEST_ASSERT_EQUAL_STRING("92%", out.value);
  TEST_ASSERT_EQUAL_INT(92, out.pct);
  TEST_ASSERT_EQUAL_UINT8(SLOT_WATCH_BAT, out.builtin_mode);

  resolve_slot_display(1, SLOT_AUTO_PLUGIN, NULL, 2500, 92, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("STP", out.label);
  TEST_ASSERT_EQUAL_STRING("6.8k", out.value);
  TEST_ASSERT_EQUAL_UINT8(SLOT_STEPS, out.builtin_mode);

  resolve_slot_display(2, SLOT_AUTO_PLUGIN, NULL, 2500, 92, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("WK", out.label);
  TEST_ASSERT_EQUAL_STRING("W52", out.value);
  TEST_ASSERT_EQUAL_UINT8(SLOT_WEEK, out.builtin_mode);

  // Page 2 (slots 3..5) offline auto fallbacks
  resolve_slot_display(3, SLOT_AUTO_PLUGIN, NULL, 2500, 92, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("BPM", out.label);
  TEST_ASSERT_EQUAL_STRING("68", out.value);
  TEST_ASSERT_EQUAL_UINT8(SLOT_HR, out.builtin_mode);

  resolve_slot_display(4, SLOT_AUTO_PLUGIN, NULL, 2500, 92, 6800, 68, 52, false, &out);
  TEST_ASSERT_EQUAL_STRING("BT", out.label);
  TEST_ASSERT_EQUAL_STRING("OFF", out.value);
  TEST_ASSERT_EQUAL_UINT8(SLOT_BT, out.builtin_mode);

  resolve_slot_display(5, SLOT_AUTO_PLUGIN, NULL, 2500, 92, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("BAT", out.label);
  TEST_ASSERT_EQUAL_STRING("92%", out.value);
  TEST_ASSERT_EQUAL_UINT8(SLOT_WATCH_BAT, out.builtin_mode);

  // Page 2 fresh plugin data overrides fallback
  resolve_slot_display(3, SLOT_AUTO_PLUGIN, &wx, 1500, 92, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("WX", out.label);
  TEST_ASSERT_EQUAL_STRING("Partly cloudy", out.value);
  TEST_ASSERT_EQUAL_UINT8(1, out.is_image);
  TEST_ASSERT_EQUAL_UINT8(0, out.builtin_mode);

  // Explicit built-in modes ignore plugin payload
  resolve_slot_display(0, SLOT_HR, &plugin, 1500, 92, 6800, 68, 52, true, &out);
  TEST_ASSERT_EQUAL_STRING("BPM", out.label);
  TEST_ASSERT_EQUAL_STRING("68", out.value);
  TEST_ASSERT_EQUAL_UINT8(SLOT_HR, out.builtin_mode);

  resolve_slot_display(0, SLOT_BT, &plugin, 1500, 92, 6800, 68, 52, false, &out);
  TEST_ASSERT_EQUAL_STRING("BT", out.label);
  TEST_ASSERT_EQUAL_STRING("OFF", out.value);
  TEST_ASSERT_EQUAL_INT(0, out.pct);
  TEST_ASSERT_EQUAL_UINT8(SLOT_BT, out.builtin_mode);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_clamp_enum);
  RUN_TEST(test_compute_face_geometry_emery_and_round);
  RUN_TEST(test_fmt_date_and_steps);
  RUN_TEST(test_resolve_slot_display_plugin_and_fallback);
  return UNITY_END();
}
