#pragma once

#include <Arduino.h>

constexpr int TEMPERATURE_PERIOD_COUNT = 5;
constexpr int TEMPERATURE_POINTS = 12;

struct DashboardSnapshot {
  bool insideValid = false;
  bool outsideValid = false;
  bool periodValid[TEMPERATURE_PERIOD_COUNT] = {};
  bool energyPeriodValid[TEMPERATURE_PERIOD_COUNT] = {};
  bool powerValid = false;
  bool forecastValid = false;
  float inside = NAN;
  float outside = NAN;
  float powerNow = NAN;
  float insideHistory[TEMPERATURE_PERIOD_COUNT][TEMPERATURE_POINTS] = {};
  float outsideHistory[TEMPERATURE_PERIOD_COUNT][TEMPERATURE_POINTS] = {};
  float energyHistory[TEMPERATURE_PERIOD_COUNT][TEMPERATURE_POINTS] = {};
  char forecast[24] = "Geen data";
  float forecastMax = NAN;
  float forecastMin = NAN;
  time_t sunrise = 0;
  time_t sunset = 0;
};

void dashboardDataBegin();
void dashboardDataLoop();
bool dashboardDataTake(DashboardSnapshot &snapshot);
