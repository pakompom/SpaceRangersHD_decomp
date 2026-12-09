# A3. Аудит переносимого GXM-ядра и shader toolchain

Дата: 2026-12-08. Тип: read-only аудит с одним контролируемым запуском `psp2cgc` в `/tmp`.
 Единственный изменённый файл SRHDW — этот отчёт. Каталог `/home/ing156/projects/maxPayne2VitaPC` не изменялся: только `ls`, чтение файлов и read-only git-команды; checkout/reset/stash/clean не выполнялись. `.gxp` и игровые данные MP2 в SRHDW не копировались; build-cache не используется как доказательство сборки.

## 1. Точное состояние MP2 (источник прочитанных версий)

| Параметр | Значение |
| --- | --- |
| Ветка | `t017-main-core-cpu` |
| HEAD | `98ef8a6` (`T11: export the remaining comic page sets per batch`) — в плане SRHDW указан устаревший `903f40d` |
| Worktree | dirty: 798 записей = 143 `M`, 2 `D`, 653 `??` |
| Индекс | для трёх ключевых файлов совпадает с HEAD; прочитаны **worktree-версии**, не HEAD |

Blob-хеши (HEAD → прочитанная worktree-версия; diff HEAD, `+/-`):

| Файл (MP2) | HEAD blob | Worktree blob (прочитан) | diff | Образец |
| --- | --- | --- | --- | --- |
| `platform/vita/gxm_common.c` | `cbd8b7134efa03a987fc0c8cea38c1723f97bd5b` | `7cd8129b6ab20b0c8babb6cb17e33bf5aad0759e` | `+8/−3` | 833 строки, 36 112 байт |
| `platform/vita/gxm_common.h` | `a62f542871abc74d077f142f3c491c97d2754786` | `4d4f223268ee929a2023681025a2921ac0795db6` | `+1/−1` | 195 строк, 10 092 байт |
| `platform/vita/main_gxm.c` | `c836eac2db623038d33c3fc44e51680b17a47a18` | `755b3a623d00f7e4c2a72ff715b2f4e5b166279f` | `+306/−9` | 1598 строк, 101 075 байт |
| `platform/vita/tex_gpu.c` | `af3e0b7dbd7a0b98041682a421f990f7d6387ad9` | тот же (чистый) | 0 | 170 строк |
| `platform/vita/tex_gpu.h` | `e742fbe70629d56272a1b9202eefde610ac64685` | тот же (чистый) | 0 | 36 строк |

Характер отличий worktree от HEAD (коротко, всё MP2-специфично и **не** подлежит переносу):

- `gxm_common.c:313-317` — `MP2_WAREHOUSE_BULLET_FX` → `scenesPerFrame = 2`; `gxm_common.c:323` — принудительный сброс в `1` для half-size target; `gxm_common.c:678,694,738` — `#ifdef MP2_WAREHOUSE_PERF_WINDOW` расширен до `|| defined(MP2_T034_ABC)`; `gxm_common.h:146` — тот же guard для `mp2_gfx_gpu_window_us`.
- `main_gxm.c` — включения `t034_abc.h`, `pad_tape_vita.h`, `scene_blur.h`, `particles_probe.h`; поля `mp2_t034_pair_frame` в `A4Rec`, функции `t034_pair_report`/`read_perf_trigger`, флаги `MP2_MAIN_WAIT_TRACE`/`MP2_WORKER_WAIT_TRACE`, остальная инструментация отчётов. Это не ядро рендера.

Итог: переносить нужно worktree-версии `gxm_common.*`/`tex_gpu.*`, но атрибуция (A7) должна фиксировать **оба** хеша — HEAD и использованную версию.

## 2. Проверка окружения и toolchain

### 2.1 VitaSDK / GXM

