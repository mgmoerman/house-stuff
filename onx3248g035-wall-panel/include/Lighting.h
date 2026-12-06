#pragma once

#include <stddef.h>
#include <stdint.h>

enum class LightRoom : uint8_t { Automatic, LivingRoom, Office, None };
enum class RoomPower : uint8_t { Empty, Off, On, Mixed };

struct PanelLight {
  uint64_t node;
  uint16_t endpoint;
  bool on;
  bool tunable;
  char name[64];
  int level = -1;
  uint16_t temperature = 0;
  int colorMode = -1;
  uint16_t coolest = 0;
  uint16_t warmest = 0;
  bool xyColor = false;
  bool dimmable = false;
  LightRoom room = LightRoom::Automatic;
};

void lightingBegin();
void lightingLoop();
size_t lightingSnapshot(PanelLight *lights, size_t capacity);
void lightingRefresh();
void lightingPair(const char *code, bool bridge);
const char *lightingPairStatus();
void lightingPower(const PanelLight &light, bool on);
void lightingAll(bool on);
RoomPower lightingRoomPower(LightRoom room);
void lightingToggleRoom(LightRoom room);
bool lightingSetRoom(const PanelLight &light, LightRoom room);
void lightingWarmth(bool evening);
int lightingWhiteWarmth(const PanelLight &light);
void lightingTemperatureAll(unsigned warmth);
void lightingTemperature(const PanelLight &light, unsigned warmth);
void lightingBrightness(const PanelLight &light, unsigned percent);
