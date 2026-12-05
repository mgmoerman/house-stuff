#pragma once

#include <Arduino.h>

void networkBegin();
void networkReconnect();
void networkLoop();
bool networkConnected();
int networkSignalRssi();
String networkSsid();
int networkChannel();
String networkIpAddress();
String networkGatewayAddress();
String networkDnsAddress();
String networkMacAddress();
void uploadLivingRoomTemperature(float celsius);
void networkStartScan();
int networkScanState();
int networkScanCount();
String networkScanSsid(int index);
int networkScanRssi(int index);
