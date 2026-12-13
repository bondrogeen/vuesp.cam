#ifndef CAMERA_H
#define CAMERA_H

#include <ESPAsyncWebServer.h>

// Initializes the OV2640 camera. Returns false when PSRAM or the sensor is
// missing; the rest of the device keeps working without a camera.
bool setupCamera();
bool cameraReady();
void loopCamera(uint32_t now);

void onCameraCapture(AsyncWebServerRequest* request);
void onCameraSave(AsyncWebServerRequest* request);
void onCameraStream(AsyncWebServerRequest* request);
void onWsEventCamera(void* arg, uint8_t* data, size_t len, uint32_t clientId, uint8_t task);

#endif
