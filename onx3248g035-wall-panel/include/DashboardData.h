#pragma once

#include <Arduino.h>

constexpr int HISTORY_PERIODS = 4;
constexpr int HISTORY_POINTS = 24;
constexpr const char *HISTORY_RANGES[HISTORY_PERIODS] = {"3h", "24h", "7d", "30d"};
constexpr const char *HISTORY_WINDOWS[HISTORY_PERIODS] = {"450s", "1h", "7h", "30h"};

constexpr int WEATHER_HOUR_COUNT = 6;
constexpr int WEATHER_DAY_COUNT = 5;

struct HourlyWeather {
  time_t time = 0;
  int code = -1;
  float temperature = NAN;
  int rainChance = -1;
};

struct DailyWeather {
  time_t date = 0;
  int code = -1;
  float high = NAN;
  float low = NAN;
  int rainChance = -1;
  float rainAmount = NAN;
};

constexpr int HEAT_PUMP_COUNT = 2;
constexpr float HEAT_PUMP_ACTIVE_WATTS = 300.0F;

struct HeatPumpReading {
  float supply = NAN;
  float returnTemperature = NAN;
  float delta = NAN;
  float watts = NAN;

  bool active() const { return isfinite(watts) && watts > HEAT_PUMP_ACTIVE_WATTS; }
};

struct PumpHistory {
  float supply[HISTORY_POINTS];
  float returnTemperature[HISTORY_POINTS];
};

struct DashboardSnapshot {
  HeatPumpReading heatPumps[HEAT_PUMP_COUNT];
  PumpHistory pumpHistory[HEAT_PUMP_COUNT][HISTORY_PERIODS];
  bool insideValid = false;
  bool outsideValid = false;
  bool periodValid[HISTORY_PERIODS] = {};
  bool energyPeriodValid[HISTORY_PERIODS] = {};
  bool pumpEnergyHistory[HISTORY_PERIODS] = {};
  bool powerValid = false;
  bool forecastValid = false;
  float inside = NAN;
  float outside = NAN;
  float powerNow = NAN;
  float insideHistory[HISTORY_PERIODS][HISTORY_POINTS] = {};
  float outsideHistory[HISTORY_PERIODS][HISTORY_POINTS] = {};
  float energyHistory[HISTORY_PERIODS][HISTORY_POINTS] = {};
  char forecast[24] = "Geen data";
  float forecastMax = NAN;
  float forecastMin = NAN;
  int forecastCode = -1;
  float forecastTemperature = NAN;
  float feelsLike = NAN;
  int humidity = -1;
  float windSpeed = NAN;
  HourlyWeather weatherHours[WEATHER_HOUR_COUNT];
  DailyWeather weatherDays[WEATHER_DAY_COUNT];
  time_t sunrise = 0;
  time_t sunset = 0;
};

const char *forecastCondition(int code);
void dashboardDataBegin();
void dashboardDataLoop();
bool dashboardDataTake(DashboardSnapshot &snapshot);
