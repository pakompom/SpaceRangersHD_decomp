# A9b6 — аркада: кэш базовой карты и offscreen-маркеры

Проектировочный документ (read-only). `port/cpp`, существующие документы и
исходники не менялись; создан только этот файл. Задача — спланировать две
вещи: (1) кэш базовой карты 960×544 BGRA с перестроением только по dirty-камере
и (2) offscreen-стрелки кораблей у края экрана. Это узкий срез A9b6 из
`docs/a9b-arcade-extensions-plan.md:694-720` (там же — `repel_overlaps` и стены;
они в этот документ не входят).

Ссылки: перепроекция/стоимость — `docs/a9b2-reprojection-plan.md`; камера/пеленг
— `docs/a9b-camera-markers-design.md`; HUD/маркеры/offscreen — 
`docs/a9-arcade-hud-markers-design.md`; камера в порте —
`port/cpp/include/srhd/game/arcade/camera.hpp:7-22`,
`port/cpp/src/game/arcade/camera.cpp:37-69`; сферическая математика —
`port/cpp/include/srhd/game/arcade/sph.hpp:5-23`,
`port/cpp/src/game/arcade/sph.cpp:25-155`; срез —
`port/cpp/tools/srhd_vita_slice.cpp`; бюджет — `docs/c2-performance-baseline.md`.

## 0. Краткий итог

| Вопрос | Решение |
|---|---|
| Базовая карта | `Image` 960×544 BGRA, `2 088 960 B`; фон + stop-линии (+ опц. контуры) |
| Кэш изображения | В `screen_bases[2]` (уже используется как карта) либо отдельный буфер |
| Dirty-флаг | `map_dirty` ставится при смене `lon/polar/bearing/D/fov/scale` или карты |
| Частота rebuild | Не более **одного раза на отрисованный кадр**, по финальной камере после fixed-step |
| Reuse | Камера не сдвинулась/`steps=0` — текстура и `Image` переиспользуются |
| Точки | Кэш сферических векторов + базис камеры вне цикла; иначе `sin/cos` на каждую точку |
| Offscreen | Только `alive && !is_player && !on_screen`; пеленг + `margin=30`, 8 секторов |
| Якоря | Прямоугольник `x∈[-450,450]`, `y∈[-242,242]`; экран `(480+x, 272+y)` |
| Главный риск | `Renderer::upload` аллоцирует CDRAM на каждый вызов и не освобождает до shutdown → переполнение при rebuild каждый кадр |
| Второй риск | Знак `Y`: базис `project_point` — нативный `+Y`, A4-кадр — `272−py`; все слои должны совпасть |

## 1. Исходное состояние и границы A9b6

### 1.1 Что уже есть

- `ArcadeMap`/`ArcadePoint`/`ArcadeLine`/`ArcadePolygon` — 
  `port/cpp/include/srhd/game/arcade/map.hpp:11-66`. Для `2Stars.map`: 13 097
  точек, 4 844 линии, 10 441 полигон (`docs/a9b-arcade-extensions-plan.md:110-117`).
- `ArcadeCamera` (`camera.hpp:7-15`) — `longitude/polar/bearing/distance/fov/
  scale/center_x/center_y`; `project_point` (`camera.cpp:37-69`) строит базис
  `c= Sph(lon,polar)`, `f=-c`, `r=norm(cross(uh,f))`, `u=cross(f,r)` и считает
  `zv=D−p·c`, `sx=cx+k·(p·r)/zv`, `sy=cy+k·(p·u)/zv`. Задняя полусфера
  отсекается `dot(p,c)<=0`; near/far в этой функции **не** проверяются (в
  отличие от A4-лямбды `srhd_vita_slice.cpp:2428`).
- Срез при загрузке рисует A4-карту фиксированной камерой в `screen_bases[2]`
  (`srhd_vita_slice.cpp:2404-2512`): сначала контуры полигонов, затем stop-линии;
  `draw_line` — Bresenham через `fill_rect` 1×1 (`:2437-2459`).
