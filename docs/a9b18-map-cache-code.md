# A9b18 — код-план: `Renderer::update`, `ArcadeMapCache`, срез

Основание: `docs/a9b17-map-cache-renderer-plan.md`, код на `6667689`.
Только план: `port/cpp` и прочие документы не менялись. Порядок работ —
1) `update` и барьер, 2) кэш, 3) интеграция в срез и тесты. Каждый шаг
собирается и проверяется отдельно.

## 1. `Renderer::update` и in-place копия

### 1.1 Контракт

`include/srhd/slice_contract.hpp:29-38`: рядом с `upload` добавить

```cpp
// true  — пиксели скопированы в существующую текстуру;
// false — handle/формат/размер не совпали или барьер не пройден.
virtual bool update(TextureHandle texture, const Image& image) = 0;
```

Возврат `bool`, а не `void`: ошибка обновления не должна ронять кадр и не
должна подменять валидную текстуру. `GxmRenderer` — единственный наследник;
`FakeRenderer` в тестах реализует оба метода.

### 1.2 Метаданные текстуры

`src/render/gxm_renderer.cpp:140-142` расширить:

```cpp
struct Texture {
  SceGxmTexture descriptor{};
  void* data = nullptr;       // Block::base, живёт до shutdown
  std::uint32_t pitch = 0;    // gpu_stride, байт
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::size_t bytes = 0;      // pitch * height
  bool update_error_logged = false;
};
```

В конце `upload` (`gxm_renderer.cpp:700-705`) заполнять все поля; handle,
descriptor и `Block` не пересоздаются. `blocks` реаллоцируется безопасно:
`Block::base` указывает на kernel-память, а не на элемент вектора.

### 1.3 `update`

Добавить `GxmRenderer::update` в `gxm_renderer.hpp/.cpp`, реализацию — в
`Impl`; проверки те же, что в `upload` (`gxm_renderer.cpp:650-672`):

```cpp
bool update(slice::TextureHandle handle, const slice::Image& image) {
  if (!initialized) return fail_once("update: not initialized");
  if (frame_open)   return fail_once("update: frame is open");
  auto it = textures.find(handle);
  if (handle == slice::kInvalidTexture || it == textures.end())
    return fail_once("update: invalid handle");

  Texture& tex = it->second;
  const std::size_t source_stride =
      static_cast<std::size_t>(image.width) * 4;
  if (image.format != slice::PixelFormat::kBgra8888 ||
      image.width != tex.width || image.height != tex.height ||
      image.stride_bytes != source_stride ||
      image.pixels.size() != source_stride * image.height ||
      source_stride > tex.pitch) {
    return fail_once("update: size/format mismatch");
  }
  try {
    wait_all_buffers();               // 1.4
  } catch (const std::exception& e) {
    return fail_once(e.what());       // копии не было
  }

  auto* dst = static_cast<std::uint8_t*>(tex.data);
  for (std::uint32_t y = 0; y < image.height; ++y) {
    std::uint8_t* row = dst + static_cast<std::size_t>(y) * tex.pitch;
    std::memcpy(row, image.pixels.data() +
                     static_cast<std::size_t>(y) * source_stride,
                source_stride);
    std::memset(row + source_stride, 0, tex.pitch - source_stride);
  }
  tex.update_error_logged = false;
  return true;
}
```

`fail_once` — лог один раз на серию (`update_error_logged`), без исключения.
Инварианты: handle/descriptor не меняются; `cdram/user`,
`sceGxmTextureInitLinear`, `textures.emplace` не вызываются; хвост строки
зануляется; `update` разрешён только вне кадра, до `begin_frame`.

### 1.4 Барьер

Карта — общая текстура: её может читать любой из `kBufferCount=3` уже
отправленных кадров. Ждать только back-буфер недостаточно
(`gxm_renderer.cpp:716-724`). Вынести helper:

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

`begin_frame` заменяет свой блок на `wait_buffer(back)`; `update` один раз
вызывает `wait_all_buffers()`. Так как вызов идёт из того же потока до
`begin_frame`, после барьера новые GPU-команды не появляются. Fallback при
недоступных notification-регионах — `sceGxmFinish`.

### 1.5 Политика

- `upload` — только при `kInvalidTexture` или смене размера/формата.
- Смена карты того же 960×544 — только `update`; `release` на каждый кадр
  запрещён.
- Если ожидание всех трёх буферов не держит p95, fallback — triple buffer
  текстуры карты (3×~2 МБ); double buffer не закрывает 3 in-flight кадра.

## 2. `ArcadeMapCache`: dirty и rebuild

