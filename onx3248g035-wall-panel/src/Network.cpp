#include "Connectivity.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <time.h>

#include "AppConfig.h"
#include "Settings.h"

namespace {
uint32_t lastReconnectMs = 0;
constexpr uint32_t RECONNECT_INTERVAL_MS = 15000;
int scanState = 0;
uint32_t scanStartedMs = 0;
constexpr uint32_t SCAN_TIMEOUT_MS = 20000;

bool configured() { return !settings().wifiSsid.isEmpty(); }

String urlEncode(const char *text) {
  String out;
  while (*text) {
    const char c = *text++;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') {
      out += c;
    } else {
      char encoded[4];
      snprintf(encoded, sizeof(encoded), "%%%02X", static_cast<unsigned char>(c));
      out += encoded;
    }
  }
  return out;
}

void connectWifi() {
  if (!configured() || WiFi.status() == WL_CONNECTED) return;
  const RuntimeSettings &config = settings();
  Serial.printf("[wifi] connecting to %s\n", config.wifiSsid.c_str());
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(DEVICE_NAME);
  WiFi.begin(config.wifiSsid.c_str(), config.wifiPassword.c_str());
  lastReconnectMs = millis();
}
}  // namespace

void networkBegin() {
  connectWifi();
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.nist.gov");
}

void networkReconnect() {
  WiFi.disconnect();
  lastReconnectMs = 0;
  connectWifi();
}

void networkLoop() {
  if (scanState == 1) {
    const int result = WiFi.scanComplete();
    if (result >= 0) {
      scanState = 2;
      Serial.printf("[wifi] scan complete: %d network(s)\n", result);
      return;
    }
    if (result == WIFI_SCAN_FAILED || millis() - scanStartedMs > SCAN_TIMEOUT_MS) {
      scanState = -1;
      Serial.printf("[wifi] scan failed or timed out (%d)\n", result);
    }
    // Never let an automatic reconnect interrupt an active scan.
    if (scanState == 1) return;
  }
  if (configured() && WiFi.status() != WL_CONNECTED &&
      millis() - lastReconnectMs >= RECONNECT_INTERVAL_MS) {
    WiFi.disconnect();
    connectWifi();
  }
}

void networkStartScan() {
  if (scanState == 1) return;
  WiFi.mode(WIFI_STA);
  // A pending connection attempt competes with an asynchronous channel scan.
  // Disconnect without erasing the saved credentials, then reconnect after the
  // UI has consumed the results.
  if (WiFi.status() != WL_CONNECTED) WiFi.disconnect(false, false);
  WiFi.scanDelete();
  scanStartedMs = millis();
  const int result = WiFi.scanNetworks(true, true);
  scanState = result == WIFI_SCAN_FAILED ? -1 : 1;
  Serial.printf("[wifi] scan started (%d)\n", result);
}

int networkScanState() { return scanState; }
int networkScanCount() { return scanState == 2 ? WiFi.scanComplete() : 0; }
String networkScanSsid(int index) {
  return index >= 0 && index < networkScanCount() ? WiFi.SSID(index) : String();
}
int networkScanRssi(int index) {
  return index >= 0 && index < networkScanCount() ? WiFi.RSSI(index) : 0;
}

bool networkConnected() { return WiFi.status() == WL_CONNECTED; }
int networkSignalRssi() { return networkConnected() ? WiFi.RSSI() : -127; }
String networkSsid() { return networkConnected() ? WiFi.SSID() : String(); }
int networkChannel() { return networkConnected() ? WiFi.channel() : 0; }
String networkIpAddress() {
  return networkConnected() ? WiFi.localIP().toString() : String();
}
String networkGatewayAddress() {
  return networkConnected() ? WiFi.gatewayIP().toString() : String();
}
String networkDnsAddress() {
  return networkConnected() ? WiFi.dnsIP().toString() : String();
}
String networkMacAddress() { return WiFi.macAddress(); }

void uploadLivingRoomTemperature(float celsius) {
  RuntimeSettings &config = settings();
  if (!networkConnected() || config.influxBaseUrl.isEmpty() ||
      config.influxToken.isEmpty()) return;

  String endpoint = config.influxBaseUrl + "/api/v2/write?org=" +
                    urlEncode(config.influxOrg.c_str()) + "&bucket=" +
                    urlEncode(config.influxBucket.c_str()) + "&precision=s";
  String payload = "room_temperature,location=" + String(SENSOR_LOCATION) +
                   ",device=" + String(DEVICE_NAME) + " value=" +
                   String(celsius, 3);

  HTTPClient http;
  // Keep the touch UI responsive even when InfluxDB is temporarily unreachable.
  http.setConnectTimeout(500);
  http.setTimeout(800);
  if (!http.begin(endpoint)) return;
  http.addHeader("Authorization", "Token " + config.influxToken);
  http.addHeader("Content-Type", "text/plain; charset=utf-8");
  const int status = http.POST(payload);
  Serial.printf("[influx] write status %d\n", status);
  http.end();
}
