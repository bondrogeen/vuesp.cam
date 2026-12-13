#ifndef SDCARD_H
#define SDCARD_H

#include <Arduino.h>

void setupSD();
void sdRememberPhoto(const String& path);
void loopSD(uint32_t now);

extern bool sdReady;
extern uint64_t sdTotal;
extern uint64_t sdUsed;

#endif