| Проверка | Результат |
| --- | --- |
| `VITASDK` | `/usr/local/vitasdk` |
| Компилятор | `arm-vita-eabi-g++ (GNU Tools for ARM Embedded Processors) 15.2.0` |
| Сборка SDK | файлы `psp2/gxm.h`, `libSceGxm_stub.a`, `share/vita.cmake`, `share/vita.toolchain.cmake` от 2026-08-25 14:04 |
| `psp2/gxm.h` | есть, 115 622 байт; `psp2/shacccg.h` есть, 5 015 байт |
| `libSceGxm_stub.a` | есть, 235 934 байт |
| `libSceShaccCg_stub.a` | есть, 27 616 байт; MP2 его не линкует, доступность модуля на устройстве не проверялась |
| API/константы | все 56 уникальных символов `sceGxm*`, встречающихся в `gxm_common.c` и `tex_gpu.c`, найдены в `psp2/gxm.h`; все 41 константа `SCE_GXM_*` тоже найдены. Пропусков нет |
| `psp2cgc` в VitaSDK | отсутствует — это внешний инструмент Sony |

Команда проверки (read-only):

```sh
grep -hoE 'sceGxm[A-Za-z0-9_]+' <MP2>/platform/vita/gxm_common.c <MP2>/platform/vita/tex_gpu.c | sort -u
# каждый символ сверен: grep -qw "$s" /usr/local/vitasdk/arm-vita-eabi/include/psp2/gxm.h
```

### 2.2 Shader toolchain: один контролируемый smoke-запуск

Инструмент: `<MP2>/local/sony-sdk/bin/psp2cgc` — shell-обёртка `WINEDEBUG=-all exec wine64 ../host_tools/bin/psp2cgc.exe "$@"`, комментарий в ней указывает Sony Vita SDK 3.570 host tools. `wine` доступен (`/usr/bin/wine`), но `psp2cgc` **не** в `PATH`. `sha256sum .../host_tools/bin/psp2cgc.exe` = `dae6c92bb97b2b8adfa26a3f85589e80eacf4ba88d2d6189bff4eaa6c87a4e27` (совпадает с брифом).

Выполнена ровно одна компиляция (выход только в `/tmp/opencode`):

```sh
<MP2>/local/sony-sdk/bin/psp2cgc -profile sce_vp_psp2 -entry main \
  -o /tmp/opencode/clear_v.gxp <MP2>/platform/vita/shaders/clear_v.cg
```

| Результат | Значение |
| --- | --- |
| Exit code | `0` |
| stdout / stderr | пустые (баннер/версия CLI при этих флагах не печатаются; версия 3.570 взята из комментария обёртки, не из вывода) |
| Файл | `/tmp/opencode/clear_v.gxp`, 252 байта |
| SHA-256 | `7fb301bc3693675b0808b02a26ef3a5fbfe55125902acb4eed74d718d3323401` |
| Первые 16 байт | `47 58 50 00 01 05 50 03 fa 00 00 00 dc 25 34 74` (магика `GXP\0`) |

Вывод: утверждение «`psp2cgc` не найден» неверно — рабочий путь есть и воспроизведён. Это зависимость **окружения**, не репозитория: проприетарный `psp2cgc.exe` лежит в git-ignored `local/`, не коммитится и не распространяется; на каждой машине нужны свой экземпляр и wine. В CMakeCache нескольких build-директорий MP2 зафиксировано `MP2_PSP2CGC:FILEPATH=<MP2>/local/sony-sdk/bin/psp2cgc` (встречается и пустой `FILEPATH=`, и `UNINITIALIZED=...`) — кэш не является доказательством воспроизводимости.

Правила сборки шейдеров MP2: `platform/vita/CMakeLists.txt:35-122` — `MP2_PSP2CGC` (cache/FILEPATH + `find_program`), 63 статических stage из `shaders/*.cg` (`:58`), profile `sce_vp_psp2`/`sce_fp_psp2` по суффиксу `_v`/`_f` (`:59-63`), alias-entries с Alternate `-entry` (`room_fc`→`main_cutout`, `roompoint4_v`→`main4`, `roompointb*_v`→`mainB*` и др., `:66-100`), `add_custom_command` (`:102-107`), `add_custom_target(mp2_shaders ALL ...)` (`:119`). 53 `.cg`-файла на диске, 3 untracked (`contrast_remap_f.cg`, `sprite_f.cg`, `sprite_v.cg`). При отсутствии компилятора `:120-122` только `WARNING` → VPK без `.gxp`; на устройстве это падает при `fopen("app0:shaders/color_v.gxp")`. Два target'а требуют `psp2cgc` жёстко: `:363-365` (`MP2_TAAU_LITE`) и `:370-375` (`MP2_WAREHOUSE_BULLET_FX`).

