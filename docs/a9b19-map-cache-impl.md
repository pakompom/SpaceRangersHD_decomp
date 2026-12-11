# A9b19 — кэш карты: план реализации

Основание: `docs/a9b18-map-cache-code.md`, код на `4c69744`, 960×544 BGRA.
Только план: `port/cpp` и прочие документы не менялись. Порядок —
1) `Renderer::update`+барьер, 2) `ArcadeMapCache`, 3) срез/логи/тесты.
Каждый шаг собирается отдельно.

## 1. `Renderer::update` и барьер

### 1.1 Контракт
`include/srhd/slice_contract.hpp:29-38`, рядом с `upload`:

```cpp
virtual bool update(TextureHandle texture, const Image& image) = 0;
```
`true` — пиксели скопированы в существующую текстуру; `false` — handle/
формат/размер/барьер не прошли, старая текстура остаётся. Ошибка нефатальна.
`GxmRenderer` (`include/srhd/render/gxm_renderer.hpp:28`) и `FakeRenderer`
реализуют оба метода.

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
В конце `upload` (`:700-705`) заполнять все поля; handle/descriptor/`Block`
не пересоздаются (`blocks` реаллоцируется, но `base` — kernel-память).

### 1.3 `update`
`Impl::update` рядом с `upload` (`:650-706`), обёртка `GxmRenderer::update`
в `.cpp` (~`:857`) и объявление в `.hpp:28`. Проверки как в `upload`:

```cpp
bool update(slice::TextureHandle handle, const slice::Image& image) {
  if (!initialized) return fail_once("update: not initialized");
  if (frame_open)   return fail_once("update: frame is open");
  auto it = textures.find(handle);
  if (handle == slice::kInvalidTexture || it == textures.end())
    return fail_once("update: invalid handle");
  Texture& tex = it->second;
  const std::size_t src = static_cast<std::size_t>(image.width) * 4;
  if (image.format != slice::PixelFormat::kBgra8888 ||
      image.width != tex.width || image.height != tex.height ||
      image.stride_bytes != src || image.pixels.size() != src * image.height ||
      src > tex.pitch)
    return fail_once("update: size/format mismatch");
  try { wait_all_buffers(); }
  catch (const std::exception& e) { return fail_once(e.what()); }

  auto* dst = static_cast<std::uint8_t*>(tex.data);
  for (std::uint32_t y = 0; y < image.height; ++y) {
    std::uint8_t* row = dst + static_cast<std::size_t>(y) * tex.pitch;
    std::memcpy(row, image.pixels.data() + static_cast<std::size_t>(y) * src, src);
    std::memset(row + src, 0, tex.pitch - src);
  }
  tex.update_error_logged = false;
  return true;
}
```
`fail_once` — один лог на серию через `update_error_logged`, без throw.
Инварианты: handle/descriptor не меняются; `cdram/user`,
`sceGxmTextureInitLinear`, `textures.emplace` не вызываются; хвост строки
зануляется. `update` разрешён только вне кадра, до `begin_frame`.

### 1.4 Барьер
Карту могут читать все `kBufferCount=3` отправленных кадра; ждать только
back недостаточно (`:716-724`). Вынести helper в `Impl`:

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
зовёт `wait_all_buffers()`. Вызов в том же потоке до `begin_frame`, после
барьера новых GPU-команд нет. Fallback без notification-регионов —
`sceGxmFinish`. Инвариант: `gpu_notifications[b] <= buffer_frame[b]`; при
сбое бюджетa — triple buffer текстуры карты (3×~2 МБ), не double.

### 1.5 Политика
`upload` — только при `kInvalidTexture` или смене размера/формата; смена
карты того же 960×544 — только `update`; `release` каждый кадр запрещён.

## 2. `ArcadeMapCache`

### 2.1 Файлы и проекция
Новые: `include/srhd/game/arcade/map_cache.hpp`,
`src/game/arcade/map_cache.cpp`; в `srhd_game_arcade`
(`port/cpp/CMakeLists.txt:252-263`). Зависит только от `slice_contract.hpp`
и `map.hpp/camera.cpp`; без GXM/UI.

Проекцию не дублировать: в `camera.hpp/.cpp` вынести basis-API, через него
выразить `project_point` и кэш:

```cpp
struct Vec3d { double x = 0.0, y = 0.0, z = 0.0; };
struct MapBasis {
  Vec3d c, forward, right, up;         // unit
  double distance = 0.0, radius = 0.0, k = 0.0;
  double near_z = 0.0, far_z = 0.0;
  double center_x = 0.0, center_y = 0.0;
};
MapBasis make_map_basis(const ArcadeCamera&, double radius);
bool project_basis(const MapBasis&, const Vec3d& unit, double& sx, double& sy);
```
`make_map_basis` = `camera.cpp:39-63`; `project_basis` = отсечения
`dot(unit,c)<=0`, `zv=distance-radius*dot(unit,c)`, `zv<=near_z||zv>far_z`,
затем `center + k*radius*dot(unit,right|up)/zv`. `project_point` — тонкая
обёртка; near/far расхождение применять только в кэше. `point_unit_`
считается один раз; смена `radius` пересчитывает только basis.

### 2.2 Состояние
```cpp
class ArcadeMapCache {
 public:
  enum class Result { kNoMap, kReuse, kUploaded, kUpdated, kFailed };
  void adopt_base(slice::Image&& image);          // screen_bases[2], 960x544
  bool refresh(const ArcadeMap&, double radius,
               const ArcadeCamera&, bool include_polygons);
  Result publish(slice::Renderer&);
  slice::Image& base() noexcept;
  slice::TextureHandle texture() const noexcept;
  bool has_texture() const noexcept { return texture_ != slice::kInvalidTexture; }
  // rebuilds/reuses/updates/uploads/failures, last_rebuild_us/last_update_us,
  // lines/polygons, texture_bytes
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
};
```
Убрать `has_texture_` из A9b18 (использовать `texture_ != kInvalidTexture`);
`dirty_` — только «нужен rebuild», снимается в `refresh`; `pending_` — «не
отправлен», снимается в `publish`.

### 2.3 `refresh` и dirty keys
Пороги: углы `1e-3°`, `distance` `0.1`, `fov/scale/center` `1e-9`.