### 2.1 Файлы и общая проекция

- `include/srhd/game/arcade/map_cache.hpp`
- `src/game/arcade/map_cache.cpp`
- `src/game/arcade/map_cache.cpp` в `srhd_game_arcade`
  (`port/cpp/CMakeLists.txt:252-267`), без зависимости от UI/GXM.

Проекцию не дублировать: в `camera.hpp/.cpp` вынести basis-API, через которое
выразить и `project_point`, и кэш:

```cpp
struct Vec3d { double x, y, z; };
struct MapBasis {
  Vec3d c, forward, right, up;  // unit
  double distance = 0.0, radius = 0.0, k = 0.0;
  double near_z = 0.0, far_z = 0.0;
  double center_x = 0.0, center_y = 0.0;
};
MapBasis make_map_basis(const ArcadeCamera&, double radius);
bool project_basis(const MapBasis&, const Vec3d& unit,
                   double& sx, double& sy);
```

`make_map_basis` повторяет `camera.cpp:39-63` (`k = scale/tan(fov*pi/360)`,
`near_z = distance-radius-100`, `far_z = distance+radius+100`). В
`project_basis` для unit-вектора:

```cpp
if (dot(unit, c) <= 0.0) return false;
const double zv = distance - radius * dot(unit, c);
if (zv <= near_z || zv > far_z) return false;
sx = center_x + k * radius * dot(unit, right) / zv;
sy = center_y + k * radius * dot(unit, up) / zv;
```

`project_point` оставить совместимым с текущими тестами; при расхождении
near/far применять только в кэше. `point_unit[i]` считается один раз; смена
`radius` пересчитывает только basis, не unit-векторы.

### 2.2 Состояние

```cpp
class ArcadeMapCache {
 public:
  enum class Result { kNoMap, kReuse, kUploaded, kUpdated, kFailed };
  void adopt_base(slice::Image&& image);       // screen_bases[2], 960x544
  bool refresh(const ArcadeMap&, double radius,
               const ArcadeCamera&, bool include_polygons);
  Result publish(slice::Renderer&);
  slice::Image& base() noexcept;
  slice::TextureHandle texture() const noexcept;
  bool has_texture() const noexcept;
  // счётчики rebuilds/updates/reuses/uploads/failures,
  // last_rebuild_us/last_update_us, lines/polygons, texture_bytes
 private:
  slice::Image base_;
  slice::TextureHandle texture_ = slice::kInvalidTexture;
  MapBasis basis_{};
  ArcadeCamera last_camera_{};
  const ArcadeMap* map_ = nullptr;
  double radius_ = 0.0;
  bool include_polygons_ = true;
  bool has_camera_ = false;
  bool dirty_ = true;    // нужен rebuild
  bool pending_ = false; // base собран, не отправлен
  std::vector<Vec3d> point_unit_;
};
```

### 2.3 Dirty-check

Пороги: углы `1e-3°`, `distance` `0.1`, `fov/scale/center` `1e-9`.

- hard: первый кадр, смена `&map`/числа точек, `radius`, `include_polygons`,
  размер `base_`;
- soft: любое поле `ArcadeCamera` выше порога;
- **не dirty**: HP, `hostiles`, `objective`, позиции/живость кораблей, курсор,
  меню, выбранная строка — это динамический слой, не карта.

```cpp
bool ArcadeMapCache::refresh(...) {
  if (map.points.empty() || base_.pixels.empty()) return false;
  const bool hard = !has_camera_ || map_ != &map || radius_ != radius ||
                    include_polygons_ != include_polygons;
  const bool soft = !has_camera_ || camera_changed(last_camera_, camera);
  if (!hard && !soft && !dirty_) return false;

  if (map_ != &map || point_unit_.size() != map.points.size()) {
    point_unit_.resize(map.points.size());      // единственная аллокация
    for (std::size_t i = 0; i < map.points.size(); ++i)
      point_unit_[i] = spherical_unit(map.points[i].longitude,
                                      map.points[i].polar_angle);
  }
  map_ = &map; radius_ = radius; include_polygons_ = include_polygons;
  basis_ = make_map_basis(camera, radius);
  rasterize_map(map, basis_, point_unit_, include_polygons_, base_);
  last_camera_ = camera; has_camera_ = true;
  dirty_ = false; pending_ = true;
  ++rebuilds_; last_rebuild_us_ = elapsed_us();
  return true;
}
```

