#include "Display.h"

#if !defined(BOARD_JC3248W535)
#include <Adafruit_CST8XX.h>
#include <Adafruit_PCF8574.h>
#endif
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <SPI.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#include <cstring>

#include <lvgl.h>

#include "BoardConfig.h"

namespace {
#if defined(BOARD_JC3248W535)
constexpr uint32_t LCD_SPI_FREQ = 32000000;
#else
constexpr uint32_t LCD_SPI_FREQ = 80000000;
#ifdef PANEL_MATTER_LIGHTING
constexpr uint16_t LVGL_BUF_LINES = 16;
#else
constexpr uint16_t LVGL_BUF_LINES = 40;
#endif
#endif

#if defined(BOARD_JC3248W535)
Arduino_DataBus *bus = new Arduino_ESP32QSPI(
    LCD_QSPI_CS_PIN, LCD_QSPI_CLK_PIN, LCD_QSPI_D0_PIN, LCD_QSPI_D1_PIN,
    LCD_QSPI_D2_PIN, LCD_QSPI_D3_PIN);
Arduino_GFX *gfx = new Arduino_AXS15231B(
    bus, GFX_NOT_DEFINED, 0, false, LCD_H_RES, LCD_V_RES,
    0, 0, 0, 0, axs15231b_320480_type1_init_operations,
    sizeof(axs15231b_320480_type1_init_operations));
#else
Arduino_DataBus *bus = new Arduino_HWSPI(
    LCD_DC_PIN, LCD_CS_PIN, LCD_SCLK_PIN, LCD_MOSI_PIN, LCD_MISO_PIN, &SPI, true);
Arduino_GFX *gfx = new Arduino_ST7796(
    bus, GFX_NOT_DEFINED, 0, false, LCD_H_RES, LCD_V_RES);
Adafruit_CST8XX touch;
Adafruit_PCF8574 ioExpander;
#endif

lv_disp_draw_buf_t drawBuffer;
lv_disp_drv_t displayDriver;
#if defined(BOARD_JC3248W535)
lv_color_t *pixelBuffer = nullptr;
#else
lv_color_t pixelBuffer[LCD_H_RES * LVGL_BUF_LINES];
#ifdef PANEL_MATTER_LIGHTING
lv_color_t *screenshotBuffer = nullptr;
#endif
#endif
volatile int pendingSwipe = 0;
uint8_t requestedBrightness = 100;
bool screenSleeping = false;
bool wakeTouchHeld = false;

void applyBacklight() {
  // A small quadratic curve gives the slider a more natural visual response.
  const uint32_t duty = static_cast<uint32_t>(requestedBrightness) *
                        requestedBrightness * 255U / 10000U;
  analogWrite(LCD_BL_PIN, screenSleeping ? 0 : constrain(static_cast<int>(duty), 1, 255));
}

void wakeScreen() {
  screenSleeping = false;
  applyBacklight();
}

#ifdef PANEL_MATTER_LIGHTING
lv_point_t usbTapPoint{};
uint32_t usbTapUntil = 0;
bool usbTapActive = false;
bool suppressSwipe = false;
#endif

#if !defined(BOARD_JC3248W535)
void setExpanderPin(uint8_t pin, bool level) {
  static uint8_t state = 0xFF;
  if (level) state |= (1U << pin);
  else state &= ~(1U << pin);
  ioExpander.digitalWriteByte(state);
}

void resetLcd() {
  if (!ioExpander.begin(PCF8574_ADDR, &Wire)) {
    Serial.println("[display] PCF8574 not found");
    return;
  }
  ioExpander.digitalWriteByte(0xFF);
  delay(20);
  setExpanderPin(PCF8574_PIN_LCD_RST, false);
  delay(120);
  setExpanderPin(PCF8574_PIN_LCD_RST, true);
  delay(120);
}
#endif

void flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *colors) {
#if defined(BOARD_JC3248W535)
  // The AXS15231B QSPI mode requires complete frames starting at row zero.
  gfx->draw16bitRGBBitmap(0, 0, reinterpret_cast<uint16_t *>(&colors->full),
                          LCD_H_RES, LCD_V_RES);
#else
  const uint32_t width = area->x2 - area->x1 + 1;
  const uint32_t height = area->y2 - area->y1 + 1;
#ifdef PANEL_MATTER_LIGHTING
  if (screenshotBuffer) {
    for (uint32_t row = 0; row < height; ++row) {
      auto *destination = screenshotBuffer + (area->y1 + row) * LCD_H_RES + area->x1;
      std::memcpy(destination, colors + row * width, width * sizeof(lv_color_t));
    }
  }
#endif
  gfx->draw16bitRGBBitmap(area->x1, area->y1,
                          reinterpret_cast<uint16_t *>(&colors->full), width, height);
#endif
  lv_disp_flush_ready(drv);
}

