#pragma once

#include <stddef.h>
#include <stdint.h>

class Print;

void displayBegin();
void displayLoop();
int displayTakeSwipe();
void displaySetBrightness(uint8_t percent);
void displaySleep();
size_t displayScreenshotSize();
bool displayWriteScreenshot(Print &output);
#ifdef PANEL_MATTER_LIGHTING
void displayUsbTap(int x, int y);
void displaySuppressSwipe();
#endif
