#include "./storage_web.h"

#include <LittleFS.h>
#include <SD_MMC.h>

#include "../files/storage.h"
#include "../sd/sd.h"
#include "../webserver/webserver.h"

namespace {

constexpr const char* kPhotosDir = "/photos";
constexpr const char* kLastPhoto = "/photos/.last";

void noCache(AsyncWebServerResponse* response) {
  response->addHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  response->addHeader("Pragma", "no-cache");
  response->addHeader("Expires", "0");
}

void sendEmptyList(AsyncWebServerRequest* request) {
  AsyncWebServerResponse* response = request->beginResponse(200, "application/json", "[]");
  noCache(response);
  request->send(response);
}

void sendNotReady(AsyncWebServerRequest* request) {
  request->send(503, RES_TYPE_JSON, "{\"state\":false,\"ready\":false}");
}

bool sdEnsure() {
  if (!sdReady) setupSD();
  return sdReady;
}

bool entryOpen(fs::FS& volume, const String& path, bool& isDir) {
  fs::File entry = volume.open(path, "r");
  if (!entry) return false;
  isDir = entry.isDirectory();
  entry.close();
  return true;
}

}  // namespace

void onSdInfo(AsyncWebServerRequest* request) {
  sdEnsure();
  if (sdReady) {
    sdTotal = SD_MMC.totalBytes();
    sdUsed = SD_MMC.usedBytes();
  }

  AsyncResponseStream* response = request->beginResponseStream("application/json");
  response->printf("{\"state\":true,\"ready\":%s,\"total\":%llu,\"used\":%llu,\"format\":false}",
                   sdReady ? "true" : "false", (unsigned long long)(sdReady ? sdTotal : 0),
                   (unsigned long long)(sdReady ? sdUsed : 0));
  noCache(response);
  request->send(response);
}

void onSdList(AsyncWebServerRequest* request) {
  if (!sdEnsure()) {
    sendEmptyList(request);
    return;
  }

  const String path =
      storage::normalizePath(request->hasParam("path") ? request->getParam("path")->value() : "/");
  fs::File dir = SD_MMC.open(path, "r");
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    sendEmptyList(request);
    return;
  }

  AsyncResponseStream* response = request->beginResponseStream("application/json");
  response->print("[");
  bool first = true;
  fs::File entry = dir.openNextFile();
  while (entry) {
    String name = entry.name();
    const int slash = name.lastIndexOf('/');
    if (slash >= 0) name = name.substring(slash + 1);
    if (name.startsWith(".")) {
      entry.close();
      entry = dir.openNextFile();
      continue;
    }
    if (!first) response->print(",");
    first = false;
    response->printf("{\"name\":\"%s\",\"size\":%u,\"isDir\":%s,\"isFile\":%s}",
                     storage::jsonEscape(name).c_str(), (unsigned)entry.size(),
                     entry.isDirectory() ? "true" : "false",
                     entry.isDirectory() ? "false" : "true");
    entry.close();
    entry = dir.openNextFile();
  }
  dir.close();
  response->print("]");
  noCache(response);
  request->send(response);
}

void onSdRequest(AsyncWebServerRequest* request) {
  if (!sdEnsure()) return sendNotReady(request);

  const uint8_t method = request->method();
  if (request->hasParam("file")) {
    const String path = storage::normalizePath(request->getParam("file")->value());
    if (method == HTTP_GET && SD_MMC.exists(path)) {
      return request->send(SD_MMC, path, String(), true);
    }
    if (method == HTTP_DELETE) {
      bool isDir = false;
      if (entryOpen(SD_MMC, path, isDir)) {
        const bool recursive = request->hasParam("recursive") && request->getParam("recursive")->value() == "1";
        const bool removed = recursive && isDir ? storage::removeTree(SD_MMC, path)
                                                : (isDir ? SD_MMC.rmdir(path) : SD_MMC.remove(path));
        return request->send(200, RES_TYPE_JSON, status(removed ? 1 : 0));
      }
    }
  }
  if (method == HTTP_POST) {
    if (request->_tempObject == (void*)2) return sendNotReady(request);
    return request->send(200, RES_TYPE_JSON, status(1));
  }
  request->send(404, RES_TYPE_JSON, status(0));
}

