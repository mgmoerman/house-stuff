#include "Ui.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <initializer_list>
#include <time.h>

#include <lvgl.h>

#include "Connectivity.h"
#include "Display.h"
#include "GeneralMockupAsset.h"
#include "Sensors.h"
#include "SecondaryMockupAssets.h"
#include "Settings.h"
#include "WeatherAssets.h"
#ifdef PANEL_MATTER_LIGHTING
#include "Lighting.h"
#endif

extern "C" {
LV_FONT_DECLARE(panel_glyphs_14)
LV_FONT_DECLARE(panel_glyphs_18)
}

namespace {

const lv_font_t *panelFont(const lv_font_t *font) {
  static const lv_font_t small = [] {
    lv_font_t result = lv_font_montserrat_14;
    result.fallback = &panel_glyphs_14;
    return result;
  }();
  static const lv_font_t medium = [] {
    lv_font_t result = lv_font_montserrat_18;
    result.fallback = &panel_glyphs_18;
    return result;
  }();
  if (font == &lv_font_montserrat_14) return &small;
  if (font == &lv_font_montserrat_18) return &medium;
  return font;
}
constexpr lv_color_t ESPRESSO = LV_COLOR_MAKE(0x2B, 0x13, 0x0C);
constexpr lv_color_t BROWN = LV_COLOR_MAKE(0x3D, 0x23, 0x19);
constexpr lv_color_t CREAM = LV_COLOR_MAKE(0xF5, 0xDF, 0xBF);
constexpr lv_color_t TERRACOTTA = LV_COLOR_MAKE(0x9E, 0x48, 0x2B);
constexpr lv_color_t OLIVE = LV_COLOR_MAKE(0x4C, 0x50, 0x2D);
constexpr lv_color_t SAND = LV_COLOR_MAKE(0xC9, 0xA6, 0x78);
constexpr lv_color_t AMBER = LV_COLOR_MAKE(0xF2, 0xA4, 0x35);
constexpr lv_color_t GREEN = LV_COLOR_MAKE(0xA8, 0xBE, 0x5D);
constexpr lv_color_t DARK_TEXT = LV_COLOR_MAKE(0x38, 0x1A, 0x0C);

enum Page : uint8_t { GENERAL, LIGHTING, HEAT_PUMPS, WEATHER, SETTINGS, PAGE_COUNT };
constexpr int HEAT_HISTORY_CLOCK = PAGE_COUNT;
lv_obj_t *screens[PAGE_COUNT]{};
lv_obj_t *historyScreen = nullptr;
lv_obj_t *temperatureHistoryScreen = nullptr;
lv_obj_t *energyHistoryScreen = nullptr;
lv_obj_t *settingsScreen = nullptr;
lv_obj_t *generalSettingsScreen = nullptr;
lv_obj_t *sourcesSettingsScreen = nullptr;
lv_obj_t *externalSettingsScreen = nullptr;
lv_obj_t *displaySettingsScreen = nullptr;
lv_obj_t *diagnosticsScreen = nullptr;
lv_obj_t *activeSettingsDetail = nullptr;
lv_obj_t *diagnosticsLabel = nullptr;
#ifdef PANEL_MATTER_LIGHTING
lv_obj_t *bridgeCodeInput = nullptr;
lv_obj_t *matterCodeInput = nullptr;
#endif
lv_obj_t *clockLabels[PAGE_COUNT + 1]{};
lv_obj_t *dateLabel = nullptr;
lv_obj_t *wifiLabels[PAGE_COUNT]{};
lv_obj_t *insideTempLabel = nullptr;
lv_obj_t *outsideTempLabel = nullptr;
lv_obj_t *forecastLabel = nullptr;
lv_obj_t *forecastRangeLabel = nullptr;
lv_obj_t *usageValueLabel = nullptr;
lv_obj_t *usageSourceLabel = nullptr;
lv_obj_t *heatPumpValueLabel = nullptr;
lv_obj_t *pumpStatus[HEAT_PUMP_COUNT]{};
lv_obj_t *pumpValues[HEAT_PUMP_COUNT][4]{};
lv_obj_t *weatherIconImage = nullptr;
#ifdef PANEL_MATTER_LIGHTING
struct RoomButton {
  lv_obj_t *button;
  lv_obj_t *state;
  LightRoom room;
  RoomPower power;
};
RoomButton roomButtons[2]{};
#endif
lv_obj_t *temperaturePeriodCharts[TEMPERATURE_PERIOD_COUNT] = {};
lv_chart_series_t *temperatureInsideSeries[TEMPERATURE_PERIOD_COUNT] = {};
lv_chart_series_t *temperatureOutsideSeries[TEMPERATURE_PERIOD_COUNT] = {};
lv_obj_t *temperatureValueLabels[TEMPERATURE_PERIOD_COUNT] = {};
lv_obj_t *energyPeriodCharts[TEMPERATURE_PERIOD_COUNT] = {};
lv_chart_series_t *energySeries[TEMPERATURE_PERIOD_COUNT] = {};
lv_obj_t *energyValueLabels[TEMPERATURE_PERIOD_COUNT] = {};
lv_obj_t *energyScaleLabels[TEMPERATURE_PERIOD_COUNT] = {};
DashboardSnapshot lastDashboardSnapshot;
bool haveDashboardSnapshot = false;
float latestTemperature = 21.2F;
bool sensorValid = false;
bool wifiConnected = false;
uint32_t lastUiUpdate = 0;
uint32_t brightnessPreviewUntil = 0;
uint32_t visualTestUntil = 0;
int currentPage = 0;

lv_obj_t *settingsKeyboard = nullptr;
lv_obj_t *gpioDropdown = nullptr;
lv_obj_t *chartDropdown = nullptr;
lv_obj_t *influxUrlInput = nullptr;
lv_obj_t *influxOrgInput = nullptr;
lv_obj_t *influxBucketInput = nullptr;
lv_obj_t *influxTokenInput = nullptr;
lv_obj_t *remotePasswordInput = nullptr;
lv_obj_t *wifiSsidInput = nullptr;
lv_obj_t *wifiPasswordInput = nullptr;
lv_obj_t *wifiNetworkDropdown = nullptr;
lv_obj_t *wifiScanButton = nullptr;
lv_obj_t *wifiSettingsStatus = nullptr;
lv_obj_t *wifiIpLabel = nullptr;
lv_obj_t *settingsForm = nullptr;
lv_obj_t *dayBrightnessSlider = nullptr;
lv_obj_t *nightBrightnessSlider = nullptr;
lv_obj_t *dayBrightnessValue = nullptr;
lv_obj_t *nightBrightnessValue = nullptr;
lv_obj_t *automaticDayNightSwitch = nullptr;
lv_obj_t *manualNightModeSwitch = nullptr;
int lastWifiScanState = 0;
lv_obj_t *measurementInput = nullptr;
lv_obj_t *bucketInput = nullptr;
lv_obj_t *fieldInput = nullptr;
lv_obj_t *locationInput = nullptr;
int selectedChart = 0;

void loadPage(int index);
void pageEvent(lv_event_t *event);
lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                lv_color_t color);
lv_obj_t *buildGeneralSettings();
lv_obj_t *buildSourceSettings();
lv_obj_t *buildExternalSettings();
lv_obj_t *buildDisplaySettings();
lv_obj_t *buildDiagnostics();

float cpuUsagePercent() {
  static uint32_t previousTotal = 0;
  static uint32_t previousIdle = 0;
  TaskStatus_t tasks[24];
  uint32_t total = 0;
  const UBaseType_t count = uxTaskGetSystemState(tasks, 24, &total);
  uint32_t idle = 0;
  for (UBaseType_t i = 0; i < count; ++i) {
    if (strncmp(tasks[i].pcTaskName, "IDLE", 4) == 0)
      idle += tasks[i].ulRunTimeCounter;
  }
  float usage = NAN;
  if (previousTotal && total > previousTotal && idle >= previousIdle) {
    const uint32_t totalDelta = total - previousTotal;
    const uint32_t idleDelta = idle - previousIdle;
    usage = 100.0F * (1.0F - static_cast<float>(idleDelta) /
                                static_cast<float>(totalDelta));
    usage = constrain(usage, 0.0F, 100.0F);
  }
  previousTotal = total;
  previousIdle = idle;
  return usage;
}

const char *signalQuality(int rssi) {
  if (rssi >= -60) return "Uitstekend";
  if (rssi >= -67) return "Goed";
  if (rssi >= -75) return "Redelijk";
  if (rssi >= -85) return "Zwak";
  return "Zeer zwak";
}

void hideKeyboard(lv_event_t *) {
  if (settingsKeyboard) lv_obj_add_flag(settingsKeyboard, LV_OBJ_FLAG_HIDDEN);
  if (settingsForm) lv_obj_set_y(settingsForm, 57);
#ifdef PANEL_MATTER_LIGHTING
  if (settingsForm && lv_scr_act() == externalSettingsScreen)
    lv_obj_set_height(settingsForm, 320);
#endif
}

void editText(lv_event_t *event) {
  if (!settingsKeyboard) return;
  if (lv_obj_get_parent(settingsKeyboard) != lv_scr_act()) {
    lv_obj_set_parent(settingsKeyboard, lv_scr_act());
  }
  lv_keyboard_set_textarea(settingsKeyboard, lv_event_get_target(event));
  lv_obj_clear_flag(settingsKeyboard, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(settingsKeyboard);
#ifdef PANEL_MATTER_LIGHTING
  auto *input = lv_event_get_target(event);
  const bool pairingCode = input == bridgeCodeInput || input == matterCodeInput;
  lv_keyboard_set_mode(settingsKeyboard, pairingCode ? LV_KEYBOARD_MODE_NUMBER :
                                                       LV_KEYBOARD_MODE_TEXT_LOWER);
  if (pairingCode && settingsForm) {
    lv_obj_set_height(settingsForm, 220);
    lv_obj_scroll_to_view(input, LV_ANIM_OFF);
  }
#endif
  // LVGL only considers the form's viewport and does not know that the
  // on-screen keyboard covers its lower half. Move low inputs above it.
  if (settingsForm && lv_event_get_target(event) == remotePasswordInput) {
    lv_obj_set_y(settingsForm, -55);
  }
}

lv_obj_t *formInput(lv_obj_t *parent, const char *caption, int y,
                    const String &value, bool password = false) {
  lv_obj_t *captionLabel = label(parent, caption, &lv_font_montserrat_14, CREAM);
  lv_obj_set_pos(captionLabel, 8, y);
  lv_obj_t *input = lv_textarea_create(parent);
  lv_obj_set_pos(input, 8, y + 20);
  lv_obj_set_size(input, 268, 38);
  lv_textarea_set_one_line(input, true);
  lv_textarea_set_text(input, value.c_str());
  lv_textarea_set_password_mode(input, password);
  lv_obj_set_style_bg_color(input, SAND, 0);
  lv_obj_set_style_text_color(input, DARK_TEXT, 0);
  lv_obj_set_style_border_width(input, 0, 0);
  lv_obj_set_style_radius(input, 8, 0);
  lv_obj_add_event_cb(input, editText, LV_EVENT_FOCUSED, nullptr);
  return input;
}

lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                lv_color_t color) {
  lv_obj_t *obj = lv_label_create(parent);
  lv_label_set_text(obj, text);
  lv_obj_set_style_text_font(obj, panelFont(font), 0);
  lv_obj_set_style_text_color(obj, color, 0);
  return obj;
}

lv_obj_t *card(lv_obj_t *parent, lv_color_t color, int x, int y, int w, int h) {
  lv_obj_t *obj = lv_obj_create(parent);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, w, h);
  lv_obj_set_style_bg_color(obj, color, 0);
  // Full software gradients are prohibitively slow on the AXS15231B's
  // full-frame PSRAM renderer. A lightly mixed base gives the same warm lift.
  lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_NONE, 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(obj, 0, 0);
  lv_obj_set_style_radius(obj, 16, 0);
  lv_obj_set_style_shadow_width(obj, 8, 0);
  lv_obj_set_style_shadow_spread(obj, 0, 0);
  lv_obj_set_style_shadow_ofs_y(obj, 2, 0);
  lv_obj_set_style_shadow_opa(obj, LV_OPA_20, 0);
  lv_obj_set_style_shadow_color(obj, lv_color_black(), 0);
  // Positions in the mock-up already include the desired inset. LVGL's default
  // container padding otherwise shifts labels twice and clips the bottom row.
  lv_obj_set_style_pad_all(obj, 0, 0);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
  return obj;
}

lv_obj_t *shape(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t color,
                int radius = 0, int border = 0, lv_color_t borderColor = CREAM) {
  lv_obj_t *obj = lv_obj_create(parent);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, w, h);
  lv_obj_set_style_pad_all(obj, 0, 0);
  lv_obj_set_style_radius(obj, radius, 0);
  lv_obj_set_style_bg_color(obj, color, 0);
  lv_obj_set_style_bg_opa(obj, border ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(obj, border, 0);
  lv_obj_set_style_border_color(obj, borderColor, 0);
  lv_obj_set_style_shadow_width(obj, 0, 0);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
  return obj;
}

enum class ArtIcon { Home, Tree, Plug, HeatPump, Weather };

