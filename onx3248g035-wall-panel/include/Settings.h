#pragma once

#include <Arduino.h>

enum ChartId : uint8_t {
  CHART_HOME_TEMPERATURE = 0,
  CHART_LIVING_HEATPUMP = 1,
  CHART_OTHER_HEATPUMP = 2,
  CHART_HEATPUMP_HISTORY = 3,
  CHART_ENERGY_HISTORY = 4,
  CHART_SOLAR = 5,
  CHART_COUNT = 6
};

struct ChartSource {
  String bucket;
  String measurement;
  String field;
  String location;
};

struct RuntimeSettings {
  int8_t oneWireGpio;
  String wifiSsid;
  String wifiPassword;
  String influxBaseUrl;
  String influxOrg;
  String influxBucket;
  String influxToken;
  String remoteAdminPassword;
  uint8_t dayBrightness;
  uint8_t nightBrightness;
  bool automaticDayNight;
  bool manualNightMode;
  ChartSource charts[CHART_COUNT];
};

void settingsBegin();
RuntimeSettings &settings();
void settingsSave();
bool isAllowedOneWireGpio(int gpio);
