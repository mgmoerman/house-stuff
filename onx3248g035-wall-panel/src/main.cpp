#include <Arduino.h>
#include <esp_system.h>

#include "Display.h"
#include "DashboardData.h"
#include "Connectivity.h"
#include "Sensors.h"
#include "Settings.h"
#include "RemoteManagement.h"
#include "Ui.h"
#ifdef PANEL_MATTER_LIGHTING
#include "Lighting.h"
#include <esp_heap_caps.h>
#include <esp_log.h>
#endif

namespace {
constexpr uint32_t UPLOAD_INTERVAL_MS = 60000;
uint32_t lastUploadMs = 0;
#ifdef PANEL_MATTER_LIGHTING
void checkUsbDiagnostics() {
  static char command[24]{};
  static size_t length = 0;
  while (Serial.available()) {
    const int character = Serial.read();
    if (character != '\r' && character != '\n') {
      if (length + 1 < sizeof(command)) command[length++] = character;
      continue;
    }
    if (!length) continue;
    command[length] = '\0';
    length = 0;
    if (!strcmp(command, "panel lights")) {
      static PanelLight lights[16];
      const size_t count = lightingSnapshot(lights, 16);
      Serial.printf("PANEL LIGHTS %u\n", static_cast<unsigned>(count));
      for (size_t i = 0; i < count; ++i)
        Serial.printf("%s | %s\n", lights[i].name, lights[i].on ? "Aan" : "Uit");
    } else if (!strncmp(command, "panel page ", 11) && command[12] == '\0' &&
               command[11] >= '0' && command[11] <= '7') {
      uiShowPageForTest(command[11] - '0');
    } else if (!strcmp(command, "panel state")) {
      uiPrintStateForTest(Serial);
    } else if (!strcmp(command, "panel swipe left")) {
      uiHandleSwipe(1);
    } else if (!strcmp(command, "panel swipe right")) {
      uiHandleSwipe(-1);
    } else if (!strncmp(command, "panel tap ", 10)) {
      int x = 0;
      int y = 0;
      if (sscanf(command + 10, "%d %d", &x, &y) == 2) displayUsbTap(x, y);
    } else if (!strcmp(command, "panel snapshot")) {
      esp_log_level_set("*", ESP_LOG_NONE);
      Serial.printf("PANEL FRAME %u\n", static_cast<unsigned>(displayScreenshotSize()));
      displayWriteScreenshot(Serial);
      Serial.flush();
      esp_log_level_set("*", ESP_LOG_INFO);
    }
  }
}
#endif
}

void setup() {
#ifdef PANEL_MATTER_LIGHTING
  heap_caps_malloc_extmem_enable(1024);
#endif
  Serial.begin(115200);
  delay(300);
  Serial.println("\nONX3248G035 Warm Natural wall panel");
  Serial.printf("[boot] reset reason code: %d\n", static_cast<int>(esp_reset_reason()));
  settingsBegin();
  dashboardDataBegin();
  displayBegin();
  uiBegin();
  sensorsBegin();
  networkBegin();
  remoteManagementBegin();
}

void loop() {
  displayLoop();
  uiHandleSwipe(displayTakeSwipe());
  sensorsLoop();
  networkLoop();
#ifdef PANEL_MATTER_LIGHTING
  static bool lightingStarted = false;
  if (!lightingStarted && networkConnected()) {
    lightingStarted = true;
    lightingBegin();
  }
  lightingLoop();
  checkUsbDiagnostics();
#endif
  dashboardDataLoop();
  remoteManagementLoop();

  const float temperature = livingRoomTemperature();
  if (livingRoomTemperatureValid()) uiSetLivingRoomTemperature(temperature, true);
  uiSetNetworkConnected(networkConnected());
  static DashboardSnapshot dashboard;
  if (dashboardDataTake(dashboard)) uiSetDashboardData(dashboard);
  uiLoop();

  const uint32_t now = millis();
  if (now - lastUploadMs >= UPLOAD_INTERVAL_MS) {
    lastUploadMs = now;
    if (livingRoomTemperatureValid()) uploadLivingRoomTemperature(temperature);
  }
  delay(5);
}
