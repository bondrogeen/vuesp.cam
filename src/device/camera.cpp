#include "./camera.h"

#include <Arduino.h>

#include <SD_MMC.h>

#include "esp_camera.h"

#include "../config/ConfigStore.h"
#include "../const/features.h"
#include "../gpio/gpio.h"
#include "../sd/sd.h"
#if VUESP_SCRIPT
#include "../runner/bytecode/BytecodeService.h"
#endif

void wsSendAll(uint8_t* message, size_t len);

// AI-Thinker ESP32-CAM pin map.
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27

#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

static bool cameraOk = false;
static bool psramOk = false;
static int cameraError = 0;
static uint16_t sensorPid = 0;
static uint8_t cameraVer = 0;

bool cameraReady() {
  return cameraOk;
}


struct CameraSettings {
  uint8_t resolution;
  uint8_t quality;
  int8_t brightness;
  int8_t contrast;
  int8_t saturation;
  int8_t sharpness;
  uint8_t effect;
  uint8_t wbMode;
  uint8_t aec;
  uint8_t agc;
  uint8_t awb;
  uint8_t aec2;
  uint8_t denoise;
  uint8_t colorbar;
  uint8_t hmirror;
  uint8_t vflip;
  uint8_t rotation;
  uint8_t awbGain;
  uint8_t dcw;
  uint8_t bpc;
  uint8_t wpc;
  uint8_t rawGma;
  uint8_t lenc;
  int8_t aeLevel;
  uint8_t agcGain;
  uint16_t aecValue;
} __attribute__((packed));

static CameraSettings camConfig = {1, 12, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1, 0, 0, 0};
static Camera camStruct = {KEY_CAMERA};
static const char* kCameraKey = "camera";
static const uint16_t kCameraVersion = 3;

static void applyCameraSettings(bool full = true);
static uint8_t activeResolution = 4;
static void resetStreamState();
static bool applyResolution(uint8_t resolution);
#if VUESP_SCRIPT
static bool photoHandler(uint8_t paramCount, const Value* params, Value& result, void* userData);
#endif
void loopCamera(uint32_t now);
static void resetStreamState();

static void cameraDefaults() {
  memset(&camConfig, 0, sizeof(camConfig));
  camConfig.resolution = 1;
  camConfig.quality = 12;
  camConfig.aec = 1;
  camConfig.agc = 1;
  camConfig.awb = 1;
  camConfig.awbGain = 1;
  camConfig.bpc = 1;
  camConfig.wpc = 1;
  camConfig.rawGma = 1;
  camConfig.lenc = 1;
}

static framesize_t cameraFrameSize(uint8_t value) {
  switch (value) {
    case 0: return FRAMESIZE_QQVGA;
    case 1: return FRAMESIZE_QVGA;
    case 2: return FRAMESIZE_CIF;
    case 3: return FRAMESIZE_VGA;
    case 4: return FRAMESIZE_SVGA;
    case 5: return FRAMESIZE_HD;
    case 6: return FRAMESIZE_SXGA;
    case 7: return FRAMESIZE_UXGA;
    default: return FRAMESIZE_QVGA;
  }
}

