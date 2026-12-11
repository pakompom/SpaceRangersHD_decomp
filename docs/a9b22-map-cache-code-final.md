# A9b22 — кэш карты: финальный код-план

Основание: `docs/a9b21-map-cache-slice.md`, `docs/a9b20-map-cache-final.md`,
код `0bbf9bb` (3016 строк), `GxmRenderer`, 960×544 BGRA. Только план:
`port/cpp` и другие документы не менялись, коммитов нет. Номера строк — по
текущему файлу; хунки применять по уникальным якорям снизу вверх.

Пакет: 1) `Renderer::update` + барьер, 2) `ArcadeMapCache` + host-тесты,
3) правки среза. Пока п.1–2 не собраны, срез не компилируется. `GxmRenderer`
и `map_cache.*` не зависят от UI; срез не лезет в приватные поля кэша.

## 1. Новые файлы и точные сигнатуры

Новые:
`port/cpp/include/srhd/game/arcade/map_cache.hpp`,
`port/cpp/src/game/arcade/map_cache.cpp`,
`port/cpp/tests/game/arcade/map_cache_tests.cpp`.

Правятся: `slice_contract.hpp`, `gxm_renderer.hpp/.cpp`, `camera.hpp/.cpp`,
`srhd_vita_slice.cpp`, `port/cpp/CMakeLists.txt`.

### 1.1 Контракт рендерера

`include/srhd/slice_contract.hpp`, рядом с `upload` (`:32`):

```cpp
// true  — пиксели скопированы в существующую текстуру;
// false — handle/формат/размер/барьер не прошли, старая текстура цела.
virtual bool update(TextureHandle texture, const Image& image) = 0;
```

`GxmRenderer` (`gxm_renderer.hpp:28`) и тестовый `FakeRenderer` реализуют оба
метода. `update` — только вне кадра, до `begin_frame`.

### 1.2 GXM-текстура и `update`

`gxm_renderer.cpp:140-142`:

```cpp
struct Texture {
  SceGxmTexture descriptor{};
  void* data = nullptr;          // Block::base, живёт до shutdown
  std::uint32_t pitch = 0;       // gpu_stride, байт
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::size_t bytes = 0;         // pitch * height
  bool update_error_logged = false;
};
```

В конце `upload` (`:700-705`) заполнить все поля; handle, descriptor и `Block`
не пересоздаются. `Impl::update` — после `upload` (`:706`):

```cpp
bool update(slice::TextureHandle handle, const slice::Image& image);
bool fail_update(Texture& tex, const std::string& reason); // лог один раз
```

Проверки как в `upload` (`:657-672`): `initialized`, `!frame_open`, handle,
`kBgra8888`, размеры/stride/pixels, `source_stride <= tex.pitch`. Затем один
`wait_all_buffers()`; при исключении — `fail_update`, копии не было. Копия
построчно `memcpy(source_stride)` + `memset` хвоста `pitch - source_stride`.
Успех сбрасывает `update_error_logged`. `cdram/user`, `sceGxmTextureInitLinear`,
`textures.emplace` в `update` не вызываются.

### 1.3 Барьер

Карту могут читать все `kBufferCount = 3` отправленных кадра. Helper в `Impl`:

```cpp
void wait_buffer(unsigned int b) {
  if (buffer_frame[b] == 0) return;
  if (!gpu_notifications) { sceGxmFinish(context); return; }
  if (gpu_notifications[b] == buffer_frame[b]) return;
  const SceGxmNotification prev{&gpu_notifications[b], buffer_frame[b]};
  check("sceGxmNotificationWait", sceGxmNotificationWait(&prev));
}

void wait_all_buffers() {
  if (!gpu_notifications) { sceGxmFinish(context); return; }
  for (unsigned int b = 0; b < kBufferCount; ++b) wait_buffer(b);
}
```

`begin_frame` (`:716-724`) заменить своим блоком на `wait_buffer(back)`.
`update` зовёт `wait_all_buffers()` один раз. Вызов в том же потоке до
`begin_frame`; после барьера новых GPU-команд нет. Fallback без
notification-регионов — `sceGxmFinish`. При просадке p95 — triple buffer
текстуры карты (3×~2 МБ), не double.

