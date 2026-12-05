#pragma once

// Copy this file to AppConfig.local.h to pre-provision a panel.
// AppConfig.local.h is ignored by Git. Leave fields blank for on-device setup.
constexpr char WIFI_SSID[] = "";
constexpr char WIFI_PASSWORD[] = "";

// InfluxDB v2 write endpoint components.
constexpr char INFLUX_BASE_URL[] = "";
constexpr char INFLUX_ORG[] = "home";
constexpr char INFLUX_BUCKET[] = "home";
#ifndef INFLUX_TOKEN_VALUE
#define INFLUX_TOKEN_VALUE ""
#endif
constexpr char INFLUX_TOKEN[] = INFLUX_TOKEN_VALUE;

constexpr char SENSOR_LOCATION[] = "woonkamer";
constexpr char DEVICE_NAME[] = "onx3248g035-wall-panel";
// Remote management is disabled while this is empty. Use a unique password.
constexpr char REMOTE_ADMIN_PASSWORD[] = "";
constexpr long GMT_OFFSET_SECONDS = 3600;
constexpr int DAYLIGHT_OFFSET_SECONDS = 3600;
