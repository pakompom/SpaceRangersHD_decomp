# A9b21 — срез кэша карты: финальный план

Основание: `docs/a9b20-map-cache-final.md` §1–3, текущий
`srhd_vita_slice.cpp` (аркада ~:2394–2791, цикл :2803–2997), `GxmRenderer`.
Только план: `port/cpp` и другие документы не менялись, коммитов нет.
Номера строк — по текущему файлу; после каждой правки они сдвигаются,
применять хунки по уникальным якорям (удобно снизу вверх).

## 0. Условия входа

Срез нельзя собрать по частям: A4/A9b2 удаляются до того, как кэш начнёт
рисовать. Поэтому A9b21 выполняется одним пакетом после merge:

1. A9b20 §1: `Renderer::update` + `wait_all_buffers` в `GxmRenderer`.
2. A9b20 §2: `ArcadeMapCache` (`map_cache.hpp/.cpp`) и `map_cache.cpp` в
   `srhd_game_arcade`.
3. Зелёные `arcade_map_cache_tests` (C1–C12) на хосте.

Без п.1–2 слайс не компилируется (`update`/`ArcadeMapCache` не существуют).
Сам A9b21 не трогает `GxmRenderer` и `map_cache.*`.

## 1. Порядок правок среза

| # | Якорь (сейчас) | Правка |
|---|---|---|
| 1 | includes :10–19 | после `world.hpp` добавить `#include "srhd/game/arcade/map_cache.hpp"` |
| 2 | :2246–2248 | после `screen_bases.push_back`, до `ui_screen`, вставить hoist-блок (см. §2) |
| 3 | :2399 | удалить локальный `srhd::game::arcade::ArcadeMap arcade_map;` |
| 4 | :2413–2415 | удалить локальный `radius`, использовать `arcade_radius` |
| 5 | :2410–2518 | удалить весь A4: `map_base`, `camera_distance/near/far`, `cot_fov`, `projection_scale`, лямбды `project`/`draw_line`/`color_at`, циклы полигонов/линий, лог `arcade render` |
| 6 | :2587–2613 | удалить A9b2: `map_view`, `fill_rect` 960×544 и повторное проецирование линий |
| 7 | :2614–2641 | удалить маркеры, health bars (прямые `fill_rect` в `screen_bases[2]`) |
| 8 | :2642–2664 | удалить offscreen-цикл, HUD `draw_text`, логи `arcade offscreen`/`arcade markers` |
| 9 | :2748–2785 | GAI декодировать в hoisted `arcade_gai`; оставить двойной `gai_cache.get` (hit/miss); удалить `blit_sprite` в `screen_bases[2]` (:2773–2776), `arcade gai frame`/`arcade gai origin`/`arcade blit` перенести в оверлей |
| 10 | перед `} else {` :2786 | `arcade_cache.adopt_base(std::move(screen_bases[2])); arcade_ready = true;` |
| 11 | анонимный namespace перед `main` (рядом с `log_printf`/`write_perf_report`) | добавить `compose_dynamic_overlay`, `log_map_cache`, `log_map_cache_summary` (§4) |
| 12 | :2929–2933 | до `if (ui_changed)` вставить refresh+compose+publish+лог; сам `ui_changed` загейтить (§5) |
| 13 | :2934–2935 | заменить `renderer.draw(ui_texture, …)` на `frame_texture` (§5) |
| 14 | :2981 перед `renderer.shutdown()` | `log_map_cache_summary(arcade_cache)` |

Удаляемое не должно остаться ни в одном виде: `project`, `draw_line`,
`color_at`, `map_base`, `map_view`, `camera_distance`, `near_depth`,
`far_depth`, `cot_fov`, `projection_scale`, `camera_lines`, `markers`,
`offscreen`. Логи парсинга/мира/nav/journey/камеры (:2401–2409, :2557–2565,
:2674–2746) сохранить.

## 2. Hoist-блок

После `screen_bases.push_back` (:2246), до `std::size_t ui_screen` (:2248):

```cpp
srhd::game::arcade::ArcadeMap arcade_map;
srhd::game::arcade::World loop_world;
srhd::game::arcade::ArcadeCamera camera;
srhd::game::arcade::ArcadeMapCache arcade_cache;
srhd::game::arcade::GaiFrameImage arcade_gai;
double arcade_radius = 1000.0;
bool arcade_ready = false;
```

