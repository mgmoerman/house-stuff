#pragma once

// Safe defaults: the UI runs with demo data until real credentials are added.
// Prefer creating include/AppConfig.local.h rather than editing this file.
#if __has_include("AppConfig.local.h")
#include "AppConfig.local.h"
#else
#ifndef INFLUX_TOKEN_VALUE
#define INFLUX_TOKEN_VALUE ""
#endif
constexpr char WIFI_SSID[] = "";
constexpr char WIFI_PASSWORD[] = "";
constexpr char INFLUX_BASE_URL[] = "";
constexpr char INFLUX_ORG[] = "home";
constexpr char INFLUX_BUCKET[] = "home";
constexpr char INFLUX_TOKEN[] = INFLUX_TOKEN_VALUE;
constexpr char SENSOR_LOCATION[] = "woonkamer";
constexpr char DEVICE_NAME[] = "onx3248g035-wall-panel";
constexpr char REMOTE_ADMIN_PASSWORD[] = "";
constexpr long GMT_OFFSET_SECONDS = 3600;
constexpr int DAYLIGHT_OFFSET_SECONDS = 3600;
#endif
