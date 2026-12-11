# A9b24 — кэш карты: финальный план

Основание: `docs/a9b23-map-cache-final.md`, HEAD `c80985a`,
`port/cpp/tools/srhd_vita_slice.cpp` (3043 строки), `gxm_renderer.cpp` (896),
`slice_contract.hpp`, `camera.*`. Только план: код, `port/cpp` и другие доки не
менялись, коммитов нет. Строки — по текущему срезу; хунки применять снизу вверх
по уникальным якорям. Отличие от A9b23: срез вырос с 3033 до 3043 строк (A9b23
reward-delivery), поэтому все якоря пересчитаны.

Пакет: 1) `Renderer::update` + барьер, 2) `ArcadeMapCache` + host-тесты,
3) правки среза. Пока п.1–2 не собраны, срез не компилируется. `GxmRenderer` и
`map_cache.*` не зависят от UI; срез не лезет в приватные поля кэша.

## 1. Файлы и сигнатуры

Новые:
`port/cpp/include/srhd/game/arcade/map_cache.hpp`,
`port/cpp/src/game/arcade/map_cache.cpp`,
`port/cpp/tests/game/arcade/map_cache_tests.cpp`.

Правятся: `slice_contract.hpp`, `gxm_renderer.hpp/.cpp`, `camera.hpp/.cpp`,
`srhd_vita_slice.cpp`, `port/cpp/CMakeLists.txt`.

### 1.1 Контракт рендерера

`slice_contract.hpp`, после `upload` (`:32`):

```cpp
// true  — пиксели скопированы в существующую текстуру;
// false — handle/формат/размер/барьер не прошли, старая текстура цела.
virtual bool update(TextureHandle texture, const Image& image) = 0;
```

`update` — только вне кадра, до `begin_frame`. Реализуют `GxmRenderer`
(`gxm_renderer.hpp:28`) и тестовый `FakeRenderer`; других наследников в
`port/cpp` нет. Чисто виртуальный метод ломает любого внешнего наследника —
менять контракт вместе с реализациями.

### 1.2 GXM-текстура и `update`

`gxm_renderer.cpp:140-142` — расширить `Texture`:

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

В конце `upload` (`:700-705`) заполнить поля:
`textures.emplace(handle, Texture{descriptor, block.base, gpu_stride,
image.width, image.height, needed})`. Handle, descriptor и `Block` не
пересоздаются. `Impl::update` — после `upload` (`:706`):

```cpp
bool update(slice::TextureHandle handle, const slice::Image& image);
bool fail_update(Texture& tex, const std::string& reason); // лог один раз
```

Проверки как в `upload` (`:654-672`): `initialized`, `!frame_open`, handle,
`kBgra8888`, `width/height == tex.width/height`, `image.stride_bytes ==
width*4`, `pixels.size() == stride*height`, `source_stride <= tex.pitch`.
Затем ровно один `wait_all_buffers()`; при исключении — `fail_update`, копии
не было. Копия построчно `memcpy(source_stride)` + `memset` хвоста
`pitch - source_stride`. Успех сбрасывает `update_error_logged` и обновляет
`last_update_us` (в кэше). `cdram/user`, `sceGxmTextureInitLinear`,
`textures.emplace` в `update` не вызываются.

### 1.3 Basis-API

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

`make_map_basis` = `camera.cpp:41-63`: `c = sph(lon,polar)`,
`forward = -c`, `up_hint = sph(lon,polar+90)`,
`right = normalize(cross(up_hint, forward))`, `up = cross(forward, right)`,
`k = scale/tan(fov*pi/360)`, `near_z = distance-radius-100`,
`far_z = distance+radius+100`. `project_basis`: `dot(unit,c) <= 0` или
`zv = distance-radius*dot(unit,c) <= 0` или `zv <= near_z || zv > far_z` →
`false`; иначе `center + k*radius*dot(unit,right|up)/zv`.
`project_point` переписать тонкой обёрткой через basis, сохранив знак `y` как в
A9b2 (`camera_tests`), а не как в A4. `camera_changed`: `fabs` разницы
`longitude/polar/bearing > 1e-3°`, `distance > 0.1`,
`fov_degrees/scale/center_x/center_y > 1e-9`.

