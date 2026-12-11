# A9b20 — кэш карты: финальный код-план

Основание: `docs/a9b19-map-cache-impl.md`, `GxmRenderer::upload/draw`, 960×544
BGRA. Только план: `port/cpp` и другие документы не менялись. Порядок:
1) `Renderer::update` + барьер, 2) `ArcadeMapCache`, 3) срез/логи/тесты.
Каждый шаг собирается отдельно.

## 1. `Renderer::update` и барьер

### 1.1 Контракт

`include/srhd/slice_contract.hpp`, рядом с `upload`:

```cpp
virtual bool update(TextureHandle texture, const Image& image) = 0;
```

`true` — пиксели скопированы в существующую текстуру; `false` — handle/
формат/размер/барьер не прошли, старая текстура остаётся. Ошибка нефатальна.
`GxmRenderer` и тестовый `FakeRenderer` реализуют оба метода.

### 1.2 Метаданные текстуры

`src/render/gxm_renderer.cpp:140-142`:

```cpp
struct Texture {
  SceGxmTexture descriptor{};
  void* data = nullptr;    // Block::base, до shutdown
  std::uint32_t pitch = 0; // gpu_stride, байт
  std::uint32_t width = 0, height = 0;
  std::size_t bytes = 0;   // pitch * height
  bool update_error_logged = false;
};
```

В конце `upload` (`:700-705`) заполнить все поля. Handle, descriptor и `Block`
не пересоздаются: `blocks` может реаллоцироваться, `base` — kernel-память.

### 1.3 `Impl::update`

Объявление в `gxm_renderer.hpp:28`, обёртка в `.cpp:857`, реализация в `Impl`
после `upload` (`:706`). Точные сигнатуры:

```cpp
bool update(slice::TextureHandle handle, const slice::Image& image);
bool fail_update(Texture& tex, const std::string& reason); // лог один раз
```

Проверки как в `upload` (`:650-672`): `initialized`, `!frame_open`, handle,
`kBgra8888`, размеры/stride/pixels, `source_stride <= tex.pitch`. Затем один
`wait_all_buffers()`; при исключении — `fail_update`, копии не было. Копия
построчно `memcpy(source_stride)` + `memset` хвоста `pitch - source_stride`.
Успех сбрасывает `update_error_logged`. Инварианты: `cdram/user`,
`sceGxmTextureInitLinear`, `textures.emplace` не вызываются; `update` только
вне кадра, до `begin_frame`.

### 1.4 Барьер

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

`begin_frame` (`:716-724`) заменяет свой блок на `wait_buffer(back)`.
`update` зовёт `wait_all_buffers()` один раз. Вызов в том же потоке до
`begin_frame`, после барьера новых GPU-команд нет. Fallback без
notification-регионов — `sceGxmFinish`. При просадке p95 — triple buffer
текстуры карты (3×~2 МБ), не double.

### 1.5 Политика

`upload` — только при `kInvalidTexture` или смене размера/формата; смена карты
того же 960×544 — только `update`; `release` каждый кадр запрещён.

## 2. `ArcadeMapCache`

### 2.1 Файлы и проекция

Новые: `include/srhd/game/arcade/map_cache.hpp`,
`src/game/arcade/map_cache.cpp`; в `srhd_game_arcade`
(`port/cpp/CMakeLists.txt:252-263`). Зависит только от `slice_contract.hpp` и
`map.hpp/camera.cpp`; без GXM/UI.

В `camera.hpp/.cpp` вынести basis-API, через него выразить `project_point`:

```cpp
struct Vec3d { double x = 0.0, y = 0.0, z = 0.0; };
struct MapBasis {
  Vec3d c, forward, right, up;         // unit
  double distance = 0.0, radius = 0.0, k = 0.0;
  double near_z = 0.0, far_z = 0.0;
  double center_x = 0.0, center_y = 0.0;
};
MapBasis make_map_basis(const ArcadeCamera& camera, double radius);
bool project_basis(const MapBasis& basis, const Vec3d& unit,
                   double& screen_x, double& screen_y);
```