#if defined(BOARD_JC3248W535)
bool readAxsTouch(int16_t &x, int16_t &y) {
  static const uint8_t command[11] = {
      0xB5, 0xAB, 0xA5, 0x5A, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00};
  uint8_t data[8] = {};
  Wire.beginTransmission(AXS15231B_TOUCH_ADDR);
  Wire.write(command, sizeof(command));
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(AXS15231B_TOUCH_ADDR, static_cast<uint8_t>(sizeof(data))) !=
      sizeof(data)) return false;
  for (uint8_t &value : data) value = Wire.read();
  if (data[0] == 0xFF || data[1] == 0 || data[1] > 1) return false;
  x = ((data[2] & 0x0F) << 8) | data[3];
  y = ((data[4] & 0x0F) << 8) | data[5];
  return x >= 0 && x < LCD_H_RES && y >= 0 && y < LCD_V_RES;
}
#endif

void readTouch(lv_indev_drv_t *, lv_indev_data_t *data) {
#ifdef PANEL_MATTER_LIGHTING
  if (usbTapActive) {
    data->point = usbTapPoint;
    usbTapActive = static_cast<int32_t>(usbTapUntil - millis()) > 0;
    data->state = usbTapActive ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
    return;
  }
#endif
  static int16_t lastX = 0;
  static int16_t lastY = 0;
  static int16_t startX = 0;
  static int16_t startY = 0;
  static bool wasPressed = false;
#if defined(BOARD_JC3248W535)
  static uint32_t lastTouchSeenMs = 0;
  constexpr uint32_t RELEASE_DEBOUNCE_MS = 150;
  const uint32_t now = millis();
  int16_t touchX = 0;
  int16_t touchY = 0;
  if (readAxsTouch(touchX, touchY)) {
    lastTouchSeenMs = now;
    lastX = touchX;
    lastY = touchY;
#else
  if (touch.touched()) {
    const CST_TS_Point point = touch.getPoint();
    lastX = constrain(point.x, 0, static_cast<int16_t>(LCD_H_RES - 1));
    lastY = constrain(point.y, 0, static_cast<int16_t>(LCD_V_RES - 1));
#endif
    if (screenSleeping) {
      wakeScreen();
      wakeTouchHeld = true;
    }
    if (wakeTouchHeld) {
      data->state = LV_INDEV_STATE_REL;
      data->point = {lastX, lastY};
      return;
    }
    if (!wasPressed) {
#ifdef PANEL_MATTER_LIGHTING
      suppressSwipe = false;
#endif
      startX = lastX;
      startY = lastY;
      wasPressed = true;
    }
    data->state = LV_INDEV_STATE_PR;
  } else {
    if (wakeTouchHeld) {
#if defined(BOARD_JC3248W535)
      // Treat the controller's short report gaps as part of the wake touch.
      if (now - lastTouchSeenMs < RELEASE_DEBOUNCE_MS) {
        data->state = LV_INDEV_STATE_REL;
        data->point = {lastX, lastY};
        return;
      }
#endif
      wakeTouchHeld = false;
    }
#if defined(BOARD_JC3248W535)
    // This controller occasionally misses one or more polls while a finger is
    // still down. Do not turn those short gaps into separate swipe gestures.
    if (wasPressed && now - lastTouchSeenMs < RELEASE_DEBOUNCE_MS) {
      data->state = LV_INDEV_STATE_PR;
      data->point.x = lastX;
      data->point.y = lastY;
      return;
    }
#endif
    if (wasPressed) {
      const int dx = lastX - startX;
      const int dy = lastY - startY;
      if (abs(dx) >= 58 && abs(dx) > abs(dy) * 2
#ifdef PANEL_MATTER_LIGHTING
          && !suppressSwipe
#endif
      ) {
        if (pendingSwipe == 0) pendingSwipe = dx < 0 ? 1 : -1;
      }
      wasPressed = false;
    }
    data->state = LV_INDEV_STATE_REL;
  }
  data->point.x = lastX;
  data->point.y = lastY;
}
}  // namespace