- A9b2 один раз перерисовывает stop-линии под follow-камерой игрока
  (`srhd_vita_slice.cpp:2576-2607`), затем рисует маркеры `5×5` и health bar
  `20×3` (`:2608-2640`). Перестроения каждый кадр, dirty-флага и кэша нет.
- Offscreen-маркеров в срезе нет. В расширениях они заявлены как A9b6
  (`docs/a9b-arcade-extensions-plan.md:467-482`).
- Сейчас аркадные блоки выполняются **на загрузке**; кадровый цикл рисует только
  UI (`srhd_vita_slice.cpp:2800-2808`). A9b6 должен вынести карту/оверлей в
  кадровый цикл (аркадная ветка) и рисовать `map_texture`, а не `ui_texture`.

### 1.2 Что добавляет A9b6

1. `ArcadeMapCache` с `Image` базовой карты, текстурой и `last_camera/dirty`.
2. `camera_moved()` — порог, при котором базу нужно перестроить.
3. Rebuild базы не чаще одного раза на кадр; иначе reuse.
4. `offscreen_anchor()` и `draw_offscreen_marker()`; таблица 8 секторов.
5. Логи `arcade map cache`/`arcade marker` (см. §5.2).

### 1.3 Блокирующее ограничение: `Renderer::upload`

`slice::Renderer::upload` возвращает новый handle (`slice_contract.hpp:31-36`);
`GxmRenderer::upload` на каждый вызов аллоцирует новый CDRAM/USER блок
(`gxm_renderer.cpp:650-704`) и складывает его в `textures`
(`gxm_renderer.cpp:190`). Явного `release/update` в API **нет**; блоки
освобождаются только в `shutdown` (`gxm_renderer.cpp:561-623`).

Следствие: перестраивать 2 МБ карту вызовом `upload()` каждый кадр нельзя —
при 60 Гц это ~125 МБ/с аллокаций; свободно ~110 МБ CDRAM
(`docs/c2-performance-baseline.md:46`), память кончится меньше чем за секунду.

Поэтому кэш должен иметь **постоянную** текстуру, а перестроение — обновлять её
на месте, одним из двух способов:

- **A (предпочтительно).** Добавить в `slice::Renderer`/`GxmRenderer`
  `update(TextureHandle, const Image&)`: копировать строки в уже существующий
  блок, к которому привязан `SceGxmTexture` (`gxm_renderer.cpp:681-691`).
  Никаких новых аллокаций/handle.
- **B.** Добавить `release(TextureHandle)` и делать `upload + release` на dirty;
  проще по коду, но это churn 2 МБ CDRAM на кадр и риск фрагментации.

До появления A/B единственный безопасный путь — не перестраивать чаще, чем
раз в загрузку (текущее состояние). Это надо зафиксировать в реализации A9b6.

Дополнительно: `SceGxmTexture` линейный и ссылается прямо на память блока,
поэтому CPU-запись в тот же блок, который читает GPU с предыдущего кадра, может
дать tearing. Либо дождаться завершения предыдущего кадра (механизм уже есть в
`begin_frame`, `gxm_renderer.cpp:687+`), либо держать два буфера base/texture
(+2 МБ CPU + 2 МБ VRAM) и менять их местами.

## 2. Кэш базовой карты

### 2.1 Слои и буферы

| Слой | Тип/размер | Когда обновляется |
|---|---|---|
| `arcade_map_base` | `slice::Image` 960×544 BGRA, `2 088 960 B` | `map_dirty` |
| `arcade_map_texture` | `TextureHandle`, GPU-зеркало | после rebuild (update/release) |
| Кэш сферических точек | `vector<Vec3f>`, `13 097×12 = 157 164 B` | загрузка/смена карты |
| Кэш проекций | `int16 x,y + uint8 flags` ×13 097 = `104 776 B` | каждый rebuild |
| Базис камеры | несколько `double` (<1 КиБ) | каждый rebuild |
| Корабли/offscreen | ~16×(32+16) ≈ `768 B` | каждый кадр |
| HUD-кэш (вне A9b6) | `240×48×4 = 46 080 B` | изменение HP/целей |