### 2.3 zlib, VPK, linker

- `zlib.h`: `ZLIB_VERSION "1.3.2"`; `libz.a` (92 398 байт) — архив для `arm-vita-eabi`, содержит `zlibVersion`, `uncompress`, `inflateInit2_`, `deflateInit2_`. Применим для `.pkg`/`ZL02`: SRHDW уже использует `find_package(ZLIB REQUIRED)` + `ZLIB::ZLIB` (`port/cpp/CMakeLists.txt:5,12`), `port/cpp/src/package_reader.cpp:12` и ZL02-ветка. MP2 GXM-таргеты `zlib` не линкуют.
- Риск кросс-компиляции: `vita.toolchain.cmake`/`vita.cmake` не фиксируют `ZLIB_ROOT`; при сборке под Vita нужно явно направить `find_package(ZLIB)` в `/usr/local/vitasdk/arm-vita-eabi` (там же есть `lib/pkgconfig/zlib.pc`), иначе будет взят host-zlib.
- VPK: `vita-pack-vpk` присутствует; `vita_create_vpk` определён в `share/vita.cmake:361-449`; отдельного бинарника `vita_create_vpk` нет (это cmake-макрос). MP2 обходит мутацию кэша `VITA_PACK_VPK_FLAGS` макросом `mp2_create_vpk` (`CMakeLists.txt:134-143`): `unset(VITA_PACK_VPK_FLAGS)` + `unset(... CACHE)` перед вызовом, плюс `add_dependencies(<target>-vpk mp2_shaders)`.
- Vita-библиотеки GXM-таргетов MP2: `SceGxm_stub SceDisplay_stub SceCtrl_stub SceIofilemgr_stub ScePower_stub m` (`:148,158,168,196,...`). Дополнительно в episode-сборках: `SceAudio_stub`, `SceTouch_stub`, `${MP2_COMIC_JANSSON}`, `${MP2_BULLET_ARCHIVE}` (`:358-359`).
- Linker options: `-Wl,--defsym,__sce_headroom=0x2000` (`:356` для `mp2_episode`, `:548` для `mp2_blowing`) при ошибке `vita-elf-create` «segment 1 overlaps»; `vita_create_self(... UNSAFE)` (`:149` и др.).

## 3. Классификация API `gxm_common.h/.c`

### 3.1 Game-agnostic ядро (переносить после адаптации имён/конфигурации)

| Раздел | Что | Места в MP2 |
| --- | --- | --- |
| Инициализация/завершение | `mp2_gfx_init/fini`, `STEP`-диагностика (`g->step`, `g->last_error`), инициализация GXM/context/patcher, terminate/free | `h:106-108`, `c:14-23`, `c:200-395`, `c:399-436` |
| Память | `mp2_cdram_alloc`, `mp2_user_alloc`, `alloc_block/alloc_gpu_block`, `usse_alloc`, выравнивание 256 KiB / 4 KiB, USSE mapping | `h:110-112,34-37`, `c:25-32,42-45,105-167` |
| Display/swap | display callback, `sceDisplaySetFrameBuf` + `WaitVblankStart`, queue add entry, тройная буферизация, sync objects, `front/back` | `c:59-71,79-93,243-258,812-833`; `h:39-42,70-72` |
| Поверхности/цели | color/depth surfaces, render target, background depth/stencil, `init_small_target` как общий примитив | `c:169-198,254-258,280-320`; `h:54-61` |
| Patcher/программы | `mp2_program_register/destroy`, `mp2_attribute_register`, `mp2_vertex_program_create`, `mp2_fragment_program_create[_ms]`, release, patcher host alloc/free | `h:44-48,114-130`, `c:47-57,438-524` |
| Uniforms/state | `mp2_gfx_set_vertex_matrix`, `reserve_*_uniforms`, `mp2_gfx_uniform`, `mp2_gfx_set_depth`, `mp2_gfx_note` | `h:168-179`, `c:572-619` |
| Кадр/отрисовка | `mp2_gfx_begin/end`, clear-треугольник и `draw_fullscreen[_raw]`, `sceGxmBeginScene/EndScene/Draw` | `h:132-138`, `c:34-40,533-539,621-644,812-833` |
| Конфигурация | MSAA-варианты (`MP2_MSAA` 0/2/4), размеры/число буферов как параметры, а не константы | `h:14-32`; `c:25-32` |

