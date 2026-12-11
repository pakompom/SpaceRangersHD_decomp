# A9b26 — растеризация карты в библиотеке (план)

Основание: HEAD `a26a053` (A9b25), `srhd_vita_slice.cpp:2413-2521` (A4),
`:2590-2616` (A9b2), `map_cache.*`, `camera.*`, `ArcadeMap`/`ArcadePolygon`.
Только план: код, `port/cpp` и другие документы не менялись, коммитов нет.
Цель — вынести локальные `project`/`draw_line`/`color_at` и обходы
полигонов/линий из среза в `srhd_game_arcade`, чтобы та же функция работала
как `ArcadeMapCache::Rebuild` (`std::function<void(slice::Image&)>`).

## 1. Новый модуль

Новые файлы:
`port/cpp/include/srhd/game/arcade/map_raster.hpp`,
`port/cpp/src/game/arcade/map_raster.cpp`.
Зависит только от `map.hpp`, `camera.hpp`, `slice_contract.hpp`; без GXM,
UI и текста. В `srhd_game_arcade` (`CMakeLists.txt:252-268`) добавить
`map_raster.cpp`.

```cpp
namespace srhd::game::arcade {

struct MapRasterStats {
  int lines = 0;           // нарисовано
  int polygons = 0;        // нарисовано
  int culled_lines = 0;    // отсечено индексом/полусферой/near-far
  int culled_polygons = 0;
};

// Полная перерисовка: фон + контуры полигонов + видимые линии.
MapRasterStats rasterize_map(slice::Image& dst, const ArcadeMap& map,
                             const ArcadeCamera& camera, double radius,
                             bool include_polygons);

// Предвычисляет базис и единичные векторы точек; operator() совместим
// с ArcadeMapCache::Rebuild.
class MapRasterizer {
 public:
  MapRasterizer(const ArcadeMap& map, ArcadeCamera camera, double radius,
                bool include_polygons);
  void operator()(slice::Image& dst) const;
  const MapRasterStats& last_stats() const noexcept;
  // ... map_, camera_, radius_, include_polygons_, MapBasis basis_,
  //     std::vector<Vec3d> point_unit_, mutable MapRasterStats stats_
};

} // namespace srhd::game::arcade
```

`rasterize_map` — тонкая обёртка над `MapRasterizer` (создать, вызвать,
вернуть `last_stats()`). В срезе `MapRasterizer` создаётся один раз на
камеру/радиус, а в `refresh` передаётся лямбда `[&r](Image& i){ r(i); }`,
чтобы не копировать массив точек в `std::function`.

## 2. Базис камеры и ориентация

Вынести из `camera.cpp:17-63` переиспользуемый базис (не дублировать
тригонометрию):

```cpp
struct Vec3d { double x = 0.0, y = 0.0, z = 0.0; };
struct MapBasis {
  Vec3d c, forward, right, up;           // unit
  double distance = 0.0, radius = 0.0, k = 0.0;
  double near_z = 0.0, far_z = 0.0;
  double center_x = 0.0, center_y = 0.0;
};
MapBasis make_map_basis(const ArcadeCamera&, double radius);
bool project_basis(const MapBasis&, const Vec3d& unit,
                   double& screen_x, double& screen_y);
```

Формулы (как `camera.cpp`): `c = sph(lon,polar)`, `forward = -c`,
`up_hint = sph(lon,polar+90)`, `right = normalize(cross(up_hint,forward))`,
`up = cross(forward,right)`, `k = scale/tan(fov*pi/360)`,
`near_z = distance-radius-100`, `far_z = distance+radius+100`.
`project_basis`: `dot(unit,c) <= 0` или
`zv = distance-radius*dot(unit,c) <= 0` или `zv < near_z || zv > far_z` →
`false`; иначе
`x = center_x + k*radius*dot(unit,right)/zv`,
`y = center_y + k*radius*dot(unit,up)/zv`.
`project_point` переписать тонкой обёрткой через `make_map_basis`/
`project_basis`.

Ориентация — каноническая из `camera.cpp`/A9b2: мир `+X` вправо, `+Y` — юг
(вниз на экране), `+Z` — дальняя сторона; экранный `Y` растёт вниз. Значит
север (`polar < 90`) даёт `y < center_y`, восток — `x > center_x`.
A4-лямбда `y = 272 - py` даёт обратный знак; при переносе она удаляется, и
карта зеркалится по вертикали относительно A4-скриншота — это осознанная
правка под натив и A9b2-тесты. Срез: для A4-кадра задать
`ArcadeCamera{lon=0, polar=90, distance=radius+1300}`, для follow-кадра —
камеру A9b2 (`sphere_radius + 1300`).

Кэш `MapCacheCamera` хранит только `longitude/polar`; `MapRasterizer` хранит
полный `ArcadeCamera`. Триггер кэша и камера в колбэке должны строиться из
одних и тех же значений, иначе `refresh` может не заметить смену `distance`.

## 3. Растеризация

- Проверить `dst`: ненулевые `width/height`, `kBgra8888`, `stride_bytes >=
  width*4`, `pixels.size() >= stride_bytes*height`; иначе вернуть пустую
  статистику и не писать.
- Фон залить `BGRA{8,10,16,255}`; писать построчно в `pixels` по
  `stride_bytes`, без `srhd::ui::fill_rect`/`draw_text`.
