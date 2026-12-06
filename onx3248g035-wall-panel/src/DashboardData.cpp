#include "DashboardData.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#ifdef PANEL_MATTER_LIGHTING
#include <esp_heap_caps.h>
#include <freertos/idf_additions.h>
#endif

#include "Settings.h"

const char *forecastCondition(int code) {
  if (code == 0) return "Helder";
  if (code == 1 || code == 2) return "Licht bewolkt";
  if (code == 3) return "Bewolkt";
  if (code == 45 || code == 48) return "Mist";
  if (code >= 51 && code <= 57) return "Motregen";
  if (code == 65 || code == 67 || code == 82) return "Zware regen";
  if (code >= 61 && code <= 67) return "Regen";
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return "Sneeuw";
  if (code == 80 || code == 81) return "Regenbuien";
  if (code >= 95) return "Onweer";
  return "Geen data";
}

namespace {
constexpr uint32_t REFRESH_MS = 5UL * 60UL * 1000UL;
constexpr uint32_t START_RETRY_MS = 5000;
DashboardSnapshot latest;
portMUX_TYPE dataMux = portMUX_INITIALIZER_UNLOCKED;
volatile bool workerRunning = false;
volatile bool newData = false;
TaskHandle_t worker = nullptr;
uint32_t lastStartMs = 0;

String quoteFlux(const String &value) {
  String escaped = value;
  escaped.replace("\\", "\\\\");
  escaped.replace("\"", "\\\"");
  return "\"" + escaped + "\"";
}

bool influxQuery(const String &flux, String &csv) {
  const RuntimeSettings &config = settings();
  if (config.influxBaseUrl.isEmpty() || config.influxToken.isEmpty()) return false;
  WiFiClientSecure client;
  HTTPClient http;
  client.setInsecure();
  http.setConnectTimeout(1200);
  http.setTimeout(1800);
  const String url = config.influxBaseUrl + "/api/v2/query?org=" + config.influxOrg;
  if (!http.begin(client, url)) return false;
  http.addHeader("Authorization", "Token " + config.influxToken);
  http.addHeader("Content-Type", "application/vnd.flux");
  http.addHeader("Accept", "application/csv");
  const int status = http.POST(flux);
  Serial.printf("[dashboard] Influx query status %d\n", status);
  if (status == 200) csv = http.getString();
  http.end();
  return status == 200;
}

int csvColumn(const String &line, const char *name) {
  int column = 0;
  int start = 0;
  while (start <= static_cast<int>(line.length())) {
    int end = line.indexOf(',', start);
    if (end < 0) end = line.length();
    if (line.substring(start, end) == name) return column;
    start = end + 1;
    ++column;
  }
  return -1;
}

String csvValue(const String &line, int wanted) {
  int column = 0;
  int start = 0;
  while (start <= static_cast<int>(line.length())) {
    int end = line.indexOf(',', start);
    if (end < 0) end = line.length();
    if (column == wanted) return line.substring(start, end);
    start = end + 1;
    ++column;
  }
  return String();
}

int parseValues(const String &csv, float *values, int maximum) {
  int valueColumn = -1;
  int count = 0;
  int start = 0;
  while (start < static_cast<int>(csv.length())) {
    int end = csv.indexOf('\n', start);
    if (end < 0) end = csv.length();
    String line = csv.substring(start, end);
    line.trim();
    start = end + 1;
    if (line.isEmpty() || line[0] == '#') continue;
    if (line.indexOf("_value") >= 0) {
      valueColumn = csvColumn(line, "_value");
      continue;
    }
    if (valueColumn < 0 || count >= maximum) continue;
    const String raw = csvValue(line, valueColumn);
    if (!raw.isEmpty()) values[count++] = raw.toFloat();
  }
  return count;
}

bool readSeries(const ChartSource &source, const char *sensor, const char *range,
                const char *window, float *values, int maximum) {
  for (int i = 0; i < maximum; ++i) values[i] = NAN;
  const String bucket = source.bucket.isEmpty() ? settings().influxBucket : source.bucket;
  String flux = "from(bucket: " + quoteFlux(bucket) + ")\n";
  flux += "  |> range(start: -" + String(range) + ")\n";
  flux += "  |> filter(fn: (r) => r._measurement == " + quoteFlux(source.measurement) + ")\n";
  flux += "  |> filter(fn: (r) => r._field == " + quoteFlux(source.field) + ")\n";
  if (*sensor != '\0') {
    flux += "  |> filter(fn: (r) => r.sensor == " + quoteFlux(sensor) + ")\n";
  }
  if (window) {
    flux += "  |> aggregateWindow(every: " + String(window) +
            ", fn: mean, createEmpty: false)\n";
  } else {
    flux += "  |> last()\n";
  }
  String csv;
  if (!influxQuery(flux, csv)) return false;
  const int count = parseValues(csv, values, maximum);
  if (window && count > 0 && count < maximum) {
    const int offset = maximum - count;
    for (int i = count - 1; i >= 0; --i) values[i + offset] = values[i];
    for (int i = 0; i < offset; ++i) values[i] = NAN;
  }
  return window ? count > 0 : count == 1;
}

bool readTemperatureSeries(const char *sensor, const char *range, const char *window,
                           float *values, int maximum) {
  const ChartSource &source = settings().charts[CHART_HOME_TEMPERATURE];
  return readSeries(source, sensor, range, window, values, maximum);
}

bool readEnergySeries(const char *range, const char *window, float *values,
                      int maximum) {
  const ChartSource &source = settings().charts[CHART_ENERGY_HISTORY];
  if (source.measurement.isEmpty() || source.field.isEmpty()) {
    for (int i = 0; i < maximum; ++i) values[i] = NAN;
    return false;
  }
  return readSeries(source, source.location.c_str(), range, window, values, maximum);
}

bool readForecast(DashboardSnapshot &snapshot) {
  WiFiClientSecure client;
  HTTPClient http;
  client.setInsecure();
  http.setConnectTimeout(1200);
  http.setTimeout(1800);
  const char *url = "https://api.open-meteo.com/v1/forecast?latitude=52.450&longitude=5.850"
      "&current=temperature_2m,apparent_temperature,relative_humidity_2m,wind_speed_10m,weather_code"
      "&hourly=temperature_2m,precipitation_probability,weather_code"
      "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,"
      "precipitation_sum,sunrise,sunset&timeformat=unixtime&timezone=Europe%2FAmsterdam"
      "&forecast_days=6&forecast_hours=6";
  if (!http.begin(client, url)) return false;
  const int status = http.GET();
  Serial.printf("[dashboard] weather status %d\n", status);
  if (status != 200) {
    http.end();
    return false;
  }
  JsonDocument doc;
  const DeserializationError error = deserializeJson(doc, http.getString());
  http.end();
  if (error) return false;
  const JsonObjectConst current = doc["current"];
  const JsonObjectConst hourly = doc["hourly"];
  const JsonObjectConst daily = doc["daily"];
  snapshot.forecastCode = current["weather_code"] | -1;
  snapshot.forecastTemperature = current["temperature_2m"] | NAN;
  snapshot.feelsLike = current["apparent_temperature"] | NAN;
  snapshot.humidity = current["relative_humidity_2m"] | -1;
  snapshot.windSpeed = current["wind_speed_10m"] | NAN;
  snapshot.forecastMax = daily["temperature_2m_max"][0] | NAN;
  snapshot.forecastMin = daily["temperature_2m_min"][0] | NAN;
  snapshot.sunrise = daily["sunrise"][0] | 0;
  snapshot.sunset = daily["sunset"][0] | 0;
  snprintf(snapshot.forecast, sizeof(snapshot.forecast), "%s",
           forecastCondition(snapshot.forecastCode));

  for (int i = 0; i < WEATHER_HOUR_COUNT; ++i) {
    auto &hour = snapshot.weatherHours[i];
    hour.time = hourly["time"][i] | 0;
    hour.code = hourly["weather_code"][i] | -1;
    hour.temperature = hourly["temperature_2m"][i] | NAN;
    hour.rainChance = hourly["precipitation_probability"][i] | -1;
  }
  for (int i = 0; i < WEATHER_DAY_COUNT; ++i) {
    const int nextDay = i + 1;
    auto &day = snapshot.weatherDays[i];
    day.date = daily["time"][nextDay] | 0;
    day.code = daily["weather_code"][nextDay] | -1;
    day.high = daily["temperature_2m_max"][nextDay] | NAN;
    day.low = daily["temperature_2m_min"][nextDay] | NAN;
    day.rainChance = daily["precipitation_probability_max"][nextDay] | -1;
    day.rainAmount = daily["precipitation_sum"][nextDay] | NAN;
  }
  return snapshot.forecastCode >= 0 && !isnan(snapshot.forecastMax) && !isnan(snapshot.forecastMin);
}

template <typename ReadValue>
void readPumpRows(const String &flux, ReadValue readValue) {
  String csv;
  if (!influxQuery(flux, csv)) return;

  int sensorColumn = -1;
  int valueColumn = -1;
  int slotColumn = -1;
  int start = 0;
  while (start < static_cast<int>(csv.length())) {
    int end = csv.indexOf('\n', start);
    if (end < 0) end = csv.length();
    String line = csv.substring(start, end);
    line.trim();
    start = end + 1;
    if (line.isEmpty() || line[0] == '#') continue;
    const int headerValue = csvColumn(line, "_value");
    if (headerValue >= 0) {
      valueColumn = headerValue;
      sensorColumn = csvColumn(line, "sensor");
      slotColumn = csvColumn(line, "slot");
      continue;
    }
    if (sensorColumn < 0 || valueColumn < 0) continue;
    const String sensor = csvValue(line, sensorColumn);
    const String raw = csvValue(line, valueColumn);
    char *tail = nullptr;
    const float value = strtof(raw.c_str(), &tail);
    if (tail == raw.c_str() || *tail || !isfinite(value)) continue;

    int slot = -1;
    if (slotColumn >= 0) {
      const String rawSlot = csvValue(line, slotColumn);
      if (rawSlot.isEmpty()) continue;
      slot = rawSlot.toInt();
    }
    readValue(sensor, slot, value);
  }
}

void readHeatPumps(DashboardSnapshot &snapshot) {
  const String flux = "from(bucket: " + quoteFlux(settings().influxBucket) + ")\n"
      "  |> range(start: -5m)\n"
      "  |> filter(fn: (r) => r._field == \"value\" and "
      "((r._measurement == \"temperature\" and r.sensor =~ /^(6kw|9kw)-(ta|tr|dt)$/) or "
      "(r._measurement == \"power\" and r.sensor =~ /^heatpump-(6|9)kw$/)))\n"
      "  |> group(columns: [\"sensor\"])\n"
      "  |> sort(columns: [\"_time\"])\n"
      "  |> last()\n"
      "  |> keep(columns: [\"sensor\", \"_value\"])\n"
      "  |> group()";
  readPumpRows(flux, [&](const String &sensor, int, float value) {
    if (sensor == "heatpump-6kw") snapshot.heatPumps[0].watts = value;
    else if (sensor == "heatpump-9kw") snapshot.heatPumps[1].watts = value;
    else if (sensor == "6kw-ta") snapshot.heatPumps[0].supply = value;
    else if (sensor == "9kw-ta") snapshot.heatPumps[1].supply = value;
    else if (sensor == "6kw-tr") snapshot.heatPumps[0].returnTemperature = value;
    else if (sensor == "9kw-tr") snapshot.heatPumps[1].returnTemperature = value;
    else if (sensor == "6kw-dt") snapshot.heatPumps[0].delta = value;
    else if (sensor == "9kw-dt") snapshot.heatPumps[1].delta = value;
  });
}

void readPumpHistory(DashboardSnapshot &snapshot) {
  constexpr const char *ranges[] = {"3h", "24h", "7d", "30d"};
  constexpr const char *windows[] = {"450s", "1h", "7h", "30h"};
  for (int period = 0; period < PUMP_HISTORY_PERIODS; ++period) {
    for (auto &pump : snapshot.pumpHistory) {
      for (float &value : pump[period].supply) value = NAN;
      for (float &value : pump[period].returnTemperature) value = NAN;
    }
    const String flux = "from(bucket: " + quoteFlux(settings().influxBucket) + ")\n"
        "  |> range(start: -" + String(ranges[period]) + ")\n"
        "  |> filter(fn: (r) => r._measurement == \"temperature\" and "
        "r._field == \"value\" and r.sensor =~ /^(6kw|9kw)-(ta|tr)$/)\n"
        "  |> map(fn: (r) => ({r with slot: int(v: (uint(v: r._time) - uint(v: r._start)) / "
        "uint(v: duration(v: \"" + String(windows[period]) + "\")))}))\n"
        "  |> group(columns: [\"sensor\", \"slot\"])\n"
        "  |> mean()\n"
        "  |> keep(columns: [\"sensor\", \"slot\", \"_value\"])\n"
        "  |> group()";
    readPumpRows(flux, [&](const String &sensor, int slot, float value) {
      if (slot < 0 || slot >= PUMP_HISTORY_POINTS) return;
      if (sensor == "6kw-ta") snapshot.pumpHistory[0][period].supply[slot] = value;
      else if (sensor == "6kw-tr") snapshot.pumpHistory[0][period].returnTemperature[slot] = value;
      else if (sensor == "9kw-ta") snapshot.pumpHistory[1][period].supply[slot] = value;
      else if (sensor == "9kw-tr") snapshot.pumpHistory[1][period].returnTemperature[slot] = value;
    });
  }
}

bool readPumpEnergyHistory(const char *range, const char *window, bool cumulative, float *values) {
  for (int i = 0; i < TEMPERATURE_POINTS; ++i) values[i] = NAN;

  String flux = "from(bucket: " + quoteFlux(settings().influxBucket) + ")\n"
      "  |> range(start: -" + String(range) + ")\n"
      "  |> filter(fn: (r) => r._measurement == \"power\" and "
      "r._field == \"value\" and r.sensor =~ /^heatpump-(6|9)kw$/)\n";
  if (cumulative) {
    // Estimate energy from observed minute averages. Missing minutes contribute no estimate.
    flux += "  |> aggregateWindow(every: 1m, fn: mean, createEmpty: false, timeSrc: \"_start\")\n"
        "  |> filter(fn: (r) => r._time >= r._start)\n";
  }
  flux += "  |> map(fn: (r) => ({r with slot: int(v: (uint(v: r._time) - uint(v: r._start)) / "
      "uint(v: duration(v: \"" + String(window) + "\")))}))\n"
      "  |> group(columns: [\"sensor\", \"slot\"])\n";
  flux += cumulative ? "  |> sum()\n" : "  |> mean()\n";
  flux += "  |> keep(columns: [\"sensor\", \"slot\", \"_value\"])\n"
      "  |> group()";
  bool valid = false;
  readPumpRows(flux, [&](const String &, int slot, float value) {
    if (slot < 0 || slot >= TEMPERATURE_POINTS || value < 0) return;
    if (!isfinite(values[slot])) values[slot] = 0;
    values[slot] += value / (cumulative ? 60000.0F : 1000.0F);
    valid = true;
  });
  return valid;
}

void fetchDashboard() {
  DashboardSnapshot snapshot;
  float value[1];
  snapshot.insideValid = readTemperatureSeries("woonkamer", "2h", nullptr, value, 1);
  if (snapshot.insideValid) snapshot.inside = value[0];
  snapshot.outsideValid = readTemperatureSeries("elburg_outside", "2h", nullptr, value, 1);
  if (snapshot.outsideValid) snapshot.outside = value[0];
  snapshot.powerValid = readEnergySeries("2h", nullptr, value, 1);
  if (snapshot.powerValid) snapshot.powerNow = value[0];
  snapshot.forecastValid = readForecast(snapshot);
  const char *ranges[TEMPERATURE_PERIOD_COUNT] = {"8h", "24h", "7d", "30d", "365d"};
  const char *windows[TEMPERATURE_PERIOD_COUNT] = {"40m", "2h", "14h", "60h", "30d"};
  const char *pumpEnergyWindows[TEMPERATURE_PERIOD_COUNT] = {"40m", "2h", "14h", "60h", "30d10h"};
  const float windowHours[TEMPERATURE_PERIOD_COUNT] = {0.0F, 0.0F, 14.0F, 60.0F, 720.0F};
  for (int period = 0; period < TEMPERATURE_PERIOD_COUNT; ++period) {
    const bool insideHistory = readTemperatureSeries("woonkamer", ranges[period], windows[period],
        snapshot.insideHistory[period], TEMPERATURE_POINTS);
    const bool outsideHistory = readTemperatureSeries("elburg_outside", ranges[period], windows[period],
        snapshot.outsideHistory[period], TEMPERATURE_POINTS);
    snapshot.periodValid[period] = insideHistory && outsideHistory;
    snapshot.energyPeriodValid[period] = readEnergySeries(
        ranges[period], windows[period], snapshot.energyHistory[period], TEMPERATURE_POINTS);
    if (snapshot.energyPeriodValid[period] && period >= 2) {
      for (float &point : snapshot.energyHistory[period])
        if (!isnan(point)) point *= windowHours[period];
    }
    if (!snapshot.energyPeriodValid[period]) {
      const bool valid = readPumpEnergyHistory(ranges[period], pumpEnergyWindows[period],
                                               period >= 2, snapshot.energyHistory[period]);
      snapshot.pumpEnergyHistory[period] = valid;
      snapshot.energyPeriodValid[period] = valid;
    }
  }
  readPumpHistory(snapshot);
  readHeatPumps(snapshot);
  portENTER_CRITICAL(&dataMux);
  latest = snapshot;
  newData = true;
  workerRunning = false;
  portEXIT_CRITICAL(&dataMux);
}

void fetchTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    fetchDashboard();
  }
}