```cpp
bool refresh(const ArcadeMap& map, double radius,
             const ArcadeCamera& camera, bool include_polygons) {
  if (map.points.empty() || base_.pixels.empty()) return false;
  const bool hard = !has_camera_ || map_ != &map || radius_ != radius ||
                    include_polygons_ != include_polygons;
  const bool soft = !has_camera_ || camera_changed(last_camera_, camera);
  if (!hard && !soft && !dirty_) return false;

  if (map_ != &map || point_unit_.size() != map.points.size()) {
    point_unit_.resize(map.points.size());       // единственная аллокация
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
Hard: первый кадр, смена `&map`/числа точек, `radius`, `include_polygons`,
размер `base_`. Soft: любое поле `ArcadeCamera` выше порога. **Не dirty:**
HP, `hostiles`, `objective`, позиции/живость кораблей, курсор, меню,
выбранная строка. `rasterize_map`: залить `{8,10,16,255}`; полигоны — 3
видимых угла → 3 линии; линии — только `line.visible`, проверять индексы;
BGRA напрямую, отрезок клиппингом к viewport до Bresenham; без `fill_rect`
1×1 и `srhd_ui_text`.

### 2.4 `publish`
```cpp
Result publish(slice::Renderer& renderer) {
  if (!map_) return Result::kNoMap;
  if (!pending_) {
    if (has_texture()) { ++reuses_; return Result::kReuse; }
    return Result::kFailed;
  }
  bool uploaded = false, ok = false;
  try {
    if (!has_texture()) {
      texture_ = renderer.upload(base_);
      uploaded = ok = has_texture();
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
Сбой не запускает rebuild: `base_` готов, следующий кадр повторяет отправку.
`upload` не растёт после первого кадра/смены размера.

### 2.5 Каденция
1. Все fixed-step тики мира за кадр — до `refresh`; rebuild ровно один по
   финальной камере.
2. `refresh==false` → `publish==kReuse`; `base_`/`texture_` не трогаются.
3. Сдвиг выше порога → один `refresh` + один `update`.
4. После первого `point_unit_` нет `new/resize`; `sin/cos` — только в
   `make_map_basis` и при первичном заполнении unit-векторов.

## 3. Срез, логи, тесты

### 3.1 Вынести состояние из `try`
`arcade_map` (`tools/srhd_vita_slice.cpp:2397`), `loop_world` (`:2566`),
`camera` (`:2581`), локальный `radius` (`:2411`) умирают до цикла. Объявить
до `try` (после `screen_bases`, `:2233`):

```cpp
srhd::game::arcade::ArcadeMap arcade_map;
srhd::game::arcade::World loop_world;
srhd::game::arcade::ArcadeCamera camera;
srhd::game::arcade::ArcadeMapCache arcade_cache;
srhd::slice::Image arcade_gai_frame;
double arcade_radius = 1000.0;
bool arcade_ready = false;
```
Внутри `try` — только парсинг/настройка; в конце
`arcade_cache.adopt_base(std::move(screen_bases[2]))`, `arcade_ready=true`.
`screen_bases[2]` после `move` пуст — `render_screen`/`ui_texture` для
индекса 2 не использовать. GAI (`:2724-2752`) декодировать в
`arcade_gai_frame` один раз; блит — в overlay, не в `screen_bases[2]`.

### 3.2 Убрать A4/A9b2-перепроекцию
Удалить: A4-заливку и локальные `project`/`draw_line` (`:2407-2515`);
A9b2-перезаливку/повторное проецирование (`:2584-2610`); прямые записи
маркеров/HUD/GAI в `screen_bases[2]` (`:2611-2658`, `:2740-2741`). Вместо —
`compose_dynamic_overlay(cache.base(), loop_world, camera, arcade_radius,
arcade_gai_frame)` сразу после `refresh==true` и до `publish`. Пока в цикле
нет `World::step`, overlay можно печь в `base_`; после fixed-step — отдельная
текстура с alpha-blending.

### 3.3 Кадровый цикл
Перед `renderer.begin_frame()` (`:2908`):

```cpp
bool rebuilt = false;
if (arcade_ready) {
  rebuilt = arcade_cache.refresh(arcade_map, arcade_radius, camera, true);
  if (rebuilt)
    compose_dynamic_overlay(arcade_cache.base(), loop_world, camera,
                            arcade_radius, arcade_gai_frame);
}
const auto result = arcade_ready
    ? arcade_cache.publish(renderer)
    : srhd::game::arcade::ArcadeMapCache::Result::kNoMap;
if (result == kUploaded || result == kUpdated || result == kFailed)
  log_map_cache(arcade_cache, result);
```
Отрисовка (`:2908-2909`): `ui_screen==2 && arcade_cache.has_texture()` →
`draw(cache.texture(), 0,0,960,544)`, иначе `draw(ui_texture,...)`;
`art_texture`/`button_art` без изменений.

### 3.4 Логи
Одна строка на rebuild/upload/update/fail; `kReuse` — только счётчик.
Summary — по `perf_limit`/в конце. `rebuild_us` — растеризация;
`update_us` — барьер+копия; `texture_bytes = pitch*height` (960×544 BGRA
≈ 2 088 960).

```text
arcade map cache: rebuild <n> reuse <n> update <n> upload <n> fail <n>
  bytes <n> points <n> lines <n> polys <n> rebuild_us <n> update_us <n>
arcade reproject: points <n> lines <n> polys <n> us <n>
arcade marker: player <vis> enemies <visible>/<total> offscreen <n>
arcade map cache summary: rebuild <n> reuse <n> update <n> upload <n> fail <n>
```

### 3.5 Тесты и приёмка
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

GXM (`update`, барьер, отсутствие аллокаций) — на Vita по логам/счётчикам.

```sh
cmake -S port/cpp -B /tmp/srhd-a9b19-build
cmake --build /tmp/srhd-a9b19-build
ctest --test-dir /tmp/srhd-a9b19-build -R 'arcade|camera' --output-on-failure
```
Приёмка: C1–C10 зелёные, `-Wall -Wextra -Wpedantic` чисто; статичная камера —
`uploads/updates/rebuilds` не растут; движение — ровно 1 `update` на
изменённый кадр; память — `screen_bases[2]` переиспользован, heap/CSV без
роста; `rebuild_us ≤ ~3 мс`, устойчивый кадр `≤ ~20 мс`.

## 4. Открытые вопросы
1. **Барьер vs triple buffer:** оставить in-place `update` с ожиданием всех
   3 notifications или при p95-просадке перейти на 3 текстуры карты
   (3×~2 МБ)?
2. **Dynamic overlay:** печь маркеры/HUD/GAI в `cache.base_` на rebuild
   (текущий план) или сразу отдельная overlay-текстура с alpha-blending?
   В кадре пока нет `World::step`.
3. **`screen_bases[2]`:** подтвердить, что MAP-экран рисует `cache.texture`,
   а старый звёздный список на нём не нужен; иначе отдельный base (+2 МБ).
4. **`Renderer::update`:** утвердить `bool` вместо `void`; нужен ли
   `release(handle)` при смене размера/карты или старый `Block` живёт до
   `shutdown`?
5. **A4 vs `project_point`:** A4 инвертирует вертикаль (`y=272-k*wy/zv`
   против `y=272+k*dot(up)/zv`). Для C5: счётчики A4, пиксели только на
   экваториальной камере, или правка A4?
6. **GAI:** брать `origin_x/origin_y` из кадра вместо литерала `(470,262)` и
   сохранять масштаб `3.0,1.0`? **`ui_texture`:** чинить upload-per-change
   (`:2261`, `:2905`) здесь или отдельной задачей?