### 1.4 `ArcadeMapCache`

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

  void adopt_base(slice::Image&& image);          // 960x544 BGRA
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

`rasterize_map`: залить `{8,10,16,255}` по BGRA; полигоны — 3 видимых угла →
3 линии; линии — только `line.visible`, индексы `points` проверять; порядок
полигоны→линии как в A4. `color_buffer` — сырые `r,g,b,a` (A4 `color_at`),
поэтому в память писать `bgra = b | g<<8 | r<<16 | a<<24`
(`r=colors[at], g=colors[at+1], b=colors[at+2], a=colors[at+3]`), иначе
каналы R/B поменяются. Отрезок клиппингом к viewport до Bresenham; без
`fill_rect` 1×1 и `srhd_ui_text`. `Stats.lines/polygons` — нарисованные;
`points = map.points.size()`; `texture_bytes =
((max(width,8)+7)/8*8)*4*height` (960×544 = 2 088 960).

`publish`: `base_` не 960×544 → `kNoMap`; `!pending_ && !has_texture()` →
`kNoMap`; `!pending_ && has_texture()` → `kReuse` (`reuses++`); `pending_ &&
!has_texture()` → `upload` (`kUploaded`, `uploads++`); `pending_ &&
has_texture()` → `update` (`kUpdated`, `updates++`, замер `last_update_us`);
при неудаче upload/update — `kFailed`, `failures++`, `pending_` остаётся
`true` (повтор на следующем кадре).

## 2. Барьер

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

`begin_frame` (`:716-724`): свой блок ожидания заменить на `wait_buffer(back)`.
`update` зовёт `wait_all_buffers()` ровно один раз, в том же потоке до
`begin_frame`; после барьера новых GPU-команд нет. Fallback без
notification-регионов — `sceGxmFinish`. Если p95 просядет — triple buffer
текстуры карты (3×~2 МБ), не double; сейчас один `Block` переиспользуется.

## 3. Dirty keys

| Ключ | Условие |
|---|---|
| hard | `!has_camera_ \|\| map_ != &map \|\| map.points.size() != point_unit_.size() \|\| radius_ != radius \|\| include_polygons_ != include_polygons \|\| base_.width != 960 \|\| base_.height != 544` |
| soft | `camera_changed(last_camera_, camera)` |
| rebuild | `hard \|\| soft \|\| dirty_` |
| unit | `map_ != &map \|\| point_unit_.size() != map.points.size()` |
| publish upload | `texture_ == kInvalidTexture` |
| publish update | `pending_ && has_texture()` |
| reuse | `!pending_ && has_texture()` |
| fail | `pending_` после неудачного upload/update |

`refresh` возвращает `false` без изменения `dirty_/stats_`, если база не
960×544 BGRA или `map.points.empty()`. Иначе при `rebuild`: единственный
`point_unit_.resize` + заполнение, `basis_ = make_map_basis(...)`,
`rasterize_map(...)`, `last_camera_ = camera; has_camera_ = true; dirty_ =
false; pending_ = true; ++stats_.rebuilds; last_rebuild_us = elapsed_us();`.

**Не dirty:** HP, `hostiles`, `objective`, позиции/живость кораблей, курсор,
меню, выбранная строка. Карта неизменна при том же `&map` и числе точек.

## 4. Порядок правок среза

Строки — `c80985a`; применять снизу вверх.