static void applyCameraSettings(bool full) {
  sensor_t* sensor = esp_camera_sensor_get();
  if (!sensor) return;
  if (full || camConfig.quality != 12) sensor->set_quality(sensor, camConfig.quality);
  if (full || camConfig.brightness != 0) sensor->set_brightness(sensor, camConfig.brightness);
  if (full || camConfig.contrast != 0) sensor->set_contrast(sensor, camConfig.contrast);
  if (full || camConfig.saturation != 0) sensor->set_saturation(sensor, camConfig.saturation);
  if (full || camConfig.sharpness != 0) sensor->set_sharpness(sensor, camConfig.sharpness);
  if (full || camConfig.effect != 0) sensor->set_special_effect(sensor, camConfig.effect);
  if (full || camConfig.wbMode != 0) sensor->set_wb_mode(sensor, camConfig.wbMode);
  if (full || camConfig.aec != 1) sensor->set_exposure_ctrl(sensor, camConfig.aec);
  if (full || camConfig.agc != 1) sensor->set_gain_ctrl(sensor, camConfig.agc);
  if (full || camConfig.awb != 1) sensor->set_whitebal(sensor, camConfig.awb);
  if (full || camConfig.aec2 != 0) sensor->set_aec2(sensor, camConfig.aec2);
  if (full || camConfig.awbGain != 1) sensor->set_awb_gain(sensor, camConfig.awbGain);
  if (full || camConfig.aeLevel != 0) sensor->set_ae_level(sensor, camConfig.aeLevel);
  if (full || camConfig.agcGain != 0) sensor->set_agc_gain(sensor, camConfig.agcGain);
  if (full || camConfig.aecValue != 0) sensor->set_aec_value(sensor, camConfig.aecValue);
  if (full || camConfig.dcw != 0) sensor->set_dcw(sensor, camConfig.dcw);
  if (full || camConfig.bpc != 1) sensor->set_bpc(sensor, camConfig.bpc);
  if (full || camConfig.wpc != 1) sensor->set_wpc(sensor, camConfig.wpc);
  if (full || camConfig.rawGma != 1) sensor->set_raw_gma(sensor, camConfig.rawGma);
  if (full || camConfig.lenc != 1) sensor->set_lenc(sensor, camConfig.lenc);
  if (full || camConfig.denoise != 0) sensor->set_denoise(sensor, camConfig.denoise);
  if (full || camConfig.colorbar != 0) sensor->set_colorbar(sensor, camConfig.colorbar);
  if (full || camConfig.hmirror != 0) sensor->set_hmirror(sensor, camConfig.hmirror);
  if (full || camConfig.vflip != 0) sensor->set_vflip(sensor, camConfig.vflip);

}

static void loadCameraSettings() {
  if (configStore.read(kCameraKey, &camConfig, sizeof(camConfig), kCameraVersion) != TConfigStatus::Ok) {
    cameraDefaults();
  }
}

static void saveCameraSettings() {
  configStore.write(kCameraKey, &camConfig, sizeof(camConfig), kCameraVersion);
}

static bool flashState() {
  for (int i = 0; i < ports_len; i++) {
    if (ports[i].gpio == 4) return ports[i].value != 0;
  }
  return false;
}

static void setFlashState(bool on) {
  for (int i = 0; i < ports_len; i++) {
    if (ports[i].gpio == 4) ports[i].value = on ? 1 : 0;
  }
  digitalWrite(4, on ? HIGH : LOW);
}

static void syncCameraStruct() {
  camStruct.key = KEY_CAMERA;
  camStruct.resolution = camConfig.resolution;
  camStruct.quality = camConfig.quality;
  camStruct.brightness = camConfig.brightness;
  camStruct.contrast = camConfig.contrast;
  camStruct.saturation = camConfig.saturation;
  camStruct.sharpness = camConfig.sharpness;
  camStruct.effect = camConfig.effect;
  camStruct.wbMode = camConfig.wbMode;
  camStruct.aec = camConfig.aec;
  camStruct.agc = camConfig.agc;
  camStruct.awb = camConfig.awb;
  camStruct.aec2 = camConfig.aec2;
  camStruct.denoise = camConfig.denoise;
  camStruct.colorbar = camConfig.colorbar;
  camStruct.hmirror = camConfig.hmirror;
  camStruct.vflip = camConfig.vflip;
  camStruct.rotation = camConfig.rotation;
  camStruct.awbGain = camConfig.awbGain;
  camStruct.dcw = camConfig.dcw;
  camStruct.bpc = camConfig.bpc;
  camStruct.wpc = camConfig.wpc;
  camStruct.rawGma = camConfig.rawGma;
  camStruct.lenc = camConfig.lenc;
  camStruct.aeLevel = camConfig.aeLevel;
  camStruct.agcGain = camConfig.agcGain;
  camStruct.aecValue = camConfig.aecValue;
  camStruct.ready = cameraOk ? 1 : 0;
  camStruct.psram = psramOk ? 1 : 0;
  camStruct.flash = flashState() ? 1 : 0;
  camStruct.pid = sensorPid;
  camStruct.ver = cameraVer;
}