`rasterize_map`: залить `base_` в BGRA `{8,10,16,255}`; полигоны — спроецировать
3 угла, при всех видимых 3 линии; линии — только `line.visible`; проверять
индексы `points`; `draw_line` писать BGRA напрямую, отрезок сначала обрезать к
viewport (Cohen–Sutherland/Liang–Barsky), затем Bresenham. Не использовать
`ui::fill_rect` 1×1 и не зависеть от `srhd_ui_text`.

### 2.4 `publish`

```cpp
Result ArcadeMapCache::publish(slice::Renderer& renderer) {
  if (!map_) return Result::kNoMap;
  if (!pending_) {
    if (has_texture_) { ++reuses_; return Result::kReuse; }
    return Result::kFailed;
  }
  bool uploaded = false, ok = false;
  try {
    if (texture_ == slice::kInvalidTexture) {
      texture_ = renderer.upload(base_);
      uploaded = ok = texture_ != slice::kInvalidTexture;
    } else {
      ok = renderer.update(texture_, base_);
    }
  } catch (const std::exception&) { ok = false; }

  if (!ok) { ++failures_; return Result::kFailed; } // pending_ сохраняется
  if (uploaded) ++uploads_; else ++updates_;
  pending_ = false; last_update_us_ = elapsed_us();
  return uploaded ? Result::kUploaded : Result::kUpdated;
}
```

Сбой `publish` не запускает rebuild заново: `base_` уже готов, следующий кадр
повторит только отправку. `upload` не растёт после первого кадра/смены размера.

### 2.5 Каденция

1. Все fixed-step тики мира за кадр — до `refresh`; камера финальная, rebuild
   ровно один.
2. `refresh == false` → `publish == kReuse`; `base_`/`texture_` не трогаются.
3. Сдвиг камеры/карты свыше порога → один `refresh` + один `update`.
4. В `refresh`/`publish` нет `new/resize` после первого `point_unit_`;
   `sin/cos` — только в `make_map_basis` и при первом заполнении unit-векторов.
5. При просадке p95 разрешено пропускать rebuild каждый второй кадр, оставляя
   `dirty_`; markers/offscreen не прореживать; для статичной камеры не
   применять.

## 3. Срез, логи, тесты

### 3.1 Вынести состояние из `try`

`arcade_map`, `loop_world`, `camera` живут внутри `try`
(`tools/srhd_vita_slice.cpp:2391-2758`) и умирают до кадрового цикла. Объявить
до `try` (после `screen_bases`):

```cpp
srhd::game::arcade::ArcadeMap arcade_map;
srhd::game::arcade::World loop_world;
srhd::game::arcade::ArcadeCamera camera;
srhd::game::arcade::ArcadeMapCache arcade_cache;
srhd::slice::Image arcade_gai_frame;
bool arcade_ready = false;
```

Внутри `try` оставить парсинг/настройку; в конце:

```cpp
arcade_cache.adopt_base(std::move(screen_bases[2]));
arcade_ready = true;
```

`screen_bases[2]` после `move` пуст — `render_screen` для индекса 2 больше не
вызывать. GAI (`srhd_vita_slice.cpp:2724-2752`) декодировать в
`arcade_gai_frame` один раз; блит делать в overlay, а не в `screen_bases[2]`.

### 3.2 Убрать A4/A9b2-перепроекцию

Удалить:

- A4-заливку, локальные `project`/`draw_line` (`:2407-2515`);
- A9b2-перезаливку и повторное проецирование линий (`:2584-2610`);
- прямые записи маркеров/HUD/GAI в `screen_bases[2]` (`:2611-2658`,
  `:2740-2741`).

Вместо них — `compose_dynamic_overlay(cache.base(), loop_world, camera, radius,
arcade_gai_frame)` (маркеры, health bars, offscreen, HUD, GAI) сразу после
`refresh == true` и до `publish`. Пока в цикле нет `World::step`, overlay можно
запекать в `base_`; после включения fixed-step — вынести в отдельную текстуру
(нужен alpha-blending).

### 3.3 Кадровый цикл

Перед `renderer.begin_frame()` (`:2901`):

```cpp
bool rebuilt = false;
if (arcade_ready) {
  rebuilt = arcade_cache.refresh(arcade_map, radius, camera, true);
  if (rebuilt) {
    compose_dynamic_overlay(arcade_cache.base(), loop_world, camera, radius,
                            arcade_gai_frame);
  }
}
auto result = arcade_ready
    ? arcade_cache.publish(renderer)
    : srhd::game::arcade::ArcadeMapCache::Result::kNoMap;
if (result == kUploaded || result == kUpdated || result == kFailed)
  log_map_cache(arcade_cache, result);
```

