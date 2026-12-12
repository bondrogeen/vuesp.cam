# vuesp.cam

ESP32-CAM: поток MJPEG `/stream`, снимок кадра JPEG `/capture`.

Проект собран на базе шаблона [Vuesp](https://github.com/bondrogeen/vuesp) 6.8.2: прошивка PlatformIO + web UI на Vue 3 и `vuesp-components`.

## Документация

Подробное описание платы, распиновка, схема, ScriptRunner и ограничения — в [DOCS.md](./DOCS.md).

## Особенности

- MJPEG-поток `/stream` и одиночный снимок `/capture`.
- OV2640, QVGA 320×240, JPEG q12, три буфера в PSRAM, XCLK 20 МГц.
- Плата без USB: прошивка через USB-UART, питание 5 В до 2 А.
- Камера занимает почти все GPIO; доступны GPIO2, 4 (вспышка), 13, 14, остальные показаны служебными.

## Плата и окружение

- PlatformIO env: `esp32` (единственный)
- Прошивка: `platformio.ini` + `platformio.generated.ini`
- Конфигурация: `vuesp.config.yaml`
- Web UI: `vue/`, файловая система LittleFS, веб-сборка попадает в `data/www`
- Версии: прошивка `6.8.2`, web `6.8.2`

## Сборка

```bash
cd vue
npm ci
npm run build-web
```

Полная сборка (генераторы + web + прошивка):

```bash
cd vue
npm run build
```

Либо отдельно:

```bash
~/.platformio/penv/bin/pio run -e esp32
~/.platformio/penv/bin/pio run -e esp32 -t buildfs
```

## Возможности

- локальный веб-интерфейс без облака;
- главная страница с окном камеры;
- dashboard: кнопка вспышки, время, uptime, куча и клиенты;
- страница GPIO с пользовательскими и служебными пинами;
- microSD в режиме SD_MMC 1-bit: вторая карточка в `File system`, drag & drop файлов и каталогов между LittleFS и картой;
- управление камерой на главной: подсветка, разрешение, поворот, отражение, качество, яркость/контраст/насыщенность, эффекты, баланс белого, экспозиция и сервисные параметры сенсора; настройки хранятся в ConfigStore и передаются структурой `Camera` по WebSocket; кнопка сброса;
- настройка Wi-Fi, безопасности и файловой системы;
- bytecode-скрипты (`/script/`), события `time` и `udp`;
- обновление прошивки и файловой системы через веб-интерфейс, recovery.

## CI

GitHub Actions собирает web UI, прошивку и LittleFS для env `esp32`, проверяет документацию и публикует артефакты в релиз при пуше тега.

## Репозиторий

<https://github.com/bondrogeen/vuesp.cam>