| # | Якорь | Правка |
|---|---|---|
| 1 | `:18` (`map.hpp`) | добавить `#include "srhd/game/arcade/map_cache.hpp"` |
| 2 | `:2249` после `}` цикла, до `:2250` | hoist-блок §4.1 |
| 3 | `:2401` | удалить локальный `ArcadeMap arcade_map;` |
| 4 | `:2412-2520` | удалить A4: `map_base`/`radius`/`camera_distance`/`near_depth`/`far_depth`/`cot_fov`/`projection_scale`/`project`/`draw_line`/`color_at`, полигоны, линии, лог `arcade render`; после лога `arcade map` (`:2411`) задать `arcade_radius` |
| 5 | `:2570` | `loop_world = srhd::game::arcade::World(world_config);` вместо локального |
| 6 | `:2585-2588` | удалить локальную `camera`; заполнить hoisted (`lon/polar` игрока, `distance = arcade_radius + 1300.0`) |
| 7 | `:2589-2666` | удалить A9b2: `map_view`, заливку, проецирование, маркеры, health bars, offscreen, HUD, логи `arcade offscreen`/`arcade markers` |
| 8 | `:2785` | декодировать в hoisted `arcade_gai`; оставить двойной `gai_cache.get` (`:2786-2787`) и логи frame/origin (`:2808-2811`); удалить `blit_sprite` (`:2812-2815`, → overlay) |
| 9 | `:2824` перед `} else {` (`:2825`, parse failed) | `if (!arcade_map.points.empty()) { arcade_cache.adopt_base(std::move(screen_bases[2])); arcade_ready = true; }` |
| 10 | перед `} // namespace` (`:525`) | `compose_dynamic_overlay`, `log_map_cache`, `log_map_cache_summary` (§4.2, §5) |
| 11 | перед `if (ui_changed)` (`:2969`) | refresh + compose + publish + лог (§4.3) |
| 12 | `:2969-2974` | загейтить `ui_changed`; выбрать `frame_texture`; `renderer.draw(frame_texture, …)` |
| 13 | `:3020` перед `renderer.shutdown()` | `log_map_cache_summary(arcade_cache);` |

Удаляемое не должно остаться ни в одном виде: `project`, `draw_line`,
`color_at`, `map_base`, `map_view`, `camera_distance`, `near_depth`,
`far_depth`, `cot_fov`, `projection_scale`, `camera_lines`, `markers`,
`offscreen`. Логи парсинга/мира/nav/journey/anim/GAI (`:2403-2411`,
`:2559-2567`, `:2668-2823`) сохранить.

### 4.1 Hoist-блок

После `screen_bases.push_back` (`:2248`) и `}` (`:2249`), до
`std::size_t ui_screen` (`:2250`):

```cpp
srhd::game::arcade::ArcadeMap arcade_map;
srhd::game::arcade::World loop_world;
srhd::game::arcade::ArcadeCamera camera;
srhd::game::arcade::ArcadeMapCache arcade_cache;
srhd::game::arcade::GaiFrameImage arcade_gai;
double arcade_radius = 1000.0;
bool arcade_ready = false;
```

### 4.2 `compose_dynamic_overlay`

Один helper в этом же `.cpp`, вызывается только после `refresh() == true`:

```cpp
static void compose_dynamic_overlay(
    slice::Image& out, const srhd::game::arcade::World& world,
    const srhd::game::arcade::ArcadeCamera& camera, double radius,
    const srhd::game::arcade::GaiFrameImage& gai);
```

Поведение 1:1 с удалёнными `:2616-2662`: `fill_rect` маркеры и health bars,
`offscreen_anchor` для врагов, `draw_text("HP 200  HOSTILES 3", 16, 300)`,
GAI через `blit_sprite(out, gai.image, 470 + lround(gai.origin_x*3.0),
262 + lround(gai.origin_y*3.0), 3.0, 1.0)` только при `gai.present`.
Внутри — лог `arcade marker`/`arcade blit` (§5). `World`/камеру не менять.

### 4.3 Кадровый цикл

После обработки ввода/курсора/`hovered` (`:2965-2968`), строго до
`renderer.begin_frame()` (`:2973`):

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

`art_texture`/`button_art` (`:2975-2980`) без изменений. После `move`
`screen_bases[2]` пуст: `render_screen(2, …)` запрещён, это обеспечивает гейт.
`refresh` — после всех тиков мира за кадр (в срезе `loop_world` пока не тикает).

## 5. Логи

```text
arcade reproject: points <n> lines <n> polys <n> us <n>
arcade map cache: rebuild <n> reuse <n> update <n> upload <n> fail <n> bytes <n> points <n> lines <n> polys <n> rebuild_us <n> update_us <n>
arcade marker: player <vis> enemies <visible>/<total> offscreen <n>
arcade map cache summary: rebuild <n> reuse <n> update <n> upload <n> fail <n>
```

`log_map_cache(cache, result)` — одна строка только на `kUploaded`/`kUpdated`/
`kFailed`; `kReuse`/`kNoMap` не логируются. `arcade reproject` — при
`rebuilt == true`. Summary — один раз перед `shutdown`. `bytes/rebuild_us/
update_us` брать из `Stats`, а не мерить в слайсе. `arcade blit` — в overlay;
`arcade gai frame`/`origin` остаются при загрузке.

