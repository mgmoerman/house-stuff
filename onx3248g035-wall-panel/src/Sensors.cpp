#include "Sensors.h"

#include <Arduino.h>
#include <DallasTemperature.h>
#include <OneWire.h>

#include "BoardConfig.h"
#include "Settings.h"

namespace {
OneWire *oneWire = nullptr;
DallasTemperature *ds18b20 = nullptr;
float currentTemperature = NAN;
uint32_t lastRequestMs = 0;
bool conversionPending = false;
int8_t activeGpio = -1;
constexpr uint32_t SAMPLE_INTERVAL_MS = 10000;
constexpr uint32_t CONVERSION_TIME_MS = 800;
}  // namespace

void sensorsBegin() {
  activeGpio = settings().oneWireGpio;
  if (activeGpio < 0) {
    Serial.println("[sensor] DS18B20 disabled: choose a confirmed free GPIO first");
    return;
  }
  oneWire = new OneWire(activeGpio);
  ds18b20 = new DallasTemperature(oneWire);
  ds18b20->begin();
  ds18b20->setWaitForConversion(false);
  ds18b20->requestTemperatures();
  conversionPending = true;
  lastRequestMs = millis();
}

void sensorsReconfigure() {
  if (ds18b20) delete ds18b20;
  if (oneWire) delete oneWire;
  ds18b20 = nullptr;
  oneWire = nullptr;
  currentTemperature = NAN;
  conversionPending = false;
  sensorsBegin();
}

void sensorsLoop() {
  if (!ds18b20) return;
  const uint32_t now = millis();
  if (conversionPending && now - lastRequestMs >= CONVERSION_TIME_MS) {
    const float value = ds18b20->getTempCByIndex(0);
    if (value > -55.0F && value < 125.0F) currentTemperature = value;
    conversionPending = false;
  }
  if (!conversionPending && now - lastRequestMs >= SAMPLE_INTERVAL_MS) {
    ds18b20->requestTemperatures();
    conversionPending = true;
    lastRequestMs = now;
  }
}

float livingRoomTemperature() {
  // Demo value keeps the UI useful before the physical sensor is attached.
  return isnan(currentTemperature) ? 21.2F : currentTemperature;
}

bool livingRoomTemperatureValid() { return !isnan(currentTemperature); }