lv_obj_t *canvasIcon(lv_obj_t *parent, int x, int y, int w, int h,
                     lv_color_t background, lv_color_t foreground,
                     ArtIcon icon) {
  lv_obj_t *canvas = lv_canvas_create(parent);
  const size_t bytes = LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h);
  void *buffer = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!buffer) buffer = heap_caps_malloc(bytes, MALLOC_CAP_8BIT);
  if (!buffer) {
    lv_obj_del(canvas);
    return nullptr;
  }
  lv_canvas_set_buffer(canvas, buffer, w, h, LV_IMG_CF_TRUE_COLOR);
  lv_canvas_fill_bg(canvas, background, LV_OPA_COVER);
  lv_obj_set_pos(canvas, x, y);

  lv_draw_line_dsc_t line;
  lv_draw_line_dsc_init(&line);
  line.color = foreground;
  line.width = 3;
  line.round_start = true;
  line.round_end = true;

  lv_draw_arc_dsc_t arc;
  lv_draw_arc_dsc_init(&arc);
  arc.color = foreground;
  arc.width = 3;
  arc.rounded = true;

  lv_draw_rect_dsc_t fill;
  lv_draw_rect_dsc_init(&fill);
  fill.bg_color = foreground;
  fill.bg_opa = LV_OPA_COVER;
  fill.border_opa = LV_OPA_TRANSP;

  auto drawLine = [&](std::initializer_list<lv_point_t> points) {
    lv_canvas_draw_line(canvas, points.begin(), points.size(), &line);
  };

  if (icon == ArtIcon::Home) {
    line.width = 4;
    drawLine({{5, 25}, {24, 8}, {43, 25}, {43, 45}, {5, 45}, {5, 25}});
  } else if (icon == ArtIcon::Tree) {
    line.width = 4;
    const lv_point_t crown[] = {{25, 8}, {18, 9}, {13, 15}, {12, 21},
                                {7, 24}, {5, 31}, {8, 38}, {15, 41},
                                {21, 40}, {27, 43}, {34, 41}, {40, 42},
                                {45, 37}, {46, 31}, {42, 26}, {43, 20},
                                {39, 14}, {33, 12}, {30, 9}, {25, 8}};
    lv_canvas_draw_line(canvas, crown, sizeof(crown) / sizeof(crown[0]), &line);
    drawLine({{26, 24}, {26, 51}});
    drawLine({{26, 38}, {17, 30}});
    drawLine({{26, 38}, {36, 29}});
  } else if (icon == ArtIcon::Plug) {
    fill.radius = 7;
    lv_canvas_draw_rect(canvas, 10, 19, 32, 22, &fill);
    line.width = 7;
    drawLine({{17, 7}, {17, 21}});
    drawLine({{35, 7}, {35, 21}});
    drawLine({{26, 39}, {26, 52}, {20, 59}, {14, 59}});
  } else if (icon == ArtIcon::HeatPump) {
    fill.bg_opa = LV_OPA_TRANSP;
    fill.border_opa = LV_OPA_COVER;
    fill.border_color = foreground;
    fill.border_width = 3;
    fill.radius = 6;
    lv_canvas_draw_rect(canvas, 3, 7, 49, 40, &fill);
    lv_canvas_draw_arc(canvas, 20, 27, 11, 0, 360, &arc);
    fill.bg_opa = LV_OPA_COVER;
    fill.border_opa = LV_OPA_TRANSP;
    fill.radius = LV_RADIUS_CIRCLE;
    lv_canvas_draw_rect(canvas, 17, 24, 7, 7, &fill);
    line.width = 4;
    drawLine({{20, 24}, {17, 17}});
    drawLine({{23, 26}, {29, 21}});
    drawLine({{23, 29}, {28, 35}});
    drawLine({{19, 30}, {14, 36}});
    drawLine({{17, 26}, {10, 23}});
    line.width = 3;
    drawLine({{36, 19}, {46, 19}});
    drawLine({{36, 27}, {46, 27}});
    drawLine({{36, 35}, {44, 35}});
    drawLine({{11, 48}, {11, 51}});
    drawLine({{44, 48}, {44, 51}});
  } else {
    const int sunX = 37;
    const int sunY = 25;
    arc.color = AMBER;
    arc.width = 4;
    fill.bg_color = AMBER;
    fill.bg_opa = LV_OPA_COVER;
    fill.border_opa = LV_OPA_TRANSP;
    fill.radius = LV_RADIUS_CIRCLE;
    lv_canvas_draw_rect(canvas, sunX - 13, sunY - 13, 27, 27, &fill);
    line.color = AMBER;
    line.width = 4;
    for (int i = 0; i < 8; ++i) {
      const float angle = i * 0.785398F;
      const int x1 = sunX + lroundf(cosf(angle) * 20.0F);
      const int y1 = sunY + lroundf(sinf(angle) * 20.0F);
      const int x2 = sunX + lroundf(cosf(angle) * 26.0F);
      const int y2 = sunY + lroundf(sinf(angle) * 26.0F);
      drawLine({{static_cast<lv_coord_t>(x1), static_cast<lv_coord_t>(y1)},
                {static_cast<lv_coord_t>(x2), static_cast<lv_coord_t>(y2)}});
    }
    fill.bg_color = CREAM;
    fill.radius = LV_RADIUS_CIRCLE;
    lv_canvas_draw_rect(canvas, 13, 39, 29, 24, &fill);
    lv_canvas_draw_rect(canvas, 29, 33, 31, 30, &fill);
    lv_canvas_draw_rect(canvas, 51, 41, 28, 22, &fill);
    fill.radius = 10;
    lv_canvas_draw_rect(canvas, 13, 49, 66, 15, &fill);
  }
  return canvas;
}

lv_obj_t *temperatureCard(lv_obj_t *screen, int x, lv_color_t color,
                          lv_color_t textColor, bool inside) {
  lv_obj_t *obj = card(screen, color, x, 68, 145, 66);
  canvasIcon(obj, 7, 6, 47, 54, color, textColor,
             inside ? ArtIcon::Home : ArtIcon::Tree);
  shape(obj, 54, 9, 2, 48, textColor, 1);
  lv_obj_t *name = label(obj, inside ? "Binnen" : "Buiten",
                         &lv_font_montserrat_18, textColor);
  lv_obj_set_pos(name, 66, 8);
  lv_obj_t *value = label(obj, "--,- C", &lv_font_montserrat_24, textColor);
  lv_obj_set_pos(value, 65, 33);
  return obj;
}

void screenBase(lv_obj_t *screen) {
  lv_obj_set_style_bg_color(screen, ESPRESSO, 0);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
  lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
}

void addHeader(lv_obj_t *screen, const char *title, bool back, int clockIndex) {
  if (back) {
    lv_obj_t *button = lv_btn_create(screen);
    lv_obj_set_pos(button, 10, 10);
    lv_obj_set_size(button, 42, 42);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_t *arrow = label(button, "<", &lv_font_montserrat_32, CREAM);
    lv_obj_center(arrow);
  }
  lv_obj_t *titleLabel = label(screen, title, &lv_font_montserrat_24, CREAM);
  lv_obj_set_pos(titleLabel, back ? 58 : 16, 17);
  clockLabels[clockIndex] = label(screen, "14:32", &lv_font_montserrat_18, CREAM);
  lv_obj_align(clockLabels[clockIndex], LV_ALIGN_TOP_RIGHT, -42, 20);
  if (clockIndex < PAGE_COUNT) {
    wifiLabels[clockIndex] = label(screen, LV_SYMBOL_WIFI, &lv_font_montserrat_18, CREAM);
    lv_obj_align(wifiLabels[clockIndex], LV_ALIGN_TOP_RIGHT, -10, 20);
  }
}

void addDots(lv_obj_t *screen, int selected) {
  for (int i = 0; i < PAGE_COUNT; ++i) {
    lv_obj_t *dot = lv_obj_create(screen);
    lv_obj_set_size(dot, 8, 8);
    lv_obj_set_pos(dot, (320 - ((PAGE_COUNT - 1) * 18 + 8)) / 2 + i * 18, 459);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(dot, 0, 0);
    lv_obj_set_style_bg_color(dot, i == selected ? CREAM : SAND, 0);
    lv_obj_set_style_bg_opa(dot, i == selected ? LV_OPA_COVER : LV_OPA_50, 0);
    lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLLABLE);
    // Indicators are deliberately not clickable.  A swipe ending over a dot
    // must never be interpreted as a second navigation action.
    lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE);
  }
}

void addScreenSleepButton(lv_obj_t *screen, int x) {
  auto *button = lv_btn_create(screen);
  lv_obj_set_pos(button, x, 12);
  lv_obj_set_size(button, 31, 35);
  lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
  lv_obj_set_style_bg_color(button, BROWN, LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_STATE_PRESSED);
  lv_obj_set_style_shadow_width(button, 0, 0);
  auto *icon = label(button, LV_SYMBOL_POWER, &lv_font_montserrat_18, SAND);
  lv_obj_center(icon);
  lv_obj_add_event_cb(button, [](lv_event_t *) { displaySleep(); }, LV_EVENT_CLICKED, nullptr);
}

void addTopLevelHeader(lv_obj_t *screen, int page, const char *title) {
  lv_obj_t *titleLabel = label(screen, title, &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(titleLabel, 16, 17);
  clockLabels[page] = label(screen, "14:32", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(clockLabels[page], 201, 19);
  addScreenSleepButton(screen, 253);
  wifiLabels[page] = label(screen, LV_SYMBOL_WIFI, &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(wifiLabels[page], 287, 18);
}

void pageEvent(lv_event_t *event) {
  const int index = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(event)));
  loadPage(index);
}

void makePageHotspot(lv_obj_t *parent, int page) {
  lv_obj_add_flag(parent, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(parent, pageEvent, LV_EVENT_CLICKED,
                      reinterpret_cast<void *>(static_cast<intptr_t>(page)));
}

WeatherIconId weatherIconFor(const char *description) {
  String text(description ? description : "");
  text.toLowerCase();
  if (text.indexOf("onweer") >= 0) return WEATHER_THUNDERSTORM;
  if (text.indexOf("sneeuw") >= 0) return WEATHER_SNOW;
  if (text.indexOf("mist") >= 0 || text.indexOf("nevel") >= 0) return WEATHER_FOG;
  if (text.indexOf("zware regen") >= 0 || text.indexOf("stort") >= 0)
    return WEATHER_HEAVY_RAIN;
  if (text.indexOf("regen") >= 0 || text.indexOf("bui") >= 0) return WEATHER_RAIN;
  if (text.indexOf("zonnig") >= 0 || text.indexOf("helder") >= 0) return WEATHER_SUNNY;
  if (text.indexOf("licht bewolkt") >= 0 || text.indexOf("halfbewolkt") >= 0)
    return WEATHER_PARTLY_CLOUDY;
  return WEATHER_OVERCAST;
}

void setWeatherIcon(const char *description) {
  if (!weatherIconImage) return;
  lv_img_set_src(weatherIconImage, weatherIconAssets[weatherIconFor(description)]);
}

void setResponsiveText(lv_obj_t *object, const char *text, int maxWidth,
                       const lv_font_t *normalFont, const lv_font_t *compactFont,
                       size_t compactAt) {
  if (!object) return;
  lv_obj_set_width(object, maxWidth);
  lv_label_set_long_mode(object, LV_LABEL_LONG_CLIP);
  lv_obj_set_style_text_font(object,
      panelFont(strlen(text) >= compactAt ? compactFont : normalFont), 0);
  lv_label_set_text(object, text);
}

lv_obj_t *metricCard(lv_obj_t *screen, int x, int y, int w, int h,
                     lv_color_t color, const char *name, const char *value,
                     lv_color_t textColor = CREAM) {
  lv_obj_t *obj = card(screen, color, x, y, w, h);
  lv_obj_t *nameLabel = label(obj, name, &lv_font_montserrat_14, textColor);
  lv_obj_set_pos(nameLabel, 12, 12);
  lv_obj_t *valueLabel = label(obj, value, &lv_font_montserrat_24, textColor);
  lv_obj_set_pos(valueLabel, 12, 35);
  return obj;
}

lv_obj_t *makeChart(lv_obj_t *parent, int x, int y, int w, int h,
                    int minValue, int maxValue) {
  lv_obj_t *chart = lv_chart_create(parent);
  lv_obj_set_pos(chart, x, y);
  lv_obj_set_size(chart, w, h);
  lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(chart, 12);
  lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, minValue, maxValue);
  lv_obj_set_style_bg_opa(chart, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(chart, 0, 0);
  lv_obj_set_style_line_color(chart, SAND, LV_PART_MAIN);
  lv_obj_set_style_line_opa(chart, LV_OPA_30, LV_PART_MAIN);
  lv_obj_set_style_size(chart, 0, LV_PART_INDICATOR);
  return chart;
}

void fillTemperatureChart(lv_obj_t *chart, lv_chart_series_t *inside,
                          lv_chart_series_t *outside,
                          const DashboardSnapshot &snapshot, int period) {
  if (!chart || !inside || !outside || period < 0 ||
      period >= TEMPERATURE_PERIOD_COUNT) return;
  for (int i = 0; i < TEMPERATURE_POINTS; ++i) {
    const lv_coord_t insideValue = snapshot.periodValid[period] &&
        !isnan(snapshot.insideHistory[period][i])
        ? lroundf(snapshot.insideHistory[period][i]) : LV_CHART_POINT_NONE;
    const lv_coord_t outsideValue = snapshot.periodValid[period] &&
        !isnan(snapshot.outsideHistory[period][i])
        ? lroundf(snapshot.outsideHistory[period][i]) : LV_CHART_POINT_NONE;
    lv_chart_set_value_by_id(chart, inside, i, insideValue);
    lv_chart_set_value_by_id(chart, outside, i, outsideValue);
  }
  lv_chart_refresh(chart);
  if (temperatureValueLabels[period]) {
    float latestInside = NAN;
    float latestOutside = NAN;
    for (int i = 0; i < TEMPERATURE_POINTS; ++i) {
      if (!isnan(snapshot.insideHistory[period][i]))
        latestInside = snapshot.insideHistory[period][i];
      if (!isnan(snapshot.outsideHistory[period][i]))
        latestOutside = snapshot.outsideHistory[period][i];
    }
    char values[48];
    if (!isnan(latestInside) && !isnan(latestOutside))
      snprintf(values, sizeof(values), "B %.1f C   Bu %.1f C", latestInside, latestOutside);
    else
      snprintf(values, sizeof(values), "B -- C   Bu -- C");
    lv_label_set_text(temperatureValueLabels[period], values);
  }
}

void closeTemperatureHistory(lv_event_t *) {
  lv_obj_t *old = temperatureHistoryScreen;
  temperatureHistoryScreen = nullptr;
  for (int i = 0; i < TEMPERATURE_PERIOD_COUNT; ++i) {
    temperaturePeriodCharts[i] = nullptr;
    temperatureInsideSeries[i] = nullptr;
    temperatureOutsideSeries[i] = nullptr;
    temperatureValueLabels[i] = nullptr;
  }
  loadPage(GENERAL);
  if (old) lv_obj_del_async(old);
}

lv_obj_t *buildTemperatureHistory() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);
  lv_obj_t *back = lv_btn_create(screen);
  lv_obj_set_pos(back, 8, 8);
  lv_obj_set_size(back, 42, 42);
  lv_obj_set_style_bg_opa(back, LV_OPA_TRANSP, 0);
  lv_obj_set_style_shadow_width(back, 0, 0);
  lv_obj_t *arrow = label(back, "<", &lv_font_montserrat_32, CREAM);
  lv_obj_center(arrow);
  lv_obj_add_event_cb(back, closeTemperatureHistory, LV_EVENT_CLICKED, nullptr);
  lv_obj_t *title = label(screen, "Temperaturen", &lv_font_montserrat_24, CREAM);
  lv_obj_set_pos(title, 56, 14);

  lv_obj_t *body = lv_obj_create(screen);
  lv_obj_set_pos(body, 0, 57);
  lv_obj_set_size(body, 320, 423);
  lv_obj_set_style_bg_opa(body, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(body, 0, 0);
  lv_obj_set_style_pad_all(body, 0, 0);
  lv_obj_set_scroll_dir(body, LV_DIR_VER);
  lv_obj_add_flag(body, LV_OBJ_FLAG_SCROLLABLE);

  const char *titles[TEMPERATURE_PERIOD_COUNT] = {
      "8 uur", "24 uur", "7 dagen", "1 maand", "1 jaar"};
  for (int period = 0; period < TEMPERATURE_PERIOD_COUNT; ++period) {
    lv_obj_t *chartCard = card(body, BROWN, 10, 5 + period * 123, 300, 115);
    lv_obj_t *heading = label(chartCard, titles[period], &lv_font_montserrat_18, CREAM);
    lv_obj_set_pos(heading, 12, 7);
    temperatureValueLabels[period] = label(chartCard, "B -- C   Bu -- C",
                                           &lv_font_montserrat_14, SAND);
    lv_obj_align(temperatureValueLabels[period], LV_ALIGN_TOP_RIGHT, -10, 10);
    lv_obj_t *scale = label(chartCard, "30 °C\n20 °C\n10 °C\n0 °C\n-10 °C",
                            &lv_font_montserrat_14, SAND);
    lv_obj_set_style_text_line_space(scale, 0, 0);
    lv_obj_set_pos(scale, 5, 32);
    lv_obj_t *chart = makeChart(chartCard, 36, 34, 252, 70, -10, 30);
    lv_obj_set_style_size(chart, 3, LV_PART_INDICATOR);
    temperaturePeriodCharts[period] = chart;
    temperatureInsideSeries[period] = lv_chart_add_series(chart, AMBER,
                                                           LV_CHART_AXIS_PRIMARY_Y);
    temperatureOutsideSeries[period] = lv_chart_add_series(chart, GREEN,
                                                            LV_CHART_AXIS_PRIMARY_Y);
    for (int i = 0; i < TEMPERATURE_POINTS; ++i) {
      lv_chart_set_next_value(chart, temperatureInsideSeries[period], LV_CHART_POINT_NONE);
      lv_chart_set_next_value(chart, temperatureOutsideSeries[period], LV_CHART_POINT_NONE);
    }
    if (haveDashboardSnapshot) fillTemperatureChart(chart,
        temperatureInsideSeries[period], temperatureOutsideSeries[period],
        lastDashboardSnapshot, period);
  }
  return screen;
}

void openTemperatureHistory(lv_event_t *) {
  if (!temperatureHistoryScreen) temperatureHistoryScreen = buildTemperatureHistory();
  lv_scr_load_anim(temperatureHistoryScreen, LV_SCR_LOAD_ANIM_MOVE_LEFT, 90, 0, false);
}

void fillEnergyChart(int period, const DashboardSnapshot &snapshot) {
  if (period < 0 || period >= TEMPERATURE_PERIOD_COUNT ||
      !energyPeriodCharts[period] || !energySeries[period]) return;
  float maximum = 0.0F;
  float latest = NAN;
  float total = 0.0F;
  for (int i = 0; i < TEMPERATURE_POINTS; ++i) {
    const float value = snapshot.energyHistory[period][i];
    if (snapshot.energyPeriodValid[period] && !isnan(value)) {
      maximum = max(maximum, value);
      latest = value;
      total += value;
    }
  }
  float axisMaximum = period < 2 ? 10.0F : 50.0F;
  if (maximum > 0.0F) {
    const float step = maximum <= 5.0F ? 1.0F : 5.0F;
    axisMaximum = max(step, ceilf(maximum / step) * step);
  }
  lv_chart_set_range(energyPeriodCharts[period], LV_CHART_AXIS_PRIMARY_Y,
                     0, lroundf(axisMaximum * 10.0F));
  for (int i = 0; i < TEMPERATURE_POINTS; ++i) {
    const float value = snapshot.energyHistory[period][i];
    const lv_coord_t point = snapshot.energyPeriodValid[period] && !isnan(value)
                                 ? lroundf(value * 10.0F)
                                 : LV_CHART_POINT_NONE;
    lv_chart_set_value_by_id(energyPeriodCharts[period], energySeries[period], i, point);
  }
  const char *unit = period < 2 ? "kW" : "kWh";
  char scale[48];
  snprintf(scale, sizeof(scale), "%.0f %s\n%.0f %s\n0 %s",
           axisMaximum, unit, axisMaximum / 2.0F, unit, unit);
  if (energyScaleLabels[period]) lv_label_set_text(energyScaleLabels[period], scale);
  char valueText[48];
  if (!snapshot.energyPeriodValid[period] || isnan(latest))
    snprintf(valueText, sizeof(valueText), "Geen data");
  else if (period < 2)
    snprintf(valueText, sizeof(valueText), "%sLaatste %.2f kW",
             snapshot.pumpEnergyHistory[period] ? "WP " : "", latest);
  else
    snprintf(valueText, sizeof(valueText), "%s %.1f kWh",
             snapshot.pumpEnergyHistory[period] ? "WP ca." : "Totaal", total);
  if (energyValueLabels[period]) lv_label_set_text(energyValueLabels[period], valueText);
  lv_chart_refresh(energyPeriodCharts[period]);
}

void closeEnergyHistory(lv_event_t *) {
  lv_obj_t *old = energyHistoryScreen;
  energyHistoryScreen = nullptr;
  for (int i = 0; i < TEMPERATURE_PERIOD_COUNT; ++i) {
    energyPeriodCharts[i] = nullptr;
    energySeries[i] = nullptr;
    energyValueLabels[i] = nullptr;
    energyScaleLabels[i] = nullptr;
  }
  loadPage(GENERAL);
  if (old) lv_obj_del_async(old);
}

lv_obj_t *buildEnergyHistory() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);
  lv_obj_t *back = lv_btn_create(screen);
  lv_obj_set_pos(back, 8, 8);
  lv_obj_set_size(back, 42, 42);
  lv_obj_set_style_bg_opa(back, LV_OPA_TRANSP, 0);
  lv_obj_set_style_shadow_width(back, 0, 0);
  lv_obj_t *arrow = label(back, "<", &lv_font_montserrat_32, CREAM);
  lv_obj_center(arrow);
  lv_obj_add_event_cb(back, closeEnergyHistory, LV_EVENT_CLICKED, nullptr);
  lv_obj_t *title = label(screen, "Verbruik", &lv_font_montserrat_24, CREAM);
  lv_obj_set_pos(title, 56, 14);

  lv_obj_t *body = lv_obj_create(screen);
  lv_obj_set_pos(body, 0, 57);
  lv_obj_set_size(body, 320, 423);
  lv_obj_set_style_bg_opa(body, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(body, 0, 0);
  lv_obj_set_style_pad_all(body, 0, 0);
  lv_obj_set_scroll_dir(body, LV_DIR_VER);
  lv_obj_add_flag(body, LV_OBJ_FLAG_SCROLLABLE);

  const char *titles[TEMPERATURE_PERIOD_COUNT] = {
      "8 uur", "24 uur", "7 dagen", "1 maand", "1 jaar"};
  for (int period = 0; period < TEMPERATURE_PERIOD_COUNT; ++period) {
    lv_obj_t *chartCard = card(body, BROWN, 10, 5 + period * 123, 300, 115);
    lv_obj_t *heading = label(chartCard, titles[period], &lv_font_montserrat_18, CREAM);
    lv_obj_set_pos(heading, 12, 7);
    energyValueLabels[period] = label(chartCard, "Geen data", &lv_font_montserrat_14, SAND);
    lv_obj_align(energyValueLabels[period], LV_ALIGN_TOP_RIGHT, -10, 10);
    energyScaleLabels[period] = label(chartCard,
        period < 2 ? "10 kW\n5 kW\n0 kW" : "50 kWh\n25 kWh\n0 kWh",
        &lv_font_montserrat_14, SAND);
    lv_obj_set_style_text_line_space(energyScaleLabels[period], 8, 0);
    lv_obj_set_pos(energyScaleLabels[period], 5, 35);
    lv_obj_t *chart = makeChart(chartCard, 62, 34, 226, 70, 0,
                                period < 2 ? 100 : 500);
    lv_obj_set_style_size(chart, 3, LV_PART_INDICATOR);
    energyPeriodCharts[period] = chart;
    energySeries[period] = lv_chart_add_series(chart, AMBER, LV_CHART_AXIS_PRIMARY_Y);
    for (int i = 0; i < TEMPERATURE_POINTS; ++i)
      lv_chart_set_next_value(chart, energySeries[period], LV_CHART_POINT_NONE);
    if (haveDashboardSnapshot) fillEnergyChart(period, lastDashboardSnapshot);
  }
  return screen;
}