- `color_buffer` — сырые `r,g,b,a`; в память писать
  `b | g<<8 | r<<16 | a<<24`. Fallback цвета — как A4:
  `{200,220,120,255}`. Проверять `offset+4 <= color_buffer.size()`.
- Полигоны: только `include_polygons`; 3 угла, все должны спроецироваться,
  иначе весь треугольник пропустить (A4-паритет). Рисовать 3 ребра цветом
  `color_offsets[0]`; порядок «полигоны, затем линии».
- Линии: только `line.visible`; проверять `first/last` в границах `points`;
  если любой конец не проецируется — пропустить, `culled_lines++`.
- Отрезок: целочисленный Брезенхем; предварительно клиппинг к
  `[0,width-1]×[0,height-1]`, чтобы не писать за кадр.
- Один раз при создании заполнить `point_unit_` (нормированные `sph`), чтобы
  не считать `sin/cos` на каждую точку при каждом rebuild.
- Полигоны пока только контурами (как A4), без заливки и z-буфера.

## 4. Интеграция в срез и кэш

- Удалить A4-блок `:2413-2521`: `radius`-локальные `project`, `draw_line`,
  `color_at`, циклы и лог `arcade render`; вместо них один вызов
  `rasterize_map(screen_bases[2], arcade_map, canonical_camera, radius, true)`.
- A9b2 `:2590-2616`: заменить фон+цикл линий на
  `rasterize_map(map_view, arcade_map, camera, radius, true)`; маркеры, бары,
  HUD и offscreen рисовать поверх, как сейчас.
- Кэш `:2748-2791`: базу сделать 960×544 BGRA (не 8×8); создать
  `MapRasterizer rasterizer(arcade_map, camera, radius, true)` и передать
  `[&](Image& i){ rasterizer(i); }` в оба `refresh`; затем `publish`.
  `adopt_base` и `publish` не менять; старый `Rebuild`-контракт сохраняется.
- Если 960×544-копия в кэше не нужна для демо — использовать существующий
  `screen_bases[2]` как базу и не добавлять лишние 2 МБ.

## 5. Логи

- `rasterize_map`/`MapRasterizer` не логируют; возвращают `MapRasterStats`.
- Срез после каждого rebuild:
  `arcade raster: lines <drawn>/<culled> polys <drawn>/<culled> size 960x544`
  (или сохранить старую строку `arcade render: lines <drawn> polys <drawn>`
  из `stats`, чтобы не ломать acceptance).
- Существующий `arcade map cache: rebuilds ...` оставить; после реального
  колбэка он должен показывать `rebuilds 1` на два `refresh` с одной камерой.
- При отладке ориентации — разовый
  `arcade raster camera: lon <n> polar <n> d <n> ydown 1`.

## 6. Тесты

- Новый `port/cpp/tests/game/arcade/map_raster_tests.cpp`, CMake-цель
  `arcade_map_raster_tests`, линк `srhd_game_arcade`.
- Синтетическая карта: центр `(0,90)` → `(480,272)`; восток `(10,90)` →
  `x>480`; север `(0,80)` → `y<272`; задняя полусфера `(180,90)` — culled.
- Линии: видимая рисует пиксели, `visible=false` — нет; битые индексы — нет
  падения и `culled_lines`; клиппинг у краёв.
- Полигоны: `include_polygons=false` не рисует; `true` — 3 ребра и
  `polygons==1`; один невидимый угол отсекает весь полигон.
- Цвет: `color_buffer {r,g,b,a}` даёт в памяти `b,g,r,a`; fallback цвета;
  неверный offset не падает.
- Callback: `ArcadeMapCache` + `MapRasterizer`, `adopt_base(960×544)`,
  первый `refresh` меняет пиксели, повторный с той же камерой — нет,
  смена `longitude` — да; статистика кэша `rebuilds/uploads/updates`.
- Детерминизм: два прогона с одинаковыми входами дают идентичные `pixels`;
  сборка без UI/GXM, `-Wall -Wextra -Wpedantic` и ASan/UBSan чисто.
- `camera_tests` дополнить проверкой `+Y` вниз/север вверх; существующие
  `map_cache_tests` не менять.

## 7. Порядок работ

1. `MapBasis`/`project_basis` в `camera.*` + тесты ориентации.
2. `map_raster.*` + `map_raster_tests` (сначала без среза).
3. Замена A4 и A9b2-циклов, лог `arcade raster`.
4. Реальный `MapRasterizer` в кэше (960×544), проверка логов.
5. Release + ASan/UBSan, Vita3K PASS, обновление status-документа A9b26.

## 8. Открытые вопросы

1. Оставить `Rebuild = void(Image&)` с камерой в захвате или расширить до
   `void(Image&, const MapBasis&)` / передавать `ArcadeCamera` в `refresh`,
   чтобы кэш сам владел базисом и не рассинхронизировался с колбэком?
2. Подтвердить ориентацию: канонический `+Y` вниз (`camera.cpp`, A9b2) —
   принимаем вертикальное зеркало A4-кадра или нужен compatibility-флаг?
3. Полигоны — только контуры (A4-паритет) или уже заливка/частичный
   куллинг треугольника?
4. База кэша всегда 960×544 BGRA и `adopt_base` это проверяет, или
   допускаем произвольный размер с клиппингом?
5. Нужен ли отдельный публичный `rasterize_map` в API, если срез всё равно
   использует `MapRasterizer`, или достаточно только класса?