Для точек достаточно одного из двух вариантов:

1. **Минимум:** оставить `project_point` для маркеров и одиночных проверок, а в
   rebuild кэшировать базис и проецировать точки циклом (см. §2.4). Кэш векторов
   тогда не нужен.
2. **Оптимум (A9b2 §1.3):** один раз заполнить `point_sphere[i]` из
   `ArcadePoint` по формуле
   `(R·sin(lon)·sin(polar), −R·cos(polar), −R·cos(lon)·sin(polar))` и на
   rebuild считать только `dot`/`zv`. Это убирает `sin/cos` на 13 097 точек.

Рекомендация: сделать (2) сразу — цена кода мала, а именно `sin/cos`/базис на
точку дают 1.88 мс host против 0.073 мс (`docs/a9b2-reprojection-plan.md:51-57`).

### 2.2 Память

| Вариант | CPU-прирост | GPU (VRAM) |
|---|---:|---:|
| Переиспользовать `screen_bases[2]` + кэши | ≈262 КиБ | ≈2.0 МиБ |
| Отдельный `arcade_map_base` + кэши | ≈2.24 МиБ | ≈2.0 МиБ |
| Double-buffer base/texture | ≈4.24 МиБ | ≈4.0 МиБ |

Свободно USER/CDRAM на baseline — `129 146 880/110 886 912 B`
(`docs/c2-performance-baseline.md:46`), поэтому 2–4 МБ не являются лимитом.
Ограничение — не RAM, а пропускная способность upload/update и поведение GXM.

Сейчас `screen_bases[2]` уже используется как карта на загрузке
(`srhd_vita_slice.cpp:2405`) и под follow-камеру (`:2582`). Если меню не
полагается на неё как на снимок, **переиспользование** — лучший вариант
(0 дополнительных 2 МБ). При возврате в меню её нужно восстановить
`compose_screen` (как при инициализации, `:2229-2240`).

### 2.3 Dirty-камера и частота

```cpp
bool camera_moved(const ArcadeCamera& a, const ArcadeCamera& b) {
  return std::fabs(a.longitude - b.longitude) > 1e-3 ||
         std::fabs(a.polar     - b.polar)     > 1e-3 ||
         std::fabs(a.bearing   - b.bearing)   > 1e-3 ||
         std::fabs(a.distance  - b.distance)  > 0.1  ||
         a.fov_degrees != b.fov_degrees || a.scale != b.scale;
}
```

Порог `1e-3°` безопасен: при `max_speed=11` на `R=1000` камера идёт
≈`0.63°`/тик (`docs/a9b2-reprojection-plan.md:89-93`), то есть любой реальный
сдвиг превышает порог. Порог не для «экономии на движении», а только чтобы не
перестраивать при неподвижном игроке и `steps=0`.

Порядок кадра:

```text
// fixed-step
accum += frame_us;
while (accum >= 20000 && steps < 3) {
  world.step();
  camera_follow_step(camera, world.ships()[player].state);  // A9b1/B9b6
  accum -= 20000;
  ++steps;
}

if (steps > 0 && camera_moved(camera, cache.last_camera)) cache.dirty = true;
if (cache.dirty) {
  rebuild_map_base(cache, arcade_map, camera);   // один rebuild на кадр
  update_map_texture(cache, renderer);            // update, не upload (см. §1.3)
  cache.last_camera = camera;
  cache.dirty = false;
}

renderer.begin_frame();
renderer.draw(cache.texture, 0, 0, 960, 544);
draw_arcade_overlay(cache.base, world, camera);   // маркеры/бары/offscreen/HUD
renderer.end_frame();
```

Правила:

- один rebuild на кадр, по **финальной** камере после цикла fixed-step;
- `steps=0` или камера не изменилась — `Image`/текстура reuse;
- смена UI/экрана/курсора, HP, `hostiles`, `objective`, позиции маркеров — **не**
  dirty для базы;