void openEnergyHistory(lv_event_t *) {
  if (!energyHistoryScreen) energyHistoryScreen = buildEnergyHistory();
  lv_scr_load_anim(energyHistoryScreen, LV_SCR_LOAD_ANIM_MOVE_LEFT, 90, 0, false);
}

#ifdef PANEL_MATTER_LIGHTING
void updateHomeRoomButtons() {
  for (auto &entry : roomButtons) {
    const RoomPower power = lightingRoomPower(entry.room);
    if (power == entry.power) continue;
    entry.power = power;

    const char *state = "Geen lampen";
    lv_color_t color = BROWN;
    if (power == RoomPower::On) {
      state = "Aan";
      color = TERRACOTTA;
    } else if (power == RoomPower::Off) {
      state = "Uit";
      color = OLIVE;
    } else if (power == RoomPower::Mixed) {
      state = "Deels aan";
      color = TERRACOTTA;
    }
    lv_label_set_text(entry.state, state);
    lv_obj_set_style_bg_color(entry.button, color, 0);
    if (power == RoomPower::Empty) lv_obj_clear_flag(entry.button, LV_OBJ_FLAG_CLICKABLE);
    else lv_obj_add_flag(entry.button, LV_OBJ_FLAG_CLICKABLE);
  }
}
#endif

void buildHomeRoomButtons(lv_obj_t *screen) {
  shape(screen, 0, 215, 320, 154, ESPRESSO, 0);
  const char *titles[] = {"Woonkamer", "Kantoor"};
  for (int i = 0; i < 2; ++i) {
    auto *button = card(screen, BROWN, 8, 220 + i * 74, 304, 68);
    auto *icon = label(button, LV_SYMBOL_POWER, &lv_font_montserrat_18, AMBER);
    lv_obj_set_pos(icon, 14, 23);
    lv_obj_set_pos(label(button, titles[i], &lv_font_montserrat_18, CREAM), 44, 22);
    auto *state = label(button, "Geen lampen", &lv_font_montserrat_14, SAND);
    lv_obj_align(state, LV_ALIGN_RIGHT_MID, -16, 0);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_CLICKABLE);
#ifdef PANEL_MATTER_LIGHTING
    auto &entry = roomButtons[i];
    entry = {button, state, i == 0 ? LightRoom::LivingRoom : LightRoom::Office, RoomPower::Empty};
    lv_obj_add_event_cb(button, [](lv_event_t *event) {
      const auto *selected = static_cast<RoomButton *>(lv_event_get_user_data(event));
      lightingToggleRoom(selected->room);
    }, LV_EVENT_CLICKED, &entry);
#endif
  }
}

