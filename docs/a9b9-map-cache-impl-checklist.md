# A9b9 — чек-лист реализации кэша карты и `update()` (срез)

Планировочный документ (read-only). `port/cpp` и существующие документы не
менялись; создан только этот файл. Основание — `docs/a9b8-map-cache-checklist.md`,
сверено с текущим кодом. Цель: при статичной камере не перепроецировать и не
перезаливать карту, а при движении делать ровно один дешёвый rebuild/update на
кадр без роста аллокаций.

## 0. Проверенные факты (влияют на план)

- A4-карта рисуется в `screen_bases[2]` один раз (`srhd_vita_slice.cpp:2404-2512`,
  полигоны + линии), затем A9b2 **перезаливает весь экран и рисует только линии**
  (`:2582-2607`) — полигоны теряются.
- Результат после `:2582` нигде не `upload`-ится. Кадровый цикл рисует
  `ui_texture` (`:2820-2832`), поэтому карта в кадре фактически не показывается.
- `GxmRenderer::upload` на каждый вызов выделяет `Block` (`gxm_renderer.cpp:650-706`),
  освобждение — только в `shutdown` (`:605-620`). `Texture` хранит лишь
  `SceGxmTexture descriptor` (`:140-142`); `update`/`release` в контракте нет
  (`slice_contract.hpp:29-38`).
- `loop_world`/`camera` локальны в загрузочном блоке (`:2562-2580`), `World::step`
  в кадре нет. Сейчас статичная камера = статичная сцена; кэш должен быть готов
  к fixed-step позже.
- Количество точек/линий/полигонов: 13097 / 4844 / 10441 (`verify_vita_run.py:285`).
  `screen_bases[2]` = 960×544×4 = 2 088 960 B; кадров в полёте `kBufferCount=3`
  (`gxm_renderer.cpp:29`).

## 1. Кэш: поля, dirty, каденция

### 1.1 Поля (сессия слайса)

```cpp
struct ArcadeMapCache {
  srhd::slice::Image base;                    // 960x544 BGRA, переиспользуется
  srhd::slice::TextureHandle texture = srhd::slice::kInvalidTexture;
  srhd::game::arcade::MapBasis basis{};       // c/forward/right/up/k/near/far
  srhd::game::arcade::ArcadeCamera last_camera{};
  const srhd::game::arcade::ArcadeMap* map = nullptr;
  double radius = 1000.0;
  bool include_polygons = true;
  bool has_camera = false;                    // первый rebuild обязателен
  bool dirty = true;
  std::vector<Vec3f> point_unit;              // 13097, 1 раз на map/radius
  std::uint32_t rebuilds = 0, updates = 0, reuses = 0, uploads = 0;
  std::uint64_t last_rebuild_us = 0;
};
```

- `base`/`point_unit` не перевыделять на rebuild; `point_unit` — только при смене
  `map`/`radius`.
- `basis` считать один раз на rebuild (sin/cos камеры), в цикле — только `dot`.
- Политику `include_polygons` зафиксировать в слайсе; смена флага — hard dirty.

### 1.2 Dirty

Hard dirty (всегда rebuild): смена `map`, `radius`, `fov_degrees`, `scale`,
`center_x/y`, размера viewport/экрана, `include_polygons`; первый кадр
(`!has_camera`); переход `D`.

Soft dirty (камера): `|Δlongitude|,|Δpolar|,|Δbearing| > 1e-3°`,
`|Δdistance| > 0.1`, `|Δfov|,|Δscale|,|Δcenter| > 1e-9`.

- Порог 1e-3° достаточен; опционально ужесточить до прогноза сдвига >0.5 px.
- **Не** dirty для базы: HP, `hostiles`, `objective`, позиции/живость кораблей,
  курсор, меню, выбранная строка. Динамический слой — отдельно (§3.2).
- Dirty-флаг снимать только после фактического rebuild+update.

### 1.3 Каденция

1. Первый кадр аркады — rebuild до первого `draw`.
2. Fixed-step: все тики за кадр, rebuild — один раз по финальной камере.
3. `!dirty` — `base`/`texture` не трогаются, `reuses++`, `dirty` сохраняется.
4. Сдвиг > порога — rebuild+update в том же кадре; не более одного на кадр.
5. Бюджет Vita: при перегрузке — база каждый 2-й кадр при движении, маркеры/
   offscreen не прореживать. Dirty держать до реального rebuild.