- смена карты, `fov`, `scale`, разрешения/`viewport`, `D`-переход — dirty;
- `D`-переход: `near/far`, `k` зависят от `D`, поэтому кэш базиса обязан
  пересчитываться; при быстром изменении `D` rebuild каждый кадр допустим;
- если бюджета не хватает — понижать частоту **базы** (каждый 2-й кадр при
  движении), но не маркеров/offscreen.

### 2.4 Rebuild и растеризация

```text
build_point_cache(map):
  for p in map.points: point_sphere.push(R*sph(p.lon, p.polar))

make_basis(camera, R, out):
  c = sph(lon, polar, 1); f = -c; uh = sph(lon, polar+90, 1)
  r = normalize(cross(uh, f)); u = cross(f, r)
  k = scale*cot(fov/2)
  near = D - R - 100; far = D + R + 100

rebuild_map_base(cache, map, camera):
  fill(cache.base, {8,10,16,255})
  basis = make_basis(camera, map.R)
  for i, v in point_sphere: cache.proj[i] = project_vec(v, basis)
  // порядок как в A4: полигоны, затем линии (srhd_vita_slice.cpp:2471-2512)
  if (include_polygons) for poly in map.polygons:
      if any corner invalid: continue
      for e in 0..2: draw_line(cache.base, proj[a], proj[b], color)
  for line in map.lines:
      if !line.visible || !proj[first].valid || !proj[last].valid: continue
      draw_line(cache.base, proj[first], proj[last], color)
```

Отличия от текущего кода, которые обязательны:

- базис и тригонометрия — **вне** цикла точек;
- `draw_line` не должен вызывать `fill_rect` на каждый пиксель
  (`srhd_vita_slice.cpp:2445`); писать BGRA напрямую, с клипом по кадру;
- near/far-тест добавить в проекцию карты (в `project_point` его нет,
  `camera.cpp:51-54`);
- порядок «полигоны → линии» сохранить для паритета с A4; сейчас follow-путь
  (`:2586-2607`) рисует только линии — это нужно осознанно решить (см. §7);
- заливку полигонов и `.opt`-куллинг не добавлять (вне A9b6).

## 3. Offscreen-маркеры

### 3.1 Пеленг (bearing delta)

Нативно — `ab_Ship.pas:728-757`; разбор — 
`docs/a9b-camera-markers-design.md:541-615`,
`docs/a9-arcade-hud-markers-design.md:143-202`. Срез:

```cpp
double delta_rel = heading_difference(
    player.state.bearing, bearing_to(player.state, target.state));
double delta = wrap_signed_deg(projected_heading_deg(player, camera) + delta_rel);
```

- `heading_difference` — `sph.cpp:33-44`; `bearing_to` — `sph.cpp:65-97`;
- `wrap_signed_deg(a)` = `wrap_heading(a)` (`sph.cpp:25-31`) с приведением к
  `(-180,180]`;
- `projected_heading_deg` в порте пока нет; при follow-камере на игроке и
  `bearing=0` допустимо упрощение
  `delta = wrap_signed_deg(bearing_to(player.state, target.state) - camera.bearing)`
  (`docs/a9b-camera-markers-design.md:606-615`);
- `project_point` **игнорирует** `camera.bearing` (`camera.cpp:37-69`), поэтому
  при появлении roll (`±0.3°/тик`, `docs/a9b-camera-markers-design.md:161-169`)
  формулу нужно пересчитать/добавить `projected_heading_deg`.

### 3.2 Восемь секторов, `margin=30`

`W=960`, `H=544`, `cx=480`, `cy=272`, `margin=30`:
`mx = W/2 − 30 = 450`, `my = H/2 − 30 = 242`. Локальные координаты — центр
`(0,0)`; экран `sx = cx + x`, `sy = cy + y`.

