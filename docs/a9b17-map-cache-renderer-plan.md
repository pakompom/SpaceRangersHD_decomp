# A9b17 — кэш карты и `Renderer::update`: план реализации

Планировочный документ (read-only). `port/cpp` и существующие документы не
менялись; создан только этот файл. Основание — `docs/a9b15-map-cache-checklist.md`
и `docs/a9b9-map-cache-impl-checklist.md`, сверено с кодом на `af70878`.

Цель: при статичной камере не перепроецировать и не перезаливать карту; при
движении — один rebuild/update на кадр, без `upload`, без роста числа текстур и
без роста аллокаций в кадровом цикле.

## 0. Исходные факты

- `slice::Renderer` (`port/cpp/include/srhd/slice_contract.hpp:29-38`) знает
  только `upload/begin_frame/draw/end_frame/shutdown`; `update` в контракте нет.
- `GxmRenderer::Texture` хранит только descriptor
  (`port/cpp/src/render/gxm_renderer.cpp:140-142`). `upload` каждый вызов делает
  `cdram/user` + `Block` и никогда его не освобождает до `shutdown`
  (`gxm_renderer.cpp:650-706`, `:605-620`).
- `upload` уже вычисляет `gpu_stride = align_up(max(width,8),8)*4`
  (`gxm_renderer.cpp:666-668`) и дописывает хвост строки нулями (`:681-686`).
- `begin_frame` ждёт только свой back-буфер: `buffer_frame[back]`
  (`gxm_renderer.cpp:716-724`). Для общей текстуры карты этого недостаточно:
  её могут читать все `kBufferCount=3` отправленных кадра (`:29`).
- Карта в срезе: A4 заливает `screen_bases[2]` линиями и полигонами
  (`port/cpp/tools/srhd_vita_slice.cpp:2407-2515`), A9b2 перезаливает её и
  рисует только линии (`:2584-2610`), маркеры/HUD/GAI пишутся туда же
  (`:2611-2658`, `:2737-2740`). Кадровый цикл рисует только `ui_texture`
  (`:2894-2906`), поэтому отдельной карты в кадре нет.
- `screen_bases[2]` — 960×544 BGRA = 2 088 960 B (`srhd_vita_slice.cpp:2232-2244`);
  `ArcadeCamera` и `project_point` уже есть
  (`include/srhd/game/arcade/camera.hpp:7-16`, `src/game/arcade/camera.cpp:39-63`).

## 1. `Renderer::update` и in-place обновление текстуры

### 1.1 Контракт

В `slice_contract.hpp` добавить `update` рядом с `upload`:

```cpp
class Renderer {
 public:
  virtual ~Renderer() = default;
  virtual TextureHandle upload(const Image& image) = 0;

  // true  — пиксели скопированы в существующую текстуру;
  // false — handle/формат/размер не совпали, текстура осталась прежней.
  virtual bool update(TextureHandle texture, const Image& image) = 0;

  virtual void begin_frame() = 0;
  virtual void draw(TextureHandle texture, float x, float y, float width,
                    float height) = 0;
  virtual void end_frame() = 0;
  virtual void shutdown() = 0;
};
```

`bool`, а не `void` из A9b15, нужен для нефатальной обработки: ошибка `update`
не должна ронять кадр и не должна заставлять рисовать невалидную текстуру.
`GxmRenderer` — единственный наследник; в host-тестах будет `FakeRenderer`.

### 1.2 Данные текстуры в GXM

`GxmRenderer::Impl::Texture` (`gxm_renderer.cpp:140-142`) расширить:

```cpp
struct Texture {
  SceGxmTexture descriptor{};
  void* data = nullptr;          // Block::base, живёт до shutdown
  std::uint32_t pitch = 0;       // gpu_stride в байтах
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::size_t bytes = 0;         // pitch * height
  bool update_error_logged = false;
};
```

`upload` в конце (`gxm_renderer.cpp:700-705`) заполняет поля, но handle и
descriptor не меняет:

```cpp
textures.emplace(handle, Texture{descriptor, block.base,
                                 static_cast<std::uint32_t>(gpu_stride),
                                 image.width, image.height, needed});
```

