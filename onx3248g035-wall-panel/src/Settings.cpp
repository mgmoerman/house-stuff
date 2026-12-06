#include "Settings.h"

#include <Preferences.h>

#include "AppConfig.h"

namespace {
Preferences preferences;
RuntimeSettings current;

String readString(const char *key, const char *fallback) {
  return preferences.getString(key, fallback);
}
}  // namespace

bool isAllowedOneWireGpio(int gpio) {
  // These signals are exposed on the 24-pin expansion connection. They are
  // only safe while their alternate UART/audio/camera function is unused.
  constexpr int allowed[] = {-1, 12, 13, 14, 15, 16, 17, 18, 21};
  for (int candidate : allowed) {
    if (candidate == gpio) return true;
  }
  return false;
}

void settingsBegin() {
  preferences.begin("wall-panel", false);
  const int storedGpio = preferences.getChar("ow_gpio", -1);
  current.oneWireGpio = isAllowedOneWireGpio(storedGpio) ? storedGpio : -1;
  current.wifiSsid = readString("wifi_ssid", WIFI_SSID);
  current.wifiPassword = readString("wifi_pw", WIFI_PASSWORD);
  if (current.wifiSsid.isEmpty() && WIFI_SSID[0] != '\0') {
    current.wifiSsid = WIFI_SSID;
    current.wifiPassword = WIFI_PASSWORD;
    preferences.putString("wifi_ssid", current.wifiSsid);
    preferences.putString("wifi_pw", current.wifiPassword);
  }
  current.influxBaseUrl = readString("if_url", INFLUX_BASE_URL);
  current.influxOrg = readString("if_org", INFLUX_ORG);
  current.influxBucket = readString("if_bucket", INFLUX_BUCKET);
  current.influxToken = readString("if_token", INFLUX_TOKEN);
  if (current.influxToken.isEmpty() && INFLUX_TOKEN[0] != '\0') {
    current.influxToken = INFLUX_TOKEN;
    preferences.putString("if_token", current.influxToken);
  }
  current.remoteAdminPassword = readString("admin_pw", REMOTE_ADMIN_PASSWORD);
  if (current.remoteAdminPassword.isEmpty() && REMOTE_ADMIN_PASSWORD[0] != '\0') {
    current.remoteAdminPassword = REMOTE_ADMIN_PASSWORD;
    preferences.putString("admin_pw", current.remoteAdminPassword);
  }
  current.dayBrightness = constrain(preferences.getUChar("bright_day", 100), 5, 100);
  current.nightBrightness = constrain(preferences.getUChar("bright_night", 25), 1, 100);
  current.automaticDayNight = preferences.getBool("daynight_auto", true);
  current.manualNightMode = preferences.getBool("night_manual", false);

  const char *defaultBucket[CHART_COUNT] = {
      "home", "heatpump_woonkamer", "heatpump_overige_ruimtes", "heatpump_woonkamer",
      "energy", "home"};
  const char *defaultMeasurement[CHART_COUNT] = {
      "temperature", "heatpump_telemetry", "heatpump_telemetry", "heatpump_telemetry",
      "power", "power"};
  const char *defaultField[CHART_COUNT] = {
      "value", "supply_c", "supply_c", "supply_c", "power_kw", "value"};
  const char *defaultLocation[CHART_COUNT] = {
      "woonkamer", "woonkamer", "overige_ruimtes", "woonkamer", "", "growatt-8kw"};
  for (int i = 0; i < CHART_COUNT; ++i) {
    char key[12];
    snprintf(key, sizeof(key), "c%d_bucket", i);
    current.charts[i].bucket = readString(key, defaultBucket[i]);
    snprintf(key, sizeof(key), "c%d_measure", i);
    current.charts[i].measurement = readString(key, defaultMeasurement[i]);
    snprintf(key, sizeof(key), "c%d_field", i);
    current.charts[i].field = readString(key, defaultField[i]);
    snprintf(key, sizeof(key), "c%d_loc", i);
    current.charts[i].location = readString(key, defaultLocation[i]);
  }
}

RuntimeSettings &settings() { return current; }

void settingsSave() {
  preferences.putChar("ow_gpio", current.oneWireGpio);
  preferences.putString("wifi_ssid", current.wifiSsid);
  preferences.putString("wifi_pw", current.wifiPassword);
  preferences.putString("if_url", current.influxBaseUrl);
  preferences.putString("if_org", current.influxOrg);
  preferences.putString("if_bucket", current.influxBucket);
  preferences.putString("if_token", current.influxToken);
  preferences.putString("admin_pw", current.remoteAdminPassword);
  preferences.putUChar("bright_day", current.dayBrightness);
  preferences.putUChar("bright_night", current.nightBrightness);
  preferences.putBool("daynight_auto", current.automaticDayNight);
  preferences.putBool("night_manual", current.manualNightMode);
  for (int i = 0; i < CHART_COUNT; ++i) {
    char key[12];
    snprintf(key, sizeof(key), "c%d_bucket", i);
    preferences.putString(key, current.charts[i].bucket);
    snprintf(key, sizeof(key), "c%d_measure", i);
    preferences.putString(key, current.charts[i].measurement);
    snprintf(key, sizeof(key), "c%d_field", i);
    preferences.putString(key, current.charts[i].field);
    snprintf(key, sizeof(key), "c%d_loc", i);
    preferences.putString(key, current.charts[i].location);
  }
}