Ориентир по объёму из брифа: ≈480–500 строк `.c` и ≈95 строк `.h` game-agnostic ядра.

### 3.2 MP2-специфика (вырезать или заменить)

| Место (MP2) | Что именно | Почему не переносится |
| --- | --- | --- |
| `gxm_common.h:28-31` | `MP2_WIDTH 960`, `MP2_HEIGHT 544`, `MP2_BUFFERS 3`, `MP2_MAX_BLOCKS 96` | конфигурация MP2; нужны параметры SRHDW |
| `gxm_common.h:56-59,64-69,78-103` | `depth_data`, `depth_linear`, `store_depth`, `offscreen`, `reflection`, `reflection_texture`, `reflection_small*`, `mp2_program color_*`, `clear_*`, поля ошибок/`attribute_*`/`color_wvp` | сценовые/диагностические состояния MP2 |
| `gxm_common.c:11-12`; `h:190-193` | `mp2_wait_sum/max`, `mp2_wait_note`, `enum MP2_W_*` | MP2-именованная статистика ожиданий |
| `gxm_common.c:59-61,73-102,782-810`; `h:139-166` | GPU-timing poller `mp2gpu`, notification region, ring 8/A5 ring 16, `mp2_gfx_gpu_frame_start/us/window_us/busy/frame_id/a5`, `mp2_a5` | инструментация MP2; при желании оставить только общий счётчик кадров как отдельный опциональный модуль |
| `gxm_common.c:169-198,259-279,322-326,541-557` | half-res mirror/reflection/offscreen target, общий depth для mirror | специфические проходы MP2 (стекло/лужи/blur) |
| `gxm_common.c:293-302`; `h:58` | проверка `MP2_DATA_ROOT "halfres.txt"` → `DF32M`/LINEAR depth | MP2-флаг и MP2-путь данных |
| `gxm_common.c:313-317` | `MP2_WAREHOUSE_BULLET_FX` → `scenesPerFrame = 2` | режим MP2 (и расхождение с HEAD) |
| `gxm_common.c:526-531` | `depth_store()` вместе с `g->store_depth` из `scene_particles` | MP2-сцена частиц |
| `gxm_common.c:348-383` | жёстко `app0:shaders/{color_v,color_f,clear_v,clear_f}.gxp`; attribute layout POSITION f32×3@0 + COLOR f32×3@12, stride 24; uniform `wvp`; атрибут `aPosition` | контракт шейдеров MP2 — заменяется на SRHDW-описание layout/parameters |
| `gxm_common.c:646-670`; `h:185-188` | `mp2_gfx_count_pixels` с цветами `18,24,32` и красным `0xFF0000FF` | диагностический тест MP2 |
| `gxm_common.c:34-40,387-393` | clear-вершины/индексы, `clear_block`, `CLEAR_INDEX_OFFSET` | можно оставить как общий fullscreen-примитив, но без MP2-шейдеров и имён |
| `gxm_common.c:678,694,738,11-12` | `#if ... MP2_T034_ABC`, `MP2_WAREHOUSE_PERF_WINDOW` | рабочие правки T034/T017 в dirty-версии |

`main_gxm.c` на ~90% MP2-специфичен: 1598 строк отчётов, сцен, таймингов, T031/T032/T034, эпизодов. Из него берётся только **форма** `main()` (`c:800`, `861`, `1158-1190`, `1583`): `mp2_gfx_init` → scene init → `begin → clear → draw → end` → `fini`. Переносить файл целиком или копировать его код не рекомендуется; если техлид решит скопировать скелет `main()`, `main_gxm.c` добавляется в список атрибуции.