### 1.4 Basis-API

`camera.hpp`:

```cpp
struct Vec3d { double x = 0.0, y = 0.0, z = 0.0; };
struct MapBasis {
  Vec3d c, forward, right, up;          // unit
  double distance = 0.0, radius = 0.0, k = 0.0;
  double near_z = 0.0, far_z = 0.0;
  double center_x = 0.0, center_y = 0.0;
};
MapBasis make_map_basis(const ArcadeCamera& camera, double radius);
bool project_basis(const MapBasis& basis, const Vec3d& unit,
                   double& screen_x, double& screen_y);
bool camera_changed(const ArcadeCamera& a, const ArcadeCamera& b) noexcept;
```

`make_map_basis` = `camera.cpp:41-63` (`k = scale/tan(fov*pi/360)`,
`near_z = distance-radius-100`, `far_z = distance+radius+100`).
`project_basis`: `dot(unit,c)<=0` или `zv = distance-radius*dot(unit,c) <= 0`
или `zv < near_z || zv > far_z` → `false`; иначе
`center + k*radius*dot(unit,right|up)/zv`. `project_point` — тонкая обёртка.
`camera_changed`: `fabs` разницы `longitude/polar/bearing > 1e-3°`,
`distance > 0.1`, `fov_degrees/scale/center_x/center_y > 1e-9`.

### 1.5 `ArcadeMapCache`

`map_cache.hpp`:

```cpp
class ArcadeMapCache {
 public:
  enum class Result { kNoMap, kReuse, kUploaded, kUpdated, kFailed };
  struct Stats {
    std::uint64_t rebuilds = 0, reuses = 0, updates = 0, uploads = 0,
                  failures = 0;
    std::uint64_t last_rebuild_us = 0, last_update_us = 0;
    std::size_t points = 0, lines = 0, polygons = 0, texture_bytes = 0;
  };

  void adopt_base(slice::Image&& image);          // screen_bases[2], 960x544
  bool refresh(const ArcadeMap& map, double radius,
               const ArcadeCamera& camera, bool include_polygons);
  Result publish(slice::Renderer& renderer);
  slice::Image& base() noexcept;
  const slice::Image& base() const noexcept;
  slice::TextureHandle texture() const noexcept;
  bool has_texture() const noexcept { return texture_ != slice::kInvalidTexture; }
  const Stats& stats() const noexcept;

 private:
  slice::Image base_;
  slice::TextureHandle texture_ = slice::kInvalidTexture;
  MapBasis basis_{};
  ArcadeCamera last_camera_{};
  const ArcadeMap* map_ = nullptr;
  double radius_ = 0.0;
  bool include_polygons_ = true, has_camera_ = false;
  bool dirty_ = true;    // нужен rebuild
  bool pending_ = false; // base собран, не отправлен
  std::vector<Vec3d> point_unit_;
  Stats stats_{};
};
```

`adopt_base`: `base_ = std::move(image)`, `texture_ = kInvalidTexture`,
`map_ = nullptr`, `has_camera_ = false`, `dirty_ = true`, `pending_ = false`,
`point_unit_.clear()`, `stats_ = {}`. Требуется 960×544 BGRA.

`map_cache.cpp`, внутренние helpers:

```cpp
Vec3d spherical_unit(double longitude_deg, double polar_deg); // как sph()
void rasterize_map(const ArcadeMap&, const MapBasis&,
                   const std::vector<Vec3d>&, bool include_polygons,
                   slice::Image&, Stats&);
void draw_segment(slice::Image&, int x0, int y0, int x1, int y1,
                  std::uint32_t bgra);
std::uint64_t elapsed_us();
```

`rasterize_map`: залить `{8,10,16,255}`; полигоны — 3 видимых угла → 3 линии;
линии — только `line.visible`, проверять индексы `points`; BGRA напрямую,
отрезок клиппингом к viewport до Bresenham; без `fill_rect` 1×1 и
`srhd_ui_text`. `Stats.lines/polygons` — нарисованные; `points` —
`map.points.size()`. `texture_bytes = ((max(width,8)+7)/8*8)*4*height`
(960×544 ≈ 2 088 960).