6. `D`-переход/смена пространства могут требовать rebuild каждый кадр — ок.
7. Без аллокаций и `sin/cos` в горячем цикле; `base`/`point_unit` переиспользуются.

## 2. Текстура: update вместо upload

### 2.1 Основной путь — in-place `update`

- [ ] Добавить в `slice::Renderer`: `virtual void update(TextureHandle, const Image&) = 0;`
      (и `release`, если нужен double buffer).
- [ ] `GxmRenderer::Texture` дополнить `void* data; uint32_t pitch,width,height; size_t bytes;`
      (`gxm_renderer.cpp:140-142`).
- [ ] `upload` заполняет эти поля из `Block`; `gpu_stride = align_up(max(w,8),8)*4`
      (`:666-668`).
- [ ] `update` повторяет проверки формата/stride/размера из `upload` (`:657-672`),
      копирует строки в **существующий** `Block`, handle/дескриптор не меняются.
- [ ] `upload` — только при `texture == kInvalidTexture`, смене размера/формата
      карты; в установившемся режиме — `update` или ничего.
- [ ] `update` ровно на dirty-rebuild, до `begin_frame`/`draw`; `updates++`,
      `rebuilds++`; `last_rebuild_us` — время последнего rebuild+update.
- [ ] Смена карты того же размера — `update`, не `upload`.
- [ ] Ошибка `update`: не рисовать невалидную текстуру, один раз залогировать,
      оставить предыдущий кадр.

### 2.2 Синхронизация (обязательно)

- Текстура карты общая для всех кадров, а `begin_frame` ждёт только свой back-буфер
  (`gxm_renderer.cpp:716-724`). Перед in-place `update` дождаться завершения всех
  `kBufferCount=3` использований: notifications `buffer_frame[b]` для всех `b`,
  либо `sceGxmFinish` при отсутствии notifications.
- При частых rebuild (движение) барьер на каждом кадре может стоить дорого —
  тогда double buffer (2.3).
- Double buffer сам по себе **не** решает 3 in-flight кадра: нужно 3 текстуры или
  барьер; 2 буфера дают только защиту от tearing при редком rebuild.

### 2.3 Fallback (только если `update` не держит бюджет)

- Double buffer: 2 `Image` + 2 текстуры, swap; +~4 МБ (CPU+VRAM). Handle
  менять в `cache.texture` только после успешного upload второго буфера.
- `release`+`upload` на dirty-кадр — крайний случай: аллокация/освобождение 2 МБ,
  churn CDRAM, риск OOM (`upload` сейчас вообще не освобождает). В штатном
  режиме **запрещён**; нужен только если `update` невозможен из-за API.

## 3. Интеграция в срез и логи

### 3.1 Точки правок (`port/cpp/tools/srhd_vita_slice.cpp`)

- [ ] Поднять `arcade_map`, `loop_world`, `camera`, `ArcadeMapCache` из `try`-блока
      (`:2393-2678`) в состояние сессии.
- [ ] Заменить A4-заливку (`:2404-2512`) и follow-перепроекцию (`:2582-2607`)
      одним `rebuild_map_base(cache, map, camera, include_polygons)`; убрать
      дублирующий локальный `project`/`draw_line`.
- [ ] Вернуть полигоны в follow-вид (сейчас теряются, `:2582-2607`).
- [ ] Не писать маркеры/HP/offscreen/HUD напрямую в `cache.base`
      (`:2609-2658`): они не должны переживать rebuild.
- [ ] В кадровом цикле (`:2820-2832`) для аркадного экрана: dirty-check →
      rebuild/update → `renderer.draw(cache.texture,...)` → динамический слой;
      `ui_texture` — только меню. Сейчас карта не рисуется вовсе.
- [ ] На входе/выходе аркады восстановить `screen_bases[2]`/`ui_texture`
      (`compose_screen`, `:2229-2240`).
- [ ] Учесть, что `render_screen` вызывает `upload` на каждое `ui_changed`
      (`:2258`, `:2820-2822`) — отдельная утечка, не маскировать её кэшем карты.
- [ ] Fixed-step можно вводить после C1/C2: dirty-камера и rebuild обязаны
      работать уже на статичной сцене.

### 3.2 Динамический слой (решение по умолчанию)

