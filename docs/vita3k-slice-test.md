# Vita3K smoke-тест вертикального среза

Дата: 2026-12-08. Цель — проверить путь `read → decode → GXM upload → draw → present`
в эмуляторе, а не только host-тестами и Vita-компиляцией.

## Окружение

- Vita3K `v0.2.1 4377-685b80a6` (Linux AppImage, frontend SDL, backend OpenGL),
  GPLv2. Профиль: `/home/ing156/projects/maxPayne2VitaPC/local/vita-tools/vita3k-wsl/profile/`.
- В профиль ранее установлены `PSVUPDAT.PUP` 3.74 и пакет шрифтов 3.73;
  `vs0:sys/external/libpgf.suprx` присутствует.
- Финальная сборка: `/tmp/srhd-vita-build/srhd_vita_slice.vpk`, SHA-256
  `8969e961e62a400d3e87cc7c5bc72a108b7bda902b5888e72233486c984c9001`
  (предыдущий diagnostic-сборки: `b536df42…f48f7cf`). Внутренний `eboot.bin`
  (SELF) пересобран вместе с VPK.
- В `ux0:/data/srhd/DATA/mainmenu.pkg` профиля скопирован только один реальный
  пакет из локальной GOG-установки, SHA-256
  `b1eef6673e617a44303eb0b7aabad4d8e7b7573beb95ca5efaa69dfb8fb2fee0`.
  Файл лежит вне репозитория, в Git/VPK не попадает.

## Команды

```sh
V=/home/ing156/projects/maxPayne2VitaPC/local/vita-tools/vita3k-wsl
export XDG_CONFIG_HOME="$V/profile/config" XDG_CACHE_HOME="$V/profile/cache"
export XDG_DATA_HOME="$V/profile/data" XDG_STATE_HOME="$V/profile/state"
export SDL_VIDEODRIVER=x11 DISPLAY=:0
cd "$V/appimage-4377/squashfs-root"
timeout 25s ./AppRun --frontend sdl -B OpenGL -l 2 -r SRHD00001
```

Установка VPK выполнялась передачей пути к `.vpk` в `AppRun`; затем запуск —
через `-r SRHD00001`. Для проверки выхода по `START` использовался удержанный
`Return` (`keyboard-button-start: Enter` в конфиге Vita3K): короткий tap
SDL-фронтендом пропускается. Журналы эмулятора —
`/tmp/opencode/vita3k-srhd-final.log`, `/tmp/opencode/vk-checksum.log`;
журнал приложения — `ux0:/data/srhd/srhd-slice.log` в профиле.

## Результат

- `Game started: Space Rangers GXM Slice (SRHD00001)`.
- Открыт `ux0:/data/srhd/DATA/mainmenu.pkg`; загружены все четыре шейдера
  `app0:/shaders/srhd_{sprite_v,texture_f,clear_v,clear_f}.gxp`.
- Журнал приложения содержит ровно одну последовательность:
  `reading package` → `decoding resource` → `decode: 40x704 stride 160 bytes
  112640 checksum 4023632054_3519354986` → `entering frame loop` →
  `exited cleanly`.
- FNV-1a decoded pixels на ARM совпал с host: `4023632054_3519354986` =
  `17281368086586660970` из `srhd_slice_host`. Значит декодирование на Vita
  побайтно совпадает с PC.
- В `ux0:/data/srhd/srhd-slice-image.ppm` приложение записало декодированный ресурс
  (P6, 40×704, BGRA→RGB). После конвертации в PNG изображение показывает
  настоящий игровой UI-текст жёлтым по чёрному («MES: YOUR HULL BELOW 20%»,
  «SPI: SHIELD ...», «FUEL ...») — визуальная проверка результата декодирования
  на ARM пройдена.
- Выход по `START` проверен: удержанный `Return` привёл к `exited cleanly` и
  штатному завершению игры эмулятором. Запись PPM в `ux0:/data` — диагностика
  этого среза, в VPK и репозиторий не входит.
- В первых прогонах (до кеширования) Vita3K скомпилировал четыре GXP-шейдера в
  GLSL; в финальных прогонах использован кеш. `|E|` в журнале финального прогона
  нет (в более ранних прогонах единственная `|E|` — отсутствующий заранее
  `srhd/srhd-slice.log`/PPM при первом `fopen`, без влияния на работу).

## Ограничения

- Кадр **framebuffer-а** визуально не получен: SDL-окно существует и активно
  (`xdotool search --pid`), но захват X11 root в WSLg даёт чёрное изображение;
  `keyboard-take-screenshot: F12` не создал файл, Qt-фронтенд аварийно завершился
  (segfault), а `color-surface-debug` не записал PNG ни с OpenGL, ни с Vulkan.
  Поэтому цвет BGRA→GXM и present на экране подтверждены только косвенно:
  загрузка четырёх `.gxp`, отсутствие ошибок GXM и штатный frame loop.
- В Vita newlib не работают `%zu`/`%llu` в `snprintf` (первый прогон вывел
  `bytes zu` и мусор вместо хеша); в точке входа используются два 32-битных
  поля через `%u`.
- Этот тест — emulator-only; физическая Vita и замеры производительности (C2)
  остаются отдельным рубежом.

## Вывод

Vita3K smoke-тест пройден: реальный ресурс Space Rangers HD читается из `.pkg`,
декодируется на ARM32 побайтно так же, как на PC (визуально подтверждено дампом
PPM), загружается как GXM-текстура, участвует в frame loop без ошибок и
завершается по `START`. Для полной приёмки C1 осталась визуальная проверка самого
кадра framebuffer-а — желательно на физической Vita.