static void loadCameraFromStruct() {
  camConfig.resolution = (uint8_t)constrain(camStruct.resolution, 0, 7);
  camConfig.quality = (uint8_t)constrain(camStruct.quality, 4, 63);
  camConfig.brightness = (int8_t)constrain(camStruct.brightness, -2, 2);
  camConfig.contrast = (int8_t)constrain(camStruct.contrast, -2, 2);
  camConfig.saturation = (int8_t)constrain(camStruct.saturation, -2, 2);
  camConfig.sharpness = (int8_t)constrain(camStruct.sharpness, -2, 2);
  camConfig.effect = (uint8_t)constrain(camStruct.effect, 0, 6);
  camConfig.wbMode = (uint8_t)constrain(camStruct.wbMode, 0, 4);
  camConfig.aec = camStruct.aec ? 1 : 0;
  camConfig.agc = camStruct.agc ? 1 : 0;
  camConfig.awb = camStruct.awb ? 1 : 0;
  camConfig.aec2 = camStruct.aec2 ? 1 : 0;
  camConfig.denoise = camStruct.denoise ? 1 : 0;
  camConfig.colorbar = camStruct.colorbar ? 1 : 0;
  camConfig.hmirror = camStruct.hmirror ? 1 : 0;
  camConfig.vflip = camStruct.vflip ? 1 : 0;
  camConfig.rotation = (uint8_t)constrain(camStruct.rotation, 0, 3);
  camConfig.awbGain = camStruct.awbGain ? 1 : 0;
  camConfig.dcw = camStruct.dcw ? 1 : 0;
  camConfig.bpc = camStruct.bpc ? 1 : 0;
  camConfig.wpc = camStruct.wpc ? 1 : 0;
  camConfig.rawGma = camStruct.rawGma ? 1 : 0;
  camConfig.lenc = camStruct.lenc ? 1 : 0;
  camConfig.aeLevel = (int8_t)constrain(camStruct.aeLevel, -2, 2);
  camConfig.agcGain = (uint8_t)constrain(camStruct.agcGain, 0, 6);
  camConfig.aecValue = (uint16_t)constrain(camStruct.aecValue, 0, 1200);
}

void onWsEventCamera(void* arg, uint8_t* data, size_t len, uint32_t clientId, uint8_t task) {
  (void)arg;
  (void)clientId;
  if (task != KEY_CAMERA || len != sizeof(camStruct)) return;
  memcpy(&camStruct, data, sizeof(camStruct));

  if (camStruct.command == CMD_SET) {
    const uint8_t previous = camConfig.resolution;
    loadCameraFromStruct();
    applyCameraSettings();
    if (camConfig.resolution != previous) {
      resetStreamState();
      if (!applyResolution(camConfig.resolution) && camConfig.resolution != 1) {
        camConfig.resolution = 1;
        applyResolution(1);
      }
    }
    setFlashState(camStruct.flash != 0);
    saveCameraSettings();
  } else if (camStruct.command == CMD_RESTORE) {
    cameraDefaults();
    resetStreamState();
    applyCameraSettings();
    applyResolution(camConfig.resolution);
    setFlashState(false);
    saveCameraSettings();
  }

  syncCameraStruct();
  wsSendAll((uint8_t*)&camStruct, sizeof(camStruct));
}

static esp_err_t cameraInit(framesize_t frameSize) {
  camera_config_t config;
  memset(&config, 0, sizeof(config));
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  // This AI-Thinker module drops DVP frames at 20 MHz; 10 MHz keeps UXGA
  // stable enough for snapshots and the MJPEG stream.
  config.xclk_freq_hz = 10000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = frameSize;
  config.jpeg_quality = 12;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  // JPEG buffers are allocated for the largest frame; smaller resolutions are
  // switched later without reallocating. Three UXGA buffers are too much for
  // 4 MB PSRAM, two are enough for capture and the MJPEG stream.
  config.fb_count = 2;
  return esp_camera_init(&config);
}