lv_obj_t *buildGeneral() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);

  // The approved mock-up is the literal visual layer. Only live content is
  // rendered above it, avoiding subtle font, spacing and icon differences.
  lv_obj_t *background = lv_img_create(screen);
  lv_img_set_src(background, &generalMockupAsset);
  lv_obj_set_pos(background, 0, 0);

  clockLabels[GENERAL] = label(screen, "14:32", &lv_font_montserrat_40, CREAM);
  lv_obj_set_pos(clockLabels[GENERAL], 16, 2);
  dateLabel = label(screen, "Datum laden...", &lv_font_montserrat_14, CREAM);
  lv_obj_set_pos(dateLabel, 17, 43);
  wifiLabels[GENERAL] = label(screen, LV_SYMBOL_WIFI, &lv_font_montserrat_24, CREAM);
  lv_obj_align(wifiLabels[GENERAL], LV_ALIGN_TOP_RIGHT, -15, 17);
  addScreenSleepButton(screen, 243);

  insideTempLabel = label(screen, "--,- C", &lv_font_montserrat_24, CREAM);
  lv_obj_set_pos(insideTempLabel, 66, 96);
  lv_obj_set_width(insideTempLabel, 82);
  lv_label_set_long_mode(insideTempLabel, LV_LABEL_LONG_CLIP);
  outsideTempLabel = label(screen, "--,- C", &lv_font_montserrat_24, DARK_TEXT);
  lv_obj_set_pos(outsideTempLabel, 224, 96);
  lv_obj_set_width(outsideTempLabel, 76);
  lv_label_set_long_mode(outsideTempLabel, LV_LABEL_LONG_CLIP);
  for (int i = 0; i < 2; ++i) {
    lv_obj_t *temperatureHotspot = lv_obj_create(screen);
    lv_obj_set_pos(temperatureHotspot, i == 0 ? 7 : 162, 65);
    lv_obj_set_size(temperatureHotspot, 151, 66);
    lv_obj_set_style_bg_opa(temperatureHotspot, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(temperatureHotspot, 0, 0);
    lv_obj_set_style_shadow_width(temperatureHotspot, 0, 0);
    lv_obj_set_style_pad_all(temperatureHotspot, 0, 0);
    if (i == 0) {
      lv_obj_add_flag(temperatureHotspot, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_event_cb(temperatureHotspot, openTemperatureHistory,
                          LV_EVENT_CLICKED, nullptr);
    } else {
      makePageHotspot(temperatureHotspot, WEATHER);
    }
  }

  weatherIconImage = lv_img_create(screen);
  lv_img_set_src(weatherIconImage, weatherIconAssets[WEATHER_PARTLY_CLOUDY]);
  // The source artwork is 120x72. Render it at roughly 90% so the icon has
  // the same visual breathing room as the original mock-up.
  lv_img_set_zoom(weatherIconImage, 230);
  lv_obj_set_pos(weatherIconImage, 18, 141);

  forecastLabel = label(screen, "Weer laden...", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(forecastLabel, 156, 166);
  lv_obj_set_width(forecastLabel, 142);
  lv_label_set_long_mode(forecastLabel, LV_LABEL_LONG_CLIP);
  forecastRangeLabel = label(screen, "", &lv_font_montserrat_14, CREAM);
  lv_obj_set_pos(forecastRangeLabel, 156, 189);

  buildHomeRoomButtons(screen);

  usageSourceLabel = label(screen, "WP", &lv_font_montserrat_14, SAND);
  lv_obj_set_pos(usageSourceLabel, 128, 385);
  lv_obj_add_flag(usageSourceLabel, LV_OBJ_FLAG_HIDDEN);
  usageValueLabel = label(screen, "-- kW", &lv_font_montserrat_24, CREAM);
  lv_obj_set_pos(usageValueLabel, 64, 410);
  lv_obj_set_width(usageValueLabel, 80);
  lv_label_set_long_mode(usageValueLabel, LV_LABEL_LONG_CLIP);
  lv_obj_t *usageHotspot = lv_obj_create(screen);
  lv_obj_set_pos(usageHotspot, 7, 372);
  lv_obj_set_size(usageHotspot, 151, 74);
  lv_obj_set_style_bg_opa(usageHotspot, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(usageHotspot, 0, 0);
  lv_obj_set_style_shadow_width(usageHotspot, 0, 0);
  lv_obj_set_style_pad_all(usageHotspot, 0, 0);
  lv_obj_add_flag(usageHotspot, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(usageHotspot, openEnergyHistory, LV_EVENT_CLICKED, nullptr);
  heatPumpValueLabel = label(screen, "-- actief", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(heatPumpValueLabel, 219, 415);
  lv_obj_set_width(heatPumpValueLabel, 80);
  lv_label_set_long_mode(heatPumpValueLabel, LV_LABEL_LONG_CLIP);

  lv_obj_t *hpHotspot = lv_obj_create(screen);
  lv_obj_set_pos(hpHotspot, 162, 372);
  lv_obj_set_size(hpHotspot, 151, 74);
  lv_obj_set_style_bg_opa(hpHotspot, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(hpHotspot, 0, 0);
  lv_obj_set_style_shadow_width(hpHotspot, 0, 0);
  lv_obj_set_style_pad_all(hpHotspot, 0, 0);
  makePageHotspot(hpHotspot, HEAT_PUMPS);

  addDots(screen, GENERAL);
  return screen;
}

void switchEvent(lv_event_t *event) {
  lv_obj_t *sw = lv_event_get_target(event);
  const bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
  lv_obj_t *value = static_cast<lv_obj_t *>(lv_event_get_user_data(event));
  lv_label_set_text(value, on ? "Aan" : "Uit");
}

void roomControl(lv_obj_t *screen, int x, int y, lv_color_t color,
                 lv_color_t textColor, const char *room, bool on) {
  lv_obj_t *obj = card(screen, color, x, y, 145, 103);
  lv_obj_t *roomLabel = label(obj, room, &lv_font_montserrat_14, textColor);
  lv_obj_set_pos(roomLabel, 10, 9);
  lv_obj_t *state = label(obj, on ? "Aan" : "Uit", &lv_font_montserrat_24, textColor);
  lv_obj_set_pos(state, 10, 34);
  lv_obj_t *sw = lv_switch_create(obj);
  lv_obj_set_size(sw, 62, 30);
  lv_obj_set_pos(sw, 72, 64);
  lv_obj_set_style_bg_color(sw, AMBER, LV_PART_INDICATOR | LV_STATE_CHECKED);
  if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
  lv_obj_add_event_cb(sw, switchEvent, LV_EVENT_VALUE_CHANGED, state);
}

#ifdef PANEL_MATTER_LIGHTING
lv_obj_t *lightList = nullptr;
lv_obj_t *pairStatusLabel = nullptr;
PanelLight *displayedLights = nullptr;
size_t displayedLightCount = 0;
bool eveningLights = false;
lv_obj_t *lightDetailScreen = nullptr;
lv_obj_t *allWarmthSlider = nullptr;
lv_obj_t *eveningButton = nullptr;
PanelLight detailLight{};

lv_obj_t *lightButton(lv_obj_t *parent, int x, int y, int width, int height,
                      const char *caption, lv_color_t color,
                      lv_event_cb_t callback, void *data = nullptr) {
  auto *button = lv_btn_create(parent);
  lv_obj_set_pos(button, x, y);
  lv_obj_set_size(button, width, height);
  lv_obj_set_style_bg_color(button, color, 0);
  lv_obj_set_style_radius(button, 12, 0);
  auto *text = label(button, caption, &lv_font_montserrat_14, CREAM);
  lv_obj_center(text);
  lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, data);
  return button;
}

lv_obj_t *lightSlider(lv_obj_t *parent, int x, int y, int width, int value,
                      lv_event_cb_t callback) {
  auto *slider = lv_slider_create(parent);
  lv_obj_set_pos(slider, x, y);
  lv_obj_set_size(slider, width, 14);
  lv_obj_set_ext_click_area(slider, 10);
  lv_obj_set_style_bg_color(slider, SAND, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(slider, CREAM, LV_PART_KNOB);
  lv_slider_set_range(slider, 0, 100);
  lv_slider_set_value(slider, value, LV_ANIM_OFF);
  lv_obj_add_event_cb(slider, [](lv_event_t *) { displaySuppressSwipe(); },
                      LV_EVENT_PRESSED, nullptr);
  lv_obj_add_event_cb(slider, callback, LV_EVENT_RELEASED, nullptr);
  return slider;
}

void openLightDetail(lv_event_t *event) {
  detailLight = *static_cast<PanelLight *>(lv_event_get_user_data(event));
  lightDetailScreen = lv_obj_create(nullptr);
  screenBase(lightDetailScreen);
  lightButton(lightDetailScreen, 8, 8, 42, 42, "<", BROWN, [](lv_event_t *) {
    auto *old = lightDetailScreen;
    lightDetailScreen = nullptr;
    loadPage(LIGHTING);
    lv_obj_del_async(old);
  });
  auto *heading = label(lightDetailScreen, detailLight.name, &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(heading, 60, 10);
  lv_obj_set_width(heading, 244);
  lv_label_set_long_mode(heading, LV_LABEL_LONG_WRAP);
  auto *controls = card(lightDetailScreen, BROWN, 8, 72, 304, 278);
  auto *brightness = label(controls, "Helderheid", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(brightness, 16, 16);
  if (detailLight.dimmable) {
    lightSlider(controls, 23, 58, 258,
                detailLight.level < 0 ? 50 : (detailLight.level * 100 + 127) / 254,
                [](lv_event_t *ev) {
      lightingBrightness(detailLight, lv_slider_get_value(lv_event_get_target(ev)));
    });
  } else {
    lv_obj_set_pos(label(controls, "Niet beschikbaar", &lv_font_montserrat_14, SAND), 16, 48);
  }
  auto *warmth = label(controls, "Wittemperatuur", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(warmth, 16, 100);
  if (detailLight.tunable) {
    const int value = lightingWhiteWarmth(detailLight);
    lightSlider(controls, 23, 140, 258, max(value, 0), [](lv_event_t *ev) {
      lightingTemperature(detailLight, lv_slider_get_value(lv_event_get_target(ev)));
    });
    lv_obj_set_pos(label(controls, "Wit", &lv_font_montserrat_14, SAND), 16, 164);
    lv_obj_align(label(controls, "Warm", &lv_font_montserrat_14, SAND),
                 LV_ALIGN_TOP_RIGHT, -16, 164);
  }
  auto *roomTitle = label(controls, "Kamer", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(roomTitle, 16, 192);
  auto *roomChoice = lv_dropdown_create(controls);
  lv_obj_set_pos(roomChoice, 16, 220);
  lv_obj_set_size(roomChoice, 272, 42);
  lv_obj_set_style_bg_color(roomChoice, SAND, 0);
  lv_obj_set_style_text_color(roomChoice, DARK_TEXT, 0);
  lv_dropdown_set_options(roomChoice, "Automatisch\nWoonkamer\nKantoor\nGeen kamer");
  lv_dropdown_set_selected(roomChoice, static_cast<uint16_t>(detailLight.room));
  lv_obj_add_event_cb(roomChoice, [](lv_event_t *event) {
    auto *dropdown = lv_event_get_target(event);
    auto *title = static_cast<lv_obj_t *>(lv_event_get_user_data(event));
    const auto selected = static_cast<LightRoom>(lv_dropdown_get_selected(dropdown));
    if (lightingSetRoom(detailLight, selected)) {
      detailLight.room = selected;
      lv_label_set_text(title, "Kamer");
    } else {
      lv_dropdown_set_selected(dropdown, static_cast<uint16_t>(detailLight.room));
      lv_label_set_text(title, "Kamer opslaan mislukt");
    }
  }, LV_EVENT_VALUE_CHANGED, roomTitle);
  lv_scr_load(lightDetailScreen);
}

void lightPowerGesture(lv_event_t *event) {
  constexpr int dragThreshold = 8;
  static lv_coord_t pressX = 0;
  static bool dragged = false;
  const auto code = lv_event_get_code(event);

  if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING) {
    auto *input = lv_indev_get_act();
    if (!input || lv_indev_get_type(input) != LV_INDEV_TYPE_POINTER) return;
    lv_point_t point;
    lv_indev_get_point(input, &point);
    if (code == LV_EVENT_PRESSED) {
      displaySuppressSwipe();
      pressX = point.x;
      dragged = false;
    } else if (abs(point.x - pressX) >= dragThreshold) {
      dragged = true;
    }
  } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
    const auto *light = static_cast<PanelLight *>(lv_event_get_user_data(event));
    auto *slider = lv_event_get_target(event);
    auto *input = lv_indev_get_act();
    const bool cancelled = code == LV_EVENT_PRESS_LOST ||
                           (input && lv_indev_get_scroll_obj(input));
    const bool on = dragged ? lv_slider_get_value(slider) != 0 : !light->on;

    // Show the reported state until Matter confirms the command.
    lv_slider_set_value(slider, light->on ? 1 : 0, LV_ANIM_OFF);
    if (!cancelled && on != light->on) lightingPower(*light, on);
  }
}

void updateGroupWarmth(const PanelLight *lights, size_t count) {
  if (!allWarmthSlider || lv_obj_has_state(allWarmthSlider, LV_STATE_PRESSED)) return;
  unsigned allSum = 0;
  unsigned allCount = 0;
  unsigned onSum = 0;
  unsigned onCount = 0;
  for (size_t i = 0; i < count; ++i) {
    const int warmth = lightingWhiteWarmth(lights[i]);
    if (warmth < 0) continue;
    allSum += warmth;
    ++allCount;
    if (lights[i].on) {
      onSum += warmth;
      ++onCount;
    }
  }
  const unsigned samples = onCount ? onCount : allCount;
  const lv_opa_t opacity = samples ? LV_OPA_COVER : LV_OPA_TRANSP;
  if (lv_obj_get_style_bg_opa(allWarmthSlider, LV_PART_KNOB) != opacity) {
    lv_obj_set_style_bg_opa(allWarmthSlider, opacity, LV_PART_KNOB);
    lv_obj_set_style_bg_opa(allWarmthSlider, opacity, LV_PART_INDICATOR);
  }
  if (samples) {
    const unsigned sum = onCount ? onSum : allSum;
    lv_slider_set_value(allWarmthSlider, (sum + samples / 2) / samples, LV_ANIM_OFF);
  }
}

void updateLightTiles() {
  if (!lightList) return;
  constexpr size_t capacity = 64;
  static auto *snapshot = static_cast<PanelLight *>(
      heap_caps_calloc(capacity, sizeof(PanelLight), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!displayedLights) {
    displayedLights = static_cast<PanelLight *>(
        heap_caps_calloc(capacity, sizeof(PanelLight), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  }
  if (!snapshot || !displayedLights) return;
  const size_t count = lightingSnapshot(snapshot, capacity);
  updateGroupWarmth(snapshot, count);
  bool changed = count != displayedLightCount || lv_obj_get_child_cnt(lightList) == 0;
  for (size_t i = 0; !changed && i < count; ++i) {
    const auto &a = snapshot[i];
    const auto &b = displayedLights[i];
    changed = a.node != b.node || a.endpoint != b.endpoint || a.on != b.on || a.room != b.room ||
              strcmp(a.name, b.name) != 0;
  }
  if (!changed) return;
  const auto scrollY = lv_obj_get_scroll_y(lightList);
  lv_obj_clean(lightList);
  displayedLightCount = count;
  memcpy(displayedLights, snapshot, count * sizeof(PanelLight));
  if (!count) {
    auto *empty = label(lightList, "Geen lampen gevonden", &lv_font_montserrat_18, CREAM);
    lv_obj_align(empty, LV_ALIGN_TOP_MID, 0, 25);
  }
  for (size_t i = 0; i < count; ++i) {
    auto &light = displayedLights[i];
    auto *tile = card(lightList, light.on ? TERRACOTTA : OLIVE,
                      7 + (i % 2) * 157, 5 + (i / 2) * 101, 149, 94);
    auto *name = label(tile, light.name, &lv_font_montserrat_14, CREAM);
    lv_obj_set_pos(name, 10, 10);
    lv_obj_set_width(name, 129);
    lv_label_set_long_mode(name, LV_LABEL_LONG_WRAP);
    auto *state = label(tile, light.on ? "Aan" : "Uit", &lv_font_montserrat_14, CREAM);
    lv_obj_align(state, LV_ALIGN_BOTTOM_LEFT, 10, -12);
    auto *power = lv_slider_create(tile);
    lv_obj_set_size(power, 41, 18);
    lv_obj_align(power, LV_ALIGN_BOTTOM_RIGHT, -19, -9);
    lv_obj_set_ext_click_area(power, 12);
    lv_obj_set_style_bg_color(power, AMBER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(power, CREAM, LV_PART_KNOB);
    lv_slider_set_range(power, 0, 1);
    lv_slider_set_value(power, light.on ? 1 : 0, LV_ANIM_OFF);
    lv_obj_add_flag(power, LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_event_cb(power, lightPowerGesture, LV_EVENT_ALL, &light);
    lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(tile, openLightDetail, LV_EVENT_CLICKED, &light);
  }
  lv_obj_scroll_to_y(lightList, scrollY, LV_ANIM_OFF);
}
#endif

lv_obj_t *buildLighting() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);
#ifdef PANEL_MATTER_LIGHTING
  lightList = lv_obj_create(screen);
  lv_obj_remove_style_all(lightList);
  lv_obj_set_pos(lightList, 0, 48);
  lv_obj_set_size(lightList, 320, 252);
  lv_obj_set_scroll_dir(lightList, LV_DIR_VER);
  lv_obj_set_pos(label(screen, "Wit", &lv_font_montserrat_14, SAND), 12, 322);
  lv_obj_set_pos(label(screen, "Warm", &lv_font_montserrat_14, SAND), 263, 322);
  allWarmthSlider = lightSlider(screen, 55, 324, 196, 0, [](lv_event_t *event) {
    const int warmth = lv_slider_get_value(lv_event_get_target(event));
    lightingTemperatureAll(warmth);
    eveningLights = false;
    lv_label_set_text(lv_obj_get_child(eveningButton, 0),
                      eveningLights ? "Avondmodus: aan" : "Avondmodus: uit");
  });
  updateGroupWarmth(nullptr, 0);
  lv_obj_add_event_cb(allWarmthSlider, [](lv_event_t *event) {
    auto *slider = lv_event_get_target(event);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_INDICATOR);
  }, LV_EVENT_PRESSED, nullptr);
  lightButton(screen, 7, 358, 149, 42, "Alles aan", TERRACOTTA,
              [](lv_event_t *) { lightingAll(true); });
  lightButton(screen, 164, 358, 149, 42, "Alles uit", OLIVE,
              [](lv_event_t *) { lightingAll(false); });
  eveningButton = lightButton(screen, 7, 406, 149, 42, "Avondmodus: uit", BROWN,
              [](lv_event_t *event) {
    eveningLights = !eveningLights;
    lightingWarmth(eveningLights);
    lv_slider_set_value(allWarmthSlider, eveningLights ? 100 : 0, LV_ANIM_OFF);
    lv_label_set_text(lv_obj_get_child(lv_event_get_target(event), 0),
                      eveningLights ? "Avondmodus: aan" : "Avondmodus: uit");
  });
  lightButton(screen, 164, 406, 149, 42, "Opnieuw zoeken", BROWN,
              [](lv_event_t *) { lightingRefresh(); });
#else
  lv_obj_t *background = lv_img_create(screen);
  lv_img_set_src(background, &lightingMockupAsset);
  lv_obj_set_pos(background, 0, 0);
#endif
  addTopLevelHeader(screen, LIGHTING, "Verlichting");
  addDots(screen, LIGHTING);
  return screen;
}

int historyPump = 0;
int historyPeriod = 1;
void updatePumpHistory();

void historyEvent(lv_event_t *event) {
  historyPump = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
  updatePumpHistory();
  lv_scr_load_anim(historyScreen, LV_SCR_LOAD_ANIM_MOVE_LEFT, 250, 0, false);
}

void heatPumpCard(lv_obj_t *screen, int y, lv_color_t background,
                  lv_color_t textColor, const char *title, const char *status,
                  const char *rule, const char *supply, const char *ret,
                  const char *delta, const char *power, bool active) {
  lv_obj_t *obj = card(screen, background, 10, y, 300, 176);
  lv_obj_t *titleLabel = label(obj, title, &lv_font_montserrat_24, textColor);
  lv_obj_set_pos(titleLabel, 12, 10);
  lv_obj_t *statusLabel = label(obj, status, &lv_font_montserrat_14, textColor);
  lv_obj_set_pos(statusLabel, 12, 42);
  lv_obj_t *ruleLabel = label(obj, rule, &lv_font_montserrat_14, textColor);
  lv_obj_set_pos(ruleLabel, 12, 62);
  lv_obj_t *arrow = label(obj, ">", &lv_font_montserrat_32, textColor);
  lv_obj_align(arrow, LV_ALIGN_TOP_RIGHT, -12, 8);

  const char *names[] = {"Aanvoer", "Retour", "dT", "Vermogen"};
  const char *values[] = {supply, ret, delta, power};
  for (int i = 0; i < 4; ++i) {
    const int x = 12 + (i % 2) * 142;
    const int yy = 80 + (i / 2) * 42;
    lv_obj_t *n = label(obj, names[i], &lv_font_montserrat_14, textColor);
    lv_obj_set_pos(n, x, yy);
    lv_obj_t *v = label(obj, values[i], &lv_font_montserrat_18, textColor);
    lv_obj_set_pos(v, x, yy + 18);
  }
  (void)active;
  lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(obj, historyEvent, LV_EVENT_CLICKED, nullptr);
}

struct WeatherRow {
  lv_obj_t *time;
  lv_obj_t *icon;
  lv_obj_t *temperature;
  lv_obj_t *rain;
  lv_obj_t *rainAmount;
  lv_obj_t *condition;
  lv_obj_t *low;
};

WeatherRow hourlyRows[WEATHER_HOUR_COUNT]{};
WeatherRow dailyRows[WEATHER_DAY_COUNT]{};
lv_obj_t *weatherNowIcon = nullptr;
lv_obj_t *weatherNowTemperature = nullptr;
lv_obj_t *weatherNowCondition = nullptr;
lv_obj_t *weatherFeelsLike = nullptr;
lv_obj_t *weatherHumidity = nullptr;
lv_obj_t *weatherWind = nullptr;

lv_obj_t *weatherLabel(lv_obj_t *parent, const char *text, int x, int y, int width,
                        const lv_font_t *font, lv_color_t color,
                        lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
  auto *object = label(parent, text, font, color);
  lv_obj_set_pos(object, x, y);
  lv_obj_set_width(object, width);
  lv_label_set_long_mode(object, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_align(object, align, 0);
  return object;
}

lv_obj_t *forecastIcon(lv_obj_t *parent, int x, int y, uint16_t scale) {
  auto *icon = lv_img_create(parent);
  lv_img_set_src(icon, weatherIconAssets[WEATHER_OVERCAST]);
  lv_img_set_pivot(icon, 0, 0);
  lv_img_set_zoom(icon, scale);
  lv_img_set_size_mode(icon, LV_IMG_SIZE_MODE_REAL);
  lv_obj_set_pos(icon, x, y);
  lv_obj_add_flag(icon, LV_OBJ_FLAG_HIDDEN);
  return icon;
}

void updateForecastIcon(lv_obj_t *icon, int code) {
  if (code < 0) {
    lv_obj_add_flag(icon, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_img_set_src(icon, weatherIconAssets[weatherIconFor(forecastCondition(code))]);
    lv_obj_clear_flag(icon, LV_OBJ_FLAG_HIDDEN);
  }
}

lv_obj_t *buildWeather() {
  auto *screen = lv_obj_create(nullptr);
  screenBase(screen);
  addTopLevelHeader(screen, WEATHER, "Weer in Elburg");
  auto *today = card(screen, BROWN, 8, 49, 304, 178);
  weatherNowIcon = forecastIcon(today, 9, 14, 108);
  weatherNowTemperature = weatherLabel(today, "--", 62, 16, 75, &lv_font_montserrat_32, CREAM);
  weatherNowCondition = weatherLabel(today, "Weer laden...", 137, 13, 156, &lv_font_montserrat_18, CREAM);
  weatherFeelsLike = weatherLabel(today, "", 137, 38, 156, &lv_font_montserrat_14, SAND);
  weatherHumidity = weatherLabel(today, "", 10, 59, 174, &lv_font_montserrat_14, SAND);
  weatherWind = weatherLabel(today, "", 184, 59, 110, &lv_font_montserrat_14, SAND);
  shape(today, 10, 82, 284, 1, SAND, 0);
  for (int i = 0; i < WEATHER_HOUR_COUNT; ++i) {
    const int x = 5 + i * 49;
    auto &row = hourlyRows[i];
    row.time = weatherLabel(today, "--:--", x, 91, 48, &lv_font_montserrat_14, SAND, LV_TEXT_ALIGN_CENTER);
    row.icon = forecastIcon(today, x + 7, 111, 73);
    row.temperature = weatherLabel(today, "--", x, 136, 48, &lv_font_montserrat_18, CREAM, LV_TEXT_ALIGN_CENTER);
    row.rain = weatherLabel(today, "--", x, 156, 48, &lv_font_montserrat_14, AMBER, LV_TEXT_ALIGN_CENTER);
  }

  weatherLabel(screen, "Komende dagen", 16, 234, 286, &lv_font_montserrat_18, CREAM);
  auto *days = card(screen, OLIVE, 8, 260, 304, 187);
  for (int i = 0; i < WEATHER_DAY_COUNT; ++i) {
    const int y = 8 + i * 36;
    auto &row = dailyRows[i];
    row.time = weatherLabel(days, "--", 10, y + 3, 26, &lv_font_montserrat_14, CREAM);
    row.icon = forecastIcon(days, 39, y - 2, 73);
    row.condition = weatherLabel(days, "--", 77, y + 3, 92, &lv_font_montserrat_14, CREAM);
    row.rain = weatherLabel(days, "--", 173, y - 2, 58, &lv_font_montserrat_14, AMBER);
    row.rainAmount = weatherLabel(days, "", 173, y + 14, 62, &lv_font_montserrat_14, SAND);
    row.temperature = weatherLabel(days, "--", 238, y + 3, 29, &lv_font_montserrat_14, CREAM, LV_TEXT_ALIGN_RIGHT);
    row.low = weatherLabel(days, "--", 269, y + 3, 29, &lv_font_montserrat_14, SAND, LV_TEXT_ALIGN_RIGHT);
  }
  addDots(screen, WEATHER);
  return screen;
}

void weatherTemperatureText(lv_obj_t *object, float temperature) {
  char text[14] = "--";
  if (isfinite(temperature)) snprintf(text, sizeof(text), "%.0f°", temperature);
  lv_label_set_text(object, text);
}

void updateWeatherPage(const DashboardSnapshot &snapshot) {
  constexpr const char *days[] = {"Zo", "Ma", "Di", "Wo", "Do", "Vr", "Za"};
  weatherTemperatureText(weatherNowTemperature, snapshot.forecastTemperature);
  updateForecastIcon(weatherNowIcon, snapshot.forecastCode);
  lv_label_set_text(weatherNowCondition,
      snapshot.forecastValid ? snapshot.forecast : "Geen weerdata");
  char detail[40] = "";
  if (isfinite(snapshot.feelsLike)) snprintf(detail, sizeof(detail), "Voelt als %.0f°", snapshot.feelsLike);
  lv_label_set_text(weatherFeelsLike, detail);
  if (snapshot.humidity >= 0) snprintf(detail, sizeof(detail), "Luchtvochtigheid %d%%", snapshot.humidity);
  else snprintf(detail, sizeof(detail), "Luchtvochtigheid --");
  lv_label_set_text(weatherHumidity, detail);
  if (isfinite(snapshot.windSpeed)) snprintf(detail, sizeof(detail), "Wind %.0f km/h", snapshot.windSpeed);
  else snprintf(detail, sizeof(detail), "Wind --");
  lv_label_set_text(weatherWind, detail);

  for (int i = 0; i < WEATHER_HOUR_COUNT; ++i) {
    const auto &hour = snapshot.weatherHours[i];
    const auto &row = hourlyRows[i];
    struct tm timeInfo;
    char timeText[6] = "--:--";
    if (hour.time > 0 && localtime_r(&hour.time, &timeInfo)) {
      strftime(timeText, sizeof(timeText), "%H:%M", &timeInfo);
    }
    lv_label_set_text(row.time, timeText);
    updateForecastIcon(row.icon, hour.code);
    weatherTemperatureText(row.temperature, hour.temperature);
    char rain[8] = "--";
    if (hour.rainChance >= 0) snprintf(rain, sizeof(rain), "%d%%", hour.rainChance);
    lv_label_set_text(row.rain, rain);
  }
  for (int i = 0; i < WEATHER_DAY_COUNT; ++i) {
    const auto &day = snapshot.weatherDays[i];
    const auto &row = dailyRows[i];
    struct tm timeInfo;
    const char *weekday = "--";
    if (day.date > 0 && localtime_r(&day.date, &timeInfo)) weekday = days[timeInfo.tm_wday];
    lv_label_set_text(row.time, weekday);
    updateForecastIcon(row.icon, day.code);
    lv_label_set_text(row.condition, day.code >= 0 ? forecastCondition(day.code) : "--");
    weatherTemperatureText(row.temperature, day.high);
    weatherTemperatureText(row.low, day.low);
    char rain[8] = "--";
    if (day.rainChance >= 0) snprintf(rain, sizeof(rain), "%d%%", day.rainChance);
    lv_label_set_text(row.rain, rain);
    char amount[16] = "";
    if (isfinite(day.rainAmount) && day.rainAmount >= 0.1F) {
      snprintf(amount, sizeof(amount), "%.1f mm", day.rainAmount);
    }
    lv_label_set_text(row.rainAmount, amount);
  }
}

lv_obj_t *buildHeatPumps() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);
  lv_obj_t *background = lv_img_create(screen);
  lv_img_set_src(background, &heatPumpsMockupAsset);
  lv_obj_set_pos(background, 0, 0);
  addTopLevelHeader(screen, HEAT_PUMPS, "Warmtepompen");
  const int ys[] = {76, 276};
  const lv_color_t colors[] = {CREAM, DARK_TEXT};
  for (int i = 0; i < HEAT_PUMP_COUNT; ++i) {
    lv_obj_t *status = label(screen, "Geen data", &lv_font_montserrat_18, colors[i]);
    pumpStatus[i] = status;
    lv_obj_set_pos(status, 111, ys[i]);
    const int valueY = i == 0 ? 130 : 331;
    const int lowerY = i == 0 ? 180 : 382;
    const int xs[] = {33, 180};
    for (int j = 0; j < 2; ++j) {
      lv_obj_t *top = label(screen, "-- °C", &lv_font_montserrat_24, colors[i]);
      pumpValues[i][j] = top;
      lv_obj_set_pos(top, xs[j], valueY);
      lv_obj_t *bottom = label(screen, j == 0 ? "-- °C" : "-- kW",
                               &lv_font_montserrat_24, colors[i]);
      pumpValues[i][j + 2] = bottom;
      lv_obj_set_pos(bottom, xs[j], lowerY);
    }
    lv_obj_t *hotspot = lv_obj_create(screen);
    lv_obj_set_pos(hotspot, 7, i == 0 ? 43 : 242);
    lv_obj_set_size(hotspot, 306, i == 0 ? 193 : 201);
    lv_obj_set_style_bg_opa(hotspot, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(hotspot, 0, 0);
    lv_obj_set_style_shadow_width(hotspot, 0, 0);
    lv_obj_add_flag(hotspot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(hotspot, historyEvent, LV_EVENT_CLICKED,
                        reinterpret_cast<void *>(static_cast<intptr_t>(i)));
  }
  addDots(screen, HEAT_PUMPS);
  return screen;
}

void backFromHistory(lv_event_t *) { loadPage(HEAT_PUMPS); }

constexpr const char *historyRanges[] = {"3u", "24u", "7d", "30d"};
lv_obj_t *pumpHistoryTitle;
lv_obj_t *pumpHistoryChart;
lv_chart_series_t *pumpHistorySeries[2];
lv_obj_t *pumpHistoryButtons[PUMP_HISTORY_PERIODS];
lv_obj_t *pumpHistoryTicks[3];
lv_obj_t *pumpHistoryStart;
lv_obj_t *pumpHistoryEmpty;
lv_obj_t *pumpHistoryStats;

void updatePumpHistory() {
  lv_label_set_text(pumpHistoryTitle, historyPump == 0 ? "Woonkamer" : "Overige ruimtes");
  for (int i = 0; i < PUMP_HISTORY_PERIODS; ++i)
    lv_obj_set_style_bg_color(pumpHistoryButtons[i], i == historyPeriod ? TERRACOTTA : GREEN, 0);

  const auto &history = lastDashboardSnapshot.pumpHistory[historyPump][historyPeriod];
  const float *values[] = {history.supply, history.returnTemperature};
  float low = INFINITY;
  float high = -INFINITY;
  for (int series = 0; series < 2; ++series) {
    for (int i = 0; i < PUMP_HISTORY_POINTS; ++i) {
      const float value = values[series][i];
      const bool valid = haveDashboardSnapshot && isfinite(value);
      if (valid) {
        low = fminf(low, value);
        high = fmaxf(high, value);
      }
      lv_chart_set_value_by_id(pumpHistoryChart, pumpHistorySeries[series], i,
                               valid ? lroundf(value * 10) : LV_CHART_POINT_NONE);
    }
  }

  const bool hasPoints = isfinite(low);
  const int bottom = hasPoints ? 5 * floorf(low / 5) : 0;
  const int step = hasPoints ? fmaxf(5, 5 * ceilf((high - bottom) / 10)) : 5;
  lv_chart_set_range(pumpHistoryChart, LV_CHART_AXIS_PRIMARY_Y, bottom * 10,
                    (bottom + 2 * step) * 10);
  for (int i = 0; i < 3; ++i)
    lv_label_set_text_fmt(pumpHistoryTicks[i], "%d °C", bottom + (2 - i) * step);
  lv_label_set_text_fmt(pumpHistoryStart, "-%s", historyRanges[historyPeriod]);
  if (hasPoints) lv_obj_add_flag(pumpHistoryEmpty, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_clear_flag(pumpHistoryEmpty, LV_OBJ_FLAG_HIDDEN);

  const auto &reading = lastDashboardSnapshot.heatPumps[historyPump];
  char power[24] = "-- kW";
  char delta[24] = "-- °C";
  if (isfinite(reading.watts)) snprintf(power, sizeof(power), "%.2f kW", reading.watts / 1000);
  if (isfinite(reading.delta)) snprintf(delta, sizeof(delta), "%.1f °C", reading.delta);
  const char *status = !isfinite(reading.watts) ? "Geen data" :
                       reading.active() ? "Actief" : "Stand-by";
  lv_label_set_text_fmt(pumpHistoryStats, "%s   ΔT %s   %s", power, delta, status);
}

void pumpHistoryPeriodEvent(lv_event_t *event) {
  historyPeriod = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
  updatePumpHistory();
}

lv_obj_t *buildHistory() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);
  lv_obj_t *back = card(screen, TERRACOTTA, 8, 8, 42, 42);
  lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_center(label(back, LV_SYMBOL_LEFT, &lv_font_montserrat_18, CREAM));
  lv_obj_add_event_cb(back, backFromHistory, LV_EVENT_CLICKED, nullptr);
  pumpHistoryTitle = label(screen, "Woonkamer", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(pumpHistoryTitle, 58, 18);
  clockLabels[HEAT_HISTORY_CLOCK] = label(screen, "--:--", &lv_font_montserrat_24, CREAM);
  lv_obj_set_pos(clockLabels[HEAT_HISTORY_CLOCK], 253, 14);

  for (int i = 0; i < PUMP_HISTORY_PERIODS; ++i) {
    lv_obj_t *button = card(screen, GREEN, 8 + 77 * i, 61, 72, 39);
    pumpHistoryButtons[i] = button;
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_center(label(button, historyRanges[i], &lv_font_montserrat_18, CREAM));
    lv_obj_add_event_cb(button, pumpHistoryPeriodEvent, LV_EVENT_CLICKED,
                        reinterpret_cast<void *>(static_cast<intptr_t>(i)));
  }

  lv_obj_t *graph = card(screen, CREAM, 8, 112, 304, 278);
  lv_obj_set_pos(label(graph, "Aanvoer", &lv_font_montserrat_18, TERRACOTTA), 53, 12);
  lv_obj_set_pos(label(graph, "Retour", &lv_font_montserrat_18, GREEN), 158, 12);
  pumpHistoryChart = makeChart(graph, 53, 48, 239, 191, 0, 100);
  lv_chart_set_div_line_count(pumpHistoryChart, 3, 5);
  lv_chart_set_point_count(pumpHistoryChart, PUMP_HISTORY_POINTS);
  lv_obj_set_style_size(pumpHistoryChart, 3, LV_PART_INDICATOR);
  pumpHistorySeries[0] = lv_chart_add_series(pumpHistoryChart, TERRACOTTA, LV_CHART_AXIS_PRIMARY_Y);
  pumpHistorySeries[1] = lv_chart_add_series(pumpHistoryChart, GREEN, LV_CHART_AXIS_PRIMARY_Y);

  for (int i = 0; i < 3; ++i) {
    pumpHistoryTicks[i] = label(graph, "", &lv_font_montserrat_14, DARK_TEXT);
    lv_obj_set_pos(pumpHistoryTicks[i], 6, 40 + i * 95);
  }
  pumpHistoryStart = label(graph, "", &lv_font_montserrat_14, DARK_TEXT);
  lv_obj_set_pos(pumpHistoryStart, 53, 245);
  lv_obj_set_pos(label(graph, "Nu", &lv_font_montserrat_14, DARK_TEXT), 271, 245);
  pumpHistoryEmpty = label(graph, "Geen historie", &lv_font_montserrat_18, DARK_TEXT);
  lv_obj_center(pumpHistoryEmpty);
  lv_obj_t *stats = card(screen, GREEN, 8, 403, 304, 55);
  pumpHistoryStats = label(stats, "", &lv_font_montserrat_18, CREAM);
  lv_obj_center(pumpHistoryStats);
  return screen;
}

int gpioFromSelection(uint16_t selected) {
  constexpr int pins[] = {-1, 12, 13, 14, 15, 16, 17, 18, 21};
  return selected < (sizeof(pins) / sizeof(pins[0])) ? pins[selected] : -1;
}

uint16_t selectionFromGpio(int gpio) {
  constexpr int pins[] = {-1, 12, 13, 14, 15, 16, 17, 18, 21};
  for (uint16_t i = 0; i < sizeof(pins) / sizeof(pins[0]); ++i) {
    if (pins[i] == gpio) return i;
  }
  return 0;
}

void storeVisibleChartSource() {
  if (!measurementInput || selectedChart < 0 || selectedChart >= CHART_COUNT) return;
  ChartSource &source = settings().charts[selectedChart];
  source.bucket = lv_textarea_get_text(bucketInput);
  source.measurement = lv_textarea_get_text(measurementInput);
  source.field = lv_textarea_get_text(fieldInput);
  source.location = lv_textarea_get_text(locationInput);
}

void loadVisibleChartSource(int chart) {
  selectedChart = constrain(chart, 0, static_cast<int>(CHART_COUNT - 1));
  const ChartSource &source = settings().charts[selectedChart];
  lv_textarea_set_text(bucketInput, source.bucket.c_str());
  lv_textarea_set_text(measurementInput, source.measurement.c_str());
  lv_textarea_set_text(fieldInput, source.field.c_str());
  lv_textarea_set_text(locationInput, source.location.c_str());
}

void chartSelectionChanged(lv_event_t *) {
  storeVisibleChartSource();
  loadVisibleChartSource(lv_dropdown_get_selected(chartDropdown));
}

void wifiNetworkChanged(lv_event_t *) {
  if (!wifiNetworkDropdown || !wifiSsidInput) return;
  char selected[64];
  lv_dropdown_get_selected_str(wifiNetworkDropdown, selected, sizeof(selected));
  char *details = strstr(selected, "  (");
  if (details) *details = '\0';
  if (selected[0] && strcmp(selected, "Geen netwerken") != 0 &&
      strcmp(selected, "Bezig met zoeken...") != 0) {
    lv_textarea_set_text(wifiSsidInput, selected);
  }
}

void wifiScanEvent(lv_event_t *) {
  if (wifiNetworkDropdown) lv_dropdown_set_options(wifiNetworkDropdown, "Bezig met zoeken...");
  if (wifiSettingsStatus) lv_label_set_text(wifiSettingsStatus, "Wifi-netwerken zoeken...");
  networkStartScan();
}

void updateWifiScanResults() {
  const int state = networkScanState();
  if (state == lastWifiScanState) return;
  lastWifiScanState = state;
  if (state == 2 && wifiNetworkDropdown) {
    String options;
    const int count = networkScanCount();
    for (int i = 0; i < count; ++i) {
      const String ssid = networkScanSsid(i);
      if (ssid.isEmpty() || options.indexOf(ssid + "\n") >= 0) continue;
      if (!options.isEmpty()) options += '\n';
      options += ssid;
      options += "  (";
      options += String(networkScanRssi(i));
      options += " dBm)";
    }
    if (options.isEmpty()) options = "Geen netwerken";
    lv_dropdown_set_options(wifiNetworkDropdown, options.c_str());
    if (wifiSettingsStatus) lv_label_set_text(wifiSettingsStatus, "Kies een netwerk uit de lijst");
  } else if (state < 0 && wifiSettingsStatus) {
    lv_label_set_text(wifiSettingsStatus, "Wifi-scan mislukt");
  }
}

void updateDiagnostics() {
  if (!diagnosticsLabel || lv_scr_act() != diagnosticsScreen) return;
  const bool connected = networkConnected();
  const int rssi = networkSignalRssi();
  const uint32_t heapTotal = ESP.getHeapSize();
  const uint32_t heapFree = ESP.getFreeHeap();
  const uint32_t psramTotal = ESP.getPsramSize();
  const uint32_t psramFree = ESP.getFreePsram();
  const float cpu = cpuUsagePercent();
  String text;
  text.reserve(640);
  text += "WIFI\n";
  text += "Status: "; text += connected ? "Verbonden" : "Niet verbonden";
  text += "\nSSID: "; text += connected ? networkSsid() : "--";
  text += "\nSignaal: ";
  if (connected) {
    text += String(rssi); text += " dBm ("; text += signalQuality(rssi); text += ")";
  } else text += "--";
  text += "\nKanaal: "; text += connected ? String(networkChannel()) : "--";
  text += "\nIP: "; text += connected ? networkIpAddress() : "--";
  text += "\nGateway: "; text += connected ? networkGatewayAddress() : "--";
  text += "\nDNS: "; text += connected ? networkDnsAddress() : "--";
  text += "\nMAC: "; text += networkMacAddress();
  text += "\n\nSYSTEEM\n";
  text += "Interne temperatuur: "; text += String(temperatureRead(), 1); text += " C";
  text += "\nCPU: "; text += String(ESP.getCpuFreqMHz()); text += " MHz";
  text += "\nCPU-belasting: ";
  text += isnan(cpu) ? String("meten...") : String(cpu, 1) + "%";
  text += "\nHeap: "; text += String((heapTotal - heapFree) / 1024);
  text += " / "; text += String(heapTotal / 1024); text += " kB gebruikt";
  text += "\nVrije heap: "; text += String(heapFree / 1024); text += " kB";
  text += "\nMinimum vrije heap: "; text += String(ESP.getMinFreeHeap() / 1024); text += " kB";
  text += "\nPSRAM: "; text += String((psramTotal - psramFree) / 1024);
  text += " / "; text += String(psramTotal / 1024); text += " kB gebruikt";
  text += "\nUptime: "; text += String(millis() / 3600000UL); text += "u ";
  text += String((millis() / 60000UL) % 60); text += "m";
  lv_label_set_text(diagnosticsLabel, text.c_str());
}

bool effectiveNightMode() {
  if (!settings().automaticDayNight) return settings().manualNightMode;
  const time_t nowEpoch = time(nullptr);
  if (haveDashboardSnapshot && lastDashboardSnapshot.sunrise > 0 &&
      lastDashboardSnapshot.sunset > lastDashboardSnapshot.sunrise &&
      nowEpoch > 0) {
    return nowEpoch < lastDashboardSnapshot.sunrise ||
           nowEpoch >= lastDashboardSnapshot.sunset;
  }
  struct tm now;
  if (!getLocalTime(&now, 5)) return false;
  return now.tm_hour >= 22 || now.tm_hour < 7;
}

void applyDisplayBrightness() {
  if (static_cast<int32_t>(brightnessPreviewUntil - millis()) > 0) return;
  displaySetBrightness(effectiveNightMode() ? settings().nightBrightness
                                            : settings().dayBrightness);
}

void brightnessChanged(lv_event_t *event) {
  char value[8];
  if (dayBrightnessSlider && dayBrightnessValue) {
    snprintf(value, sizeof(value), "%d%%", static_cast<int>(lv_slider_get_value(dayBrightnessSlider)));
    lv_label_set_text(dayBrightnessValue, value);
  }
  if (nightBrightnessSlider && nightBrightnessValue) {
    snprintf(value, sizeof(value), "%d%%", static_cast<int>(lv_slider_get_value(nightBrightnessSlider)));
    lv_label_set_text(nightBrightnessValue, value);
  }
  if (event) {
    lv_obj_t *slider = lv_event_get_target(event);
    displaySetBrightness(lv_slider_get_value(slider));
    brightnessPreviewUntil = millis() + 5000;
  }
}

void brightnessSliderInteraction(lv_event_t *event) {
  if (!settingsForm) return;
  const lv_event_code_t code = lv_event_get_code(event);
  if (code == LV_EVENT_PRESSED) lv_obj_clear_flag(settingsForm, LV_OBJ_FLAG_SCROLLABLE);
  if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
    lv_obj_add_flag(settingsForm, LV_OBJ_FLAG_SCROLLABLE);
}

void backToSettings(lv_event_t *) {
#ifdef PANEL_MATTER_LIGHTING
  pairStatusLabel = nullptr;
  bridgeCodeInput = nullptr;
  matterCodeInput = nullptr;
#endif
  hideKeyboard(nullptr);
  if (settingsKeyboard && lv_obj_get_parent(settingsKeyboard) != settingsScreen) {
    lv_obj_set_parent(settingsKeyboard, settingsScreen);
  }
  lv_obj_t *oldScreen = activeSettingsDetail;
  activeSettingsDetail = nullptr;
  lv_scr_load_anim(settingsScreen, LV_SCR_LOAD_ANIM_NONE, 0, 0, false);
  if (oldScreen) lv_obj_del_async(oldScreen);

  generalSettingsScreen = nullptr;
  sourcesSettingsScreen = nullptr;
  externalSettingsScreen = nullptr;
  displaySettingsScreen = nullptr;
  diagnosticsScreen = nullptr;
  diagnosticsLabel = nullptr;
  wifiNetworkDropdown = nullptr;
  wifiScanButton = nullptr;
  wifiSettingsStatus = nullptr;
  wifiIpLabel = nullptr;
  wifiSsidInput = nullptr;
  wifiPasswordInput = nullptr;
  remotePasswordInput = nullptr;
  settingsForm = nullptr;
  dayBrightnessSlider = nullptr;
  nightBrightnessSlider = nullptr;
  dayBrightnessValue = nullptr;
  nightBrightnessValue = nullptr;
  automaticDayNightSwitch = nullptr;
  manualNightModeSwitch = nullptr;
  influxUrlInput = nullptr;
  influxOrgInput = nullptr;
  influxBucketInput = nullptr;
  influxTokenInput = nullptr;
  chartDropdown = nullptr;
  bucketInput = nullptr;
  measurementInput = nullptr;
  fieldInput = nullptr;
  locationInput = nullptr;
  gpioDropdown = nullptr;
}

void openSettingsSection(lv_event_t *event) {
  const int section = static_cast<int>(
      reinterpret_cast<intptr_t>(lv_event_get_user_data(event)));
  lv_obj_t *target = nullptr;
  if (section == 0) target = generalSettingsScreen = buildGeneralSettings();
  if (section == 1) target = sourcesSettingsScreen = buildSourceSettings();
  if (section == 2) target = externalSettingsScreen = buildExternalSettings();
  if (section == 3) target = displaySettingsScreen = buildDisplaySettings();
  if (section == 4) target = diagnosticsScreen = buildDiagnostics();
  if (!target) return;
  activeSettingsDetail = target;
  lv_scr_load_anim(target, LV_SCR_LOAD_ANIM_MOVE_LEFT, 90, 0, false);
}

void addSettingsHeader(lv_obj_t *screen, const char *title) {
  lv_obj_t *back = lv_btn_create(screen);
  lv_obj_set_pos(back, 8, 7);
  lv_obj_set_size(back, 42, 42);
  lv_obj_set_style_bg_opa(back, LV_OPA_TRANSP, 0);
  lv_obj_set_style_shadow_width(back, 0, 0);
  lv_obj_t *arrow = label(back, "<", &lv_font_montserrat_32, CREAM);
  lv_obj_center(arrow);
  lv_obj_add_event_cb(back, backToSettings, LV_EVENT_CLICKED, nullptr);
  lv_obj_t *heading = label(screen, title, &lv_font_montserrat_24, CREAM);
  lv_obj_set_pos(heading, 55, 14);
}

void addSettingsActions(lv_obj_t *screen, lv_event_cb_t saveHandler) {
  lv_obj_t *cancel = lv_btn_create(screen);
  lv_obj_set_pos(cancel, 10, 423);
  lv_obj_set_size(cancel, 145, 44);
  lv_obj_set_style_bg_color(cancel, OLIVE, 0);
  lv_obj_t *cancelLabel = label(cancel, "Annuleren", &lv_font_montserrat_14, CREAM);
  lv_obj_center(cancelLabel);
  lv_obj_add_event_cb(cancel, backToSettings, LV_EVENT_CLICKED, nullptr);
  lv_obj_t *save = lv_btn_create(screen);
  lv_obj_set_pos(save, 165, 423);
  lv_obj_set_size(save, 145, 44);
  lv_obj_set_style_bg_color(save, TERRACOTTA, 0);
  lv_obj_t *saveLabel = label(save, "Opslaan", &lv_font_montserrat_14, CREAM);
  lv_obj_center(saveLabel);
  lv_obj_add_event_cb(save, saveHandler, LV_EVENT_CLICKED, nullptr);
}

void saveGeneralSettings(lv_event_t *) {
  const String password = lv_textarea_get_text(wifiPasswordInput);
  if (password.isEmpty()) {
    lv_label_set_text(wifiSettingsStatus, "Wachtwoord ontbreekt - niet opgeslagen");
    lv_obj_set_style_text_color(wifiSettingsStatus, TERRACOTTA, 0);
    return;
  }
  RuntimeSettings &config = settings();
  config.wifiSsid = lv_textarea_get_text(wifiSsidInput);
  config.wifiPassword = password;
  config.remoteAdminPassword = lv_textarea_get_text(remotePasswordInput);
  settingsSave();
  networkReconnect();
  backToSettings(nullptr);
}

void saveDisplaySettings(lv_event_t *) {
  RuntimeSettings &config = settings();
  config.dayBrightness = lv_slider_get_value(dayBrightnessSlider);
  config.nightBrightness = lv_slider_get_value(nightBrightnessSlider);
  config.automaticDayNight = lv_obj_has_state(automaticDayNightSwitch, LV_STATE_CHECKED);
  config.manualNightMode = lv_obj_has_state(manualNightModeSwitch, LV_STATE_CHECKED);
  settingsSave();
  applyDisplayBrightness();
  backToSettings(nullptr);
}

void saveSourceSettings(lv_event_t *) {
  storeVisibleChartSource();
  RuntimeSettings &config = settings();
  config.influxBaseUrl = lv_textarea_get_text(influxUrlInput);
  config.influxOrg = lv_textarea_get_text(influxOrgInput);
  config.influxBucket = lv_textarea_get_text(influxBucketInput);
  config.influxToken = lv_textarea_get_text(influxTokenInput);
  settingsSave();
  backToSettings(nullptr);
}

void saveExternalSettings(lv_event_t *) {
  settings().oneWireGpio = gpioFromSelection(lv_dropdown_get_selected(gpioDropdown));
  settingsSave();
  sensorsReconfigure();
  backToSettings(nullptr);
}

lv_obj_t *settingsSectionButton(lv_obj_t *screen, int y, lv_color_t color,
                                const char *title, const char *subtitle,
                                int section) {
  lv_obj_t *button = card(screen, color, 10, y, 300, 82);
  lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *titleLabel = label(button, title, &lv_font_montserrat_24, CREAM);
  lv_obj_set_pos(titleLabel, 14, 10);
  lv_obj_t *subLabel = label(button, subtitle, &lv_font_montserrat_14, CREAM);
  lv_obj_set_pos(subLabel, 14, 48);
  lv_obj_t *arrow = label(button, ">", &lv_font_montserrat_32, CREAM);
  lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -14, 0);
  lv_obj_add_event_cb(button, openSettingsSection, LV_EVENT_CLICKED,
                      reinterpret_cast<void *>(static_cast<intptr_t>(section)));
  return button;
}

lv_obj_t *buildSettings() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);
  lv_obj_t *background = lv_img_create(screen);
  lv_img_set_src(background, &settingsMockupAsset);
  lv_obj_set_pos(background, 0, 0);
  addTopLevelHeader(screen, SETTINGS, "Instellingen");
  struct SectionHotspot { int x; int y; int w; int h; int section; };
  const SectionHotspot hotspots[] = {
      {7, 61, 150, 129, 0}, {164, 61, 149, 129, 1},
      {7, 197, 150, 129, 2}, {164, 197, 149, 129, 3},
      {7, 333, 306, 112, 4}};
  for (const SectionHotspot &spot : hotspots) {
    lv_obj_t *button = lv_obj_create(screen);
    lv_obj_set_pos(button, spot.x, spot.y);
    lv_obj_set_size(button, spot.w, spot.h);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(button, 0, 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(button, openSettingsSection, LV_EVENT_CLICKED,
                        reinterpret_cast<void *>(static_cast<intptr_t>(spot.section)));
  }
  settingsKeyboard = lv_keyboard_create(screen);
  lv_obj_set_size(settingsKeyboard, 320, 190);
  lv_obj_align(settingsKeyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_add_event_cb(settingsKeyboard, hideKeyboard, LV_EVENT_READY, nullptr);
  lv_obj_add_event_cb(settingsKeyboard, hideKeyboard, LV_EVENT_CANCEL, nullptr);
  lv_obj_add_flag(settingsKeyboard, LV_OBJ_FLAG_HIDDEN);
  addDots(screen, SETTINGS);
  return screen;
}

lv_obj_t *buildGeneralSettings() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);
  addSettingsHeader(screen, "Algemeen");
  settingsForm = card(screen, BROWN, 10, 57, 300, 352);
  lv_obj_set_scroll_dir(settingsForm, LV_DIR_VER);
  lv_obj_add_flag(settingsForm, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *form = settingsForm;
  label(form, "WiFi-netwerk", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(lv_obj_get_child(form, 0), 8, 8);
  wifiNetworkDropdown = lv_dropdown_create(form);
  lv_obj_set_pos(wifiNetworkDropdown, 8, 36);
  lv_obj_set_size(wifiNetworkDropdown, 204, 38);
  lv_dropdown_set_options(wifiNetworkDropdown, "Druk op Scan");
  lv_obj_set_style_bg_color(wifiNetworkDropdown, SAND, 0);
  lv_obj_set_style_text_color(wifiNetworkDropdown, DARK_TEXT, 0);
  lv_obj_add_event_cb(wifiNetworkDropdown, wifiNetworkChanged, LV_EVENT_VALUE_CHANGED, nullptr);
  wifiScanButton = lv_btn_create(form);
  lv_obj_set_pos(wifiScanButton, 218, 36);
  lv_obj_set_size(wifiScanButton, 66, 38);
  lv_obj_set_style_bg_color(wifiScanButton, TERRACOTTA, 0);
  lv_obj_t *scanLabel = label(wifiScanButton, "Scan", &lv_font_montserrat_14, CREAM);
  lv_obj_center(scanLabel);
  lv_obj_add_event_cb(wifiScanButton, wifiScanEvent, LV_EVENT_CLICKED, nullptr);
  wifiSsidInput = formInput(form, "Netwerknaam (SSID)", 82, settings().wifiSsid);
  wifiPasswordInput = formInput(form, "WiFi-wachtwoord", 147,
                                settings().wifiPassword, true);
  wifiSettingsStatus = label(form, "", &lv_font_montserrat_14, SAND);
  lv_obj_set_pos(wifiSettingsStatus, 8, 212);
  remotePasswordInput = formInput(form, "Remote beheerwachtwoord", 239,
                                  settings().remoteAdminPassword, true);
  wifiIpLabel = label(form, "Niet verbonden", &lv_font_montserrat_14, SAND);
  lv_obj_set_pos(wifiIpLabel, 8, 307);

  addSettingsActions(screen, saveGeneralSettings);
  return screen;
}

lv_obj_t *buildDisplaySettings() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);
  addSettingsHeader(screen, "Weergave");
  settingsForm = card(screen, BROWN, 10, 57, 300, 352);
  lv_obj_t *form = settingsForm;
  lv_obj_t *displayTitle = label(form, "Scherm", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(displayTitle, 8, 12);
  lv_obj_t *dayLabel = label(form, "Helderheid overdag", &lv_font_montserrat_14, CREAM);
  lv_obj_set_pos(dayLabel, 8, 48);
  dayBrightnessSlider = lv_slider_create(form);
  lv_obj_set_pos(dayBrightnessSlider, 8, 74);
  lv_obj_set_size(dayBrightnessSlider, 220, 18);
  lv_obj_set_ext_click_area(dayBrightnessSlider, 8);
  lv_slider_set_range(dayBrightnessSlider, 5, 100);
  lv_slider_set_value(dayBrightnessSlider, settings().dayBrightness, LV_ANIM_OFF);
  dayBrightnessValue = label(form, "", &lv_font_montserrat_14, SAND);
  lv_obj_set_pos(dayBrightnessValue, 238, 68);
  lv_obj_add_event_cb(dayBrightnessSlider, brightnessChanged, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_event_cb(dayBrightnessSlider, brightnessSliderInteraction, LV_EVENT_ALL, nullptr);

  lv_obj_t *nightLabel = label(form, "Helderheid 's nachts", &lv_font_montserrat_14, CREAM);
  lv_obj_set_pos(nightLabel, 8, 116);
  nightBrightnessSlider = lv_slider_create(form);
  lv_obj_set_pos(nightBrightnessSlider, 8, 142);
  lv_obj_set_size(nightBrightnessSlider, 220, 18);
  lv_obj_set_ext_click_area(nightBrightnessSlider, 8);
  lv_slider_set_range(nightBrightnessSlider, 1, 100);
  lv_slider_set_value(nightBrightnessSlider, settings().nightBrightness, LV_ANIM_OFF);
  nightBrightnessValue = label(form, "", &lv_font_montserrat_14, SAND);
  lv_obj_set_pos(nightBrightnessValue, 238, 136);
  lv_obj_add_event_cb(nightBrightnessSlider, brightnessChanged, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_event_cb(nightBrightnessSlider, brightnessSliderInteraction, LV_EVENT_ALL, nullptr);

  lv_obj_t *autoLabel = label(form, "Automatisch met de zon", &lv_font_montserrat_14, CREAM);
  lv_obj_set_pos(autoLabel, 8, 205);
  automaticDayNightSwitch = lv_switch_create(form);
  lv_obj_set_pos(automaticDayNightSwitch, 226, 195);
  lv_obj_set_size(automaticDayNightSwitch, 58, 30);
  if (settings().automaticDayNight) lv_obj_add_state(automaticDayNightSwitch, LV_STATE_CHECKED);

  lv_obj_t *manualLabel = label(form, "Handmatige nachtmodus", &lv_font_montserrat_14, CREAM);
  lv_obj_set_pos(manualLabel, 8, 258);
  manualNightModeSwitch = lv_switch_create(form);
  lv_obj_set_pos(manualNightModeSwitch, 226, 248);
  lv_obj_set_size(manualNightModeSwitch, 58, 30);
  if (settings().manualNightMode) lv_obj_add_state(manualNightModeSwitch, LV_STATE_CHECKED);
  brightnessChanged(nullptr);
  addSettingsActions(screen, saveDisplaySettings);
  return screen;
}

lv_obj_t *buildSourceSettings() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);
  addSettingsHeader(screen, "Bronnen");
  lv_obj_t *form = card(screen, BROWN, 10, 57, 300, 352);
  lv_obj_set_scroll_dir(form, LV_DIR_VER);
  lv_obj_add_flag(form, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *title = label(form, "InfluxDB algemeen", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(title, 8, 8);
  influxUrlInput = formInput(form, "URL", 36, settings().influxBaseUrl);
  influxOrgInput = formInput(form, "Organisatie", 101, settings().influxOrg);
  influxBucketInput = formInput(form, "Standaardbucket", 166, settings().influxBucket);
  influxTokenInput = formInput(form, "Token", 231, settings().influxToken, true);
  lv_obj_t *chartTitle = label(form, "Bron per grafiek", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(chartTitle, 8, 300);
  chartDropdown = lv_dropdown_create(form);
  lv_obj_set_pos(chartDropdown, 8, 328);
  lv_obj_set_size(chartDropdown, 276, 38);
  lv_dropdown_set_options(chartDropdown,
      "Algemeen 24 uur\nWoonkamer warmtepomp\nOverige ruimtes\nHistorische warmtepomp\nVerbruikshistorie");
  lv_obj_set_style_bg_color(chartDropdown, TERRACOTTA, 0);
  lv_obj_set_style_text_color(chartDropdown, CREAM, 0);
  lv_obj_add_event_cb(chartDropdown, chartSelectionChanged, LV_EVENT_VALUE_CHANGED, nullptr);
  bucketInput = formInput(form, "Bucket", 373, settings().charts[0].bucket);
  measurementInput = formInput(form, "Measurement", 438, settings().charts[0].measurement);
  fieldInput = formInput(form, "Field", 503, settings().charts[0].field);
  locationInput = formInput(form, "Location/sensor-tag", 568,
                            settings().charts[0].location);
  addSettingsActions(screen, saveSourceSettings);
  return screen;
}

lv_obj_t *buildExternalSettings() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);
  addSettingsHeader(screen, "Extern");
  lv_obj_t *form = card(screen, BROWN, 10, 57, 300, 352);
#ifdef PANEL_MATTER_LIGHTING
  settingsForm = form;
  lv_obj_set_height(form, 320);
  lv_obj_add_flag(form, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(form, LV_DIR_VER);
#endif
  lv_obj_t *title = label(form, "1-Wire sensor", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(title, 8, 10);
  gpioDropdown = lv_dropdown_create(form);
  lv_obj_set_pos(gpioDropdown, 8, 42);
  lv_obj_set_size(gpioDropdown, 276, 42);
  lv_dropdown_set_options(gpioDropdown,
      "Uitgeschakeld\nGPIO12 (UART RX)\nGPIO13 (UART TX)\nGPIO14 (audio)\n"
      "GPIO15 (audio)\nGPIO16 (audio)\nGPIO17 (camera)\nGPIO18 (camera)\nGPIO21 (camera)");
  lv_dropdown_set_selected(gpioDropdown, selectionFromGpio(settings().oneWireGpio));
  lv_obj_set_style_bg_color(gpioDropdown, SAND, 0);
  lv_obj_set_style_text_color(gpioDropdown, DARK_TEXT, 0);
  lv_obj_t *warning = label(form,
      "Sluit DATA aan op de gekozen GPIO.\nGebruik 3,3 V, GND en een 4,7k\npull-up tussen DATA en 3,3 V.",
      &lv_font_montserrat_14, SAND);
  lv_obj_set_pos(warning, 8, 102);
#ifdef PANEL_MATTER_LIGHTING
  bridgeCodeInput = formInput(form, "IKEA Zigbee-bridgecode", 171, "", true);
  lightButton(form, 8, 233, 276, 42, "DIRIGERA koppelen en opslaan", OLIVE, [](lv_event_t *) {
    lightingPair(lv_textarea_get_text(bridgeCodeInput), true);
    lv_textarea_set_text(bridgeCodeInput, "");
  });
  matterCodeInput = formInput(form, "Matter-lampcode", 286, "", true);
  lightButton(form, 8, 348, 276, 42, "Matter-lamp koppelen en opslaan", TERRACOTTA, [](lv_event_t *) {
    lightingPair(lv_textarea_get_text(matterCodeInput), false);
    lv_textarea_set_text(matterCodeInput, "");
  });
  pairStatusLabel = label(screen, lightingPairStatus(), &lv_font_montserrat_14, SAND);
  lv_obj_set_pos(pairStatusLabel, 12, 380);
  lv_obj_set_width(pairStatusLabel, 296);
  lv_label_set_long_mode(pairStatusLabel, LV_LABEL_LONG_WRAP);
#endif
  addSettingsActions(screen, saveExternalSettings);
  return screen;
}

lv_obj_t *buildDiagnostics() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);
  addSettingsHeader(screen, "Diagnose");
  lv_obj_t *panel = card(screen, BROWN, 10, 57, 300, 390);
  diagnosticsLabel = label(panel, "Diagnose laden...", &lv_font_montserrat_14, CREAM);
  lv_obj_set_pos(diagnosticsLabel, 12, 10);
  lv_obj_set_width(diagnosticsLabel, 276);
  lv_label_set_long_mode(diagnosticsLabel, LV_LABEL_LONG_WRAP);
  return screen;
}

void loadPage(int index) {
  if (index < 0 || index > SETTINGS || !screens[index]) return;
  currentPage = index;
  // Animated full-screen moves can expose a blank RGB refresh frame on this
  // panel. Keep gesture navigation, but switch the LVGL screen atomically.
  lv_scr_load_anim(screens[index], LV_SCR_LOAD_ANIM_NONE, 0, 0, false);
}

void updateClock() {
  constexpr const char *weekdays[] = {
      "Zondag", "Maandag", "Dinsdag", "Woensdag", "Donderdag", "Vrijdag", "Zaterdag"};
  constexpr const char *months[] = {
      "januari", "februari", "maart", "april", "mei", "juni",
      "juli", "augustus", "september", "oktober", "november", "december"};

  struct tm timeInfo;
  char timeText[6] = "--:--";
  if (getLocalTime(&timeInfo, 5)) {
    strftime(timeText, sizeof(timeText), "%H:%M", &timeInfo);
    if (dateLabel) {
      char dateText[40];
      snprintf(dateText, sizeof(dateText), "%s %d %s", weekdays[timeInfo.tm_wday],
               timeInfo.tm_mday, months[timeInfo.tm_mon]);
      if (strcmp(lv_label_get_text(dateLabel), dateText) != 0) {
        lv_label_set_text(dateLabel, dateText);
      }
    }
  }
  for (lv_obj_t *clock : clockLabels) {
    if (clock) lv_label_set_text(clock, timeText);
  }
}
}  // namespace

void uiBegin() {
  screens[GENERAL] = buildGeneral();
  screens[LIGHTING] = buildLighting();
  screens[HEAT_PUMPS] = buildHeatPumps();
  screens[WEATHER] = buildWeather();
  historyScreen = buildHistory();
  settingsScreen = buildSettings();
  screens[SETTINGS] = settingsScreen;
  applyDisplayBrightness();
  loadPage(GENERAL);
}

void uiLoop() {
  updateWifiScanResults();
  if (millis() - lastUiUpdate < 1000) return;
  lastUiUpdate = millis();
#ifdef PANEL_MATTER_LIGHTING
  if (lv_scr_act() == screens[LIGHTING]) updateLightTiles();
  if (lv_scr_act() == screens[GENERAL]) updateHomeRoomButtons();
  if (pairStatusLabel) lv_label_set_text(pairStatusLabel, lightingPairStatus());
#endif
  updateClock();
  applyDisplayBrightness();
  updateDiagnostics();
  if (wifiIpLabel) {
    const String status = networkConnected()
                              ? String("Verbonden · ") + networkIpAddress()
                              : String("Niet verbonden");
    lv_label_set_text(wifiIpLabel, status.c_str());
    lv_obj_set_style_text_color(wifiIpLabel, networkConnected() ? GREEN : SAND, 0);
  }
  if (insideTempLabel) {
    char text[20];
    if (sensorValid) snprintf(text, sizeof(text), "%.1f C", latestTemperature);
    else snprintf(text, sizeof(text), "--,- C");
    setResponsiveText(insideTempLabel, text, 82, &lv_font_montserrat_24,
                      &lv_font_montserrat_18, 7);
  }
  for (lv_obj_t *wifi : wifiLabels) {
    if (!wifi) continue;
    if (!wifiConnected) {
      lv_label_set_text(wifi, "-");
      lv_obj_set_style_text_color(wifi, SAND, 0);
      continue;
    }
    const int rssi = networkSignalRssi();
    lv_label_set_text(wifi, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_color(wifi,
        rssi >= -67 ? GREEN : (rssi >= -78 ? AMBER : TERRACOTTA), 0);
  }
}

void uiHandleSwipe(int direction) {
#ifdef PANEL_MATTER_LIGHTING
  if (lightDetailScreen && lv_scr_act() == lightDetailScreen) return;
#endif
  if (direction == 0 || lv_scr_act() == historyScreen ||
      lv_scr_act() == temperatureHistoryScreen || lv_scr_act() == energyHistoryScreen ||
      lv_scr_act() == generalSettingsScreen || lv_scr_act() == sourcesSettingsScreen ||
      lv_scr_act() == externalSettingsScreen || lv_scr_act() == displaySettingsScreen ||
      lv_scr_act() == diagnosticsScreen ||
      (settingsKeyboard && !lv_obj_has_flag(settingsKeyboard, LV_OBJ_FLAG_HIDDEN))) return;
  loadPage(constrain(currentPage + direction, static_cast<int>(GENERAL),
                     static_cast<int>(SETTINGS)));
}

void uiSetNetworkConnected(bool connected) { wifiConnected = connected; }

void uiSetLivingRoomTemperature(float celsius, bool valid) {
  latestTemperature = celsius;
  sensorValid = valid;
}

void updateHeatPumpReadings(const DashboardSnapshot &snapshot) {
  int active = 0;
  int known = 0;
  for (int i = 0; i < HEAT_PUMP_COUNT; ++i) {
    const auto &pump = snapshot.heatPumps[i];
    const bool powerKnown = isfinite(pump.watts);
    if (powerKnown) ++known;
    if (pump.active()) ++active;
    lv_label_set_text(pumpStatus[i], powerKnown ? (pump.active() ? "Actief" : "Stand-by") : "Geen data");

    const float values[] = {pump.supply, pump.returnTemperature, pump.delta, pump.watts / 1000.0F};
    for (int j = 0; j < 4; ++j) {
      char text[24];
      if (!isfinite(values[j])) snprintf(text, sizeof(text), "%s", j == 3 ? "-- kW" : "-- °C");
      else snprintf(text, sizeof(text), j == 3 ? "%.2f kW" : "%.1f °C", values[j]);
      setResponsiveText(pumpValues[i][j], text, 119, &lv_font_montserrat_24, &lv_font_montserrat_18, 8);
    }
  }
  char text[20] = "-- actief";
  if (active || known == HEAT_PUMP_COUNT) snprintf(text, sizeof(text), "%d actief", active);
  setResponsiveText(heatPumpValueLabel, text, 80, &lv_font_montserrat_18, &lv_font_montserrat_14, 10);
}

void uiSetDashboardData(const DashboardSnapshot &snapshot) {
  if (static_cast<int32_t>(visualTestUntil - millis()) > 0) return;
  lastDashboardSnapshot = snapshot;
  updateWeatherPage(snapshot);
  updateHeatPumpReadings(snapshot);
  haveDashboardSnapshot = true;
  if (lv_scr_act() == historyScreen) updatePumpHistory();
  if (snapshot.insideValid) {
    latestTemperature = snapshot.inside;
    sensorValid = true;
  }
  if (!snapshot.insideValid && !sensorValid && insideTempLabel) {
    lv_label_set_text(insideTempLabel, "--,- C");
  }
  if (usageValueLabel) {
    char power[24];
    float watts = 0;
    bool pumpPowerValid = false;
    for (const auto &pump : snapshot.heatPumps) {
      if (!isfinite(pump.watts)) continue;
      watts += pump.watts;
      pumpPowerValid = true;
    }
    const bool showPumpPower = !snapshot.powerValid && pumpPowerValid;
    if (showPumpPower) lv_obj_clear_flag(usageSourceLabel, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(usageSourceLabel, LV_OBJ_FLAG_HIDDEN);
    if (snapshot.powerValid || showPumpPower)
      snprintf(power, sizeof(power), "%.2f kW",
               showPumpPower ? watts / 1000 : snapshot.powerNow);
    else
      snprintf(power, sizeof(power), "-- kW");
    setResponsiveText(usageValueLabel, power, 80, &lv_font_montserrat_24,
                      &lv_font_montserrat_18, 7);
  }
  if (snapshot.outsideValid && outsideTempLabel) {
    char text[20];
    snprintf(text, sizeof(text), "%.1f C", snapshot.outside);
    setResponsiveText(outsideTempLabel, text, 76, &lv_font_montserrat_24,
                      &lv_font_montserrat_18, 6);
  } else if (outsideTempLabel) {
    lv_label_set_text(outsideTempLabel, "--,- C");
  }
  if (snapshot.forecastValid) {
    setWeatherIcon(snapshot.forecast);
    if (forecastLabel) setResponsiveText(forecastLabel, snapshot.forecast, 142,
        &lv_font_montserrat_18, &lv_font_montserrat_14, 14);
    if (forecastRangeLabel) {
      char text[32];
      snprintf(text, sizeof(text), "Max %.0f  Min %.0f",
               snapshot.forecastMax, snapshot.forecastMin);
      lv_label_set_text(forecastRangeLabel, text);
    }
  } else {
    setWeatherIcon("bewolkt");
    if (forecastLabel) lv_label_set_text(forecastLabel, "Weer niet beschikbaar");
    if (forecastRangeLabel) lv_label_set_text(forecastRangeLabel, "");
  }
  for (int period = 0; period < TEMPERATURE_PERIOD_COUNT; ++period) {
    fillTemperatureChart(temperaturePeriodCharts[period],
                         temperatureInsideSeries[period],
                         temperatureOutsideSeries[period], snapshot, period);
    fillEnergyChart(period, snapshot);
  }
}

void uiSetVisualTestCase(int testCase) {
  if (testCase < 0) {
    visualTestUntil = 0;
    if (usageValueLabel) lv_label_set_text(usageValueLabel, "-- kW");
    if (heatPumpValueLabel) lv_label_set_text(heatPumpValueLabel, "-- actief");
    if (haveDashboardSnapshot) uiSetDashboardData(lastDashboardSnapshot);
    return;
  }
  visualTestUntil = millis() + 60000;
  const char *inside = "21.8 C";
  const char *outside = "5.2 C";
  const char *forecast = "Bewolkt";
  const char *range = "Max 6  Min 4";
  const char *power = "1.24 kW";
  const char *heatPumps = "1 actief";
  if (testCase == 1) {
    inside = "-18.7 C";
    outside = "48.9 C";
    forecast = "Zware regenbuien";
    range = "Max 38  Min -12";
    power = "99.99 kW";
    heatPumps = "2 actief";
  } else if (testCase == 2) {
    inside = "--,- C";
    outside = "--,- C";
    forecast = "Niet beschikbaar";
    range = "";
    power = "-- kW";
    heatPumps = "-- actief";
  }
  setResponsiveText(insideTempLabel, inside, 82, &lv_font_montserrat_24,
                    &lv_font_montserrat_18, 7);
  setResponsiveText(outsideTempLabel, outside, 76, &lv_font_montserrat_24,
                    &lv_font_montserrat_18, 6);
  setResponsiveText(forecastLabel, forecast, 142, &lv_font_montserrat_18,
                    &lv_font_montserrat_14, 14);
  setWeatherIcon(forecast);
  lv_label_set_text(forecastRangeLabel, range);
  setResponsiveText(usageValueLabel, power, 80, &lv_font_montserrat_24,
                    &lv_font_montserrat_18, 7);
  setResponsiveText(heatPumpValueLabel, heatPumps, 80, &lv_font_montserrat_18,
                    &lv_font_montserrat_14, 10);
}

void uiShowPageForTest(int page) {
  if (page >= GENERAL && page <= HEAT_PUMPS) {
    loadPage(page);
  } else if (page == 3) {
    loadPage(SETTINGS);
  } else if (page == 7) {
    loadPage(WEATHER);
  } else if (page == 4 && historyScreen) {
    updatePumpHistory();
    lv_scr_load(historyScreen);
  } else if (page == 5) {
    if (!temperatureHistoryScreen) temperatureHistoryScreen = buildTemperatureHistory();
    lv_scr_load(temperatureHistoryScreen);
  } else if (page == 6) {
    if (!energyHistoryScreen) energyHistoryScreen = buildEnergyHistory();
    lv_scr_load(energyHistoryScreen);
  }
}

#ifdef PANEL_MATTER_LIGHTING
void uiPrintStateForTest(Print &output) {
  const lv_obj_t *screen = lv_scr_act();
  const struct { const lv_obj_t *screen; const char *name; } routes[] = {
      {screens[GENERAL], "home"}, {screens[LIGHTING], "lighting"},
      {screens[HEAT_PUMPS], "heat-pumps"}, {screens[WEATHER], "weather"},
      {screens[SETTINGS], "settings"}, {temperatureHistoryScreen, "temperature-history"},
      {energyHistoryScreen, "energy-history"}, {historyScreen, "pump-history"},
      {lightDetailScreen, "light-detail"}, {generalSettingsScreen, "general-settings"},
      {sourcesSettingsScreen, "sources"}, {externalSettingsScreen, "external"},
      {displaySettingsScreen, "display"}, {diagnosticsScreen, "diagnostics"}};
  const char *name = "unknown";
  for (const auto &route : routes) {
    if (screen == route.screen) {
      name = route.name;
      break;
    }
  }

  unsigned energyRanges = 0;
  unsigned pumpRanges = 0;
  if (haveDashboardSnapshot) {
    for (int period = 0; period < TEMPERATURE_PERIOD_COUNT; ++period)
      if (lastDashboardSnapshot.energyPeriodValid[period]) energyRanges |= 1U << period;
    for (int period = 0; period < PUMP_HISTORY_PERIODS; ++period) {
      const auto &history = lastDashboardSnapshot.pumpHistory[historyPump][period];
      for (int slot = 0; slot < PUMP_HISTORY_POINTS; ++slot) {
        if (isfinite(history.supply[slot]) || isfinite(history.returnTemperature[slot]))
          pumpRanges |= 1U << period;
      }
    }
  }
  output.printf("PANEL STATE %s %d %d %u %u %d\n", name, historyPump, historyPeriod,
                energyRanges, pumpRanges, haveDashboardSnapshot);
}
#endif
