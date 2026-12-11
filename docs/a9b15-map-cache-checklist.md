# A9b15 — кэш карты: короткий чек-лист

Планировочный документ (read-only). `port/cpp` и другие документы не менялись;
создан только этот файл. Основание — `docs/a9b9-map-cache-impl-checklist.md`,
сверено с текущим кодом. Цель: при статичной камере не перепроецировать и не
перезаливать карту; при движении — один rebuild/update на кадр без роста
аллокаций.

## 0. Факты

- A9b2 перепроецирует линии каждый rebuild и теряет полигоны
  (`tools/srhd_vita_slice.cpp:2584-2607`); карта не участвует в кадровом цикле
  (`:2887` рисует только `ui_texture`).
- `GxmRenderer::upload` каждый вызов аллоцирует `Block`
  (`src/render/gxm_renderer.cpp:650-706`), освобождение — только в `shutdown`
  (`:605-620`). `Texture` хранит только descriptor (`:140-142`), `update` в
  контракте нет (`include/srhd/slice_contract.hpp:29-38`).
- `screen_bases[2]` = 960×544 BGRA ≈ 2.04 МиБ; в полёте `kBufferCount=3`
  (`gxm_renderer.cpp:29`). `begin_frame` ждёт только свой back-буфер (`:711-724`).

## 1. Поля кэша и dirty

- [ ] `ArcadeMapCache`: `Image base` (переиспользуется), `TextureHandle texture`,
  `MapBasis basis`, `ArcadeCamera last_camera`, `const ArcadeMap* map`,
  `radius`, `include_polygons`, `has_camera`, `dirty`, `point_unit`.
- [ ] Счётчики: `rebuilds`, `updates`, `reuses`, `uploads`, `last_rebuild_us`.
- [ ] `point_unit` пересчитывать только при смене `map`/`radius`; `basis` — один
  раз на rebuild; в горячем цикле только `dot`/проекция, без `sin/cos`.
- [ ] Hard dirty (rebuild + update): смена `map`, `radius`, `fov_degrees`,
  `scale`, `center_x/y`, размера viewport, `include_polygons`, первый кадр,
  переход `D`.
- [ ] Soft dirty (камера): `|Δlongitude|, |Δpolar|, |Δbearing| > 1e-3°`;
  `|Δdistance| > 0.1`; `|Δfov|, |Δscale|, |Δcenter| > 1e-9`.
- [ ] **Не** dirty: HP, `hostiles`, `objective`, корабли, курсор, меню,
  выбранная строка. Динамический слой — отдельно (§3).
- [ ] Dirty снимать только после фактического `rebuild + update`.

## 2. Текстура: update вместо upload

- [ ] В `slice::Renderer` добавить `virtual void update(TextureHandle, const Image&)`.
- [ ] `GxmRenderer::Texture` дополнить `data`, `pitch`, `width`, `height`,
  `bytes`; `upload` заполняет их и создаёт `Block`.
- [ ] `update` валидирует формат/stride/размер (как `upload`, `:657-672`) и
  копирует строки в существующий `Block`; handle и descriptor не меняются.
- [ ] `gpu_stride = align_up(max(width,8),8)*4`; хвост строки заполнять нулями.
- [ ] `upload` — только первый кадр/смена размера или формата карты; в
  установившемся режиме — `update` на dirty или ничего. Смена карты того же
  размера — `update`.
- [ ] Синхронизация перед in-place `update`: дождаться всех `kBufferCount=3`
  использований (notifications `buffer_frame[b]`) либо `sceGxmFinish`.
- [ ] Fallback — double buffer (2 `Image` + 2 текстуры), только если in-place
  не держит бюджет; `release`+`upload` в штатном режиме запрещён.
- [ ] Ошибка `update`: один лог, не рисовать невалидную текстуру, оставить
  предыдущий кадр.

## 3. Интеграция в срез и логи

- [ ] Поднять `arcade_map`, `loop_world`, `camera`, `ArcadeMapCache` из
  `try`-блока (`srhd_vita_slice.cpp:2393-2678`) в состояние сессии.
- [ ] Заменить A4-заливку (`:2404-2512`) и A9b2-перепроекцию (`:2584-2607`)
  одним `rebuild_map_base(cache, map, camera, include_polygons)`.
- [ ] Вернуть полигоны в follow-вид; убрать дублирующий локальный `project`/
  `draw_line`. `draw_line` писать BGRA напрямую с клипом, не через `fill_rect`.
- [ ] `cache.base` — только карта; маркеры/HP/offscreen/HUD писать в отдельный
  scratch (копия `base` + overlay), не в `base`.
- [ ] В кадровом цикле (`:2820-2890`): dirty-check → rebuild/update →
  `draw(cache.texture,...)` → динамический слой; `ui_texture` — только меню.
- [ ] Разобраться с `render_screen` → `upload` на каждое `ui_changed`
  (`:2258`, `:2820-2822`) — отдельная утечка, картой не маскировать.
- [ ] Logs (одна строка на rebuild, reuse — счётчик):

```text
arcade map cache: rebuild <n> reuse <n> updates <n> uploads <n> bytes 2088960 us <n>
arcade reproject: points 13097 lines <n> polys <n> us <n>
arcade marker: player <vis> enemies <visible>/<total> offscreen <n>
```

- [ ] `uploads` не растёт после первого кадра/смены размера; `us` — только
  последний rebuild+update.

## 4. Тесты и приёмка

- [ ] Host-тесты `tests/game/arcade/map_cache_tests.cpp`:
  - C1 статичная камера → 0 rebuild/update, `reuses++`;
  - C2 сдвиг > порога → ровно 1 rebuild/update за кадр;
  - C3 3 тика за кадр → 1 rebuild по финальной камере;
  - C4 переход `D` → near/far/`k` пересчитаны, dirty;
  - C5 каноническая камера → линии и полигоны как A4;
  - C6 `project_cached` vs `project_point` → `max|Δ| < 1e-6`, ±1 px;
  - C7 смена `fov/scale/center/radius/map/include_polygons` → dirty;
  - C8 10 000 статичных кадров → нет роста heap, `uploads` const;
  - C9 `update` тем же размером → handle не меняется, новый `Block` не создан;
  - C10 смена карты того же размера → `update`, не `upload`.
- [ ] `camera_tests.cpp`: O1–O6 (границы, за экраном, игрок, клиппинг) под
  ASan/UBSan.
- [ ] Команды:

```sh
cmake -S port/cpp -B /tmp/srhd-a9b15-build
cmake --build /tmp/srhd-a9b15-build
ctest --test-dir /tmp/srhd-a9b15-build -R arcade --output-on-failure
```

- [ ] C1–C10, O1–O6 зелёные; A5–A9b14 не сломаны; `-Wall -Wextra -Wpedantic`
  чисто; Release и ASan/UBSan без ошибок.
- [ ] Статичная камера: 0 rebuild/update за кадр, `uploads` постоянно.
  Движение: 1 rebuild/update за кадр, p50/p95 не хуже
  `docs/c2-performance-baseline.md`; >20 мс устойчиво — нет.
- [ ] `arcade map cache ... us` ≤ ~3 мс; overlay/offscreen < 0.5 мс.
- [ ] Прирост памяти ≤ ~2.5 МиБ (≤ ~0.3 МиБ при переиспользовании
  `screen_bases[2]`), без роста по кадрам; число текстур не растёт.
- [ ] Визуально: карта видна, полигоны не пропадают после follow, нет tearing/
  дрожания, offscreen не перекрывает HUD.
