#ifndef STORAGE_WEB_H
#define STORAGE_WEB_H

#include <ESPAsyncWebServer.h>

// SD card API for the ESP32-CAM SD_MMC card: /sd, /sd/info, /sd/list,
// /sd/mkdir, /sd/rename and /copy between LittleFS and the card.
void onSdInfo(AsyncWebServerRequest* request);
void onSdList(AsyncWebServerRequest* request);
void onSdRequest(AsyncWebServerRequest* request);
void onSdUpload(AsyncWebServerRequest* request, String filename, size_t index, uint8_t* data, size_t len,
                bool final);
void onSdMkdir(AsyncWebServerRequest* request);
void onSdRename(AsyncWebServerRequest* request);
void onCopyFile(AsyncWebServerRequest* request);

// GET /photos/last: the most recently saved photo as a JPEG.
void onPhotoLast(AsyncWebServerRequest* request);

#endif
