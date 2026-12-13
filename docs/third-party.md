# Сторонние компоненты и источники кода

Реестр источников, используемых при C++/GXM-порте. Игровые executable, их DLL и лицензионные ресурсы Space Rangers HD сюда не включаются и в репозиторий не копируются.

## Сторонние зависимости

| Компонент | Источник | Версия / commit | Лицензия | Где используется | Ограничения |
|---|---|---|---|---|---|
| `okgf` | https://github.com/pakompom/okgf | `7f41bc64cc87a8d77afab69b5e7be91126390dd9` | MIT (`LICENSE`, SHA-256 `2885d66b6d7469a4714246cc68dc4c03f02f07b930d98121e1d886e394f9ea4b`); `vendor/softfloat` — BSD 3-Clause (`vendor/softfloat/COPYING.txt`, SHA-256 `1a9bde4daac8f2fd9593128ef605238471209e79c9fc2cabc22557d3da29fa65`) | `port/cpp/third_party/okgf/`; static target `okgf` → `libokgf.a`; декодеры `.gi` formats 1/2/3/5/6 | Host и Vita static-сборки проходят; Vita: `COMPATIBLE` + `OKGF_PORTABLE_MATH=ON`; `EXACT` требует x87; AVI/zlib-экспорты вне upstream scope; `okgf.dll` не копировать |
| `psp2cgc` | Локальный экземпляр Sony PS Vita SDK 3.570 (`local/sony-sdk/host_tools/bin/psp2cgc.exe`, SHA-256 `dae6c92bb97b2b8adfa26a3f85589e80eacf4ba88d2d6189bff4eaa6c87a4e27`) | SDK 3.570 / compiler banner 3.5.0 build 13276 | Проприетарный инструмент Sony | Сборка `.gxp` из Cg-исходников | Не коммитить и не распространять; требуется wine и отдельная установка на каждой машине; `.gxp` не закоммичены |
| VitaSDK | `/usr/local/vitasdk`, newlib/vita-headers/vita-toolchain (сборка 2026-08-25), gcc 15.2.0 | версии фиксируются в `version_info.txt` | Смешанные лицензии SDK (BSD-3 для toolchain cmake) | Toolchain, GXM/zlib headers и stub-библиотеки, VPK | Не включать SDK в репозиторий |
| zlib | VitaSDK `lib/libz.a`, `zlib.h` | 1.3.2 | zlib | Чтение `ZL02` в `.pkg` reader и `.sav`/`.gai` | Системная библиотека SDK |
| `Vitagram` (клавиатура) | https://github.com/ing156/VitaPlane.git, `/home/ing156/projects/vitagram` | `907566e3f86a7bef63f466a6531ca7462927af5a` (v0.40.05, 2026-11-23) | MIT (`LICENSE`, SHA-256 `bbcf143adf4f5eec3fcbdbb645492e5270920fe72cea9cedb617d8f407c281dd`) | Модель, геометрия и логика клавиш `AsciiKeyboard` в `port/cpp/src/game/session/ascii_keyboard.cpp` | Перенесены только модель/геометрия/обработка клавиш; рендер написан заново под CPU BGRA и шрифт 5x7 порта. Emoji, i18n, split-жесты, темы, системная IME и vita2d **не** переносятся; исходные файлы Vitagram в репозиторий не копируются |

### V3: клавиатура из Vitagram

- Источник: `/home/ing156/projects/vitagram`, `src/custom_keyboard.{h,cpp}` и
  `src/keyboard_layout.{h,cpp}` на commit `907566e3f86a7bef63f466a6531ca7462927af5a`.
- Перенесено: раскладка `qwertyuiop / asdfghjkl / zxcvbnm` с shift и delete по
  краям нижнего ряда, ряд цифр, нижний ряд с пробелом и клавишами правки;
  геометрия (`keys_top` 262, высота клавиши 64, зазор 8, боковые клавиши 82,
  максимальная ширина 88, центрирование рядов); поведение (shift снимается
  после одного символа, фокус сохраняет горизонтальную позицию при смене ряда,
  ok/cancel закрывают клавиатуру).
- Написано заново: отрисовка в CPU BGRA-кадр 960×544, навигация по паду и
  тачскрину, ограничение длины, поле seed только из цифр.
- Не перенесено: emoji-клавиши, i18n, split-жесты, темы, системная IME, любые
  зависимости vita2d. ASCII-раскладка — по границам плана среза.

### A6: регистрация `okgf`