`blocks` — `std::vector<Block>`, но `Block::base` указывает на kernel-память, а
не на элемент вектора, поэтому реаллокация `blocks` указатель не ломает.

### 1.3 Реализация `update`

`Impl::update` повторяет проверки `upload` (`gxm_renderer.cpp:657-672`) и
копирует строки в **существующий** `Block`:

```cpp
bool update(slice::TextureHandle handle, const slice::Image& image) {
  if (!initialized) { log_once("update: not initialized"); return false; }
  if (frame_open)   { log_once("update: frame is open"); return false; }
  auto it = textures.find(handle);
  if (handle == slice::kInvalidTexture || it == textures.end()) {
    log_once("update: invalid handle"); return false;
  }
  Texture& tex = it->second;
  const std::size_t source_stride =
      static_cast<std::size_t>(image.width) * 4;
  if (image.format != slice::PixelFormat::kBgra8888 ||
      image.width != tex.width || image.height != tex.height ||
      image.stride_bytes != source_stride ||
      image.pixels.size() != source_stride * image.height ||
      source_stride > tex.pitch) {
    log_once("update: size/format mismatch"); return false;
  }

  try {
    wait_all_buffers();                 // см. 1.4
  } catch (const std::exception& error) {
    log_once(error.what()); return false; // копирования не было
  }

  auto* destination = static_cast<std::uint8_t*>(tex.data);
  for (std::uint32_t y = 0; y < image.height; ++y) {
    std::uint8_t* row = destination + static_cast<std::size_t>(y) * tex.pitch;
    std::memcpy(row, image.pixels.data() + static_cast<std::size_t>(y) *
                     source_stride, source_stride);
    std::memset(row + source_stride, 0, tex.pitch - source_stride);
  }
  tex.update_error_logged = false;
  return true;
}
```

Инварианты:

- `handle` не меняется; `textures.emplace`, `cdram/user`, новый `Block` и
  `sceGxmTextureInitLinear` не вызываются;
- `update` разрешён только вне кадра, до `begin_frame` (в кадре — `false` и один
  лог);
- ошибка валидации/барьера оставляет старую текстуру и старый descriptor;
- хвост строки (`gpu_stride - source_stride`) зануляется, чтобы не тянуть мусор
  за правым краем.

### 1.4 Барьер: ждать все in-flight буферы

`begin_frame` (`gxm_renderer.cpp:716-724`) ждёт только back-буфер, но карта —
общая текстура. Перед in-place записью нужно дождаться последних отправок всех
`kBufferCount=3` буферов. Вынести общий helper и переиспользовать его в
`begin_frame`:

```cpp
void wait_buffer(unsigned int buffer) {
  if (buffer_frame[buffer] == 0) return;
  if (!gpu_notifications) { sceGxmFinish(context); return; }
  if (gpu_notifications[buffer] == buffer_frame[buffer]) return;
  const SceGxmNotification previous{
      &gpu_notifications[buffer], buffer_frame[buffer]};
  check("sceGxmNotificationWait", sceGxmNotificationWait(&previous));
}

void wait_all_buffers() {
  if (!gpu_notifications) { sceGxmFinish(context); return; }
  for (unsigned int buffer = 0; buffer < kBufferCount; ++buffer) {
    wait_buffer(buffer);
  }
}
```

`begin_frame` заменяет свой блок на `wait_buffer(back)`. `update` вызывает
`wait_all_buffers()` ровно один раз перед копированием. Так как `update`
вызывается из того же потока до `begin_frame`, после барьера новые команды не
появляются и гонки с GPU нет. Если notification-регион недоступен, используется
существующий fallback `sceGxmFinish`.

### 1.5 Ошибки и fallback

- `update` не бросает наружу ошибки валидации и барьера: один лог на серию,
  `false`, старый кадр остаётся.
- `upload` используется только при `texture == kInvalidTexture` или смене
  размера/формата; смена карты того же размера — только `update`.
- `release`/`upload` на каждый dirty-кадр запрещён: это аллокация/освобождение
  ~2 МБ и churn CDRAM.
- Если барьер всех трёх буферов не держит бюджет при движении, fallback —
  triple buffer текстуры карты (3×~2 МБ) с выбором буфера, не занятого ни одним
  из трёх кадров. Double buffer сам по себе не решает 3 in-flight кадра.