## 6. CMake и тесты

`port/cpp/CMakeLists.txt`: в `srhd_game_arcade` (`:252-267`) добавить
`src/game/arcade/map_cache.cpp`. После `arcade_camera_tests` (`:502-505`):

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
| C5 | канонический вид | линии/полигоны совпадают с A4 по счётчикам; пиксели — как у `project_point`/A9b2 |
| C6 | `project_basis` vs `project_point` | видимые точки: `max abs(Δ) < 1e-6`, после `lround` ±1 px |
| C7 | смена `fov/scale/center/radius/map/include_polygons` | новый rebuild+update |
| C8 | 10 000 статичных `refresh+publish` | `rebuilds/updates/uploads` const, `reuses==10000`, capacity не растут |
| C9 | `update` тем же размером | handle не меняется, `uploads` не растёт, новый `Block` не создаётся |
| C10 | другая карта 960×544 | `kUpdated`, `uploads` не растёт |
| C11 | `publish` fail → успех | `pending_` сохранён, `failures++`, следующий `publish` — `kUpdated` |
| C12 | `adopt_base` + пустая карта | `refresh=false`, `publish=kNoMap`, `uploads==0` |

`C5` — также проверять цвет пикселя на линии: канал R/B соответствует
`color_buffer` (ловит ошибку BGRA-swap).

```sh
cmake -S port/cpp -B /tmp/srhd-a9b24-build
cmake --build /tmp/srhd-a9b24-build
ctest --test-dir /tmp/srhd-a9b24-build -R 'arcade|camera' --output-on-failure
```

GXM (`update`, барьер, отсутствие аллокаций) — только Vita по логам и
`mallinfo`/CSV; host-тесты его не покрывают.

## 7. Риски

1. **Контракт:** `Renderer::update` чисто виртуальный; любой внешний
   наследник без метода перестанет собираться. В репозитории только
   `GxmRenderer`, но менять `slice_contract` и реализации одним пакетом.
2. **GPU hazard:** текстуру читают до 3 in-flight кадров. `wait_all_buffers()`
   обязан быть до CPU-копии; без notification-регионов — `sceGxmFinish`.
   Ошибка даёт tearing/порчу кадра, а не падение.
3. **`adopt_base`:** `std::move` опустошает `screen_bases[2]`; любой поздний
   `render_screen(2, …)` нарисует пустой кадр. Защищает гейт `ui_changed`.
4. **Оверлей статичен между rebuild:** маркеры/HUD/GAI пересобираются только
   при смене камеры/карты. Если `loop_world` начнёт тикать, маркеры застынут —
   нужен отдельный soft-dirty или per-frame overlay.
5. **Dirty по указателю/размеру:** in-place мутация `arcade_map` с тем же
   адресом и числом точек не заметна. Сейчас карта парсится один раз — ок;
   при переиспользовании буфера нужен версионный ключ.
6. **Память:** base ~2.09 МБ host + текстура ~2.09 МБ CDRAM + GAI/UI. При
   просадке p95 — triple buffer карты (3×~2 МБ), не double.
7. **GAI-якорь:** смещение `origin*3` не доказано; сейчас origin только
   логируется. Ошибка — спрайт уедет, карта не пострадает.
8. **Пустая карта/нет пакета:** `arcade_ready=false`, MAP падает на старый
   UI-путь; нужен ли fallback-заглушка — открытый вопрос.

## 8. Открытые вопросы

1. **GAI-якорь:** применять `origin*3` (как в §4.2) или оставить текущие
   `(470,262)` без смещения?
2. **Пустая карта:** MAP без карты (старый UI-путь) допустим или нужна
   fallback-заглушка до первого успешного `refresh`?
3. **Живая камера/мир:** per-frame `World::step()`/follow в A9b24 или отдельной
   задачей? Сейчас `loop_world` статичен, `updates==0` без движения.
4. **Оверлей:** пересобирать каждый кадр (дороже upload) или только на rebuild
   (текущий план)?
5. **`ui_texture`:** upload-per-change (`:2266`, `:2970`) чинить здесь или
   отдельной задачей? На MAP он больше не используется.