## 2. Dirty keys

| Ключ | Условие |
|---|---|
| hard | `!has_camera_ \|\| map_ != &map \|\| map.points.size() != point_unit_.size() \|\| radius_ != radius \|\| include_polygons_ != include_polygons \|\| base_.width != 960 \|\| base_.height != 544` |
| soft | `camera_changed(last_camera_, camera)` |
| rebuild | `hard \|\| soft \|\| dirty_` |
| unit | `map_ != &map \|\| point_unit_.size() != map.points.size()` |
| publish upload | `texture_ == kInvalidTexture` |
| publish update | `pending_ && has_texture()` |
| reuse | `!pending_ && has_texture()` |
| fail | `pending_ && !has_texture()` после неудачного upload/update |

`refresh` возвращает `false` без изменения `dirty_/stats_`, если
`map.points.empty()` или `base_` не 960×544 BGRA. Иначе при `rebuild`:
единственный `point_unit_.resize` + заполнение, `basis_ = make_map_basis(...)`,
`rasterize_map(...)`, `last_camera_ = camera; has_camera_ = true; dirty_ = false;
pending_ = true; ++stats_.rebuilds; last_rebuild_us = elapsed_us();`.

**Не dirty:** HP, `hostiles`, `objective`, позиции/живость кораблей, курсор,
меню, выбранная строка. Карта неизменна при том же `&map` и числе точек.

## 3. Порядок правок среза

Применять снизу вверх; строки — текущие.

| # | Якорь | Правка |
|---|---|---|
| 1 | includes `:10-19` | после `world.hpp` добавить `#include "srhd/game/arcade/map_cache.hpp"` |
| 2 | `:2246` после `screen_bases.push_back` / до `:2248` | hoist-блок §3.1 |
| 3 | `:2399` | удалить локальный `ArcadeMap arcade_map;` |
| 4 | `:2413-2415` | удалить локальный `radius`; после лога `arcade map` задать `arcade_radius = sphere_radius > 0 ? sphere_radius : 1000.0` |
| 5 | `:2410-2518` | удалить весь A4: `project`/`draw_line`/`color_at`, полигоны, линии, лог `arcade render` |
| 6 | `:2568` | убрать локальный `World loop_world(world_config)`; выполнить `loop_world = srhd::game::arcade::World(world_config);` |
| 7 | `:2583` | убрать локальный `ArcadeCamera camera`; заполнить hoisted `camera` (`longitude/polar`, `distance = arcade_radius + 1300.0`) на том же месте |
| 8 | `:2587-2613` | удалить A9b2: `map_view`, заливку 960×544, повторное проецирование линий |
| 9 | `:2614-2664` | удалить маркеры, health bars, offscreen, HUD `draw_text`, логи `arcade offscreen`/`arcade markers` |
| 10 | `:2774-2788` | декодировать в hoisted `arcade_gai`; оставить двойной `gai_cache.get`; удалить `blit_sprite` в `screen_bases[2]`, логи `arcade gai frame`/`origin` оставить при загрузке, `arcade blit` — в overlay |
| 11 | `:2798` перед `} else {` | `if (!arcade_map.points.empty()) { arcade_cache.adopt_base(std::move(screen_bases[2])); arcade_ready = true; }` |
| 12 | перед `} // namespace` `:523` | добавить `compose_dynamic_overlay`, `log_map_cache`, `log_map_cache_summary` (§3.2, §4) |
| 13 | `:2941` после `hovered`, до `if (ui_changed)` `:2942` | refresh + compose + publish + лог (§3.3) |
| 14 | `:2942-2945` | загейтить `ui_changed`; `:2947` рисовать `frame_texture` (§3.3) |
| 15 | `:2993` перед `renderer.shutdown()` | `log_map_cache_summary(arcade_cache);` |

Удаляемое не должно остаться ни в одном виде: `project`, `draw_line`,
`color_at`, `map_base`, `map_view`, `camera_distance`, `near_depth`,
`far_depth`, `cot_fov`, `projection_scale`, `camera_lines`, `markers`,
`offscreen`. Логи парсинга/мира/nav/journey/камеры/GAI `:2401-2409`,
`:2557-2565`, `:2674-2797` сохранить.

