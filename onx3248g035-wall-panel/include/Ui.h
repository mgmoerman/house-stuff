#pragma once

#include "DashboardData.h"

void uiBegin();
void uiLoop();
void uiHandleSwipe(int direction);
void uiSetNetworkConnected(bool connected);
void uiSetLivingRoomTemperature(float celsius, bool valid);
void uiSetDashboardData(const DashboardSnapshot &snapshot);
void uiSetVisualTestCase(int testCase);
void uiShowPageForTest(int page);
#ifdef PANEL_MATTER_LIGHTING
void uiPrintStateForTest(Print &output);
#endif