| # | Сектор | `Δ` (град.) | `x` | `y` |
|---:|---|---:|---:|---|
| 1 | верх-право | `[0,45]` | `mx·Δ/45` | `−my` |
| 2 | верх-лево | `[−45,0)` | `mx·Δ/45` | `−my` |
| 3 | право-верх | `(45,90]` | `+mx` | `my·(Δ−90)/45` |
| 4 | право-низ | `(90,135]` | `+mx` | `my·(Δ−90)/45` |
| 5 | низ-право | `(135,180]` | `(180−Δ)/45·mx` | `+my` |
| 6 | низ-лево | `[−180,−135]` | `−(180+Δ)/45·mx` | `+my` |
| 7 | лево-низ | `[−135,−90)` | `−mx` | `(−Δ−90)/45·my` |
| 8 | лево-верх | `[−90,−45)` | `−mx` | `(−Δ−90)/45·my` |
| — | иначе | — | `100` | `100` |

Контрольные точки (`docs/a9-arcade-hud-markers-design.md:182-192`):

| `Δ` | локально | экран |
|---:|---|---|
| `0` | `(0,−242)` | `(480,30)` |
| `±45` | `(±450,−242)` | `(930,30)/(30,30)` |
| `±90` | `(±450,0)` | `(930,272)/(30,272)` |
| `±135` | `(±450,242)` | `(930,514)/(30,514)` |
| `180`/`−180` | `(0,242)` | `(480,514)` |
| `30` | `(300,−242)` | `(780,30)` |
| `60` | `(450,−161.33)` | `(930,110.67)` |

Все корректные `Δ` дают точки на прямоугольнике `±450/±242`; `fallback`
`(100,100)` не должен срабатывать для `|Δ|≤180`.

### 3.3 Условие отрисовки и порядок

```text
visible = projection.valid && 0 <= x < 960 && 0 <= y < 544
offscreen = ship.alive && !ship.is_player && !visible
```

- `project_point` уже отсекает заднюю полусферу, поэтому `!valid` означает
  «за камерой» и тоже ведёт в offscreen;
- при появлении поля `front` (горизонт) условие дополнить `!front` для кораблей
  перед камерой, но за горизонтом (`docs/a9b-arcade-extensions-plan.md:469-476`);
- маркеры рисуются после карты, health-бары — после маркеров, offscreen — после
  баров, HUD — последним (`docs/a9-arcade-hud-markers-design.md:396-401`);
- размер — ромб/треугольник `5×5`, цвет врага `{255,80,80,255}`; союзника/цель
  `{255,220,80,255}` (`docs/a9b-camera-markers-design.md:617-628`);
- `fill_rect` сам клиппит (`port/cpp/src/ui/text/compose.cpp:52-73`), но якоря и
  так лежат на 30 px внутри кадра.

Минимальная отрисовка без текстур:

```cpp
void draw_offscreen_marker(Image& img, int sx, int sy, Color c) {
  fill_rect(img, sx - 2, sy - 1, 5, 3, c);
  fill_rect(img, sx - 1, sy - 2, 3, 5, c);
}
```

## 4. Хелперы среза и политика reuse

### 4.1 Чистая математика (host-тестируемая)

Чтобы тесты не зависели от `tools/`, чистые функции стоит положить в
`srhd::game::arcade` (например, `hud.hpp/.cpp`), как предлагает
`docs/a9-arcade-hud-markers-design.md:405-488`:

```cpp
namespace srhd::game::arcade {

struct HudViewport { double width = 960.0, height = 544.0, margin = 30.0; };
struct EdgeAnchor  { double x = 0.0, y = 0.0; bool fallback = false; };

double wrap_signed_deg(double angle);                 // (-180,180]
EdgeAnchor offscreen_anchor(double delta_deg, const HudViewport& view);

} // namespace srhd::game::arcade
```

`offscreen_anchor` — точный порт таблицы §3.2. Тесты — по контрольным точкам.

### 4.2 Кэш и растеризация (в слайсе)

