#include "RemoteManagement.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <WebServer.h>

#include "AppConfig.h"
#include "Connectivity.h"
#include "Display.h"
#include "Sensors.h"
#include "Settings.h"
#include "Ui.h"

namespace {
WebServer server(80);
bool started = false;
bool enabled = false;

const char PAGE[] PROGMEM = R"HTML(
<!doctype html><html lang="nl"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Warm Natural paneel</title><style>
body{font-family:system-ui;background:#2b130c;color:#fae8cc;max-width:760px;margin:30px auto;padding:0 16px}
textarea{box-sizing:border-box;width:100%;height:430px;background:#e2be8b;color:#381a0c;padding:12px;border:0;border-radius:12px}
button,input{font:inherit;margin:8px 8px 8px 0;padding:10px 16px;border:0;border-radius:10px;background:#b9552f;color:#fff}
.card{background:#4a281b;padding:18px;border-radius:16px;margin-bottom:16px}.ok{color:#a8be5d}
</style></head><body><h1>Warm Natural paneel</h1>
<div class="card"><h2>Configuratie</h2><p>Bewerk of importeer JSON en druk op opslaan.</p>
<textarea id="cfg"></textarea><br><button onclick="save()">Opslaan</button>
<button onclick="downloadCfg()">Download JSON</button><input type="file" id="file" accept="application/json">
<span id="status"></span></div>
<div class="card"><h2>Firmware-update</h2><form method="POST" action="/update" enctype="multipart/form-data">
<input type="file" name="firmware" accept=".bin" required><button>Upload firmware</button></form></div>
<script>
const cfg=document.querySelector('#cfg'),status=document.querySelector('#status');
fetch('/api/config').then(r=>r.json()).then(j=>cfg.value=JSON.stringify(j,null,2));
function save(){fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:cfg.value})
.then(async r=>{status.textContent=await r.text();status.className=r.ok?'ok':''})}
function downloadCfg(){const b=new Blob([cfg.value],{type:'application/json'});const a=document.createElement('a');a.href=URL.createObjectURL(b);a.download='wall-panel-config.json';a.click()}
document.querySelector('#file').onchange=e=>{const r=new FileReader();r.onload=()=>cfg.value=r.result;r.readAsText(e.target.files[0])};
</script></body></html>)HTML";

bool authenticated() {
  const String &password = settings().remoteAdminPassword;
  if (password.isEmpty()) return false;
  if (server.authenticate("admin", password.c_str())) return true;
  server.requestAuthentication();
  return false;
}

String configJson() {
  JsonDocument doc;
  RuntimeSettings &config = settings();
  doc["oneWireGpio"] = config.oneWireGpio;
  JsonObject wifi = doc["wifi"].to<JsonObject>();
  wifi["ssid"] = config.wifiSsid;
  wifi["password"] = config.wifiPassword;
  JsonObject influx = doc["influxdb"].to<JsonObject>();
  influx["url"] = config.influxBaseUrl;
  influx["org"] = config.influxOrg;
  influx["bucket"] = config.influxBucket;
  influx["token"] = config.influxToken;
  JsonObject display = doc["display"].to<JsonObject>();
  display["dayBrightness"] = config.dayBrightness;
  display["nightBrightness"] = config.nightBrightness;
  display["automaticDayNight"] = config.automaticDayNight;
  display["manualNightMode"] = config.manualNightMode;
  JsonArray charts = doc["charts"].to<JsonArray>();
  for (int i = 0; i < CHART_COUNT; ++i) {
    JsonObject chart = charts.add<JsonObject>();
    chart["id"] = i;
    chart["bucket"] = config.charts[i].bucket;
    chart["measurement"] = config.charts[i].measurement;
    chart["field"] = config.charts[i].field;
    chart["location"] = config.charts[i].location;
  }
  String output;
  serializeJsonPretty(doc, output);
  return output;
}

bool applyConfig(const String &body, String &error) {
  JsonDocument doc;
  const DeserializationError parseError = deserializeJson(doc, body);
  if (parseError) {
    error = String("Ongeldige JSON: ") + parseError.c_str();
    return false;
  }
  const int gpio = doc["oneWireGpio"] | -1;
  if (!isAllowedOneWireGpio(gpio)) {
    error = "GPIO staat niet in de veilige keuzelijst";
    return false;
  }
  RuntimeSettings &config = settings();
  config.oneWireGpio = gpio;
  JsonObject wifi = doc["wifi"];
  if (!wifi.isNull()) {
    config.wifiSsid = String(wifi["ssid"] | "");
    config.wifiPassword = String(wifi["password"] | "");
  }
  JsonObject influx = doc["influxdb"];
  config.influxBaseUrl = String(influx["url"] | "");
  config.influxOrg = String(influx["org"] | "");
  config.influxBucket = String(influx["bucket"] | "");
  config.influxToken = String(influx["token"] | "");
  JsonObject display = doc["display"];
  if (!display.isNull()) {
    config.dayBrightness = constrain(static_cast<int>(display["dayBrightness"] | 100), 5, 100);
    config.nightBrightness = constrain(static_cast<int>(display["nightBrightness"] | 25), 1, 100);
    config.automaticDayNight = display["automaticDayNight"] | true;
    config.manualNightMode = display["manualNightMode"] | false;
  }
  JsonArray charts = doc["charts"];
  for (JsonObject chart : charts) {
    const int id = chart["id"] | -1;
    if (id < 0 || id >= CHART_COUNT) continue;
    config.charts[id].bucket = String(chart["bucket"] | "");
    config.charts[id].measurement = String(chart["measurement"] | "");
    config.charts[id].field = String(chart["field"] | "");
    config.charts[id].location = String(chart["location"] | "");
  }
  settingsSave();
  sensorsReconfigure();
  networkReconnect();
  return true;
}

void configureWebServer() {
  server.on("/", HTTP_GET, [] {
    if (!authenticated()) return;
    server.send_P(200, "text/html; charset=utf-8", PAGE);
  });
  server.on("/api/config", HTTP_GET, [] {
    if (!authenticated()) return;
    server.send(200, "application/json", configJson());
  });
  server.on("/api/config", HTTP_POST, [] {
    if (!authenticated()) return;
    String error;
    if (!applyConfig(server.arg("plain"), error)) {
      server.send(400, "text/plain; charset=utf-8", error);
      return;
    }
    server.send(200, "text/plain; charset=utf-8", "Configuratie opgeslagen");
  });
  server.on("/api/screenshot.ppm", HTTP_GET, [] {
    if (!authenticated()) return;
    const size_t size = displayScreenshotSize();
    if (!size) {
      server.send(501, "text/plain", "Framebuffer screenshot niet beschikbaar");
      return;
    }
    server.setContentLength(size);
    server.send(200, "image/x-portable-pixmap", "");
    displayWriteScreenshot(server.client());
  });
  server.on("/api/ui-test", HTTP_POST, [] {
    if (!authenticated()) return;
    uiSetVisualTestCase(constrain(server.arg("case").toInt(), -1, 2));
    server.send(200, "text/plain", "UI testdata actief voor 60 seconden");
  });
  server.on("/api/ui-page", HTTP_POST, [] {
    if (!authenticated()) return;
    uiShowPageForTest(constrain(server.arg("page").toInt(), 0, 7));
    server.send(200, "text/plain", "UI pagina geladen");
  });
  server.on("/update", HTTP_POST, [] {
    if (!authenticated()) return;
    const bool success = !Update.hasError();
    server.send(success ? 200 : 500, "text/plain",
                success ? "Update voltooid; apparaat herstart" : "Update mislukt");
    delay(250);
    if (success) ESP.restart();
  }, [] {
    if (!authenticated()) return;
    HTTPUpload &upload = server.upload();
    if (upload.status == UPLOAD_FILE_START) {
      Update.begin(UPDATE_SIZE_UNKNOWN);
    } else if (upload.status == UPLOAD_FILE_WRITE) {
      Update.write(upload.buf, upload.currentSize);
    } else if (upload.status == UPLOAD_FILE_END) {
      Update.end(true);
    }
  });
  server.onNotFound([] {
    if (!authenticated()) return;
    server.send(404, "text/plain", "Niet gevonden");
  });
  server.begin();
}
}  // namespace

void remoteManagementBegin() {
  if (settings().remoteAdminPassword.isEmpty()) {
    Serial.println("[remote] disabled: no admin password configured");
    return;
  }
  enabled = true;
}

void startServices() {
  ArduinoOTA.setHostname(DEVICE_NAME);
  ArduinoOTA.setPassword(settings().remoteAdminPassword.c_str());
  ArduinoOTA.begin();
  configureWebServer();
  started = true;
  Serial.println("[remote] web configuration and OTA enabled");
}

void remoteManagementLoop() {
  const bool passwordConfigured = !settings().remoteAdminPassword.isEmpty();
  if (!passwordConfigured && (enabled || started)) {
    if (started) {
      server.stop();
      ArduinoOTA.end();
      started = false;
    }
    enabled = false;
    Serial.println("[remote] disabled: admin password removed");
  } else if (passwordConfigured && !enabled) {
    enabled = true;
    Serial.println("[remote] enabled: admin password configured");
  }
  if (enabled && !started && networkConnected()) startServices();
  if (!started) return;
  server.handleClient();
  ArduinoOTA.handle();
}