Все типы default-конструируемы (`World(WorldConfig = {})`). Внутри `try`
(`:2394`) убрать локальные `arcade_map` (:2399), `loop_world` (:2568),
`camera` (:2583), `gai_frame`/`gai_cache`-кадр. `arcade_radius` присвоить
после успешного `parse_arcade_map`: `sphere_radius > 0 ? sphere_radius :
1000.0`; `camera.distance = arcade_radius + 1300.0` (:2586).

## 3. `compose_dynamic_overlay`

Один helper в этом же `.cpp` (не в `map_cache`), вызывается только после
`refresh() == true` — оверлей живёт в `base_`, а не в текстуре:

```cpp
static void compose_dynamic_overlay(
    slice::Image& out, const srhd::game::arcade::World& world,
    const srhd::game::arcade::ArcadeCamera& camera, double radius,
    const srhd::game::arcade::GaiFrameImage& gai);
```

Поведение 1:1 с удалёнными :2614–2658: `fill_rect` маркеры и health bars,
`offscreen_anchor` для врагов, `draw_text("HP 200  HOSTILES 3")`, GAI через
`blit_sprite(out, gai.image, 470 + lround(gai.origin_x*3.0),
262 + lround(gai.origin_y*3.0), 3.0, 1.0)` только при `gai.present`.
Внутри — лог `arcade marker: …` (§6). Камеру/`World` не менять.

## 4. Логи кэша

`log_map_cache(cache, result)` — одна строка на `kUploaded`/`kUpdated`/
`kFailed`; `kReuse`/`kNoMap` не логируются (только счётчики). `rebuild`
логируется при `rebuilt == true` через `arcade reproject`. Summary — один раз
перед `shutdown`.

```text
arcade reproject: points <n> lines <n> polys <n> us <n>
arcade map cache: rebuild <n> reuse <n> update <n> upload <n> fail <n> bytes <n> points <n> lines <n> polys <n> rebuild_us <n> update_us <n>
arcade marker: player <vis> enemies <visible>/<total> offscreen <n>
arcade map cache summary: rebuild <n> reuse <n> update <n> upload <n> fail <n>
```

`bytes/rebuild_us/update_us` брать из `ArcadeMapCache::Stats` (`texture_bytes`,
`last_rebuild_us`, `last_update_us`), а не мерить в слайсе.

## 5. Кадровый цикл

Вставлять после обработки ввода/курсора/`hovered` (:2929), строго до
`renderer.begin_frame()` (:2934):

```cpp
bool rebuilt = false;
if (arcade_ready) {
  rebuilt = arcade_cache.refresh(arcade_map, arcade_radius, camera, true);
  if (rebuilt) {
    compose_dynamic_overlay(arcade_cache.base(), loop_world, camera,
                            arcade_radius, arcade_gai);
    const auto& s = arcade_cache.stats();
    log_printf("arcade reproject: points %zu lines %zu polys %zu us %llu",
               s.points, s.lines, s.polygons,
               static_cast<unsigned long long>(s.last_rebuild_us));
  }
}
const auto cache_result = arcade_ready
    ? arcade_cache.publish(renderer)
    : srhd::game::arcade::ArcadeMapCache::Result::kNoMap;
if (cache_result == srhd::game::arcade::ArcadeMapCache::Result::kUploaded ||
    cache_result == srhd::game::arcade::ArcadeMapCache::Result::kUpdated ||
    cache_result == srhd::game::arcade::ArcadeMapCache::Result::kFailed)
  log_map_cache(arcade_cache, cache_result);
```

Публичный API `ArcadeMapCache` не расширять ради лога: всё нужное уже в
`stats()`.

Гейт `ui_changed` (:2930) и выбор текстуры (:2935):

```cpp
if (ui_changed && !(arcade_ready && ui_screen == 2))
  ui_texture = render_screen(ui_screen, ui_selected, cursor_x, cursor_y, hovered);

const auto frame_texture =
    (arcade_ready && ui_screen == 2 && arcade_cache.has_texture())
        ? arcade_cache.texture()
        : ui_texture;
renderer.draw(frame_texture, 0.0f, 0.0f, 960.0f, 544.0f);
```