Отрисовка (`:2901-2909`): на `ui_screen == 2` рисовать
`arcade_cache.texture()` (0,0,960,544), иначе — `ui_texture`; `art_texture` и
`button_art` без изменений. `ui_texture`/`render_screen` для индекса 2 не
использовать.

### 3.4 Логи

Одна строка на rebuild/upload/update/fail; `kReuse` — только счётчик, без
`log_printf` каждый кадр. Summary — по `perf_limit`/в конце.

```text
arcade map cache: rebuild <n> reuse <n> update <n> upload <n> fail <n>
  bytes <n> points <n> lines <n> polys <n> rebuild_us <n> update_us <n>
arcade reproject: points <n> lines <n> polys <n> us <n>
arcade marker: player <vis> enemies <visible>/<total> offscreen <n>
arcade map cache summary: rebuild <n> reuse <n> update <n> upload <n> fail <n>
```

`rebuild_us` — растеризация; `update_us` — барьер + копия. `texture_bytes` —
фактический `pitch*height` (960×544 BGRA ≈ 2 088 960). Счётчики не должны менять
поведение.

### 3.5 Тесты

`tests/game/arcade/map_cache_tests.cpp` + `FakeRenderer : slice::Renderer`
(`uploads/updates`, хранит handle; `update` проверяет размеры, не копирует
2 МБ). CMake — по образцу `arcade_camera_tests` (`CMakeLists.txt:465-468`).

| # | Сценарий | Ожидание |
|---|---|---|
| C1 | камера не менялась | `refresh=false`, `publish=kReuse`, `reuses++`, `updates/uploads` const |
| C2 | `longitude` > 1e-3° | ровно 1 `refresh`/`update` за вызов |
| C3 | 3 изменения камеры до `refresh` | 1 rebuild по финальной камере |
| C4 | `distance 21000 → 2300` | basis/near/far пересчитаны, dirty |
| C5 | канонический вид | счётчики линий/полигонов совпадают с A4; пиксели — на экваториальной камере |
| C6 | `project_basis` vs `project_point` | `max|Δ| < 1e-6`; после `lround` ±1 px |
| C7 | смена `fov/scale/center/radius/map/include_polygons` | новый rebuild + update |
| C8 | 10 000 статичных `refresh+publish` | `rebuilds/updates/uploads` const, `reuses==10000`, capacity не растут |
| C9 | `update` тем же размером | handle не меняется, `uploads` не растёт, новый `Block` не создаётся |
| C10 | другая карта 960×544 | `kUpdated`, `uploads` не растёт |

`camera_tests.cpp` дополнить границами/экраном/клиппингом, прогнать под
ASan/UBSan. GXM-часть (`update`, барьер, отсутствие аллокаций) проверяется на
Vita по логам/счётчикам, не host-тестом.

```sh
cmake -S port/cpp -B /tmp/srhd-a9b18-build
cmake --build /tmp/srhd-a9b18-build
ctest --test-dir /tmp/srhd-a9b18-build -R 'arcade|camera' --output-on-failure
```

Приёмка: C1–C10 зелёные, `-Wall -Wextra -Wpedantic` чисто; статичная камера —
`uploads/updates/rebuilds` не растут; движение — ровно 1 `update` на
изменённый кадр; память — `screen_bases[2]` переиспользован, heap/CSV без роста
по кадрам; `rebuild_us` ≤ ~3 мс, устойчивый кадр ≤ ~20 мс.

## 4. Открытые вопросы

1. **Барьер vs triple buffer:** оставить in-place `update` с ожиданием всех
   3 notifications или при просадке p95 перейти на 3 текстуры карты (3×~2 МБ)?
2. **Dynamic overlay:** запекать маркеры/HUD/GAI в `cache.base` на rebuild
   (текущий план) или сразу делать отдельную overlay-текстуру с
   alpha-blending? Сейчас в кадре нет `World::step`.
3. **`screen_bases[2]`:** подтвердить, что MAP-экран рисует `cache.texture`, а
   старый звёздный список на нём не нужен; иначе нужен отдельный base (+2 МБ).
4. **`Renderer::update`:** утвердить `bool` вместо `void`; нужен ли
   `release(handle)` для смены размера/карты или допустимо оставлять старый
   `Block` до `shutdown`?
5. **GAI:** использовать `origin_x/origin_y` из кадра вместо литерала
   `(470,262)` и сохранять текущий масштаб `3.0,1.0`?
6. **`ui_texture`:** `render_screen` по-прежнему делает `upload` на каждое
   `ui_changed` (`:2261`, `:2897-2899`) — чинить в A9b18 или отдельной задачей?