### 3.1 Hoist-блок

После `screen_bases.push_back` (`:2246`), до `std::size_t ui_screen` (`:2248`):

```cpp
srhd::game::arcade::ArcadeMap arcade_map;
srhd::game::arcade::World loop_world;
srhd::game::arcade::ArcadeCamera camera;
srhd::game::arcade::ArcadeMapCache arcade_cache;
srhd::game::arcade::GaiFrameImage arcade_gai;
double arcade_radius = 1000.0;
bool arcade_ready = false;
```

### 3.2 `compose_dynamic_overlay`

Один helper в этом же `.cpp`, вызывается только после `refresh() == true`:

```cpp
static void compose_dynamic_overlay(
    slice::Image& out, const srhd::game::arcade::World& world,
    const srhd::game::arcade::ArcadeCamera& camera, double radius,
    const srhd::game::arcade::GaiFrameImage& gai);
```

Поведение 1:1 с удалёнными `:2614-2658`: `fill_rect` маркеры и health bars,
`offscreen_anchor` для врагов, `draw_text("HP 200  HOSTILES 3")`, GAI через
`blit_sprite(out, gai.image, 470 + lround(gai.origin_x*3.0),
262 + lround(gai.origin_y*3.0), 3.0, 1.0)` только при `gai.present`.
Внутри — лог `arcade marker` (§4); для GAI — `arcade blit`. `World`/камеру
не менять.

### 3.3 Кадровый цикл

После обработки ввода/курсора/`hovered`, строго до `renderer.begin_frame()`
(`:2946`):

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

Гейт и выбор текстуры:

```cpp
if (ui_changed && !(arcade_ready && ui_screen == 2))
  ui_texture = render_screen(ui_screen, ui_selected, cursor_x, cursor_y, hovered);

const auto frame_texture =
    (arcade_ready && ui_screen == 2 && arcade_cache.has_texture())
        ? arcade_cache.texture()
        : ui_texture;
renderer.draw(frame_texture, 0.0f, 0.0f, 960.0f, 544.0f);
```

`art_texture`/`button_art` (`:2948-2953`) без изменений. После `move`
`screen_bases[2]` пуст: `render_screen(2, …)` запрещён, это обеспечивает гейт.
`refresh` — после всех тиков мира за кадр (в срезе `loop_world` пока не тикает).

## 4. Логи

```text
arcade reproject: points <n> lines <n> polys <n> us <n>
arcade map cache: rebuild <n> reuse <n> update <n> upload <n> fail <n> bytes <n> points <n> lines <n> polys <n> rebuild_us <n> update_us <n>
arcade marker: player <vis> enemies <visible>/<total> offscreen <n>
arcade map cache summary: rebuild <n> reuse <n> update <n> upload <n> fail <n>
```

`log_map_cache(cache, result)` — одна строка только на `kUploaded`/`kUpdated`/
`kFailed`; `kReuse`/`kNoMap` не логируются. `arcade reproject` — при
`rebuilt == true`. Summary — один раз перед `shutdown`. `bytes/rebuild_us/
update_us` брать из `Stats` (`texture_bytes`, `last_rebuild_us`,
`last_update_us`), а не мерить в слайсе. Сохранить `arcade gai frame`/`origin`
при загрузке; `arcade blit` — в overlay.

## 5. CMake и тесты

`port/cpp/CMakeLists.txt:252-263`: добавить
`src/game/arcade/map_cache.cpp` в `srhd_game_arcade`. Цель после
`arcade_camera_tests` (`:483-486`):

```cmake
add_executable(arcade_map_cache_tests tests/game/arcade/map_cache_tests.cpp)
target_link_libraries(arcade_map_cache_tests PRIVATE srhd_game_arcade)
target_compile_options(arcade_map_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME arcade_map_cache_tests COMMAND arcade_map_cache_tests)
```

`FakeRenderer : slice::Renderer` реализует `upload` и `update` (handle не
меняет, 2 МБ не копирует), `begin_frame/draw/end_frame/shutdown` — no-op.