## 2. Кэш: dirty и каденция

### 2.1 Файлы и типы

Новый модуль без зависимости от `srhd_ui_text` и GXM:

- `port/cpp/include/srhd/game/arcade/map_cache.hpp`;
- `port/cpp/src/game/arcade/map_cache.cpp`;
- добавить `src/game/arcade/map_cache.cpp` в `srhd_game_arcade`
  (`port/cpp/CMakeLists.txt:252-267`).

`map_cache.cpp` использует только `slice_contract.hpp` (заголовок), типы
`ArcadeMap/ArcadeCamera` и собственный BGRA-растеризатор. Это позволяет тестам
линковать `srhd_game_arcade` без UI и без GXM.

```cpp
struct Vec3d { double x = 0.0, y = 0.0, z = 0.0; };

struct MapBasis {
  Vec3d camera{};    // unit c = sph(camera.longitude, camera.polar)
  Vec3d forward{};
  Vec3d right{};
  Vec3d up{};
  double distance = 0.0;
  double k = 0.0;    // scale / tan(fov/2)
  double radius = 0.0;
  double near_z = 0.0;
  double far_z = 0.0;
  double center_x = 0.0;
  double center_y = 0.0;
};

Vec3d spherical_unit(double longitude, double polar);
MapBasis make_map_basis(const ArcadeCamera& camera, double radius);
bool project_cached(const MapBasis& basis, const Vec3d& unit,
                    double& screen_x, double& screen_y);
```

`make_map_basis` повторяет `camera.cpp:39-63`: `c`, `forward=-c`,
`up_hint=sph(lon, polar+90)`, `right=normalize(cross(up_hint, forward))`,
`up=cross(forward, right)`, `k=scale/tan(fov*pi/360)`,
`near_z=distance-radius-100`, `far_z=distance+radius+100`.
`project_cached` повторяет `project_point`: отсечение `dot(point,c)<=0`,
`zv = distance - dot(point,c)`, `zv<=near_z || zv>far_z`, затем
`center + k*dot(point,right/up)/zv`.

`project_point` переписать через эти же функции, чтобы не было двух формул.
`point_unit[i] = spherical_unit(point.longitude, point.polar_angle)` считается
один раз на карту; `radius` в unit не входит, поэтому смена радиуса не требует
пересчёта векторов, только `basis`.

### 2.2 Состояние кэша

```cpp
class ArcadeMapCache {
 public:
  enum class Result { kNoMap, kReuse, kUploaded, kUpdated, kFailed };

  void adopt_base(slice::Image image);   // screen_bases[2], 960x544 BGRA
  bool refresh(const ArcadeMap& map, double radius,
               const ArcadeCamera& camera, bool include_polygons);
  Result publish(slice::Renderer& renderer);

  slice::Image& base() noexcept;
  const slice::Image& base() const noexcept;
  slice::TextureHandle texture() const noexcept;
  bool has_texture() const noexcept;

  std::uint32_t rebuilds() const noexcept;
  std::uint32_t updates() const noexcept;
  std::uint32_t reuses() const noexcept;
  std::uint32_t uploads() const noexcept;
  std::uint32_t failures() const noexcept;
  std::uint64_t last_rebuild_us() const noexcept;
  std::uint64_t last_update_us() const noexcept;
  std::uint32_t lines() const noexcept;
  std::uint32_t polygons() const noexcept;
  std::size_t texture_bytes() const noexcept;

 private:
  slice::Image base_;
  slice::TextureHandle texture_ = slice::kInvalidTexture;
  MapBasis basis_{};
  ArcadeCamera last_camera_{};
  const ArcadeMap* map_ = nullptr;
  double radius_ = 0.0;
  bool include_polygons_ = true;
  bool has_camera_ = false;
  bool dirty_ = true;      // нужен rebuild
  bool pending_ = false;   // base собран, текстура ещё нет
  bool has_texture_ = false;
  std::vector<Vec3d> point_unit_;
  std::size_t point_count_ = 0;
  // counters...
};
```