`make_map_basis` = `camera.cpp:39-63`; `project_basis` = отсечения
`dot(unit,c) <= 0`, `zv = distance - radius*dot(unit,c)`,
`zv <= near_z || zv > far_z`, затем
`center + k*radius*dot(unit,right|up)/zv`. `project_point` — тонкая обёртка;
near/far расхождение применять только в кэше. `point_unit_` считается один
раз; смена `radius` пересчитывает только basis.

### 2.2 Состояние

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

### 2.3 Dirty keys

| Ключ | Условие |
|---|---|
| hard | `!has_camera_ \|\| map_ != &map \|\| map.points.size() != point_unit_.size() \|\| radius_ != radius \|\| include_polygons_ != include_polygons \|\| base_.width != 960 \|\| base_.height != 544` |
| soft | `camera_changed(last_camera_, camera)` |
| rebuild | `hard \|\| soft \|\| dirty_` |
| unit | `map_ != &map \|\| point_unit_.size() != map.points.size()` |
| publish upload | `texture_ == kInvalidTexture` |
| publish update | `pending_ && has_texture()` |
| reuse | `!pending_ && has_texture()` |

`camera_changed` (`camera.cpp`, `noexcept`): `fabs` разницы
`longitude/polar/bearing > 1e-3°`, `distance > 0.1`,
`fov_degrees/scale/center_x/center_y > 1e-9`.

**Не dirty:** HP, `hostiles`, `objective`, позиции/живость кораблей, курсор,
меню, выбранная строка. Карта считается неизменной при том же `&map` и числе
точек.

### 2.4 `refresh`

```cpp
bool refresh(const ArcadeMap& map, double radius,
             const ArcadeCamera& camera, bool include_polygons);
```

Возвращает `false`, если `map.points.empty()` или `base_` не 960×544 BGRA.
Иначе: посчитать `hard/soft`; если `!hard && !soft && !dirty_` — `false`.
При смене карты/числа точек — единственный `point_unit_.resize` и заполнение
`spherical_unit(longitude, polar_angle)`. Затем
`map_ = &map; radius_ = radius; include_polygons_ = include_polygons;`
`basis_ = make_map_basis(camera, radius)`;
`rasterize_map(map, basis_, point_unit_, include_polygons_, base_)`.
В конце `last_camera_ = camera; has_camera_ = true; dirty_ = false;
pending_ = true; ++stats_.rebuilds;` и `last_rebuild_us`.

`rasterize_map` (`map_cache.cpp`): залить `{8,10,16,255}`; полигоны — 3
видимых угла → 3 линии; линии — только `line.visible`, проверять индексы
`points`; BGRA напрямую, отрезок клиппингом к viewport до Bresenham; без
`fill_rect` 1×1 и `srhd_ui_text`. Счётчики `lines/polygons` — в `Stats`.

### 2.5 `publish`

```cpp
Result publish(slice::Renderer& renderer);
```

`!map_` → `kNoMap`. `!pending_`: есть текстура → `++reuses`, `kReuse`; иначе
`kFailed`. `pending_`: `upload` при `kInvalidTexture`, иначе `update`; оба в
`try/catch`. Ошибка → `++failures`, `kFailed`, `pending_` сохраняется. Успех:
`++uploads` или `++updates`, `pending_ = false`, `last_update_us`. Сбой не
запускает rebuild: `base_` готов, следующий кадр повторяет отправку.
`texture_bytes = ((max(width,8)+7)/8*8)*4*height` (960×544 BGRA ≈ 2 088 960).

### 2.6 Каденция

1. Все fixed-step тики мира за кадр — до `refresh`; rebuild ровно один по
   финальной камере.
2. `refresh == false` → `publish == kReuse`; `base_`/`texture_` не трогаются.
3. Сдвиг выше порога → один `refresh` + один `update`.
4. После первого `point_unit_` нет `new/resize`; `sin/cos` — только в
   `make_map_basis` и при первичном заполнении unit-векторов.

## 3. Срез

### 3.1 Hoist points

Include после `:15`: `#include "srhd/game/arcade/map_cache.hpp"`.

После `screen_bases.push_back` (`:2246`), до `ui_screen` (`:2247`) объявить:

```cpp
srhd::game::arcade::ArcadeMap arcade_map;
srhd::game::arcade::World loop_world;
srhd::game::arcade::ArcadeCamera camera;
srhd::game::arcade::ArcadeMapCache arcade_cache;
srhd::game::arcade::GaiFrameImage arcade_gai;
double arcade_radius = 1000.0;
bool arcade_ready = false;
```

Внутри `try` (`:2394`): убрать локальные объявления `arcade_map` (`:2398`),
`loop_world` (`:2567`), `camera` (`:2582`), локальный `radius` (`:2411-2414`).
`arcade_radius` присвоить из `arcade_map.sphere_radius` (fallback 1000.0).

### 3.2 Удалить A4/A9b2-слой

- A4-заливку и локальные `project`/`draw_line`/полигоны/линии, лог
  `arcade render` — `:2410-2518`.
- A9b2-перезаливку и повторное проецирование линий — `:2587-2610`.
- Прямые записи маркеров/HUD в `screen_bases[2]` — `:2611-2658`.
- GAI-блит в `screen_bases[2]` — `:2762`; декодировать в `arcade_gai`
  (`:2754-2757`) один раз.

Вместо них — `compose_dynamic_overlay` (helper в этом же `.cpp`, использует
`ui::fill_rect`, `ui::draw_text`, `ui::blit_sprite`):

```cpp
static void compose_dynamic_overlay(
    slice::Image& out, const srhd::game::arcade::World& world,
    const srhd::game::arcade::ArcadeCamera& camera, double radius,
    const srhd::game::arcade::GaiFrameImage& gai);
```

Маркеры/health bars/offscreen — `project_point`/`offscreen_anchor`;
GAI — только `gai.present`, `scale = 3.0`, позиция
`(470 + lround(gai.origin_x*3.0), 262 + lround(gai.origin_y*3.0))`.

В конце успешного `if (parse_arcade_map(...))`, до `else` с `parse failed`
(`:2768`):

```cpp
arcade_cache.adopt_base(std::move(screen_bases[2]));
arcade_ready = true;
```

При ошибке парсинга `screen_bases[2]` не двигать, `arcade_ready` остаётся
`false`.

### 3.3 Кадровый цикл

Перед `renderer.begin_frame()` (`:2923`):

```cpp
bool rebuilt = false;
if (arcade_ready) {
  rebuilt = arcade_cache.refresh(arcade_map, arcade_radius, camera, true);
  if (rebuilt)
    compose_dynamic_overlay(arcade_cache.base(), loop_world, camera,
                            arcade_radius, arcade_gai);
}
const auto cache_result = arcade_ready
    ? arcade_cache.publish(renderer)
    : srhd::game::arcade::ArcadeMapCache::Result::kNoMap;
if (cache_result == srhd::game::arcade::ArcadeMapCache::Result::kUploaded ||
    cache_result == srhd::game::arcade::ArcadeMapCache::Result::kUpdated ||
    cache_result == srhd::game::arcade::ArcadeMapCache::Result::kFailed)
  log_map_cache(arcade_cache, cache_result);
```

`ui_changed` (`:2919-2922`): не звать `render_screen` для MAP, пока кэш готов:

```cpp
if (ui_changed && !(arcade_ready && ui_screen == 2))
  ui_texture = render_screen(ui_screen, ui_selected, cursor_x, cursor_y, hovered);
```

Отрисовка (`:2924`):

```cpp
const auto frame_texture =
    (arcade_ready && ui_screen == 2 && arcade_cache.has_texture())
        ? arcade_cache.texture()
        : ui_texture;
renderer.draw(frame_texture, 0.0f, 0.0f, 960.0f, 544.0f);
```

`art_texture`/`button_art` без изменений. `screen_bases[2]` после `move` пуст;
`render_screen(2, ...)` запрещён.

## 4. Логи

Одна строка на rebuild/upload/update/fail; `kReuse`/`kNoMap` — только счётчики.
Summary — по `perf_limit`/в конце.