`art_texture`/`button_art` (:2936–2941) без изменений. После `move`
`screen_bases[2]` пуст: `render_screen(2, …)` запрещён, это обеспечивает гейт.
`refresh` — после всех тиков мира за кадр (сейчас слайс `loop_world` не
тикает, см. открытые вопросы).

## 6. CMake и тесты

- `port/cpp/CMakeLists.txt:252-263`: в `srhd_game_arcade` добавить
  `src/game/arcade/map_cache.cpp`.
- Новый `port/cpp/tests/game/arcade/map_cache_tests.cpp`; `FakeRenderer :
  slice::Renderer` реализует `upload` и `update` (handle не меняет, 2 МБ не
  копирует), `begin_frame/draw/end_frame/shutdown` — no-op.
- Цель после `arcade_camera_tests` (:483–486):

```cmake
add_executable(arcade_map_cache_tests tests/game/arcade/map_cache_tests.cpp)
target_link_libraries(arcade_map_cache_tests PRIVATE srhd_game_arcade)
target_compile_options(arcade_map_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME arcade_map_cache_tests COMMAND arcade_map_cache_tests)
```

- Сценарии C1–C12 — как в A9b20 §5; слайс-специфичные: C9 (handle не
  меняется), C11 (`pending_` после fail), C12 (`adopt_base` + пустая карта).
- Хост: `cmake -S port/cpp -B /tmp/srhd-a9b21-build && cmake --build … &&
  ctest --test-dir … -R 'arcade|camera'`.
- GXM (`update`, барьер, отсутствие аллокаций) — только Vita по логам и
  `mallinfo`/CSV; host-тесты его не покрывают.

## 7. Риски отката

| Риск | Признак | Откат / митигация |
|---|---|---|
| Вертикальный флип | Карта зеркальна относительно A4 (`y=272-py` vs `y=272+k*dot(up)/zv`) | C5: сверять счётчики линий/полигонов и пиксели на экваториальной камере; при регрессе — флип только в `compose`/`rasterize`, не менять `project_point` (сломает `offscreen_anchor`) |
| Use-after-move | Падение/мусор на MAP после `adopt_base` | Гейт `render_screen(2)` + `frame_texture`; проверить, что ни один путь не зовёт `render_screen(2)` при `arcade_ready` |
| Пустая карта / parse fail | MAP показывает чужой кадр: `screen_bases[2]` уже moved, `has_texture()==false` | `arcade_ready` ставить только при непустых `points`; иначе не делать `adopt_base` и оставить старый MAP-путь; либо отрисовать map-UI fallback до move |
| Потеря UI-слоя | С MAP исчезают layout/overlay/текст (rasterize заливает всё) | Намеренно по A9b20 §3; откат — композит static UI в `base_` до оверлея или заливка только области карты |
| GPU-гонка при `update` | Мигание/порча текстуры на Vita | `wait_all_buffers` до `begin_frame`; при p95-просадке — triple buffer текстуры (+2×2 МБ), не double |
| Память | Рост heap/CSV после включения | `adopt_base` только `std::move`, без копии 2 МБ; `screen_bases[2]` переиспользован; C8 (10 000 кадров) |
| Нет тиков мира | `updates==0`, камера статична, кэш не проверяется в движении | Ожидаемо для среза; приёмка — по C-тестам, живое движение — отдельная задача/открытый вопрос |
| Частичный откат | После revert одного хунка A4 уже удалён, кэш не подключён — MAP пуст | Откатывать `srhd_vita_slice.cpp` целиком (A4+A9b2 возвращаются вместе) или держать ветку/копию; CMake/тесты и `map_cache.*` откатываются независимо |

## 8. Открытые вопросы

1. **Вертикаль:** принять новый `project_point` (правая тройка) или
   сохранить ориентацию A4 флипом в растеризации? От этого зависит C5.
2. **Пустая карта/сбой:** оставлять MAP пустым, сохранять старый UI-fallback
   или не делать `adopt_base` до первого успешного `refresh`?
3. **Живая камера:** в слайсе `loop_world` не тикает и `camera` не следует за
   игроком; добавлять per-frame `step()`/follow в A9b21 или отдельной задачей?
4. **GAI-якорь:** `(470,262)+round(origin*3)` или canvas-центр из
   `gai.bounds` (A9b16)?
5. **`ui_texture`:** upload-per-change (:2264, :2932) чинить здесь или
   отдельной задачей? На MAP он теперь не используется.