```cpp
struct ArcadeVertex { std::int16_t x, y; std::uint8_t valid, pad; };

struct ArcadeMapCache {
  srhd::slice::Image base;                       // 960x544 BGRA
  srhd::slice::TextureHandle texture = srhd::slice::kInvalidTexture;
  srhd::game::arcade::ArcadeCamera last_camera;
  bool dirty = true;
  std::uint32_t rebuilds = 0, reuses = 0, updates = 0;
  std::vector<Vec3f> point_sphere;               // 13 097
  std::vector<ArcadeVertex> projected;           // 13 097
};

bool camera_moved(const ArcadeCamera&, const ArcadeCamera&);
void build_point_cache(ArcadeMapCache&, const ArcadeMap&);
void rebuild_map_base(ArcadeMapCache&, const ArcadeMap&, const ArcadeCamera&,
                      bool include_polygons);
void update_map_texture(ArcadeMapCache&, srhd::slice::Renderer&);  // update/release

void draw_ship_marker(srhd::slice::Image&, const ArcadeVertex&, bool player);
void draw_health_bar(srhd::slice::Image&, const ArcadeVertex&,
                     double visual_diameter, double health, double max_health);
void draw_offscreen_marker(srhd::slice::Image&, int sx, int sy,
                           const srhd::ui::Color&);
void draw_arcade_overlay(srhd::slice::Image&, const World&,
                         const ArcadeCamera&, const ArcadeMapCache&);
```

`draw_health_bar` — по A9: `width = clamp(round(visual_diameter), 4, 200)`,
`h=3`, `x = round(sx) − width/2`, `y = round(sy) + round(visual_diameter/2)`,
`filled = round(health/max*width)`, красный/синий + белая нижняя кромка;
вызывать только при `valid && front` (`docs/a9b2-reprojection-plan.md:213-235`).
В `Ship` поля `visual_diameter` пока нет (`world.hpp:42-68`) — на первый проход
можно оставить `20` как в текущем срезе (`srhd_vita_slice.cpp:2629`).

### 4.3 Когда rebuild, а когда reuse

| Событие | База `Image` | Текстура | Маркеры/бары/offscreen |
|---|---|---|---|
| Загрузка/смена карты | rebuild | update/upload | пересчитать |
| `World::step` + камера сдвинулась | rebuild, ≤1/кадр | update | каждый кадр |
| `steps=0` или камера та же | reuse | reuse | дёшево; можно каждый кадр |
| `D`-переход | rebuild (near/far, `k`) | update | каждый кадр |
| HP/hostiles/objective | reuse | reuse | перерисовать бары/HUD |
| UI/курсор/меню | reuse | reuse | не трогать |
| `fov/scale/viewport` | rebuild | update | пересчитать проекцию |
| Возврат из аркады в меню | восстановить `screen_bases[2]` | — | — |

### 4.4 Точки интеграции в `srhd_vita_slice.cpp`

- `screen_bases` и `screen_bases[2]` — `:2229-2240`, `:2405`, `:2582`;
  предлагается переиспользовать `screen_bases[2]` как `cache.base`.
- A4-растеризация (`:2404-2512`) и follow-перепроекция (`:2576-2607`) —
  источник кода для `rebuild_map_base`; их надо не дублировать, а вынести.
- `draw_line` (`:2437-2459`) — оптимизировать/вынести; `project`
  (`:2415-2436`) заменить на базисный вариант.
- Маркеры/бары (`:2608-2640`) — вынести в `draw_arcade_overlay` и добавить
  offscreen.
- Кадровый цикл (`:2800-2808`) — аркадная ветка должна рисовать
  `cache.texture` и оверлей вместо `ui_texture`; `update_map_texture` вызывать
  до `begin_frame`, с учётом завершения предыдущего кадра (§1.3).
- Логи: текущий `arcade markers: ships ...` (`:2638-2640`) расширить до
  `arcade marker: player ... enemies ... offscreen ...`.

## 5. Тесты и приёмка

### 5.1 Host-тесты (без GPU)

Новый `port/cpp/tests/game/arcade/hud_tests.cpp` (чистые `offscreen_anchor`,
`wrap_signed_deg`) и — при выносе кэша в тестируемый хелпер — 
`map_cache_tests.cpp`. Камера по умолчанию: `lon=0,polar=90,bearing=0,R=1000,
D=2300,fov=88,scale=960`, центр `(480,272)` (`docs/a9b-camera-markers-design.md:841-870`).

