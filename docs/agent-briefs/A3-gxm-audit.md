# Бриф A3. Проверить переносимое GXM ядро и shader toolchain

- **Тип работы:** read-only технический аудит (с одним контрольным запуском компилятора шейдеров в `/tmp`).
- **Владелец:** Vita/GXM агент.
- **Выход:** `docs/gxm-integration-audit.md`.
- **Зависимости:** A7 (атрибуция MP2-кода) — для итоговой формулировки лицензии; техническая часть независима.
- **Не делать:** не редактировать, не перезаписывать, не сбрасывать `maxPayne2VitaPC`; не копировать `.gxp` и игровые данные MP2; не считать build-cache доказательством воспроизводимой сборки.

## Входы

- `/home/ing156/projects/maxPayne2VitaPC`, ветка `t017-main-core-cpu`, HEAD `98ef8a6` (в плане указан устаревший `903f40d`). Worktree dirty: 798 записей (143 modified, 2 deleted, 653 untracked). Все три ключевых файла (`platform/vita/gxm_common.c`, `gxm_common.h`, `main_gxm.c`) отличаются от HEAD.
- VitaSDK: `VITASDK=/usr/local/vitasdk`, gcc/arm-vita-eabi 15.2.0, сборка SDK от 2026-08-25; GXM — `arm-vita-eabi/include/psp2/gxm.h`, `libSceGxm_stub.a`; zlib 1.3.2 (`libz.a`, `zlib.h`); `vita-pack-vpk`, `share/vita.cmake`, `share/vita.toolchain.cmake`.
- Shader toolchain: `/home/ing156/projects/maxPayne2VitaPC/local/sony-sdk/bin/psp2cgc` (wine-обёртка над `host_tools/bin/psp2cgc.exe`, Sony SDK 3.570). SHA-256 exe: `dae6c92bb97b2b8adfa26a3f85589e80eacf4ba88d2d6189bff4eaa6c87a4e27`. В самом VitaSDK `psp2cgc` нет.
- Лицензия: в MP2 нет `LICENSE`/`NOTICE`; владелец кода (ing156) разрешил передачу адаптированных файлов `platform/vita` в SRHDW под **MIT** с атрибуцией — детали в A7.

## Что уже установлено

**`gxm_common.h` (195 строк) / `gxm_common.c` (833 строки):**

- Game-agnostic ядро ≈ 480–500 строк `.c` и ≈ 95 строк `.h`: `mp2_gfx_init/fini` (`:200-292`, `:397-436`), display callback и swap queue (`:59-103`, `:812-833`), CDRAM/USER block allocation и USSE mapping (`:105-167`), depth/color surfaces и render target (`:303-326`), patcher buffer (`:328-346`), `mp2_program_register/destroy` (`:439-482`), attribute/program create (`:484-524`), uniforms и state (`:572-619`), clear и fullscreen draw (`:621-670`), begin/end frame (`:533-557`, `:812-833`).
- MP2-специфика ≈ 330–360 строк `.c`: GPU-timing poller `mp2gpu` (`:672-810`) и A5 ring (`:59-102`, `:782-810`), half-res mirror target (`:169-198`, `:322-326`), `halfres.txt` → DF32M depth (`:293-302`), `MP2_WAREHOUSE_BULLET_FX` → `scenesPerFrame=2` (`:313-317`), offscreen/reflection surfaces (`:259-279`, `:541-557`), `mp2_gfx_count_pixels` (`:646-670`), `store_depth` из `scene_particles` (`:526-531`), жёстко зашитые `app0:shaders/{color_v,color_f,clear_v,clear_f}.gxp` (`:349-350`, `:374-375`), attribute layout POSITION f32×3@0 + COLOR f32×3@12 stride 24 (`:40`, `:351-354`), uniform `wvp` (`:359`) и attribute `aPosition` (`:376-383`).
- В `gxm_common.*` **нет** texture upload — он в отдельном `tex_gpu.h` (36 строк) / `tex_gpu.c` (170 строк): sampler setup (`:19-26`), загрузка MP2T-контейнера (`:40-84`), linear RGBA8 с паддингом строки до 8 текселей (`:117-127`), swizzled BC1–3 (`:128-137`), CDRAM→USER fallback (`:82-104`), LOD bias (`:161-169`). Зависимость от MP2-формата — `src/render/tex_format.h` (`mp2t_parse`, `mp2t_swizzle`) — заменяемая.
- `main_gxm.c` (101 075 байт, 1598 строк) на ~90% MP2-специфичен. Из него берётся только форма `main()` (`:800`): `mp2_gfx_init` → scene init → `begin/clear/draw/end` → `fini`.

**Shader build:**