## 4. Texture upload: `tex_gpu.c/.h` и зависимость от MP2T

Публичный API (`tex_gpu.h`): `mp2_align_texture` (`:20`), `mp2_texture_sampler` (`:22`), `mp2_neutral_texture` (`:24`), `mp2_read_file` (`:26`), `mp2_texset_load` (`:31`), `mp2_texset_free` (`:32`), `mp2_texset_set_lod_bias` (`:34`); структура `mp2_texset` (`:13-18`) и счётчики USER-fallback (`:29-30`).

Механизм (`tex_gpu.c`):

- `:10-12` — таблица `gxm_formats[MP2T_FORMAT_COUNT]`: `U8U8U8U8_ABGR`, `UBC1_ABGR`, `UBC2_ABGR`, `UBC3_ABGR`.
- `:14-17,11 (`h:11`) — выравнивание больше/равно 256 байт.
- `:19-26` — sampler: LINEAR min/mag, REPEAT u/v, mip-filter только при `levels > 1`.
- `:28-38` — нейтральная 8×8 mid-grey текстура (`128*2/255≈1`) как lightmap.
- `:40-61` — чтение файла целиком в `malloc` (`setvbuf(...,_IONBF,0)`).
- `:63-80,117-127` — RGBA8: mip-цепочка только для power-of-two, строка каждого уровня паддится до 8 текселей (не 8 байт), `sceGxmTextureInitLinear`.
- `:128-137` — BC1–3: уже swizzled данные копируются как есть (`set.swizzled`), иначе `mp2t_swizzle`; `sceGxmTextureInitSwizzled`.
- `:99-104` — один CDRAM-блок на набор; при нехватке contiguous CDRAM — fallback в USER RAM с учётом `mp2_texset_user_sets/bytes`.
- `:139-151` — ошибка возвращает исходную строку (`__LINE__`), `g->last_error` = код `sceGxm`, при ошибке ничего не остаётся аллоцировано.
- `:161-169` — LOD bias для `count + extra` дескрипторов.

Зависимость от MP2-формата: `tex_gpu.c:3` включает `../../src/render/tex_format.h`; `mp2t_parse` (`:91`), `mp2t_swizzle` (`:131`), `MP2T_RGBA8` (`:98,117`), `MP2T_FORMAT_COUNT` (`:10`), поля `mp2t_entry {format,width,height,levels,data_size,data_offset}` и `mp2t_set {count,entries,swizzled}`. Это **заменяемый** контейнер: в SRHDW источник байтов — `srhd::PackageReader` + GI-декодер (`assets/`), а `mp2t_parse/mp2t_swizzle` переносить нельзя. Сам приём (CDRAM-блок, выравнивание, InitLinear/InitSwizzled, sampler, LOD bias, USER-fallback) остаётся полезным; для вертикального среза достаточно RGBA8, BC1–3 можно отложить до появления доказанного формата SRHDW.

## 5. VPK и linker: что учесть в SRHDW

- Библиотеки минимума: `SceGxm_stub SceDisplay_stub SceCtrl_stub SceIofilemgr_stub ScePower_stub m`.
- При `vita-elf-create` «segment 1 overlaps»: `-Wl,--defsym,__sce_headroom=0x2000`.
- `vita_create_self(... UNSAFE)`; `vita_create_vpk` — cmake-макрос из `share/vita.cmake`.
- Очищать `VITA_PACK_VPK_FLAGS` перед каждым VPK (иначе `FILE` из предыдущего VPK попадут в следующий).
- Шейдеры должны быть в VPK как `shaders/<name>.gxp`; сборка `.gxp` обязательна как отдельный target, а не «тихо отсутствующий» шаг.

## 6. Предложение по API для `port/cpp/include/srhd/render/` (НЕ финальное)

Контракт вертикального среза фиксирует техлид до B1/B2; ниже — кандидат для обсуждения. Стиль — как в `srhd/package_reader.hpp` (C++17, `namespace srhd`).

Предлагаемые заголовки:

- `render/types.hpp` — `enum class RenderError { Ok, InitFailed, OutOfMemory, InvalidProgram, InvalidParameter, UnsupportedFormat, IoError, DeviceLost }`; шаблон `Result<T>` с `value()`, `error()`, `step`/`source_line` (аналог `g->step`), без исключений на Vita-пути; `Size`, `SampleCount`.
- `render/device.hpp` — `class GxmDevice` (не копируемый, RAII): `static Result<GxmDevice> create(DeviceConfig{width,height,swap_chain,sample_count,shader_root})`; `Result<Frame> begin_frame()`, `void present(Frame&&)`; владеет context, patcher, display-очередью, memory blocks, framebuffer/depth. Конфигурация вместо `MP2_WIDTH/MP2_BUFFERS/MP2_MSAA`.
- `render/shader.hpp` — `ShaderProgram` (register/unregister `.gxp` из `std::span<const std::uint8_t>`, копирует байты в-owned память), `VertexLayout`/`VertexStream` (атрибуты задаются данными, не хардкодом POSITION/COLOR), `UniformWriter` (reserve + typed write), `BlendState`/`DepthState`.
- `render/texture.hpp` — `struct TextureDesc { width,height,mips,format,filter,address_mode,swizzled }`; `class TextureCache` с `Result<TextureHandle> upload(std::span<const std::uint8_t> bytes, TextureDesc desc, UploadPolicy policy)`, `release(handle)`, `set_lod_bias(handle, bias)`. Caller владеет CPU-байтами и может их освободить сразу после вызова; GPU-память и дескрипторыowned кэшем. `UploadPolicy`: `PreferCdram` / `AllowUserRam` (последний — явный, с measurable slowdown).
- `render/frame.hpp` — RAII `Frame` для `begin/end`, чтобы нельзя было забыть `sceGxmEndScene`.

Владение и ошибки: никаких «голых» указателей, переживших вызов; все GPU-блоки/free и program/texture destruction — в деструкторах; первая отрицательная ошибка сохраняется с номером строки (`step`) для отчёта на устройстве. Именование без префикса `mp2_`. Парсинг SRHDW-форматов остаётся в `assets/`, рендер получает уже декодированные байты — так зависимость от MP2T не проникает в `render/`.

## 7. Таблица «что переносим / что вырезаем»

| Файл MP2 | Что переносим (адаптируя) | Что вырезаем |
| --- | --- | --- |
| `platform/vita/gxm_common.h` | типы/структуры device, display, program, block; декларации init/fini, alloc, program/attribute/vertex/fragment, frame/clear/uniform/depth; параметризованные размеры и MSAA | `MP2_*` константы (960×544, 3 буфера), A5/GPU-timing проект, offscreen/reflection/depth-поля MP2, `mp2_gfx_count_pixels`, `mp2_wait_*`, MP2_T034 guard'ы |
| `platform/vita/gxm_common.c` | `STEP`/ошибки, alloc+USSE mapping, display callback/queue, context/patcher, surfaces/render target, program register/create/release, begin/clear/draw/end, uniform helpers | `halfres.txt`→DF32M, `MP2_WAREHOUSE_BULLET_FX`, A5 ring + GPU poller, mirror/offscreen/reflection_small, `depth_store`, `count_pixels`, `app0:shaders/*.gxp`, POSITION/COLOR layout, `wvp`/`aPosition`, MP2-имена |
| `platform/vita/tex_gpu.h`, `tex_gpu.c` | приём загрузки: выравнивание, sampler, RGBA8 linear с паддингом до 8 текселей, swizzled BC1–3, CDRAM→USER fallback, LOD bias, 결과 `__LINE__` | `mp2t_parse`/`mp2t_swizzle`, `MP2T_*`, `mp2_` имена, `mp2_read_file` как публичный API MP2, neutral lightmap константы MP2 |
| `platform/vita/main_gxm.c` | только **форма** `main()`: init → scene/prepare → begin/clear/draw/end → fini | весь MP2-контент: сцены/эпизоды/T031–T034, отчёты, тайминги, контроллер, пал-тейп, clock presets |
| `platform/vita/shaders/clear_v.cg`, `clear_f.cg`, `color_v.cg`, `color_f.cg` | только как справочный синтаксис Cg для psp2cgc (не копировать в VPK) | сами `.gxp` и любые игровые шейдеры MP2; у SRHDW должны быть свои Cg-исходники |
| `platform/vita/CMakeLists.txt:35-122,135-143,145-152` | схема `MP2_PSP2CGC`/`add_custom_command`/`add_custom_target`, `mp2_create_vpk` с очисткой кэша, linker options | имена target'ов/title ID MP2, 63 MP2-stage, CPU clock/тестовые опции, `MP2_` флаги |

## 8. Передача в A7: список файлов для атрибуции

Подтверждаю перечень из брифа A7 (минимальный набор, реально переносимый в `port/cpp/`):

1. `platform/vita/gxm_common.h` — HEAD `a62f5428…`, использована `4d4f2232…`.
2. `platform/vita/gxm_common.c` — HEAD `cbd8b713…`, использована `7cd8129b…`.
3. `platform/vita/tex_gpu.h` — HEAD/использована `e742fbe7…` (чистый).
4. `platform/vita/tex_gpu.c` — HEAD/использована `af3e0b7d…` (чистый).
5. Опционально (если техлид решит использовать как основу): `platform/vita/shaders/clear_v.cg`, `clear_f.cg` — только Cg-исходники, **не** `.gxp`.
6. Build-glue по ссылке: `platform/vita/CMakeLists.txt:35-122,135-143,145-152` — адаптированная логика, не дословная копия.

`main_gxm.c` в минимальный набор **не входит** (берётся только форма `main()`); если будет скопирован какой-либо его код — добавить в реестр с хешами `c836eac2…`/`755b3a62…`. Полные хеши — в разделе 1. Источник: `98ef8a6`, ветка `t017-main-core-cpu`, MIT по разрешению владельца от 2026-12-08; `psp2cgc.exe` — проприетарный внешний инструмент Sony, в реестр A7 заносится отдельной строкой как tool, не как код.

## 9. Ограничения и блокеры

1. MP2 read-only: никаких checkout/reset/stash/clean; все три файла отличаются от HEAD (dirty worktree), поэтому атрибуция обязана фиксировать HEAD и использованную версию раздельно.
2. Лицензия/атрибуция (A7) должна быть зафиксирована **до** переноса кода в `port/cpp/`.
3. `psp2cgc` — проприетарный инструмент Sony в git-ignored `local/`, отсутствует в VitaSDK и в `PATH`; нужен wine + локальная копия `psp2cgc.exe`. Не коммитить/не распространять. CLI при тестовых флагах не печатает версию — 3.570 подтверждена только комментарием обёртки.
4. Без `psp2cgc` MP2-сборка даёт VPK без шейдеров и падает на устройстве; build-cache с `.gxp` не заменяет воспроизводимый toolchain.
5. На устройстве ничего не проверялось: поведение GXM, shadow/depth formats и `libSceShaccCg_stub` остаются непроверенными.
6. `find_package(ZLIB)` в SRHDW не привязан к VitaSDK — при кросс-сборке возможен host-zlib; требуется явный `ZLIB_ROOT`/pkg-config sysroot.
7. `render/` в `port/cpp/include/srhd/` ещё не существует; API из раздела 6 — предложение, финализирует техлид перед B1/B2.
8. В MP2 нет `LICENSE`/`NOTICE`; перенос без записи A7 невозможен.

## 10. Воспроизводимая проверка (только read-only + /tmp)

```sh
git -C <MP2> branch --show-current
git -C <MP2> log --oneline -1
git -C <MP2> status --porcelain | wc -l
git -C <MP2> rev-parse HEAD:platform/vita/gxm_common.c
git -C <MP2> hash-object platform/vita/gxm_common.c
sha256sum <MP2>/local/sony-sdk/host_tools/bin/psp2cgc.exe
<MP2>/local/sony-sdk/bin/psp2cgc -profile sce_vp_psp2 -entry main \
  -o /tmp/opencode/clear_v.gxp <MP2>/platform/vita/shaders/clear_v.cg
sha256sum /tmp/opencode/clear_v.gxp
```