static bool drainCameraFrames(uint8_t count) {
  for (uint8_t i = 0; i < count; i++) {
    camera_fb_t* fb = nullptr;
    // Higher resolutions need time for the first frame after set_framesize().
    for (uint8_t attempt = 0; attempt < 15 && fb == nullptr; attempt++) {
      fb = esp_camera_fb_get();
      if (fb == nullptr) delay(30);
    }
    if (fb == nullptr) return false;
    esp_camera_fb_return(fb);
  }
  return true;
}

static bool applyResolution(uint8_t resolution) {
  sensor_t* sensor = esp_camera_sensor_get();
  if (!sensor) return false;
  if (sensor->set_framesize(sensor, cameraFrameSize(resolution)) != 0) return false;
  if (!drainCameraFrames(3)) return false;
  activeResolution = resolution;
  return true;
}

static bool switchCaptureResolution(uint8_t resolution) {
  if (resolution == activeResolution) return true;
  resetStreamState();
  return applyResolution(resolution);
}

static void restoreCaptureResolution(uint8_t resolution) {
  if (resolution == activeResolution) return;
  resetStreamState();
  applyResolution(resolution);
}

static uint32_t lastRecoveryAt = 0;

static bool recoverCamera() {
  const uint32_t now = millis();
  if (now - lastRecoveryAt < 5000) return false;
  lastRecoveryAt = now;

  esp_camera_deinit();
  cameraOk = false;
  esp_err_t err = cameraInit(FRAMESIZE_SVGA);
  if (err != ESP_OK) err = cameraInit(FRAMESIZE_SVGA);
  if (err != ESP_OK) return false;

  cameraOk = true;
  activeResolution = 4;
  psramOk = psramFound();
  applyCameraSettings(false);
  if (!applyResolution(camConfig.resolution)) camConfig.resolution = 4;
  return true;
}

static uint8_t requestedResolution(AsyncWebServerRequest* request, uint8_t fallback) {
  if (!request->hasParam("resolution")) return fallback;
  const long value = request->getParam("resolution")->value().toInt();
  if (value < 0 || value > 7) return 0xFF;
  return (uint8_t)value;
}

static void refreshSensorInfo() {
  sensor_t* sensor = esp_camera_sensor_get();
  if (sensor) {
    sensorPid = sensor->id.PID;
    cameraVer = sensor->id.VER;
  }
}


static uint8_t pendingResolution = 0xFF;
static uint32_t pendingResolutionAt = 0;
static bool pendingWarmApply = true;
static uint32_t warmApplyAt = 0;

bool setupCamera() {
  loadCameraSettings();
  esp_err_t err = cameraInit(FRAMESIZE_SVGA);
  cameraError = (int)err;
  if (err != ESP_OK) {
    cameraOk = false;
    Serial.printf("[camera] init failed: 0x%x\n", err);
    return false;
  }
  cameraOk = true;
  activeResolution = 4;
  psramOk = psramFound();
  applyCameraSettings(false);
  pendingResolution = camConfig.resolution;
  pendingResolutionAt = 0;
  pendingWarmApply = true;
  warmApplyAt = 0;
  refreshSensorInfo();
#if VUESP_SCRIPT
  bytecodeService.vm().registerFunction(16, photoHandler);
#endif
  Serial.printf("[camera] ready, pid=0x%02x ver=0x%02x\n", (unsigned)sensorPid, (unsigned)cameraVer);
  return true;
}