BaseType_t startWorker() {
#ifdef PANEL_MATTER_LIGHTING
  // This network worker makes no flash writes.
  return xTaskCreatePinnedToCoreWithCaps(fetchTask, "dashboard-data", 12288,
      nullptr, 1, &worker, 0, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
  return xTaskCreatePinnedToCore(fetchTask, "dashboard-data", 12288, nullptr, 1,
                                &worker, 0);
#endif
}
}  // namespace

void dashboardDataBegin() {
  lastStartMs = millis() - REFRESH_MS;
  if (startWorker() != pdPASS) {
    Serial.println("[dashboard] Could not reserve data task stack");
  }
}

void dashboardDataLoop() {
  if (workerRunning || WiFi.status() != WL_CONNECTED ||
      millis() - lastStartMs < REFRESH_MS) return;
  lastStartMs = millis();
  if (!worker) {
    if (startWorker() != pdPASS) {
      Serial.println("[dashboard] Could not allocate data task");
      lastStartMs = millis() - (REFRESH_MS - START_RETRY_MS);
      return;
    }
  }
  workerRunning = true;
  xTaskNotifyGive(worker);
}

bool dashboardDataTake(DashboardSnapshot &snapshot) {
  if (!newData) return false;
  portENTER_CRITICAL(&dataMux);
  snapshot = latest;
  newData = false;
  portEXIT_CRITICAL(&dataMux);
  return true;
}