`refresh` — dirty-check + rebuild `base_`. `publish` — `upload/update/reuse`.
Разделение нужно, чтобы срез между ними мог дорисовать динамический слой
(маркеры/HUD/GAI) в `base_` до отправки текстуры.

### 2.3 Dirty-логика

```cpp
bool camera_changed(const ArcadeCamera& a, const ArcadeCamera& b) {
  constexpr double kAngleEps = 1e-3;   // градусы
  constexpr double kDistanceEps = 0.1; // D
  constexpr double kLinearEps = 1e-9;
  return std::fabs(a.longitude - b.longitude) > kAngleEps ||
         std::fabs(a.polar - b.polar) > kAngleEps ||
         std::fabs(a.bearing - b.bearing) > kAngleEps ||
         std::fabs(a.distance - b.distance) > kDistanceEps ||
         std::fabs(a.fov_degrees - b.fov_degrees) > kLinearEps ||
         std::fabs(a.scale - b.scale) > kLinearEps ||
         std::fabs(a.center_x - b.center_x) > kLinearEps ||
         std::fabs(a.center_y - b.center_y) > kLinearEps;
}
```

`refresh`:

```cpp
bool ArcadeMapCache::refresh(const ArcadeMap& map, double radius,
                             const ArcadeCamera& camera,
                             bool include_polygons) {
  if (map.points.empty() || base_.pixels.empty()) return false;

  const bool hard = !has_camera_ || map_ != &map || radius_ != radius ||
                    include_polygons_ != include_polygons;
  const bool soft = !has_camera_ || camera_changed(last_camera_, camera);
  if (!hard && !soft && !dirty_) return false;

  if (map_ != &map || point_count_ != map.points.size()) {
    point_unit_.resize(map.points.size());
    for (std::size_t i = 0; i < map.points.size(); ++i) {
      point_unit_[i] = spherical_unit(map.points[i].longitude,
                                      map.points[i].polar_angle);
    }
    point_count_ = map.points.size();
  }

  map_ = &map;
  radius_ = radius;
  include_polygons_ = include_polygons;
  basis_ = make_map_basis(camera, radius);
  rasterize_map(map, basis_, point_unit_, include_polygons_, base_);

  last_camera_ = camera;
  has_camera_ = true;
  dirty_ = true;
  pending_ = true;
  ++rebuilds_;
  last_rebuild_us_ = elapsed_us();
  return true;
}
```

Hard dirty: смена `map` (указатель/число точек), `radius`, `include_polygons`,
размер `base_`, первый кадр. Soft dirty: камера по порогам выше; сюда же
попадают `fov/scale/center` (порог 1e-9) и переход `D` (порог 0.1). Смена
`radius` не пересчитывает `point_unit`, только `basis/near/far`.

**Не dirty:** HP, `hostiles`, `objective`, позиции/живость кораблей, курсор,
меню, выбранная строка. Динамический слой — отдельно (2.5).

`dirty_` снимается только в `publish` после успешной отправки. Если `update`
вернул `false` или `upload` бросил, `dirty_`/`pending_` сохраняются, следующий
кадр повторит rebuild/publish.

### 2.4 `publish`: upload только первый раз

```cpp
ArcadeMapCache::Result ArcadeMapCache::publish(slice::Renderer& renderer) {
  if (!map_) return Result::kNoMap;
  if (!pending_) {
    if (has_texture_) { ++reuses_; return Result::kReuse; }
    return Result::kFailed;
  }

  bool uploaded = false;
  bool ok = false;
  try {
    if (!has_texture_) {
      texture_ = renderer.upload(base_);
      uploaded = ok = texture_ != slice::kInvalidTexture;
    } else {
      ok = renderer.update(texture_, base_);
    }
  } catch (const std::exception&) {
    ok = false;
  }

  if (!ok) {
    ++failures_;
    return Result::kFailed;  // dirty_/pending_ не сбрасываем
  }
  if (uploaded) {
    has_texture_ = true;
    ++uploads_;
  } else {
    ++updates_;
  }
  pending_ = false;
  dirty_ = false;
  last_update_us_ = elapsed_us();
  return uploaded ? Result::kUploaded : Result::kUpdated;
}
```

### 2.5 Каденция