| # | Сценарий | Ожидание |
|---|---|---|
| C1 | Камера не изменилась, `steps=0` | `rebuilds` не растёт, `reuses++`, текстура та же |
| C2 | Камера сдвинулась > порога | ровно 1 rebuild на кадр |
| C3 | `steps=1..3` | 1 rebuild по финальной камере; промежуточные не рендерятся |
| C4 | `D: 21000→2300` | near/far и `k` пересчитаны; rebuild на кадр |
| C5 | Каноническая камера | линии/контуры совпадают с A4-кадром (diff 0 или счётчики 2705/5843) |
| C6 | `project_all` vs `project_point` | `max|Δx|,|Δy| < 1e-6`; округление ±1 px |
| C7 | Смена карты/`fov`/`scale` | `dirty=true` |
| C8 | 10 000 кадров без смены камеры | нет роста heap/аллокаций |
| O1 | `Δ=0,±30,±45,±60,±90,±135,180,−180` | таблица §3.2 |
| O2 | Любой корректный `Δ` | `x∈[-450,450]`, `y∈[-242,242]`; fallback не срабатывает |
| O3 | Корабль в кадре | offscreen не рисуется |
| O4 | Корабль за камерой/`!valid` | offscreen рисуется |
| O5 | Игрок | offscreen не рисуется |
| O6 | Якорь y `y=30/514`, x `x=30/930` | клиппинг без OOB (ASan/UBSan) |
| M1 | Маркер/бар на `(0,0)`/`(959,543)` | клиппинг без OOB |
| M2 | Бар `health=max/max/2/0` | `filled=width/width/2/0`; красный/синий/белая кромка |

### 5.2 Команды и логи

```sh
cmake -S port/cpp -B /tmp/srhd-a9b6-build
cmake --build /tmp/srhd-a9b6-build
ctest --test-dir /tmp/srhd-a9b6-build -R arcade --output-on-failure
```

Ожидаемые строки (дополнить A9a/A9b2):

```text
arcade map cache: rebuild <n> reuse <n> updates <n> bytes 2088960 us <n>
arcade reproject: points 13097 valid <n> lines <n> polys <n> us <n>
arcade marker: player <vis> enemies <visible>/<total> offscreen <n>
arcade hud: hp <n>/<max> hostiles <n> state ACTIVE|VICTORY|EXIT|DEFEAT
```

Критерии: C1–C8, O1–O6, M1–M2 зелёные; Release и ASan/UBSan без ошибок;
`arcade_camera_tests` и A5–A9b4 не сломаны; `-Wall -Wextra -Wpedantic` чистые.

### 5.3 Vita3K и память

- 60 кадров, `frame p50/p95` не хуже baseline ~`16 665/16 896 мкс`
  (`docs/c2-performance-baseline.md:40`); устойчивых кадров >20 мс быть не
  должно; при движении один rebuild/кадр допустим, но не больше.
- Ориентир `arcade map cache ... us`: ≤ ~3 мс на Vita3K при одном rebuild;
  overlay/offscreen <0.5 мс. Если не укладывается — сначала отключить контуры
  полигонов, затем понизить частоту базы, но не маркеров.
- `srhd-slice-memory.csv`: прирост после загрузки ≤~2.5 МБ (или ≤~0.3 МБ при
  переиспользовании `screen_bases[2]`), без роста в кадрах. `updates` может
  расти, а число/объём аллокаций — нет.
- VPK не должен заметно вырасти (новых ассетов нет).

## 6. Риски производительности и корректности на Vita

1. **Утечка текстур (критично).** `upload()` аллоцирует блок на вызов и не
   освобождает до `shutdown` (`gxm_renderer.cpp:650-704,561-623`). Rebuild 2 МБ
   каждый кадр = ~125 МБ/с → OOM. Обязателен `update()` или `release()` (§1.3).
2. **Пропускная способность памяти.** Даже без утечки 2 МБ копий на кадр —
   это ~120 МБ/с чтения+записи. Нужен dirty-only режим и, если возможно,
   рисование прямо в постоянный GPU-буфер; иначе double-buffer.