- `cache.base` — только карта. Пока в кадре нет `World::step`, допустимо печь
  маркеры в `base` на rebuild (статика = корректно).
- После включения fixed-step: маркеры/HUD рисовать в отдельный scratch (копия
  `base` + overlay) и обновлять одну полноэкранную текстуру через `update` на
  тик, либо добавить alpha-blended путь отрисовки мелких спрайтов. Полный
  `upload` на кадр не использовать.
- `draw_line` писать BGRA напрямую с клипом, не через `fill_rect` 1×1
  (`:2437-2459`).

### 3.3 Логи (одна строка на rebuild; reuse — счётчик)

```text
arcade map cache: rebuild <n> reuse <n> updates <n> uploads <n> bytes 2088960 us <n>
arcade reproject: points 13097 lines <n> polys <n> us <n>
arcade marker: player <vis> enemies <visible>/<total> offscreen <n>
arcade hud: hp <n>/<max> hostiles <n> state ACTIVE|VICTORY|EXIT|DEFEAT
```

- `us` — последний rebuild+update, не сумма; `bytes` — фактический BGRA.
- `uploads` должен перестать расти после первого кадра/смены размера.

## 4. Тесты и приёмка

### 4.1 Host-тесты (`port/cpp/tests/game/arcade/map_cache_tests.cpp`)

| # | Сценарий | Ожидание |
|---|---|---|
| C1 | камера та же, `steps=0` | `rebuilds`/`updates` не растут, `reuses++` |
| C2 | сдвиг камеры > порога | ровно 1 rebuild+update/кадр |
| C3 | 3 тика за кадр | 1 rebuild по финальной камере |
| C4 | `D: 21000→2300` | near/far/`k` пересчитаны, dirty |
| C5 | каноническая камера | линии **и** полигоны как A4 (diff 0/счётчики) |
| C6 | `project_cached` vs `project_point` | `max|Δ|<1e-6`, округление ±1 px |
| C7 | смена `fov/scale/center/radius/map/include_polygons` | dirty |
| C8 | 10 000 статичных кадров | нет роста heap/аллокаций, `uploads` const |
| C9 | `update` тем же размером | handle не меняется, новый `Block` не создаётся |
| C10 | смена карты того же размера | `update`, не `upload` |

`camera_tests.cpp` — offscreen O1–O6 из A9b8 §4.1 (границы, фронт-за-экраном,
игрок, клиппинг под ASan/UBSan).

### 4.2 Команды и критерии

```sh
cmake -S port/cpp -B /tmp/srhd-a9b9-build
cmake --build /tmp/srhd-a9b9-build
ctest --test-dir /tmp/srhd-a9b9-build -R arcade --output-on-failure
```

- [ ] C1–C10, O1–O6 зелёные; A5–A9b8 не сломаны; `-Wall -Wextra -Wpedantic` чисто.
- [ ] Release и ASan/UBSan без ошибок.
- [ ] Статичная камера: 0 rebuild/update за кадр, `uploads` постоянно.
- [ ] Динамика: 1 rebuild/update за кадр, p50/p95 не хуже baseline
      (`docs/c2-performance-baseline.md:40`); >20 мс устойчиво — нет.
- [ ] `arcade map cache ... us` ≤ ~3 мс; overlay/offscreen <0.5 мс.
- [ ] `srhd-slice-memory.csv`: прирост ≤~2.5 МБ (≤~0.3 МБ при переиспользовании
      `screen_bases[2]`), без роста в кадрах; число текстур не растёт.
- [ ] Визуально: карта реально видна в кадре, полигоны не пропадают после follow,
      нет tearing/дрожания, offscreen не перекрывает HUD.

## 5. Открытые вопросы

1. `update` in-place с барьером на все 3 буфера или double buffer сразу?
   Если in-place — notification-wait или `sceGxmFinish`?
2. Переиспользовать `screen_bases[2]` или отдельный `arcade_map_base`?
3. Полигоны в follow-виде: вернуть всегда или только по флагу (цена ~10k полигонов)?
4. Динамический слой: печь в `base` на rebuild (пока нет `World::step`) или сразу
   отдельная scratch-текстура через `update`?
5. Нужен ли alpha-blended спрайтовый путь в `Renderer`, или overlay остаётся
   CPU-композитом?
6. `bearing/roll` включать в проекцию сейчас или оставить `0` до
   `projected_heading_deg`?