1. Первый кадр аркады: `refresh` → rebuild → `publish` → `upload`.
2. Fixed-step: все тики мира за кадр выполняются до `refresh`; камера берётся
   финальная, поэтому rebuild ровно один.
3. `refresh == false` → `publish == kReuse`, `reuses++`; `base_` и `texture_` не
   трогаются.
4. Сдвиг камеры/карты больше порога → один `refresh` + один `update` в кадре.
5. `upload` не вызывается после первого кадра/смены размера; смена карты того
   же размера идёт через `update`.
6. Если бюджет Vita не держит барьер при движении, разрешено пропускать
   rebuild каждый второй кадр, **оставляя `dirty_`**; маркеры/offscreen не
   прореживать. Для статичной камеры это не применяется.
7. В `refresh`/`publish` нет `new`/`resize` (кроме первого `point_unit_`),
   `sin/cos` только в `make_map_basis` и при первом заполнении `point_unit_`.

### 2.6 Растеризация и динамический слой

`rasterize_map`:

- залить `base_` цветом `{8,10,16,255}` напрямую в BGRA;
- для каждого полигона спроецировать 3 угла; если все видимы — 3 линии
  `color_at(polygon.color_offsets[0])`, иначе пропустить (как A4);
- для каждой `line.visible` спроецировать концы, `color_at(line.first_color)`;
- считать `lines_`, `polygons_` (видимые), `points_` (размер карты);
- проверять индексы `points` перед доступом (не полагаться на парсер);
- `draw_line` писать BGRA напрямую и **обрезать отрезок к viewport**
  (Cohen–Sutherland/Liang–Barsky) до Bresenham: иначе при перспективе концы
  могут уехать на тысячи пикселей и цикл станет дорогим;
- не использовать `ui::fill_rect` 1×1 и не зависеть от `srhd_ui_text`.

Динамический слой: `refresh` рисует только карту. Срез сразу после
`refresh == true` вызывает `compose_dynamic_overlay(cache.base(), ...)` и лишь
потом `publish`. Так маркеры/HP/offscreen/HUD/GAI-блит попадают в отправляемую
текстуру, но не участвуют в dirty-логике карты. Пока в кадровом цикле нет
`World::step`, это корректно: без rebuild динамика не меняется. После включения
fixed-step нужно вынести overlay в отдельную текстуру (или включить
alpha-blending в `Renderer`) и обновлять её независимо от `cache.texture`;
`cache.base` при этом остаётся только картой.

## 3. Интеграция в срез и логи

### 3.1 Вынести состояние из `try`

Сейчас `arcade_map`, `loop_world`, `camera` живут в `try`-блоке
(`srhd_vita_slice.cpp:2392-2755`) и умирают до кадрового цикла. Вынести в
состояние сессии (перед `try`, после `screen_bases`):

```cpp
srhd::game::arcade::ArcadeMap arcade_map;
srhd::game::arcade::World loop_world;
srhd::game::arcade::ArcadeCamera camera;
srhd::game::arcade::ArcadeMapCache arcade_cache;
srhd::slice::Image arcade_gai_frame;
bool arcade_ready = false;
```

`World` имеет конструктор по умолчанию, поэтому можно объявить и присвоить
`loop_world = World(world_config)`; альтернатива — `std::optional`. Внутри
`try` оставить парсинг/настройку, в конце (после `camera`) выполнить
`arcade_cache.adopt_base(std::move(screen_bases[2]))` и `arcade_ready = true`.
`screen_bases[2]` после этого пуст — это ожидаемо, см. 3.3.

### 3.2 Убрать A4/A9b2-перепроекцию

Удалить блоки:

- A4-заливку и локальные `project`/`draw_line` (`srhd_vita_slice.cpp:2407-2515`);
- A9b2-перезаливку и повторное проецирование линий (`:2584-2610`);
- прямые записи маркеров/HUD в `screen_bases[2]` (`:2611-2658`);
- прямой `blit_sprite(screen_bases[2], ...)` (`:2737-2740`); декодировать GAI в
  `arcade_gai_frame` и блитить его в overlay при rebuild.

Вместо них — один `compose_dynamic_overlay(base, loop_world, camera, radius,
arcade_gai_frame)` (маркеры, health bars, offscreen, HUD, GAI) и логи
`arcade marker`/`arcade reproject`.