void loopCamera(uint32_t now) {
  if (pendingWarmApply) {
    if (warmApplyAt == 0) {
      warmApplyAt = now;
      return;
    }
    if (now - warmApplyAt < 1500) return;
    pendingWarmApply = false;
    resetStreamState();
    applyCameraSettings(true);
    drainCameraFrames(3);
  }
  if (pendingResolution == 0xFF) return;
  if (pendingResolutionAt == 0) {
    pendingResolutionAt = now;
    return;
  }
  if (now - pendingResolutionAt < 1500) return;

  const uint8_t resolution = pendingResolution;
  pendingResolution = 0xFF;
  pendingResolutionAt = 0;
  resetStreamState();
  applyCameraSettings();
  if (!applyResolution(resolution) && resolution != 1) {
    camConfig.resolution = 1;
    applyResolution(1);
    saveCameraSettings();
  }
}

void onCameraCapture(AsyncWebServerRequest* request) {
  if (!cameraOk) {
    request->send(503, "text/plain", "Camera is not ready");
    return;
  }

  const uint8_t requested = requestedResolution(request, activeResolution);
  if (requested > 7) {
    request->send(400, "text/plain", "Invalid resolution");
    return;
  }
  const uint8_t previous = activeResolution;
  if (!switchCaptureResolution(requested)) {
    restoreCaptureResolution(previous);
    request->send(500, "text/plain", "Resolution is not supported");
    return;
  }

  camera_fb_t* fb = esp_camera_fb_get();
  if (fb == nullptr && recoverCamera()) fb = esp_camera_fb_get();
  if (fb == nullptr) {
    restoreCaptureResolution(previous);
    request->send(500, "text/plain", "Camera capture failed");
    return;
  }

  uint8_t* buf = static_cast<uint8_t*>(ps_malloc(fb->len));
  if (buf == nullptr) {
    esp_camera_fb_return(fb);
    request->send(500, "text/plain", "Out of memory");
    return;
  }

  memcpy(buf, fb->buf, fb->len);
  const size_t len = fb->len;
  esp_camera_fb_return(fb);
  restoreCaptureResolution(previous);

  AsyncWebServerResponse* response = request->beginResponse(200, "image/jpeg", buf, len);
  response->addHeader("Connection", "close");
  response->addHeader("Cache-Control", "no-store");
  request->onDisconnect([buf]() { free(buf); });
  request->send(response);
}

static String nextPhotoPath() {
  if (!SD_MMC.exists("/photos")) SD_MMC.mkdir("/photos");

  uint32_t next = 1;
  File dir = SD_MMC.open("/photos");
  if (dir && dir.isDirectory()) {
    File entry = dir.openNextFile();
    while (entry) {
      String name = entry.name();
      const int slash = name.lastIndexOf('/');
      if (slash >= 0) name = name.substring(slash + 1);
      // Only the firmware naming scheme photo-00001.jpg is counted; the UI
      // writes timestamped names and must not affect the sequence.
      if (name.startsWith("photo-") && name.endsWith(".jpg") && name.length() == 15) {
        const uint32_t value = name.substring(6, 11).toInt();
        if (value >= next) next = value + 1;
      }
      entry.close();
      entry = dir.openNextFile();
    }
    dir.close();
  }

  char path[40];
  snprintf(path, sizeof(path), "/photos/photo-%05lu.jpg", (unsigned long)next);
  return String(path);
}

static bool savePhotoFrame(String& path, size_t& size, uint8_t resolution) {
  if (!cameraOk) return false;
  if (!sdReady) setupSD();
  if (!sdReady) return false;

  const uint8_t previous = activeResolution;
  if (!switchCaptureResolution(resolution)) {
    restoreCaptureResolution(previous);
    return false;
  }

  camera_fb_t* fb = esp_camera_fb_get();
  if (fb == nullptr && recoverCamera()) {
    switchCaptureResolution(resolution);
    fb = esp_camera_fb_get();
  }
  if (fb == nullptr) {
    restoreCaptureResolution(previous);
    return false;
  }

  path = nextPhotoPath();
  File file = SD_MMC.open(path, "w");
  if (!file) {
    esp_camera_fb_return(fb);
    restoreCaptureResolution(previous);
    return false;
  }

  size = fb->len;
  const size_t written = file.write(fb->buf, size);
  file.close();
  esp_camera_fb_return(fb);
  restoreCaptureResolution(previous);
  if (written == size) sdRememberPhoto(path);
  return written == size;
}