void onSdUpload(AsyncWebServerRequest* request, String filename, size_t index, uint8_t* data, size_t len,
                bool final) {
  if (request->_tempObject == (void*)2) return;
  if (index == 0) request->_tempObject = nullptr;

  progress.size += len;
  progress.status = !index ? 1 : 2;

  if (!index) {
    progress.size = 0;
    progress.length = request->contentLength();
    if (!sdEnsure()) {
      request->_tempObject = (void*)2;
      return;
    }

    const String path = storage::normalizePath(filename);
    storage::ensureDir(SD_MMC, path.substring(0, path.lastIndexOf('/')));
    if (request->_tempFile) request->_tempFile.close();
    request->_tempFile = SD_MMC.open(path, "w");
    if (!request->_tempFile) {
      request->_tempObject = (void*)2;
      return;
    }
  }

  if (len && request->_tempFile) request->_tempFile.write(data, len);

  if (final) {
    if (request->_tempFile) request->_tempFile.close();
    if (filename.length()) sdRememberPhoto(storage::normalizePath(filename));
    request->_tempObject = (void*)3;
  }
  sendProgress(final);
}

void onSdMkdir(AsyncWebServerRequest* request) {
  if (!request->hasParam("path")) return request->send(400, RES_TYPE_JSON, status(0));
  if (!sdEnsure()) return sendNotReady(request);

  const String path = storage::normalizePath(request->getParam("path")->value());
  bool exists = false;
  entryOpen(SD_MMC, path, exists);
  if (exists) return request->send(200, RES_TYPE_JSON, status(0));

  const int slash = path.lastIndexOf('/');
  if (slash > 0) storage::ensureDir(SD_MMC, path.substring(0, slash));
  const bool ok = SD_MMC.mkdir(path);
  request->send(200, RES_TYPE_JSON, status(ok ? 1 : 0));
}

void onSdRename(AsyncWebServerRequest* request) {
  if (!request->hasParam("from") || !request->hasParam("to"))
    return request->send(400, RES_TYPE_JSON, status(0));
  if (!sdEnsure()) return sendNotReady(request);

  const String from = storage::normalizePath(request->getParam("from")->value());
  const String to = storage::normalizePath(request->getParam("to")->value());
  const bool ok = SD_MMC.rename(from, to);
  request->send(200, RES_TYPE_JSON, status(ok ? 1 : 0));
}

static String latestPhotoPath() {
  File file = SD_MMC.open(kLastPhoto, "r");
  if (file) {
    String path = file.readString();
    file.close();
    path.trim();
    if (path.startsWith("/photos/") && SD_MMC.exists(path)) return path;
  }

  // Fallback: newest jpg by name if the pointer is missing or stale.
  String best;
  File dir = SD_MMC.open(kPhotosDir);
  if (dir && dir.isDirectory()) {
    File entry = dir.openNextFile();
    while (entry) {
      String name = entry.name();
      const int slash = name.lastIndexOf('/');
      if (slash >= 0) name = name.substring(slash + 1);
      if (!entry.isDirectory() && name.endsWith(".jpg") && !name.startsWith(".") && name > best) {
        best = name;
      }
      entry.close();
      entry = dir.openNextFile();
    }
    dir.close();
  }

  return best.length() ? String(kPhotosDir) + "/" + best : String();
}

void onPhotoLast(AsyncWebServerRequest* request) {
  if (!sdEnsure()) return sendNotReady(request);

  const String path = latestPhotoPath();
  if (!path.length()) {
    request->send(404, "text/plain", "No photos");
    return;
  }

  AsyncWebServerResponse* response = request->beginResponse(SD_MMC, path, "image/jpeg");
  noCache(response);
  request->send(response);
}

void onCopyFile(AsyncWebServerRequest* request) {
  if (!request->hasParam("from") || !request->hasParam("to") || !request->hasParam("file") ||
      !request->hasParam("dir"))
    return request->send(400, RES_TYPE_JSON, status(0));
  if (!sdEnsure()) return sendNotReady(request);

  const String from = request->getParam("from")->value();
  const String to = request->getParam("to")->value();
  if (from == to) return request->send(400, RES_TYPE_JSON, status(0));

  const String file = storage::normalizePath(request->getParam("file")->value());
  const String dir = storage::normalizePath(request->getParam("dir")->value());
  bool ok = false;
  if (from == "fs" && to == "sd") {
    ok = storage::copyTree(LittleFS, SD_MMC, file, dir);
  } else if (from == "sd" && to == "fs") {
    ok = storage::copyTree(SD_MMC, LittleFS, file, dir);
  }
  request->send(200, RES_TYPE_JSON, status(ok ? 1 : 0));
}