### 3.3 Кадровый цикл

В цикле (`srhd_vita_slice.cpp:2767-2938`) перед `renderer.begin_frame()`:

```cpp
bool rebuilt = false;
if (arcade_ready) {
  rebuilt = arcade_cache.refresh(arcade_map, radius, camera, true);
  if (rebuilt) {
    compose_dynamic_overlay(arcade_cache.base(), loop_world, camera, radius,
                            arcade_gai_frame);
    log_reproject(arcade_cache);
  }
}
const auto cache_result =
    arcade_ready ? arcade_cache.publish(renderer)
                 : srhd::game::arcade::ArcadeMapCache::Result::kNoMap;
if (cache_result == Result::kUploaded || cache_result == Result::kUpdated ||
    cache_result == Result::kFailed) {
  log_map_cache(arcade_cache, cache_result);
}
```

Отрисовка: карту показывать на MAP-экране (`ui_screen == 2`), остальные экраны
не менять:

```cpp
renderer.begin_frame();
if (arcade_ready && ui_screen == 2 && arcade_cache.has_texture()) {
  renderer.draw(arcade_cache.texture(), 0.0f, 0.0f, 960.0f, 544.0f);
} else {
  renderer.draw(ui_texture, 0.0f, 0.0f, 960.0f, 544.0f);
}
// art_texture / button_art остаются как есть
renderer.end_frame();
```

`render_screen` (`srhd_vita_slice.cpp:2247-2266`) не должен пытаться загрузить
пустой `screen_bases[2]` после `adopt_base`: при `arcade_ready && ui_screen == 2`
не вызывать `render_screen` для индекса 2, а рисовать `cache.texture`. Для
остальных индексов поведение прежнее.

### 3.4 Логи

Одна строка на rebuild/upload/update; на `kReuse` — без лога, только счётчик.
В конце цикла/по `perf_limit` — summary.

```text
arcade map cache: rebuild <n> reuse <n> updates <n> uploads <n> fail <n>
  bytes <n> points <n> lines <n> polys <n> rebuild_us <n> update_us <n>
arcade reproject: points <n> lines <n> polys <n> us <n>
arcade marker: player <vis> enemies <visible>/<total> offscreen <n>
arcade map cache summary: rebuild <n> reuse <n> updates <n> uploads <n> fail <n>
```

- `rebuild_us` — только растеризация; `update_us` — барьер + копирование.
- `uploads` должен перестать расти после первого кадра/смены размера.
- `texture_bytes` — фактический `pitch*height` (для 960×544 BGRA ≈ 2 088 960).
- Счётчики/лог не должны менять поведение: `log_printf` только на rebuild или
  summary, не каждый reuse-кадр.

## 4. Тесты и приёмка

### 4.1 Host-тесты `tests/game/arcade/map_cache_tests.cpp`

Добавить `FakeRenderer : slice::Renderer` (счётчики `uploads/updates`, хранит
handle; `update` не копирует 2 МБ, проверяет размеры и считает вызовы).

| # | Сценарий | Ожидание |
|---|---|---|
| C1 | камера не менялась | `refresh=false`, `publish=kReuse`, `reuses++`, `updates/uploads` const |
| C2 | сдвиг `longitude` > `1e-3°` | ровно 1 `refresh`/`update` за вызов, `rebuilds/updates +1` |
| C3 | 3 изменения камеры до `refresh` | 1 rebuild по финальной камере |
| C4 | `D: 21000 → 2300` | `basis.distance/near_z/far_z` пересчитаны, dirty |
| C5 | канонический вид | видимые линии/полигоны совпадают с A4 по счётчикам; для экваториальной камеры — и по пикселям |
| C6 | `project_cached` vs `project_point` | по сетке точек/камер `max|Δ| < 1e-6`, после `lround` ±1 px |
| C7 | смена `fov/scale/center/radius/map/include_polygons` | каждый случай → новый rebuild/update |
| C8 | 10 000 статичных `refresh+publish` | `rebuilds/updates/uploads` const, `reuses == 10000`, `base.pixels.capacity()`/`point_unit.capacity()` не растут |
| C9 | `update` тем же размером | handle не меняется, `uploads` не растёт, новый `Block` не создаётся |
| C10 | другая карта того же размера | `kUpdated`, `uploads` не растёт |