void displayBegin() {
  Wire.begin(NEXTION_IIC_SDA_PIN, NEXTION_IIC_SCL_PIN, 400000);
#if !defined(BOARD_JC3248W535)
  resetLcd();
#endif

  if (!gfx->begin(LCD_SPI_FREQ)) {
    Serial.println("[display] display init failed");
  }
  // Exact transform produced by the official portrait example configuration.
  gfx->setRotation(0);
  gfx->fillScreen(RGB565_BLACK);
  pinMode(LCD_BL_PIN, OUTPUT);
  applyBacklight();

#if !defined(BOARD_JC3248W535)
  if (!touch.begin(&Wire, CST826_ADDR)) {
    Serial.println("[display] CST826 touch init warning");
  }
#else
  Wire.beginTransmission(AXS15231B_TOUCH_ADDR);
  if (Wire.endTransmission() != 0) {
    Serial.println("[display] AXS15231B touch init warning");
  }
#endif

  lv_init();
#if defined(BOARD_JC3248W535)
  pixelBuffer = static_cast<lv_color_t *>(
      heap_caps_aligned_alloc(16, LCD_H_RES * LCD_V_RES * sizeof(lv_color_t),
                              MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!pixelBuffer) {
    Serial.println("[display] full-screen PSRAM allocation failed");
    abort();
  }
  lv_disp_draw_buf_init(&drawBuffer, pixelBuffer, nullptr, LCD_H_RES * LCD_V_RES);
#else
#ifdef PANEL_MATTER_LIGHTING
  screenshotBuffer = static_cast<lv_color_t *>(
      heap_caps_calloc(LCD_H_RES * LCD_V_RES, sizeof(lv_color_t),
                       MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!screenshotBuffer) Serial.println("[display] Screenshot buffer allocation failed");
#endif
  lv_disp_draw_buf_init(&drawBuffer, pixelBuffer, nullptr,
                        LCD_H_RES * LVGL_BUF_LINES);
#endif
  lv_disp_drv_init(&displayDriver);
  displayDriver.hor_res = LCD_H_RES;
  displayDriver.ver_res = LCD_V_RES;
  displayDriver.flush_cb = flush;
  displayDriver.draw_buf = &drawBuffer;
#if defined(BOARD_JC3248W535)
  displayDriver.full_refresh = 1;
#endif
  lv_disp_drv_register(&displayDriver);

  static lv_indev_drv_t inputDriver;
  lv_indev_drv_init(&inputDriver);
  inputDriver.type = LV_INDEV_TYPE_POINTER;
  inputDriver.read_cb = readTouch;
  lv_indev_drv_register(&inputDriver);
}

void displayLoop() {
  static uint32_t lastMs = millis();
  const uint32_t now = millis();
  lv_tick_inc(now - lastMs);
  lastMs = now;
  lv_timer_handler();
}

#ifdef PANEL_MATTER_LIGHTING
void displaySuppressSwipe() { suppressSwipe = true; }

void displayUsbTap(int x, int y) {
  if (x < 0 || x >= LCD_H_RES || y < 0 || y >= LCD_V_RES) return;
  if (screenSleeping) {
    wakeScreen();
    return;
  }
  usbTapPoint.x = x;
  usbTapPoint.y = y;
  usbTapUntil = millis() + 85;
  usbTapActive = true;
}
#endif

int displayTakeSwipe() {
  const int swipe = pendingSwipe;
  pendingSwipe = 0;
  return swipe;
}

void displaySetBrightness(uint8_t percent) {
  percent = constrain(percent, 1, 100);
  if (percent == requestedBrightness) return;
  requestedBrightness = percent;
  if (!screenSleeping) applyBacklight();
}

void displaySleep() {
  screenSleeping = true;
  pendingSwipe = 0;
  applyBacklight();
}

size_t displayScreenshotSize() {
#if defined(BOARD_JC3248W535)
  if (!pixelBuffer) return 0;
#elif defined(PANEL_MATTER_LIGHTING)
  if (!screenshotBuffer) return 0;
#endif
#if defined(BOARD_JC3248W535) || defined(PANEL_MATTER_LIGHTING)
  return strlen("P6\n320 480\n255\n") + LCD_H_RES * LCD_V_RES * 3U;
#else
  return 0;
#endif
}

bool displayWriteScreenshot(Print &output) {
#if defined(BOARD_JC3248W535)
  const lv_color_t *frame = pixelBuffer;
#elif defined(PANEL_MATTER_LIGHTING)
  const lv_color_t *frame = screenshotBuffer;
#endif
#if defined(BOARD_JC3248W535) || defined(PANEL_MATTER_LIGHTING)
  if (!frame) return false;
  output.print("P6\n320 480\n255\n");
  uint8_t row[LCD_H_RES * 3];
  for (int y = 0; y < LCD_V_RES; ++y) {
    for (int x = 0; x < LCD_H_RES; ++x) {
      const uint16_t pixel = frame[y * LCD_H_RES + x].full;
      row[x * 3] = ((pixel >> 11) & 0x1F) * 255 / 31;
      row[x * 3 + 1] = ((pixel >> 5) & 0x3F) * 255 / 63;
      row[x * 3 + 2] = (pixel & 0x1F) * 255 / 31;
    }
    if (output.write(row, sizeof(row)) != sizeof(row)) return false;
  }
  return true;
#else
  (void)output;
  return false;
#endif
}