- Cg-исходники `platform/vita/shaders/*.cg` (53 файла, из них 3 untracked), каждый с собственной строкой вызова `psp2cgc -profile sce_vp_psp2|sce_fp_psp2 -entry main -o <out>.gxp <src>.cg`.
- Правила CMake: `platform/vita/CMakeLists.txt:35-122` (`MP2_PSP2CGC`, `find_program`, 63 stage, alias-entries с Alternate `-entry`, `add_custom_target(mp2_shaders ALL ...)`); при отсутствии компилятора `:120-122` только `WARNING` → VPK без шейдеров, что на устройстве падает при `fopen("app0:shaders/color_v.gxp")` (`docs/research/T09-SCENE.md:842-846,863-866`). Два target'а требуют `psp2cgc` жёстко (`:363-365`, `:370-375`).
- `.gxp` в git не закоммичены; на диске ~12 503 файла в git-ignored build/local каталогах. Отработанный путь компиляции есть: `local/sony-sdk/bin/psp2cgc` через wine; в CMakeCache нескольких build-директорий зафиксирован `MP2_PSP2CGC:FILEPATH=.../psp2cgc`.
- Ограничение: `psp2cgc.exe` — проприетарный инструмент Sony, лежит в git-ignored `local/`, не подлежит коммиту/распространению; на каждой машине нужен свой экземпляр + wine. Альтернатива на устройстве — `libSceShaccCg_stub.a` / `psp2/shacccg.h` (MP2 не использует, доступность модуля не проверена).

**Vita-линковка (по MP2):** `SceGxm_stub SceDisplay_stub SceCtrl_stub SceIofilemgr_stub ScePower_stub m`; при ошибке `vita-elf-create` «segment 1 overlaps» — `-Wl,--defsym,__sce_headroom=0x2000`. VPK: `vita_create_vpk` мутирует cached `VITA_PACK_VPK_FLAGS`, поэтому MP2 использует обёртку `mp2_create_vpk` со сбросом кэша (`CMakeLists.txt:135-143`).

## Шаги

1. Зафиксировать точное состояние MP2: commit, blob-хеши прочитанных версий трёх файлов, перечень их отличий от HEAD (коротко, без переноса MP2-специфики).
2. Проверить воспроизводимость shader toolchain контрольным запуском (только `/tmp`):
   `<MP2>/local/sony-sdk/bin/psp2cgc -profile sce_vp_psp2 -entry main -o /tmp/opencode/clear_v.gxp <MP2>/platform/vita/shaders/clear_v.cg`
   Записать версию/banner компилятора, exit code и размер/хеш результата.
3. Классифицировать публичный API `gxm_common.h` по разделам 2.1–2.4 отчёта; составить минимальный список файлов для адаптации и для каждого выписать MP2-specific assumptions, которые нужно убрать/заменить.
4. Проверить доступность всех GXM API в `psp2/gxm.h` и наличие библиотек; отдельно подтвердить применимость Vita zlib для `.pkg`/ZL02 (MP2 его не линкует, но SDK-библиотека есть).
5. Сформулировать предложение по API для `port/cpp/include/srhd/render/` (имена, владение буферами, ошибки, upload interface) — **не финализировать**: итоговый контракт вертикального среза фиксирует техлид перед B1/B2.
6. Передать в A7 список файлов, подлежащих атрибуции.

## Команды проверки

```sh
git -C /home/ing156/projects/maxPayne2VitaPC log --oneline -1
git -C /home/ing156/projects/maxPayne2VitaPC status --porcelain | wc -l
git -C /home/ing156/projects/maxPayne2VitaPC diff --stat HEAD -- platform/vita/gxm_common.c platform/vita/gxm_common.h platform/vita/main_gxm.c
/usr/local/vitasdk/bin/arm-vita-eabi-g++ --version
sha256sum /home/ing156/projects/maxPayne2VitaPC/local/sony-sdk/host_tools/bin/psp2cgc.exe
```

## Критерии готовности

Есть перечень переносимых примитивов, требуемые API, зависимости/версии, ограничения лицензий, список MP2-специфичных мест с путями и строками, а также воспроизводимая команда проверки `.gxp` (или чётко описанный блокер). Утверждение «psp2cgc не найден» в планах должно быть исправлено.

## Ограничения и блокеры

- Соседний проект read-only: никаких checkout/reset/stash/clean.
- `psp2cgc` не гарантирован на другой машине; это зависимость окружения, не репозитория.
- Нужна запись лицензии/атрибуции (A7) до переноса кода в `port/cpp/`.

## Handoff

Вернуть: таблицу «файл → что перенимаем → что вырезаем», проверенную команду сборки `.gxp`, список Vita-библиотек и linker options, предложение по render API и список файлов для атрибуции.