void onCameraSave(AsyncWebServerRequest* request) {
  const uint8_t requested = requestedResolution(request, activeResolution);
  if (requested > 7) {
    request->send(400, "application/json", "{\"state\":false,\"error\":\"resolution\"}");
    return;
  }

  String path;
  size_t size = 0;
  if (!savePhotoFrame(path, size, requested)) {
    request->send(500, "application/json", "{\"state\":false}");
    return;
  }

  String body = "{\"state\":true,\"path\":\"" + path + "\",\"size\":" + String((unsigned)size) +
                ",\"resolution\":" + String((unsigned)requested) + "}";
  request->send(200, "application/json", body);
}

#if VUESP_SCRIPT
static bool photoHandler(uint8_t paramCount, const Value* params, Value& result, void*) {
  uint8_t resolution = activeResolution;
  if (paramCount > 0) {
    const uint32_t value = params[0].type == VAL_INT ? (uint32_t)params[0].intVal : params[0].uintVal;
    if (value > 7) {
      result.type = VAL_INT;
      result.intVal = 0;
      return true;
    }
    resolution = (uint8_t)value;
  }

  String path;
  size_t size = 0;
  result.type = VAL_INT;
  result.intVal = savePhotoFrame(path, size, resolution) ? 1 : 0;
  return true;
}
#endif

static camera_fb_t* streamFb = nullptr;
static size_t streamFbOffset = 0;
static char streamHeader[128];
static size_t streamHeaderLen = 0;
static size_t streamHeaderOffset = 0;
static uint32_t streamGeneration = 0;

static void resetStreamState() {
  if (streamFb) {
    esp_camera_fb_return(streamFb);
    streamFb = nullptr;
  }
  streamFbOffset = 0;
  streamHeaderLen = 0;
  streamHeaderOffset = 0;
  streamGeneration++;
}

void onCameraStream(AsyncWebServerRequest* request) {
  if (!cameraOk) {
    request->send(503, "text/plain", "Camera is not ready");
    return;
  }

  // A reload opens a new /stream while the old chunked response may still be
  // draining. Invalidate it and release its framebuffer before starting.
  resetStreamState();
  const uint32_t generation = streamGeneration;
  AsyncWebServerResponse* response = request->beginChunkedResponse(
      "multipart/x-mixed-replace; boundary=frame",
      [generation](uint8_t* buffer, size_t maxLen, size_t index) -> size_t {
        if (generation != streamGeneration || !cameraOk) return 0;

        if (streamFb == nullptr) {
          streamFb = esp_camera_fb_get();
          if (streamFb == nullptr) return 0;
          streamHeaderLen = snprintf(streamHeader, sizeof(streamHeader),
                               "\r\n--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
                               static_cast<unsigned>(streamFb->len));
          streamHeaderOffset = 0;
          streamFbOffset = 0;
        }

        size_t written = 0;
        while (streamHeaderOffset < streamHeaderLen && written < maxLen) {
          buffer[written++] = streamHeader[streamHeaderOffset++];
        }
        while (streamFbOffset < streamFb->len && written < maxLen) {
          buffer[written++] = streamFb->buf[streamFbOffset++];
        }
        if (streamFbOffset >= streamFb->len) {
          esp_camera_fb_return(streamFb);
          streamFb = nullptr;
        }
        return written;
      });

  response->addHeader("Cache-Control", "no-store");
  request->send(response);
}

void onCameraStatus(AsyncWebServerRequest* request) {
  char body[96];
  snprintf(body, sizeof(body),
           "{\"ready\":%s,\"psram\":%s,\"error\":%d,\"pid\":\"0x%02x\",\"ver\":\"0x%02x\"}",
           cameraOk ? "true" : "false", psramOk ? "true" : "false", cameraError,
           (unsigned)sensorPid, (unsigned)cameraVer);
  request->send(200, "application/json", body);
}
