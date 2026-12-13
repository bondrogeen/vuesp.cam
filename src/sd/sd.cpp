#include "./sd.h"

#include <SD_MMC.h>

// AI-Thinker ESP32-CAM microSD in 1-bit mode: CLK 14, CMD 15, D0 2.
// D1 (4) is the flash LED, D2 (12) and D3 (13) stay unused in 1-bit mode.
static uint32_t lastCheck = 0;
static bool pinsConfigured = false;

bool sdReady = false;
uint64_t sdTotal = 0;
uint64_t sdUsed = 0;

static bool mountSD() {
  if (!pinsConfigured) {
    SD_MMC.setPins(14, 15, 2);
    pinsConfigured = true;
  }
  if (!SD_MMC.begin("/sdm", true, false, 4000)) return false;

  sdTotal = SD_MMC.totalBytes();
  sdUsed = SD_MMC.usedBytes();
  sdReady = true;
  Serial.println("[sdcard] mounted");
  return true;
}

void setupSD() {
  mountSD();
}

void sdRememberPhoto(const String& path) {
  if (!sdReady || !path.startsWith("/photos/")) return;
  if (!SD_MMC.exists("/photos")) SD_MMC.mkdir("/photos");
  File file = SD_MMC.open("/photos/.last", "w");
  if (!file) return;
  file.print(path);
  file.close();
}

void loopSD(uint32_t now) {
  if (now - lastCheck < 10000) return;
  lastCheck = now;

  if (!sdReady) {
    mountSD();
    return;
  }
  sdTotal = SD_MMC.totalBytes();
  sdUsed = SD_MMC.usedBytes();
}