```text
arcade map cache: rebuild <n> reuse <n> update <n> upload <n> fail <n>
  bytes <n> points <n> lines <n> polys <n> rebuild_us <n> update_us <n>
arcade reproject: points <n> lines <n> polys <n> us <n>
arcade marker: player <vis> enemies <visible>/<total> offscreen <n>
arcade map cache summary: rebuild <n> reuse <n> update <n> upload <n> fail <n>
```

`rebuild_us` — растеризация; `update_us` — барьер + копия; `texture_bytes` —
фактический `pitch*height`. `log_map_cache` — helper среза:

```cpp
static void log_map_cache(const srhd::game::arcade::ArcadeMapCache& cache,
                          srhd::game::arcade::ArcadeMapCache::Result result);
```

## 5. Тесты

`tests/game/arcade/map_cache_tests.cpp`; `FakeRenderer : slice::Renderer`
(`uploads/updates`, хранит handle; `update` проверяет размеры, 2 МБ не
копирует, `begin_frame/draw/end_frame/shutdown` — no-op). CMake — по образцу
`arcade_camera_tests` (`port/cpp/CMakeLists.txt:471-474`):

```cmake
add_executable(arcade_map_cache_tests tests/game/arcade/map_cache_tests.cpp)
target_link_libraries(arcade_map_cache_tests PRIVATE srhd_game_arcade)
target_compile_options(arcade_map_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME arcade_map_cache_tests COMMAND arcade_map_cache_tests)
```

| # | Сценарий | Ожидание |
|---|---|---|
| C1 | камера не менялась | `refresh=false`, `publish=kReuse`, `reuses++`, `updates/uploads` const |
| C2 | `longitude` > 1e-3° | ровно 1 `refresh`/`update` за вызов |
| C3 | 3 изменения камеры до `refresh` | 1 rebuild по финальной камере |
| C4 | `distance 21000→2300` | basis/near/far пересчитаны, dirty |
| C5 | канонический вид | линии/полигоны совпадают с A4; пиксели — на экваториальной камере |
| C6 | `project_basis` vs `project_point` | `max|Δ|<1e-6`; после `lround` ±1 px |
| C7 | смена `fov/scale/center/radius/map/include_polygons` | новый rebuild+update |
| C8 | 10 000 статичных `refresh+publish` | `rebuilds/updates/uploads` const, `reuses==10000`, capacity не растут |
| C9 | `update` тем же размером | handle не меняется, `uploads` не растёт, новый `Block` не создаётся |
| C10 | другая карта 960×544 | `kUpdated`, `uploads` не растёт |
| C11 | `publish` fail → успех | `pending_` сохранён, `failures++`, следующий `publish` — `kUpdated` |
| C12 | `adopt_base` + пустая карта | `refresh=false`, `publish=kNoMap`, `uploads==0` |

GXM (`update`, барьер, отсутствие аллокаций) — на Vita по логам/счётчикам.

```sh
cmake -S port/cpp -B /tmp/srhd-a9b20-build
cmake --build /tmp/srhd-a9b20-build
ctest --test-dir /tmp/srhd-a9b20-build -R 'arcade|camera' --output-on-failure
```

Приёмка: C1–C12 зелёные, `-Wall -Wextra -Wpedantic` чисто; статичная камера —
`uploads/updates/rebuilds` не растут; движение — ровно 1 `update` на
изменённый кадр; память — `screen_bases[2]` переиспользован, heap/CSV без
роста; `rebuild_us ≤ ~3 мс`, устойчивый кадр `≤ ~20 мс`.

## 6. Открытые вопросы

1. **GAI-якорь:** `(470,262) + round(origin*3.0)` или canvas-центр из
   `gai.bounds` по A9b16?
2. **`screen_bases[2]`:** подтвердить, что MAP-экран рисует `cache.texture`, а
   старый звёздный список на нём не нужен; иначе отдельный base (+2 МБ).
3. **A4 vs `project_point`:** A4 инвертирует вертикаль
   (`y=272-k*wy/zv` против `y=272+k*dot(up)/zv`). Для C5 — счётчики A4,
   пиксели только на экваториальной камере, или правка A4?
4. **`ui_texture`:** upload-per-change (`:2261`, `:2921`) чинить здесь или
   отдельной задачей?