| # | Сценарий | Ожидание |
|---|---|---|
| C1 | камера не менялась | `refresh=false`, `publish=kReuse`, `reuses++`, `updates/uploads` const |
| C2 | `longitude` > 1e-3° | ровно 1 `refresh`/`update` за вызов |
| C3 | 3 изменения камеры до `refresh` | 1 rebuild по финальной камере |
| C4 | `distance 21000→2300` | basis/near/far пересчитаны, dirty |
| C5 | канонический вид | линии/полигоны совпадают с A4 по счётчикам; ориентация пикселей — как у текущего `project_point`/A9b2 |
| C6 | `project_basis` vs `project_point` | для обеих видимых точек `max abs(Δ) < 1e-6`; после `lround` ±1 px |
| C7 | смена `fov/scale/center/radius/map/include_polygons` | новый rebuild+update |
| C8 | 10 000 статичных `refresh+publish` | `rebuilds/updates/uploads` const, `reuses==10000`, capacity не растут |
| C9 | `update` тем же размером | handle не меняется, `uploads` не растёт, новый `Block` не создаётся |
| C10 | другая карта 960×544 | `kUpdated`, `uploads` не растёт |
| C11 | `publish` fail → успех | `pending_` сохранён, `failures++`, следующий `publish` — `kUpdated` |
| C12 | `adopt_base` + пустая карта | `refresh=false`, `publish=kNoMap`, `uploads==0` |

```sh
cmake -S port/cpp -B /tmp/srhd-a9b22-build
cmake --build /tmp/srhd-a9b22-build
ctest --test-dir /tmp/srhd-a9b22-build -R 'arcade|camera' --output-on-failure
```

GXM (`update`, барьер, отсутствие аллокаций) — только Vita по логам и
`mallinfo`/CSV; host-тесты его не покрывают.

## 6. Риски

| Риск | Признак | Митигация / откат |
|---|---|---|
| Вертикальный флип | Карта зеркальна относительно A4 (`y=272-py` vs `y=272+k*dot(up)/zv`) | Кэш повторяет `project_point` (как A9b2, текущий видимый кадр); C5 — счётчики A4, пиксели `project_point`; флип не добавлять |
| Use-after-move | Падение/мусор на MAP после `adopt_base` | Гейт `render_screen(2)` + `frame_texture`; `arcade_ready` только при непустых `points` |
| Пустая карта / parse fail | MAP показывает чужой кадр: `screen_bases[2]` уже moved | Не делать `adopt_base`, `arcade_ready=false`, оставить старый MAP-путь |
| Потеря UI-слоя | С MAP исчезают layout/overlay/текст (rasterize заливает всё) | Намеренно по A9b20 §3; откат — композит static UI в `base_` до оверлея |
| GPU-гонка при `update` | Мигание/порча текстуры на Vita | `wait_all_buffers` до `begin_frame`; при p95-просадке — triple buffer (+2×2 МБ), не double |
| Память | Рост heap/CSV после включения | `adopt_base` только `std::move`, без копии 2 МБ; C8 (10 000 кадров) |
| Нет тиков мира | `updates==0`, камера статична, кэш не проверяется в движении | Ожидаемо для среза; приёмка по C-тестам, живое движение — отдельная задача |
| Частичный откат | После revert одного хунка A4 удалён, кэш не подключён — MAP пуст | Откатывать `srhd_vita_slice.cpp` целиком; CMake/тесты и `map_cache.*` — независимо |
| Сборка контракта | Другой наследник `slice::Renderer` без `update` | Наследник только `GxmRenderer`; `FakeRenderer` в тестах реализует оба метода |

## 7. Открытые вопросы

1. **GAI-якорь:** оставить `(470,262)+round(origin*3)` или canvas-центр из
   `gai.bounds` (A9b16)?
2. **Пустая карта:** подтвердить, что MAP без карты (старый UI-путь) допустим,
   или рисовать fallback-заглушку до первого успешного `refresh`?
3. **Живая камера:** добавлять per-frame `World::step()`/follow в A9b22 или
   отдельной задачей? Сейчас срез статичен.
4. **`ui_texture`:** upload-per-change (`:2264`, `:2943`) чинить здесь или
   отдельной задачей? На MAP он больше не используется.