- Исходники зафиксированы на commit `7f41bc64cc87a8d77afab69b5e7be91126390dd9`, вложенный `.git` удалён, файлы upstream не модифицированы.
- Целевой DLL: `okgf.dll` из `$SRHD_GOG_ROOT`, SHA-256 `0ca91f482e1490bcf71da0672d1a72604a591f1b415dbc4c4f329f176eea5d55` (совпадает с README upstream); в репозиторий и VPK не включается.
- Host: `cmake -S port/cpp/third_party/okgf -B /tmp/srhd-okgf-build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DOKGF_GAME_RELEASE=SRHD -DOKGF_MATH_BACKEND=COMPATIBLE` → `libokgf.a`; smoke на синтетическом буфере — OK.
- Vita: тот же набор с `-DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake -DOKGF_PORTABLE_MATH=ON -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY` → `libokgf.a` (ELF32 ARM); libpng 1.6.58, libjpeg 62, zlib 1.3.2 из VitaSDK найдены, полная сборка без сабсета. `NATIVE` также собирается, `EXACT` на ARM неприменим.
- Для `port/cpp/CMakeLists.txt`: `add_subdirectory(third_party/okgf)` (опции `BUILD_SHARED_LIBS`, `OKGF_GAME_RELEASE`, `OKGF_MATH_BACKEND`, `OKGF_PORTABLE_MATH` задать до вызова), линковать `okgf`; `okgf_softfloat` подключается сам при `COMPATIBLE`. Публичный define `OKGF_GAME_RELEASE=OKGF_GAME_SRHD` и include `port/cpp/third_party/okgf/include` уже заданы таргетом; приватный include `src`; зависимости `JPEG::JPEG`, `PNG::PNG` (zlib транзитивно), `m`.
- Численные расхождения: `COMPATIBLE` — softfloat и программный trig (последний бит может отличаться от x87 `FSIN/FCOS`); `NATIVE` — binary64, возможны иные округления при рескейле.

## Код из соседнего проекта Max Payne 2

**Разрешение:** владелец кода (ing156) разрешил передачу адаптированных файлов `platform/vita` под лицензией **MIT** с атрибуцией (2026-12-08). До этого разрешения проект не содержал лицензии на `platform/vita`, и перенос был запрещён правилом 6 `docs/agent-execution-plan.md`.

**Источник:** `/home/ing156/projects/maxPayne2VitaPC`, ветка `t017-main-core-cpu`, commit `98ef8a6` (`98ef8a62805d07abd2dad48f52dda5e368f25b18`). Worktree на момент фиксации dirty (798 записей), поэтому для каждого файла дополнительно фиксируется blob прочитанной версии.

| Исходный файл | Целевой файл | Blob HEAD | Blob прочитанной версии | Что адаптируется | Что исключается |
|---|---|---|---|---|---|
| `platform/vita/gxm_common.h` | определяется A7 | `a62f542…` | `4d4f223…` | declarative API lifecycle/память/программы | `MP2_` имена, 960×544/triple buffer, A5 ring, GPU timing, reflection/offscreen, `count_pixels`, wait notes |
| `platform/vita/gxm_common.c` | определяется A7 | `cbd8b71…` | `7cd8129…` | GXM init/fini, display queue, surfaces, patcher, uniforms, begin/end/present | half-res mirror target, `halfres.txt`, `scenesPerFrame`, hardcoded `app0:shaders/*`, GPU poller, A5 stamps, RED_FILL, `depth_store` |
| `platform/vita/main_gxm.c` | определяется A7 | `c836eac…` | `755b3a6…` | только форма `main()` | ~90% MP2 scene/report/episode/profile/clock code |
| `platform/vita/tex_gpu.*` | определяется A7 | фиксируется A7 | фиксируется A7 | sampler setup, linear RGBA8 upload, swizzled BC, LOD bias | MP2T container parsing, neutral lightmap, MP2 stats |

Точный перечень перенесённых файлов и размеры правок заполняются при фактической адаптации (A3/B2). MIT-разрешение владельца от 2026-12-08 и перечень покрытых файлов добавлены в `NOTICE.md`; `LICENSE` расширен на `port/cpp/` с исключением `port/cpp/third_party/`, где действуют собственные лицензии upstream. Blob-хеши выше относятся к прочитанной версии dirty worktree — при переносе файлов фиксировать их повторно.

Для асинхронной телеметрии 2026-12-10 использованы принципы poller-а
`platform/vita/gxm_common.c` и ограниченного окна `platform/vita/perf_window.h`.
Прочитана рабочая копия MP2 с HEAD `2db4406bc2ad11f88637c530f1e17cb817714613`.
Git blob прочитанных файлов — `7cd8129b6ab20b0c8babb6cb17e33bf5aad0759e`
и `aca530db6232fb07621177c765b9b4afaa699d89` соответственно. Реализация
адаптирована к ID кадров и lifecycle SRHD, файлы MP2 целиком не переносились.

**Не переносится ни при каких условиях:** MP2 scene/room/model/audio modules, MP2 `.gxp`, MP2 RAS/LDB/RPS/MP2T форматы и конвертеры как «форматы Space Rangers», MP2 текстуры/звуки/скрипты, локальные пользовательские данные.

## Данные Space Rangers HD

Установка GOG читается только через `SRHD_GOG_ROOT` (в этой среде `/mnt/c/Program Files (x86)/GOG Galaxy/Games/Space Rangers HD A War Apart`). Подтверждённые хеши:

```text
Rangers.exe  83300344af802bc51e64389c58f047e5afdf195c133048098be3881fae29ed98
okgf.dll     0ca91f482e1490bcf71da0672d1a72604a591f1b415dbc4c4f329f176eea5d55
zlib.dll     ac25f74b02842b7e67d0cd290bcab4ff315832e7a17969ab45f5b4d7b5c80ef5
MatrixGame.dll dd05c3cc9d372448676d4d666a35e6f81e88ea49da7d911ede00c85b69b43c5b
```

Эти файлы, а также `.pkg`, `.dat`, сохранения и пользовательские конфигурации не попадают в Git, тестовые fixtures, отчёты, сборки и VPK. Пользователь должен самостоятельно скопировать лицензированные данные в свою установку.
