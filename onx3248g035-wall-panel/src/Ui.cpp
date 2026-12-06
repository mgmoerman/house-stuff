#include "Ui.h"
#include "DashboardLayout.h"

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
namespace layout = DashboardLayout;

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
lv_obj_t *solarValueLabel = nullptr;
lv_obj_t *homePumpStatus[HEAT_PUMP_COUNT]{};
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

enum class ArtIcon { Home, Tree, Plug, HeatPump, Solar, Weather };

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
  } else if (icon == ArtIcon::Solar) {
    // A tilted panel, its support, and a small sun in the same rounded line style.
    line.width = 2;
    drawLine({{11, 24}, {39, 24}, {46, 43}, {4, 43}, {11, 24}});
    drawLine({{8, 33}, {42, 33}});
    drawLine({{20, 24}, {17, 43}});
    drawLine({{30, 24}, {33, 43}});
    drawLine({{25, 43}, {25, 49}});
    drawLine({{17, 49}, {33, 49}});
    arc.color = AMBER;
    arc.width = 2;
    lv_canvas_draw_arc(canvas, 34, 11, 5, 0, 360, &arc);
    line.color = AMBER;
    drawLine({{34, 1}, {34, 3}});
    drawLine({{24, 11}, {26, 11}});
    drawLine({{42, 11}, {44, 11}});
    drawLine({{27, 4}, {29, 6}});
    drawLine({{40, 4}, {42, 2}});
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

void addScreenSleepButton(lv_obj_t *screen, int x) {
  auto *button = lv_btn_create(screen);
  lv_obj_set_pos(button, x, 8);
  lv_obj_set_size(button, 31, 34);
  lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
  lv_obj_set_style_bg_color(button, BROWN, LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_STATE_PRESSED);
  lv_obj_set_style_shadow_width(button, 0, 0);
  auto *icon = label(button, LV_SYMBOL_POWER, &lv_font_montserrat_18, SAND);
  lv_obj_center(icon);
  lv_obj_add_event_cb(button, [](lv_event_t *) { displaySleep(); }, LV_EVENT_CLICKED, nullptr);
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

void addTopLevelHeader(lv_obj_t *screen, int page, const char *title = nullptr) {
  if (title) {
    lv_obj_set_pos(label(screen, title, &lv_font_montserrat_18, CREAM), 12, 4);
    clockLabels[page] = label(screen, "--:--", &lv_font_montserrat_14, SAND);
    lv_obj_set_pos(clockLabels[page], 12, 24);
  }
  addScreenSleepButton(screen, 164);
  wifiLabels[page] = label(screen, LV_SYMBOL_WIFI, &lv_font_montserrat_18, CREAM);
  lv_obj_set_width(wifiLabels[page], 27);
  lv_obj_set_style_text_align(wifiLabels[page], LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_pos(wifiLabels[page], 195, 15);

  const char *icons[] = {LV_SYMBOL_LEFT, LV_SYMBOL_RIGHT};
  for (int i = 0; i < 2; ++i) {
    const int destination = page + (i == 0 ? -1 : 1);
    const bool available = destination >= GENERAL && destination <= SETTINGS;
    auto *button = card(screen, BROWN, 228 + i * 44, 8, 39, 34);
    lv_obj_set_style_radius(button, 10, 0);
    lv_obj_set_style_bg_color(button, TERRACOTTA, LV_STATE_PRESSED);
    auto *icon = label(button, icons[i], &lv_font_montserrat_18, available ? CREAM : SAND);
    lv_obj_center(icon);
    if (available) {
      makePageHotspot(button, destination);
    } else {
      lv_obj_set_style_text_opa(icon, LV_OPA_40, 0);
      lv_obj_clear_flag(button, LV_OBJ_FLAG_CLICKABLE);
    }
  }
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

enum class HistoryView { Pump, Temperature, Energy, Solar };
HistoryView historyView = HistoryView::Pump;
int historyBackPage = HEAT_PUMPS;
int historyPump = 0;
int historyPeriod = 1;

void showHistory(HistoryView view, bool animate = true);

void openTemperatureHistory(lv_event_t *) { showHistory(HistoryView::Temperature); }
void openEnergyHistory(lv_event_t *) { showHistory(HistoryView::Energy); }
void openSolarHistory(lv_event_t *) { showHistory(HistoryView::Solar); }
void historyEvent(lv_event_t *event);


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
  const char *titles[] = {"Woonkamer", "Kantoor"};
  for (int i = 0; i < 2; ++i) {
    auto *button = card(screen, BROWN, layout::left, layout::homeRoomsY + i * (layout::homeRoomsHeight + layout::gap),
                        layout::column, layout::homeRoomsHeight);
    auto *icon = label(button, LV_SYMBOL_POWER, &lv_font_montserrat_18, AMBER);
    lv_obj_set_pos(icon, 12, 15);
    lv_obj_set_pos(label(button, titles[i], &lv_font_montserrat_14, CREAM), 39, 16);
    auto *state = label(button, "Geen lampen", &lv_font_montserrat_14, SAND);
    lv_obj_set_pos(state, 39, 41);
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
  addTopLevelHeader(screen, GENERAL);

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
    lv_obj_set_pos(temperatureHotspot, i == 0 ? layout::left : layout::right, layout::homeTemperatureY);
    lv_obj_set_size(temperatureHotspot, layout::column, layout::homeTemperatureHeight);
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
  lv_obj_set_pos(weatherIconImage, 18, layout::homeWeatherY + 5);

  forecastLabel = label(screen, "Weer laden...", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(forecastLabel, 156, layout::homeWeatherY + 30);
  lv_obj_set_width(forecastLabel, 142);
  lv_label_set_long_mode(forecastLabel, LV_LABEL_LONG_CLIP);
  forecastRangeLabel = label(screen, "", &lv_font_montserrat_14, CREAM);
  lv_obj_set_pos(forecastRangeLabel, 156, layout::homeWeatherY + 53);

  buildHomeRoomButtons(screen);

  lv_obj_set_pos(label(screen, "WP", &lv_font_montserrat_14, SAND), 127, layout::homePowerY + 14);
  usageValueLabel = label(screen, "-- kW", &lv_font_montserrat_24, CREAM);
  lv_obj_set_pos(usageValueLabel, 64, layout::homePowerY + 40);
  lv_obj_set_width(usageValueLabel, 80);
  lv_label_set_long_mode(usageValueLabel, LV_LABEL_LONG_CLIP);
  lv_obj_t *usageHotspot = lv_obj_create(screen);
  lv_obj_set_pos(usageHotspot, layout::left, layout::homePowerY);
  lv_obj_set_size(usageHotspot, layout::column, layout::homePowerHeight);
  lv_obj_set_style_bg_opa(usageHotspot, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(usageHotspot, 0, 0);
  lv_obj_set_style_shadow_width(usageHotspot, 0, 0);
  lv_obj_set_style_pad_all(usageHotspot, 0, 0);
  lv_obj_add_flag(usageHotspot, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(usageHotspot, openEnergyHistory, LV_EVENT_CLICKED, nullptr);
  const char *pumpNames[] = {"Woonkamer", "Overige ruimtes"};
  for (int i = 0; i < HEAT_PUMP_COUNT; ++i) {
    auto *pumpCard = card(screen, TERRACOTTA, layout::right, layout::homeRoomsY + i * (layout::homeRoomsHeight + layout::gap),
                          layout::column, layout::homeRoomsHeight);
    lv_obj_set_pos(label(pumpCard, pumpNames[i], &lv_font_montserrat_14, CREAM), 12, 11);
    auto *icon = canvasIcon(pumpCard, 9, 32, 56, 55, TERRACOTTA, CREAM, ArtIcon::HeatPump);
    if (icon) {
      lv_img_set_pivot(icon, 0, 0);
      lv_img_set_zoom(icon, 161);
      lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
    }
    homePumpStatus[i] = label(pumpCard, "Geen data", &lv_font_montserrat_14, CREAM);
    lv_obj_set_pos(homePumpStatus[i], 52, 42);
    lv_obj_add_flag(pumpCard, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(pumpCard, historyEvent, LV_EVENT_CLICKED,
                        reinterpret_cast<void *>(static_cast<intptr_t>(i)));
  }

  auto *solar = card(screen, BROWN, layout::right, layout::homePowerY, layout::column, layout::homePowerHeight);
  auto *solarIcon = canvasIcon(solar, 9, 28, 50, 53, BROWN, CREAM, ArtIcon::Solar);
  if (solarIcon) {
    lv_img_set_pivot(solarIcon, 0, 0);
    lv_img_set_zoom(solarIcon, 213);
    lv_obj_clear_flag(solarIcon, LV_OBJ_FLAG_CLICKABLE);
  }
  shape(solar, 60, 34, 1, 33, SAND, 1);
  lv_obj_set_pos(label(solar, "Zonnepanelen", &lv_font_montserrat_14, CREAM), 11, 10);
  solarValueLabel = label(solar, "-- kW", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(solarValueLabel, 69, 40);
  lv_obj_add_flag(solar, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(solar, openSolarHistory, LV_EVENT_CLICKED, nullptr);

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
                      i % 2 == 0 ? layout::left : layout::right,
                      (i / 2) * (94 + layout::gap), layout::column, 94);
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
  constexpr int controlHeight = 46;
  constexpr int lastControlsY = layout::bottom - controlHeight;
  constexpr int firstControlsY = lastControlsY - layout::gap - controlHeight;
  constexpr int sliderY = firstControlsY - 30;
  lv_obj_set_pos(lightList, 0, layout::top);
  lv_obj_set_size(lightList, 320, sliderY - layout::gap - layout::top);
  lv_obj_set_scroll_dir(lightList, LV_DIR_VER);
  lv_obj_set_pos(label(screen, "Wit", &lv_font_montserrat_14, SAND), 12, sliderY);
  lv_obj_set_pos(label(screen, "Warm", &lv_font_montserrat_14, SAND), 263, sliderY);
  allWarmthSlider = lightSlider(screen, 55, sliderY + 2, 196, 0, [](lv_event_t *event) {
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
  lightButton(screen, layout::left, firstControlsY, layout::column, controlHeight, "Alles aan", TERRACOTTA,
              [](lv_event_t *) { lightingAll(true); });
  lightButton(screen, layout::right, firstControlsY, layout::column, controlHeight, "Alles uit", OLIVE,
              [](lv_event_t *) { lightingAll(false); });
  eveningButton = lightButton(screen, layout::left, lastControlsY, layout::column, controlHeight, "Avondmodus: uit", BROWN,
              [](lv_event_t *event) {
    eveningLights = !eveningLights;
    lightingWarmth(eveningLights);
    lv_slider_set_value(allWarmthSlider, eveningLights ? 100 : 0, LV_ANIM_OFF);
    lv_label_set_text(lv_obj_get_child(lv_event_get_target(event), 0),
                      eveningLights ? "Avondmodus: aan" : "Avondmodus: uit");
  });
  lightButton(screen, layout::right, lastControlsY, layout::column, controlHeight, "Opnieuw zoeken", BROWN,
              [](lv_event_t *) { lightingRefresh(); });
#else
  lv_obj_t *background = lv_img_create(screen);
  lv_img_set_src(background, &lightingMockupAsset);
  lv_obj_set_pos(background, 0, 0);
#endif
  addTopLevelHeader(screen, LIGHTING, "Verlichting");
  return screen;
}

void historyEvent(lv_event_t *event) {
  historyPump = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
  showHistory(HistoryView::Pump);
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
  constexpr int todayHeight = 178;
  constexpr int outlookHeadingY = layout::top + todayHeight + layout::gap;
  constexpr int outlookY = outlookHeadingY + 28;
  auto *today = card(screen, BROWN, layout::left, layout::top, layout::width, todayHeight);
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

  weatherLabel(screen, "Komende dagen", 16, outlookHeadingY, 286, &lv_font_montserrat_18, CREAM);
  auto *days = card(screen, OLIVE, layout::left, outlookY, layout::width, layout::bottom - outlookY);
  for (int i = 0; i < WEATHER_DAY_COUNT; ++i) {
    const int y = 8 + i * 37;
    auto &row = dailyRows[i];
    row.time = weatherLabel(days, "--", 10, y + 3, 26, &lv_font_montserrat_14, CREAM);
    row.icon = forecastIcon(days, 39, y - 2, 73);
    row.condition = weatherLabel(days, "--", 77, y + 3, 92, &lv_font_montserrat_14, CREAM);
    row.rain = weatherLabel(days, "--", 173, y - 2, 58, &lv_font_montserrat_14, AMBER);
    row.rainAmount = weatherLabel(days, "", 173, y + 14, 62, &lv_font_montserrat_14, SAND);
    row.temperature = weatherLabel(days, "--", 238, y + 3, 29, &lv_font_montserrat_14, CREAM, LV_TEXT_ALIGN_RIGHT);
    row.low = weatherLabel(days, "--", 269, y + 3, 29, &lv_font_montserrat_14, SAND, LV_TEXT_ALIGN_RIGHT);
  }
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
  const int rowY[] = {layout::firstPumpY, layout::secondPumpY};
  const int rowHeight[] = {layout::firstPumpHeight, layout::secondPumpHeight};
  const int sourceY[] = {43, 241};
  const int sourceHeight[] = {193, 202};
  const lv_color_t colors[] = {CREAM, DARK_TEXT};
  for (int i = 0; i < HEAT_PUMP_COUNT; ++i) {
    const auto artworkY = [&](int y) {
      return rowY[i] + (y - sourceY[i]) * rowHeight[i] / sourceHeight[i];
    };
    lv_obj_t *status = label(screen, "Geen data", &lv_font_montserrat_18, colors[i]);
    pumpStatus[i] = status;
    lv_obj_set_pos(status, 111, artworkY(i == 0 ? 76 : 276));
    const int valueY = artworkY(i == 0 ? 130 : 331);
    const int lowerY = artworkY(i == 0 ? 180 : 382);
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
    lv_obj_set_pos(hotspot, layout::left, rowY[i]);
    lv_obj_set_size(hotspot, layout::width, rowHeight[i]);
    lv_obj_set_style_bg_opa(hotspot, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(hotspot, 0, 0);
    lv_obj_set_style_shadow_width(hotspot, 0, 0);
    lv_obj_add_flag(hotspot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(hotspot, historyEvent, LV_EVENT_CLICKED,
                        reinterpret_cast<void *>(static_cast<intptr_t>(i)));
  }
  return screen;
}

void backFromHistory(lv_event_t *) {
  loadPage(historyBackPage);
}

constexpr const char *historyRanges[HISTORY_PERIODS] = {"3u", "24u", "7d", "30d"};
constexpr lv_color_t HISTORY_CARD = LV_COLOR_MAKE(0xC4, 0x9C, 0x73);
constexpr lv_color_t HISTORY_PRIMARY = LV_COLOR_MAKE(0x78, 0x34, 0x19);
constexpr lv_color_t HISTORY_SECONDARY = LV_COLOR_MAKE(0x36, 0x43, 0x2C);
lv_obj_t *historyTitle;
lv_obj_t *historyChart;
lv_chart_series_t *historySeries[2];
lv_obj_t *historyLegend[2];
lv_obj_t *historyButtons[HISTORY_PERIODS];
lv_obj_t *historyTicks[3];
lv_obj_t *historyStart;
lv_obj_t *historyEmpty;
lv_obj_t *historyStats;

void updateHistory() {
  const auto &snapshot = lastDashboardSnapshot;
  const bool pump = historyView == HistoryView::Pump;
  const bool energy = historyView == HistoryView::Energy;
  const bool solar = historyView == HistoryView::Solar;
  const bool power = energy || solar;
  const bool longEnergy = energy && historyPeriod >= 2;
  const char *unit = power ? (longEnergy ? "kWh" : "kW") : "°C";
  const float *primary = snapshot.insideHistory[historyPeriod];
  const float *secondary = snapshot.outsideHistory[historyPeriod];
  const char *title = "Temperatuur";
  const char *firstLabel = "Binnen";
  const char *secondLabel = "Buiten";
  if (pump) {
    const auto &history = snapshot.pumpHistory[historyPump][historyPeriod];
    primary = history.supply;
    secondary = history.returnTemperature;
    title = historyPump == 0 ? "Woonkamer" : "Overige ruimtes";
    firstLabel = "Aanvoer";
    secondLabel = "Retour";
  } else if (power) {
    primary = solar ? snapshot.solarHistory[historyPeriod] : snapshot.energyHistory[historyPeriod];
    secondary = nullptr;
    title = solar ? "Zonnepanelen" : "Verbruik";
    firstLabel = solar ? "Opwekvermogen" : "Warmtepompen";
    secondLabel = "";
  }

  lv_label_set_text(historyTitle, title);
  lv_label_set_text(historyLegend[0], firstLabel);
  lv_label_set_text(historyLegend[1], secondLabel);
  for (int i = 0; i < HISTORY_PERIODS; ++i)
    lv_obj_set_style_bg_color(historyButtons[i], i == historyPeriod ? TERRACOTTA : BROWN, 0);

  const float *values[] = {primary, secondary};
  float low = INFINITY;
  float high = -INFINITY;
  float latest = NAN;
  float total = 0;
  for (int series = 0; series < 2; ++series) {
    for (int i = 0; i < HISTORY_POINTS; ++i) {
      if (!haveDashboardSnapshot || !values[series] || !isfinite(values[series][i])) continue;
      const float value = values[series][i];
      low = fminf(low, value);
      high = fmaxf(high, value);
      if (series == 0) {
        latest = value;
        total += value;
      }
    }
  }

  const bool hasPoints = isfinite(low);
  const float interval = power ? (high <= 4 ? 1 : 5) : 5;
  const float bottom = hasPoints ? interval * floorf((pump ? low : fminf(low, 0)) / interval) : 0;
  const float step = hasPoints ? fmaxf(interval, interval * ceilf((high - bottom) / (2 * interval))) : interval;
  const float top = bottom + 2 * step;
  // Normalize chart coordinates so large monthly kWh totals fit LVGL's coordinate type.
  constexpr int plotScale = 1000;
  for (int series = 0; series < 2; ++series) {
    for (int i = 0; i < HISTORY_POINTS; ++i) {
      const bool valid = haveDashboardSnapshot && values[series] && isfinite(values[series][i]);
      lv_chart_set_value_by_id(historyChart, historySeries[series], i,
          valid ? lroundf((values[series][i] - bottom) * plotScale / (top - bottom)) : LV_CHART_POINT_NONE);
    }
  }
  for (int i = 0; i < 3; ++i)
    lv_label_set_text_fmt(historyTicks[i], "%d %s", static_cast<int>(top - i * step), unit);
  lv_label_set_text_fmt(historyStart, "-%s", historyRanges[historyPeriod]);
  if (hasPoints) lv_obj_add_flag(historyEmpty, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_clear_flag(historyEmpty, LV_OBJ_FLAG_HIDDEN);

  char stats[84] = "Geen data";
  if (pump) {
    const auto &reading = snapshot.heatPumps[historyPump];
    char power[24] = "-- kW";
    char delta[24] = "-- °C";
    if (isfinite(reading.watts)) snprintf(power, sizeof(power), "%.2f kW", reading.watts / 1000);
    if (isfinite(reading.delta)) snprintf(delta, sizeof(delta), "%.1f °C", reading.delta);
    const char *status = !isfinite(reading.watts) ? "Geen data" :
                         reading.active() ? "Actief" : "Stand-by";
    snprintf(stats, sizeof(stats), "%s   ΔT %s   %s", power, delta, status);
  } else if (power && hasPoints) {
    const char *summary = solar ? "Laatste" : (longEnergy ? "WP ca." : "WP laatste");
    snprintf(stats, sizeof(stats), "%s %.2f %s", summary, longEnergy ? total : latest, unit);
  } else if (solar && settings().charts[CHART_SOLAR].measurement.isEmpty()) {
    snprintf(stats, sizeof(stats), "Stel bron in bij Bronnen");
  } else if (!power && (snapshot.insideValid || snapshot.outsideValid)) {
    char inside[24] = "-- °C";
    char outside[24] = "-- °C";
    if (snapshot.insideValid) snprintf(inside, sizeof(inside), "%.1f °C", snapshot.inside);
    if (snapshot.outsideValid) snprintf(outside, sizeof(outside), "%.1f °C", snapshot.outside);
    snprintf(stats, sizeof(stats), "Binnen %s   Buiten %s", inside, outside);
  }
  lv_label_set_text(historyStats, stats);
}

void showHistory(HistoryView view, bool animate) {
  if (historyView != view) historyPeriod = 1;
  historyView = view;
  historyBackPage = view == HistoryView::Pump && (!animate || currentPage == HEAT_PUMPS)
      ? HEAT_PUMPS : GENERAL;
  updateHistory();
  if (animate) lv_scr_load_anim(historyScreen, LV_SCR_LOAD_ANIM_MOVE_LEFT, 200, 0, false);
  else lv_scr_load(historyScreen);
}

void historyPeriodEvent(lv_event_t *event) {
  historyPeriod = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
  updateHistory();
}

lv_obj_t *buildHistory() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  screenBase(screen);
  lv_obj_t *back = card(screen, TERRACOTTA, 8, 8, 42, 42);
  lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_center(label(back, LV_SYMBOL_LEFT, &lv_font_montserrat_18, CREAM));
  lv_obj_add_event_cb(back, backFromHistory, LV_EVENT_CLICKED, nullptr);
  historyTitle = label(screen, "", &lv_font_montserrat_18, CREAM);
  lv_obj_set_pos(historyTitle, 58, 18);
  clockLabels[HEAT_HISTORY_CLOCK] = label(screen, "--:--", &lv_font_montserrat_24, CREAM);
  lv_obj_set_pos(clockLabels[HEAT_HISTORY_CLOCK], 253, 14);

  for (int i = 0; i < HISTORY_PERIODS; ++i) {
    lv_obj_t *button = card(screen, BROWN, 8 + 77 * i, 61, 72, 39);
    historyButtons[i] = button;
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_center(label(button, historyRanges[i], &lv_font_montserrat_18, CREAM));
    lv_obj_add_event_cb(button, historyPeriodEvent, LV_EVENT_CLICKED,
                        reinterpret_cast<void *>(static_cast<intptr_t>(i)));
  }

  lv_obj_t *graph = card(screen, HISTORY_CARD, 8, 112, 304, 278);
  historyLegend[0] = label(graph, "", &lv_font_montserrat_18, HISTORY_PRIMARY);
  historyLegend[1] = label(graph, "", &lv_font_montserrat_18, HISTORY_SECONDARY);
  lv_obj_set_pos(historyLegend[0], 62, 12);
  lv_obj_set_pos(historyLegend[1], 167, 12);
  historyChart = makeChart(graph, 62, 48, 230, 191, 0, 1000);
  lv_chart_set_div_line_count(historyChart, 3, 5);
  lv_chart_set_point_count(historyChart, HISTORY_POINTS);
  lv_obj_set_style_line_color(historyChart, DARK_TEXT, LV_PART_MAIN);
  lv_obj_set_style_size(historyChart, 3, LV_PART_INDICATOR);
  historySeries[0] = lv_chart_add_series(historyChart, HISTORY_PRIMARY, LV_CHART_AXIS_PRIMARY_Y);
  historySeries[1] = lv_chart_add_series(historyChart, HISTORY_SECONDARY, LV_CHART_AXIS_PRIMARY_Y);

  for (int i = 0; i < 3; ++i) {
    historyTicks[i] = label(graph, "", &lv_font_montserrat_14, DARK_TEXT);
    lv_obj_set_pos(historyTicks[i], 6, 40 + i * 95);
  }
  historyStart = label(graph, "", &lv_font_montserrat_14, DARK_TEXT);
  lv_obj_set_pos(historyStart, 62, 245);
  lv_obj_set_pos(label(graph, "Nu", &lv_font_montserrat_14, DARK_TEXT), 271, 245);
  historyEmpty = label(graph, "Geen historie", &lv_font_montserrat_18, DARK_TEXT);
  lv_obj_center(historyEmpty);
  lv_obj_t *stats = card(screen, BROWN, 8, 403, 304, 55);
  historyStats = label(stats, "", &lv_font_montserrat_18, CREAM);
  lv_obj_center(historyStats);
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
      {layout::left, layout::settingsFirstY, layout::column, layout::settingsFirstHeight, 0},
      {layout::right, layout::settingsFirstY, layout::column, layout::settingsFirstHeight, 1},
      {layout::left, layout::settingsSecondY, layout::column, layout::settingsSecondHeight, 2},
      {layout::right, layout::settingsSecondY, layout::column, layout::settingsSecondHeight, 3},
      {layout::left, layout::settingsDiagnosticsY, layout::width, layout::settingsDiagnosticsHeight, 4}};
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
      "Temperatuur algemeen\nWoonkamer warmtepomp\nOverige ruimtes\nHistorische warmtepomp\nHuisverbruik (later)\nZonnepanelen");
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
  // panel. Switch the LVGL screen atomically when navigating.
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

void uiSetNetworkConnected(bool connected) { wifiConnected = connected; }

void uiSetLivingRoomTemperature(float celsius, bool valid) {
  latestTemperature = celsius;
  sensorValid = valid;
}

void updateHeatPumpReadings(const DashboardSnapshot &snapshot) {
  for (int i = 0; i < HEAT_PUMP_COUNT; ++i) {
    const auto &pump = snapshot.heatPumps[i];
    const bool powerKnown = isfinite(pump.watts);
    const char *status = powerKnown ? (pump.active() ? "Actief" : "Stand-by") : "Geen data";
    lv_label_set_text(pumpStatus[i], status);
    lv_label_set_text(homePumpStatus[i], status);

    const float values[] = {pump.supply, pump.returnTemperature, pump.delta, pump.watts / 1000.0F};
    for (int j = 0; j < 4; ++j) {
      char text[24];
      if (!isfinite(values[j])) snprintf(text, sizeof(text), "%s", j == 3 ? "-- kW" : "-- °C");
      else snprintf(text, sizeof(text), j == 3 ? "%.2f kW" : "%.1f °C", values[j]);
      setResponsiveText(pumpValues[i][j], text, 119, &lv_font_montserrat_24, &lv_font_montserrat_18, 8);
    }
  }

}

void uiSetDashboardData(const DashboardSnapshot &snapshot) {
  if (static_cast<int32_t>(visualTestUntil - millis()) > 0) return;
  lastDashboardSnapshot = snapshot;
  updateWeatherPage(snapshot);
  updateHeatPumpReadings(snapshot);
  haveDashboardSnapshot = true;
  if (snapshot.insideValid) {
    latestTemperature = snapshot.inside;
    sensorValid = true;
  }
  if (!snapshot.insideValid && !sensorValid && insideTempLabel) {
    lv_label_set_text(insideTempLabel, "--,- C");
  }
  float watts = 0;
  bool pumpPowerValid = false;
  for (const auto &pump : snapshot.heatPumps) {
    if (!isfinite(pump.watts)) continue;
    watts += pump.watts;
    pumpPowerValid = true;
  }
  char power[24] = "-- kW";
  if (pumpPowerValid) snprintf(power, sizeof(power), "%.2f kW", watts / 1000);
  setResponsiveText(usageValueLabel, power, 80, &lv_font_montserrat_24, &lv_font_montserrat_18, 7);

  char solarPower[24] = "-- kW";
  if (isfinite(snapshot.solarNow)) snprintf(solarPower, sizeof(solarPower), "%.2f kW", snapshot.solarNow);
  setResponsiveText(solarValueLabel, solarPower, 75, &lv_font_montserrat_18, &lv_font_montserrat_14, 8);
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
  if (lv_scr_act() == historyScreen) updateHistory();
}

void uiSetVisualTestCase(int testCase) {
  if (testCase < 0) {
    visualTestUntil = 0;
    if (usageValueLabel) lv_label_set_text(usageValueLabel, "-- kW");
    lv_label_set_text(solarValueLabel, "-- kW");
    if (haveDashboardSnapshot) uiSetDashboardData(lastDashboardSnapshot);
    return;
  }
  visualTestUntil = millis() + 60000;
  const char *inside = "21.8 C";
  const char *outside = "5.2 C";
  const char *forecast = "Bewolkt";
  const char *range = "Max 6  Min 4";
  const char *power = "1.24 kW";
  const char *solar = "2.75 kW";
  if (testCase == 1) {
    inside = "-18.7 C";
    outside = "48.9 C";
    forecast = "Zware regenbuien";
    range = "Max 38  Min -12";
    power = "99.99 kW";
    solar = "99.99 kW";
  } else if (testCase == 2) {
    inside = "--,- C";
    outside = "--,- C";
    forecast = "Niet beschikbaar";
    range = "";
    power = "-- kW";
    solar = "-- kW";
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
  setResponsiveText(solarValueLabel, solar, 75, &lv_font_montserrat_18,
                    &lv_font_montserrat_14, 8);
}

void uiShowPageForTest(int page) {
  if (page >= GENERAL && page <= HEAT_PUMPS) {
    loadPage(page);
  } else if (page == 3) {
    loadPage(SETTINGS);
  } else if (page == 7) {
    loadPage(WEATHER);
  } else if (page == 4) {
    showHistory(HistoryView::Pump, false);
  } else if (page == 5) {
    showHistory(HistoryView::Temperature, false);
  } else if (page == 6) {
    showHistory(HistoryView::Energy, false);
  }
}

#ifdef PANEL_MATTER_LIGHTING
void uiPrintStateForTest(Print &output) {
  const lv_obj_t *screen = lv_scr_act();
  const struct { const lv_obj_t *screen; const char *name; } routes[] = {
      {screens[GENERAL], "home"}, {screens[LIGHTING], "lighting"},
      {screens[HEAT_PUMPS], "heat-pumps"}, {screens[WEATHER], "weather"},
      {screens[SETTINGS], "settings"},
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

  if (screen == historyScreen) {
    name = historyView == HistoryView::Pump ? "pump-history" :
           historyView == HistoryView::Energy ? "energy-history" :
           historyView == HistoryView::Solar ? "solar-history" : "temperature-history";
  }
  unsigned temperatureRanges = 0;
  unsigned energyRanges = 0;
  unsigned pumpRanges = 0;
  unsigned solarRanges = 0;
  if (haveDashboardSnapshot) {
    for (int period = 0; period < HISTORY_PERIODS; ++period) {
      if (lastDashboardSnapshot.energyPeriodValid[period]) energyRanges |= 1U << period;
      if (lastDashboardSnapshot.periodValid[period]) temperatureRanges |= 1U << period;
      for (float sample : lastDashboardSnapshot.solarHistory[period]) {
        if (isfinite(sample)) {
          solarRanges |= 1U << period;
          break;
        }
      }
      const auto &history = lastDashboardSnapshot.pumpHistory[historyPump][period];
      for (int slot = 0; slot < HISTORY_POINTS; ++slot) {
        if (isfinite(history.supply[slot]) || isfinite(history.returnTemperature[slot]))
          pumpRanges |= 1U << period;
      }
    }
  }
  output.printf("PANEL STATE %s %d %d %u %u %u %u %d\n", name, historyPump, historyPeriod,
                energyRanges, pumpRanges, temperatureRanges, solarRanges, haveDashboardSnapshot);
}
#endif