`camera_tests.cpp` дополнить O1–O6 (границы, за экраном, игрок, клиппинг) и
прогнать под ASan/UBSan. C9/C10 проверяют контракт `update`; GXM-часть
проверяется логами/счётчиками на Vita, не host-тестом.

`CMakeLists.txt`: добавить

```cmake
add_executable(arcade_map_cache_tests tests/game/arcade/map_cache_tests.cpp)
target_link_libraries(arcade_map_cache_tests PRIVATE srhd_game_arcade)
target_compile_options(arcade_map_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME arcade_map_cache_tests COMMAND arcade_map_cache_tests)
```

### 4.2 Команды

```sh
cmake -S port/cpp -B /tmp/srhd-a9b17-build
cmake --build /tmp/srhd-a9b17-build
ctest --test-dir /tmp/srhd-a9b17-build -R arcade --output-on-failure
```

### 4.3 Приёмка

- C1–C10, O1–O6 зелёные; A5–A9b16 не сломаны; `-Wall -Wextra -Wpedantic`
  чисто; Release и ASan/UBSan без ошибок.
- Статичная камера: `uploads/updates/rebuilds` не растут, `reuses++`;
  в кадре нет вызовов `renderer.upload` для карты.
- Движение: ровно 1 `update` на изменённый кадр, `uploads` const; `update`
  не аллоцирует и не меняет handle.
- Память: `screen_bases[2]` переиспользован под `base_`, дополнительный heap —
  только `point_unit_` (~13 097 × 24 B ≈ 0.30 МиБ); GPU-текстура ~2.0 МиБ;
  число текстур не растёт; heap/CSV без роста по кадрам.
- Время: `rebuild_us` ≤ ~3 мс; overlay/offscreen < 0.5 мс; `update_us`
  (барьер+копия) не выводит устойчивый кадр за >20 мс. Барьер измерять
  отдельно, чтобы отличать стоимость проекции от ожидания GPU.
- Визуально: карта видна на MAP-экране, полигоны не пропадают после follow,
  нет tearing/дрожания, offscreen не перекрывает HUD; при статичной камере нет
  мигания из-за лишних `upload`.

## 5. Открытые вопросы

1. **Барьер vs буферы:** оставить in-place `update` с ожиданием всех 3
   notifications или при просадке p95 перейти на triple buffer текстур карты
   (3×~2 МБ)? Double buffer не закрывает 3 in-flight кадра.
2. **Проекция A4 vs `project_point`:** у A4 вертикальная ось инвертирована
   относительно `camera.cpp` (`y = 272 - k*wy/zv` против
   `y = 272 + k*dot(up)/zv`). Что считать каноническим для C5: счётчики A4 и
   пиксельное сравнение только на экваториальной камере, или исправление A4?
3. **Динамический слой:** пока нет `World::step` в кадре, запекать
   маркеры/HUD/GAI в `cache.base` на rebuild (план) или сразу делать отдельную
   overlay-текстуру с alpha-blending (потребует blend state и, возможно,
   правки шейдера)?
4. **Переиспользование `screen_bases[2]`:** подтвердить, что MAP-экран теперь
   рисует `cache.texture`, а старый звёздный список на нём не нужен; иначе
   понадобится отдельный base (+2 МБ heap).
5. **`Renderer::update`:** утвердить `bool update(...)` вместо `void` из A9b15;
   нужен ли также `release(handle)` для смены размера/карты или допустимо
   оставить старый `Block` до `shutdown`?
6. **`bearing/roll`:** сейчас `project_point` игнорирует `camera.bearing`;
   оставить 0 до появления `projected_heading_deg` или учитывать в
   `MapBasis` сразу?
7. **`ui_texture`:** `render_screen` по-прежнему делает `upload` на каждое
   `ui_changed` (`srhd_vita_slice.cpp:2261`, `:2894-2897`). Это отдельная
   утечка; чинить её в A9b17 или отдельной задачей, не маскируя кэшем карты?
