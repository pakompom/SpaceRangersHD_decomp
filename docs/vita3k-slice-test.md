# Vita3K smoke-тест вертикального среза

## Повторная проверка 2026-12-10

- Основная сборка с асинхронной телеметрией прошла 3600 кадров, verifier `PASS`.
  Frame p50/p95 — 16 665/16 778 мкс. Последнее окно содержит 1024 записи,
  все GPU-замеры завершены. Итоговый heap 458 656 байт и свободная USER/CDRAM
  совпали с прогоном на 1200 кадрах.
- Штатный выход по START подтверждён в отдельном Xvfb-дисплее. Production SELF
  завершился после 177 кадров, verifier `PASS`, все 177 GPU-записей готовы.
  Передача Enter в WSLg SDL-окно оказалась нестабильной, поэтому для проверки
  фокуса и доставки ввода использован Xvfb.
- Инструментированный renderer выполнил 120 кадров по 120 спрайтов.
  Проверены сохранность вершин и индексов, защитные байты после каждого блока
  и независимость трёх кадровых арен. Каждая арена использовала три блока
  по 4096 байт, до 53 спрайтов на блок. Все 120 GPU-записей готовы.
- Прямое чтение framebuffer-а после завершения GPU выявило ошибку формата
  текстуры. Для BGRA-байтов исходный `U8U8U8U8_BGRA` переставлял каналы,
  включая alpha. Исправление на `A8R8G8B8` подтвердилось A/B-проверкой
  красных, зелёных, синих и белых текстур. Все 120 центров спрайтов и фон
  совпали с ожидаемыми RGBA-значениями. Начало строк — сверху слева.
  Снимок сохранён в `.local/vita-test/multidraw-framebuffer.png`.
- Production VPK после исправления каналов прошёл отдельный прогон на 1200
  кадров в Xvfb. SHA-256 —
  `669b10851925069445a0d3bd46ce16f0981a226c98dcd22f122e6934a38bda07`.
  Verifier `PASS`, все 1024 GPU-записи окна готовы, frame p50/p95 —
  16 666/16 763 мкс. Процентили и снимки памяти сверены независимо по CSV.

Стресс-сборка отличается тестовыми текстурами, проверками буферов и чтением
последнего framebuffer-а. Автовыход в ней задан после 120 кадров.
Обычная сборка сохраняет обработку START и загрузку реальных игровых данных.

Ниже приведён первоначальный прогон 2026-12-08.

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