3. **CPU-проекция.** `project_point` пересчитывает базис и `sin/cos` на каждую
   точку/вызов (`camera.cpp:37-69`); текущий follow-путь вызывает его дважды на
   линию (`:2593-2599`). Host: 1.88 мс наивно против 0.073 мс с кэшем
   (`docs/a9b2-reprojection-plan.md:51-57`); на Vita закладывать ×3…×6.
   Обязательны предвычисленные векторы и базис, без аллокаций в кадре.
4. **Растеризация.** ~20.5 тыс. сегментов и ~66 тыс. пикселей на rebuild;
   `draw_line` через `fill_rect` 1×1 (`:2445`) — лишние вызовы. Писать напрямую
   в BGRA с клипом; host 0.60 мс, Vita 2–4 мс.
5. **Z-fighting/согласование знака Y.** `project_point` — нативный `+Y`
   (`camera.cpp:62-68`), A4-кадр — `272−py` (`srhd_vita_slice.cpp:2434`).
   База, маркеры, бары и offscreen обязаны использовать один знак; рекомендация
   A9b2 — нативный `+Y` (`docs/a9b2-reprojection-plan.md:260-267`). Это
   блокирующий пункт приёмки.
6. **Roll камеры.** `project_point` не применяет `camera.bearing`; offscreen-
   пеленг и будущий roll (`±0.3°/тик`) разъедутся. Сейчас `bearing=0`, но
   формулу §3.1 надо оставить совместимой с `projected_heading_deg`.
7. **Tearing/синхронизация.** Запись в блок, который GPU читает с прошлого
   кадра, без ожидания/двойного буфера даёт разрывы. `begin_frame` уже ждёт
   notification (`gxm_renderer.cpp:687+`), но update карты должен происходить в
   безопасной точке кадра.
8. **Частота и дрожание.** При 3 тиках/кадр промежуточные камеры не рендерятся:
   карта отстаёт до ~2 тиков (~8 px при 11 units/тик,
   `docs/a9b2-reprojection-plan.md:89-93`). Один rebuild по финальной камере —
   компромисс; при жалобах на плавность — rebuild на тик, если бюджет позволяет.
9. **Память.** 2–4 МБ не проблема на фоне ~110–129 МБ свободных
   (`docs/c2-performance-baseline.md:46`), но избегать второй полной копии
   кадра и роста числа текстур.
10. **Offscreen-визуал.** Создание `OffscreenMarker`/`OffscreenLabel` в нативном
    коде не восстановлено (`docs/a9b-camera-markers-design.md:543-549`): цвет,
    размер, правило скрытия — решение порта; стрелка `5×5` — отклонение,
    допустимое для среза.

## 7. Открытые вопросы

1. Переиспользовать `screen_bases[2]` как `arcade_map_base` или завести
   отдельный буфер, чтобы не ломать снимок меню?
2. Какой путь обновления текстуры выбираем: `Renderer::update()` на месте,
   `release()` + upload или double-buffer? Без этого A9b6 нельзя включать каждый
   кадр.
3. База рисует только stop-линии (как текущий follow-путь, `:2586-2607`) или и
   контуры полигонов (как A4, `:2471-2512`)? Контуры дают паритет, но заметно
   дороже.
4. Порог `camera_moved` и частота: всегда 1 rebuild/кадр при движении или
   каждый 2-й кадр, если Vita не держит бюджет?
5. Offscreen — только враги (`team != player.team`) или все не-игроки, включая
   союзников/цели? Нужны ли подписи `OffscreenLabel`?
6. Рисовать offscreen при `valid && front`, но за пределами экрана, — только по
   `!on_screen`; добавлять ли `!front` (горизонт) сразу?
7. Знак `Y`: фиксируем нативный `+Y` (рекомендация A9b2) или совместимость с
   уже снятыми кадрами `272−py`? От этого зависят golden-кадры.
8. Включать ли `bearing`/roll камеры в offscreen-пеленг сразу или оставить
   `bearing=0` до появления `projected_heading_deg`?
