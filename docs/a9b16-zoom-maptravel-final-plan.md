# A9b16 — аркада: финальная сборка zoom-out → map-travel → zoom-in → battle

Планировочный документ (read-only). `port/cpp`, другие документы и исходники
**не меняются**, коммита нет; создан только этот файл. База — текущее дерево
после A9b15 (`arcade_gai_tests`, Release/ASan **63/63**). Номера строк даны по
этому дереву и при реализации сверяются заново.

Тик — 20 мс. В порте `R = SphereRadius = 1000`, `near = 1300`,
`far = 20000`, `ArcadePathStep = 4`; то есть `D_near = R + 1300 = 2300`,
`D_far = R + 20000 = 21000`.

Продолжение `docs/a9b12-zoom-maptravel-impl.md` и `docs/a9b13-journey-status.md`.
A9b12 был целевым планом; в дереве часть сущностей реализована иначе, поэтому
ниже сначала фиксируется фактическое состояние, затем — минимальная доводка до
полного цикла.

## 0. Сверка с текущим портом

| Что | Фактически сейчас | Файл/строки |
|---|---|---|
| `ArcadePhase` | `{kBattle,kVictory,kReachedExit,kDefeat}`, переходных фаз нет | `world.hpp:35` |
| `ExitReason` | `{kNone,kZone,kVictoryExit,kBattleExit}` | `world.hpp:36` |
| Латч выхода | `phase_`/`exit_reason_` пишутся в `update_phase`, снять событие нельзя | `world.cpp:562-586` |
| Триггер зоны | сравнение в arc units с `radius_degrees + zone_radius` (дефект) | `world.cpp:310-335`, сравнение `:329` |
| `World` | нет `ExitEvent`, `take_exit_event`, `current_space`, `enter_space` | `world.hpp:99-157` |
| `CameraTransition` | только `distance=2300`, линейные `+20/−5`/`+50/−10`, без `speed` | `transition.hpp:6-13`, `transition.cpp:7-23` |
| `ArcadeJourney` | уже есть, но как граф зон: `build(zones, links)`, `next_space(current)`, `danger`, `should_enter_battle` | `journey.hpp:10-27`, `journey.cpp:5-57` |
| `ArcadeSession` | отсутствует | — |
| Слайс | весь аркадный блок одноразово при загрузке | `srhd_vita_slice.cpp:2391-2751` |
| Кадровый цикл | начинается после загрузки, аркаду не тикает | `srhd_vita_slice.cpp:2763` |
| CMake | `srhd_game_arcade` и аркадные тесты зарегистрированы | `CMakeLists.txt:252-263`, `:439-493` |

Ключевые расхождения с A9b12:

1. `ArcadeJourney` — не `ArcadeSpace`/`plan_route`, а внутрикартовый граф зон.
   В финальной сборке используем его как есть: «следующее пространство» — это
   соседняя зона текущего `ArcadeMap`; реальные отдельные `.map` — позже.
2. `CameraTransition` линейный. Меняем формулу на faithful из A9b12, сохраняя
   `distance=2300` по умолчанию и сигнатуры существующих тестов.
3. `ArcadePhase` расширяем только дописыванием в конец; старые значения не
   перенумеровываются.

## 1. `ArcadeSession`, машина фаз и поток событий

### 1.1 Владение состоянием

| Состояние | Владелец | Комментарий |
|---|---|---|
| Корабли, снаряды, зоны, `exit_event_`, `enemies_defeated_`, `current_space_`, `journey_` | `World` | боевые факты; нужны `enter_space` |
| `ArcadePhase` переходов, `CameraTransition`, текущий `ArcadeMap`, `BattleExitSnapshot`, `ReturnScreen`, `travel_*`, `view_*` | `ArcadeSession` | presentation/transition state |
| `ZoneGraph` | отдельно | внутрикартовые маршруты; с journey не сливать |

`World::phase_` остаётся для обратной совместимости и старых тестов, но
описывает только боевой результат. Переходные фазы `kZoomOut/kMapTravel/
kZoomIn/kBattleExit` пишет только `ArcadeSession`.

### 1.2 Enum и типы

Дописать в конец, не меняя существующие значения:

```cpp
enum class ArcadePhase {
  kBattle, kVictory, kReachedExit, kDefeat,   // существующие
  kZoomOut, kMapTravel, kZoomIn, kBattleExit  // новые
};

enum class ExitReason {
  kNone, kZone, kVictoryExit, kBattleExit,    // существующие
  kJumpHole                                   // дописать в конец
};

enum class ReturnScreen { kNone, kStarMap, kScriptArcade };

struct ExitEvent {
  ExitReason reason = ExitReason::kNone;
  int from_space = -1;
  int exit_zone = -1;
  int tick = 0;
};

struct BattleExitSnapshot {
  ExitReason reason = ExitReason::kNone;
  double hull_points = 0.0;
  bool clear_in_hyperspace = false;
  int surviving_ships = 0;
  ReturnScreen return_screen = ReturnScreen::kNone;
};
```

`kVictory` остаётся панелью внутри боя. В этом срезе панель не рисуется:
`kVictoryExit` автоподтверждается, чтобы не менять текущее поведение
`transition_tests.cpp:107-114`.

### 1.3 API `World`

Добавить в `world.hpp`:

```cpp
const ExitEvent& exit_event() const noexcept;
std::optional<ExitEvent> take_exit_event();
void request_exit(ExitReason reason, int exit_zone = -1);
int current_space() const noexcept;
bool enemies_defeated() const noexcept;
BattleExitSnapshot battle_exit_snapshot() const;

void set_journey(ArcadeJourney journey);
const ArcadeJourney& journey() const noexcept;
ArcadeJourney& journey() noexcept;

void enter_space(const ArcadeMap& map, int space_id, unsigned int seed,
                 int ai_ship_count);
void kill_ship(int index, int source = -1);
```

Заменить `exit_reason_` на `ExitEvent exit_event_`; `exit_reason()` вернуть
`exit_event_.reason`. Добавить поля
`bool enemies_defeated_ = false; int current_space_ = -1; ArcadeJourney journey_;`.
Подключить `<optional>`, `<cstdint>` и `journey.hpp`.

### 1.4 Латч и приоритет выхода

```cpp
void World::request_exit(ExitReason reason, int exit_zone) {
  if (reason == ExitReason::kNone) return;
  if (exit_event_.reason != ExitReason::kNone) return;
  exit_event_ = ExitEvent{reason, current_space_, exit_zone, tick_};
}

std::optional<ExitEvent> World::take_exit_event() {
  if (exit_event_.reason == ExitReason::kNone) return std::nullopt;
  ExitEvent event = exit_event_;
  exit_event_ = {};
  return event;
}
```

`update_phase()` переписать в `update_objective_and_exit()`, вызывать последним
в `step()` (`world.cpp:771`). Приоритет: уже стоящий латч → смерть игрока →
триггер → ноль врагов.

```cpp
void World::update_objective_and_exit() {
  if (exit_event_.reason != ExitReason::kNone) return;
  const int pi = find_player_index();
  if (pi < 0) return;
  const Ship& player = ships_[static_cast<std::size_t>(pi)];
  if (!player.alive || player.health <= 0.0) {
    phase_ = ArcadePhase::kDefeat;
    request_exit(ExitReason::kBattleExit);
    return;
  }
  const int zi = find_containing_zone(player);
  if (zi >= 0) {
    const ArcadeZone& zone = zones_[static_cast<std::size_t>(zi)];
    if (zone.kind >= 2 && zone.kind <= 4) {
      phase_ = ArcadePhase::kReachedExit;
      request_exit(ExitReason::kZone, zi);
      return;
    }
  }
  if (hostiles_alive(player.team) == 0) {
    phase_ = ArcadePhase::kVictory;
    request_exit(ExitReason::kVictoryExit);
  }
}
```

Обязательно починить единицы триггера: `find_containing_zone` сравнивает
сферическое расстояние с
`Pi * config_.sphere_radius * zone.radius_degrees / 180.0`, строго `<`
(`world.cpp:329` сейчас сравнивает с `radius_degrees + zone_radius`). Без этого
выход из боя не сработает на реальных картах.

`hostiles_alive` дополнить `ship.health > 0.0`; `kill_ship` ставит
`enemies_defeated_`, когда убит враг, игрок жив и врагов не осталось. Вызовы
`kill_ship` обновить: зона — `source=-1`, снаряды — `projectile.source`.

### 1.5 `enter_space` и следующий бой

```cpp
void World::enter_space(const ArcadeMap& map, int space_id,
                        unsigned int seed, int ai_ship_count) {
  ships_.clear();
  projectiles_.clear();
  exit_event_ = {};
  enemies_defeated_ = false;
  phase_ = ArcadePhase::kBattle;
  current_space_ = space_id;
  zones_ = map.zones;
  stop_points_ = map.points;
  stop_lines_ = map.lines;
  spawn_ships(seed, ai_ship_count, space_id);
}
```

`spawn_demo` разбить на `spawn_ships(seed, ai_count, player_space)` и обёртку.
Важно: игрок ставится в центр зоны `player_space`, если индекс валиден, иначе в
первую `kind == 1`, иначе в первую зону. Сейчас `spawn_demo` всегда выбирает
`kind == 1` (`world.cpp:253-269`), без этого «следующее пространство» не
отличимо от старта. `tick_` не сбрасывать.

### 1.6 `ArcadeSession`

Новый `include/srhd/game/arcade/session.hpp` + `src/game/arcade/session.cpp`.
`session.hpp` не должен тянуть `PackageReader`.

```cpp
using MapLoadFn = std::function<bool(int space_id, ArcadeMap& out)>;

struct ArcadeSession {
  World world;
  ArcadeMap map;
  ArcadePhase phase = ArcadePhase::kBattle;
  CameraTransition camera;
  BattleExitSnapshot exit_snapshot;
  ReturnScreen return_screen = ReturnScreen::kNone;

  int current_space = -1;
  int previous_space = -1;
  int next_space = -1;
  std::vector<unsigned char> visited;  // по индексу зоны
  double travel_remaining = 0.0;
  double travel_total = 0.0;
  double view_longitude = 0.0;
  double view_polar = 90.0;

  void begin(WorldConfig config, ArcadeJourney journey,
             const ArcadeMap& start_map, int start_space,
             unsigned int seed, int ai_count);
  void tick(const MapLoadFn& load_map);
  void sync_camera(ArcadeCamera& camera) const;
};
```

Внутренние методы: `step_battle`, `on_exit`, `start_zoom_out`,
`advance_map_travel`, `on_arrival`, `start_zoom_in`, `begin_battle_exit`,
`choose_next_space`, `space_seed`, `enter_loaded_space`.

`begin`:

```text
world.set_journey(std::move(journey))
world.enter_space(start_map, start_space, seed, ai_count)
map = start_map; current_space = start_space; previous_space = -1
visited.assign(map.zones.size(), 0); visited[start_space] = 1
phase = kBattle
camera.distance = R + near; camera.speed = 10
view_longitude/polar = центр start_space
```

`tick` — ровно одна смена фазы за вызов:

```text
kBattle:
  world.step()
  if (auto ev = world.take_exit_event()) on_exit(*ev)
kZoomOut:
  if (advance_camera_zoom_out(camera, R + far)) {
    camera.distance = R + near; camera.speed = 10
    phase = kMapTravel
    begin_map_travel()          // выбрать next и посчитать travel_total
  }
kMapTravel:
  advance_map_travel()          // шаг 4 units/tick + интерполяция view_*
  if (travel_remaining <= 0) on_arrival(load_map)
kZoomIn:
  if (advance_camera_zoom_in(camera, R + near)) phase = kBattle
kVictory:
  world.request_exit(ExitReason::kVictoryExit)   // автоподтверждение
  on_exit(world.take_exit_event().value())
kBattleExit:
  // ничего не тикает, snapshot уже снят
kDefeat:
  begin_battle_exit()
```

`on_exit`:

```text
kZone / kVictoryExit → start_zoom_out()
kJumpHole / kBattleExit → begin_battle_exit()
```

`begin_battle_exit`: `exit_snapshot = world.battle_exit_snapshot()`,
`return_screen = exit_snapshot.return_screen`, `phase = kBattleExit`.
Пока `world.exit_event().reason != kNone`, сессия не вызывает `enter_space` и не
начинает новый бой.

### 1.7 Таблица переходов

| Из | Событие | В | Кто |
|---|---|---|---|
| `kBattle` | `take_exit(kZone/kVictoryExit)` | `kZoomOut` | `ArcadeSession` |
| `kBattle` | `take_exit(kJumpHole/kBattleExit)` | `kBattleExit` | `ArcadeSession` |
| `kZoomOut` | `D >= R+far` | `kMapTravel` | `ArcadeSession` |
| `kMapTravel` | прибытие, roll=true | `kZoomIn` | `ArcadeSession` |
| `kMapTravel` | прибытие, roll=false, есть куда идти | `kMapTravel` | `ArcadeSession` |
| `kMapTravel` | прибытие, идти некуда / load fail | `kBattleExit` | `ArcadeSession` |
| `kZoomIn` | `D <= R+near` | `kBattle` | `ArcadeSession` |
| `kVictory` | автоподтверждение (legacy) | `kZoomOut` | `ArcadeSession` |

Не более одной смены фазы за `tick`. Если на прибытии roll=false и маршрут
закончился, `request_exit(kBattleExit)` ставится сразу, а `kBattleExit`
выставляется на следующем тике.

## 2. `CameraTransition` и `D` по фазам

### 2.1 API без поломки текущих тестов

`transition_state_tests.cpp:14` требует `CameraTransition{}.distance == 2300` и
`zoom_out(2300) == true`. Сохраняем значение по умолчанию и сигнатуры, добавляем
`speed` и faithful-функции:

```cpp
struct CameraTransition {
  double distance = 2300.0;
  double speed = 0.0;

  bool update(double target, double up, double down);  // legacy
  bool zoom_out(double far_distance);                  // legacy-обёртка
  bool zoom_in(double near_distance);                  // legacy-обёртка
};

bool advance_camera_zoom_out(CameraTransition& t, double far_distance);
bool advance_camera_zoom_in(CameraTransition& t, double near_distance);
```

`zoom_out`/`zoom_in` реализовать через `advance_camera_*`; `update` оставить
только для совместимости. Функции чистые: без `World`, логов и RNG.

### 2.2 Формулы (`ab_MainForm.pas:2671-2698`)

```cpp
bool advance_camera_zoom_out(CameraTransition& t, double far_distance) {
  double step = 1000.0;
  step = step > t.speed ? std::min(step, t.speed + 20.0)
                        : std::max(step, t.speed - 5.0);
  t.speed = step;
  t.distance += step;
  if (t.distance >= far_distance) { t.distance = far_distance; return true; }
  return false;
}

bool advance_camera_zoom_in(CameraTransition& t, double near_distance) {
  double step = std::max(10.0, (t.distance - near_distance) / 20.0);
  step = step > t.speed ? std::min(step, t.speed + 50.0)
                        : std::max(step, t.speed - 10.0);
  t.speed = step;
  t.distance -= step;
  if (t.distance <= near_distance) { t.distance = near_distance; return true; }
  return false;
}
```

Инвариант: `speed >= 0`, нет NaN/Inf, при достижении цели только clamp.
Существующие тесты укладываются: out от 2300 сразу clamp-ится; out от 1000 до
2100 — меньше 100 шагов; in от 21000 до 2300 — меньше 10000 шагов.

### 2.3 `D` и начальные скорости по фазам

| Фаза | `D` | `speed` на входе | Источник |
|---|---|---|---|
| `kBattle` | `R + near = 2300` | фиксирован | `EnterMapView`, follow camera |
| `kZoomOut` | от `R + near` до `R + far = 21000` | `10` | `BeginMapTransition` |
| `kMapTravel` | `R + near = 2300` | `10` (не используется) | `EnterMapView` |
| `kZoomIn` | старт `R + far = 21000`, финиш `R + near` | `500` | `start_zoom_in` |
| `kBattleExit` | `R + near` | фиксирован | панель/snapshot |

Константы:

```cpp
constexpr double kArcadeNearOffset = 1300.0;
constexpr double kArcadeFarOffset = 20000.0;
constexpr double kArcadePathStep = 4.0;
constexpr int kMapTravelTicks = 24;  // 480 мс на переход, см. §3.4
inline double camera_near(double radius) { return radius + kArcadeNearOffset; }
inline double camera_far(double radius) { return radius + kArcadeFarOffset; }
```

Переход `kZoomOut → kMapTravel` в нативе сопровождается сменой `D` с 21000 на
2300 (`EnterMapView`). Это не интерполируется: камера «встаёт» на карту. Если
нужна плавность, см. открытый вопрос 3.

### 2.4 Синхронизация с рендером

Слайс каждый кадр до `project_point`/`offscreen_anchor` вызывает:

```cpp
session.sync_camera(camera);
```

```cpp
void ArcadeSession::sync_camera(ArcadeCamera& camera) const {
  camera.longitude = view_longitude;
  camera.polar = view_polar;
  camera.distance = this->camera.distance;
}
```

В `kBattle` `view_longitude/polar` — позиция игрока (follow); в `kZoomOut/
kZoomIn` — позиция игрока/зоны нового пространства; в `kMapTravel` —
интерполяция между центрами `current_space` и `next_space` (см. §3.4).

## 3. Передача эстафеты journey и загрузка следующего пространства

### 3.1 Текущая семантика `ArcadeJourney`

Сейчас journey строится из `ArcadeMap.zones` и `zone_links`
(`journey.cpp:5-22`), `next_space(current)` берёт соседа с минимальной
`danger` (tie — меньший id), `danger(zone)` = `zone.kind`,
`should_enter_battle(danger, seed)` детерминирован. Отдельных `map_path` и
`ArcadeSpace` нет.

Для финальной сборки этого достаточно: «пространство» — это зона текущей карты,
`enter_space(map, next_space, ...)` ставит игрока в эту зону. Реальная загрузка
отдельных `.map` остаётся на потом (см. открытые вопросы 1 и 6).

### 3.2 Анти-осцилляция и конец маршрута

`next_space(current)` без состояния может дать `0 → 1 → 0 → …`. Добавить в
`ArcadeJourney` перегрузку, не ломая старую:

```cpp
int next_space(int current, int avoid,
               const std::vector<unsigned char>* visited) const;
```

Правило выбора:

```text
кандидаты = adjacency[current], исключая avoid и уже посещённые (если visited)
если кандидатов нет → -1
иначе min по (danger, id)
```

Сессия хранит `visited` по числу зон и помечает `next` после успешного
`enter_space`. `-1` означает конец маршрута → `request_exit(kBattleExit)`.
Старый `next_space(current)` оставить как обёртку
`next_space(current, -1, nullptr)`; `journey_tests.cpp` не меняется.

### 3.3 Seed и roll

Seed для пространства — отдельный, боевой RNG `World` не трогать:

```cpp
unsigned int ArcadeJourney::seed_for(int space,
                                     unsigned int base_seed) const {
  unsigned int s = base_seed ^
                   (static_cast<unsigned int>(space) * 2654435761u);
  return s == 0 ? 1u : s;
}
```

`should_enter_battle` уже реализован (`journey.cpp:48-57`):
`danger <= 0 → false`, `danger >= 100 → true`, xorshift32, `1 + s%100 <= danger`.
Условие `ai_count > 0` проверяет сессия, не journey.

### 3.4 Прибытие и загрузка

Сессия на прибытии (`on_arrival`):

```text
next = journey.next_space(current_space, previous_space, &visited)
if (next < 0) { world.request_exit(kBattleExit); phase = kBattleExit; return; }

seed = journey.seed_for(next, base_seed)
battle = ai_count > 0 && journey.should_enter_battle(journey.danger(next), seed)

ArcadeMap loaded;
if (!load_map(next, loaded)) {
  world.request_exit(kBattleExit); phase = kBattleExit; return;
}

previous_space = current_space
current_space = next
visited[next] = 1
world.enter_space(loaded, next, seed, battle ? ai_count : 0)
map = std::move(loaded)
view_longitude/polar = центр зоны next

if (battle) {
  phase = kZoomIn
  camera.distance = R + far; camera.speed = 500
} else {
  // остаёмся в kMapTravel, цель — следующий next_space
  begin_map_travel(load_map)
}
```

`MapLoadFn` в этом срезе (слайс):

```cpp
auto load_map = [&](int space_id, ArcadeMap& out) {
  if (space_id < 0 ||
      static_cast<std::size_t>(space_id) >= session.map.zones.size()) {
    return false;
  }
  // A9b16: все пространства — зоны одной 2Stars.map.
  out = session.map;
  return true;
};
```

Отдельные `space.map_path` и каталог `ABMap/Portal/Priority/ActiveArcadeRequest`
отложены. Если journey позже получит `ArcadeSpace.map_path`, лоадер начнёт
читать файл, а при ошибке — `kBattleExit`, без изменения state machine.

### 3.5 Движение по карте

В `begin_map_travel(load_map)`:

```text
next = choose_next_space()           // §3.2
if (next < 0) { request_exit(kBattleExit); return; }

travel_total = kMapTravelTicks * kArcadePathStep   // 24 * 4 = 96 units
travel_remaining = travel_total
travel_from = center(current_space)
travel_to = center(next)
```

Каждый тик `kMapTravel`:

```text
travel_remaining -= kArcadePathStep
t = 1.0 - max(0.0, travel_remaining) / travel_total
view_longitude = lerp_angle(travel_from.longitude, travel_to.longitude, t)
view_polar = lerp(travel_from.polar, travel_to.polar, t)
if (travel_remaining <= 0) on_arrival(load_map)
```

`lerp_angle` берёт кратчайшую дугу через `wrap_heading`-подобную нормализацию;
`view_polar` ограничен `[0,180]`. Фиксированные 24 тика дают детерминизм и
конечное число логов; реальная кривая `ShipPath` не портируется. Если нужна
faithful-скорость, заменить на `spherical_distance` центров зон — см. открытый
вопрос 2.

## 4. Интеграция в слайс, логи, CMake, тесты

### 4.1 Новые файлы и CMake

| Файл | Содержимое |
|---|---|
| `include/srhd/game/arcade/session.hpp` + `src/game/arcade/session.cpp` | `ArcadeSession`, `arcade_phase_name` |
| `tests/game/arcade/session_tests.cpp` | полный цикл фаз, детерминизм, конец маршрута |
| правки `world.hpp/.cpp` | латч, `ExitEvent`, `enter_space`, триггер |
| правки `transition.hpp/.cpp` | `speed`, `advance_camera_*` |
| правки `journey.hpp/.cpp` | `next_space(current, avoid, visited)`, `seed_for` |

`session.cpp` добавить в `srhd_game_arcade` (`CMakeLists.txt:252-263`);
`session_tests` — рядом с `arcade_journey_tests` (`:444-447`). Новые тесты
добавляются, старые не удаляются.

### 4.2 Перенос аркадного блока из загрузки в кадровый цикл

Сейчас блок `srhd_vita_slice.cpp:2391-2751` выполняется один раз до
`log_message("entering frame loop")` (`:2754`). Разделить:

1. **При загрузке** (внутри существующего `try`): после `parse_arcade_map`
   построить `ArcadeJourney` из `arcade_map.zones/zone_links`, создать
   `WorldConfig`, `ArcadeSession`, выбрать `start_space` (первая зона
   `kind == 1`, иначе 0), вызвать `session.begin(...)`. Оставить статические
   логи `arcade map/render/nav/gai`.
2. **Удалить одноразовые демо-блоки**: `loop_world`/`spawn_demo` 100 тиков
   (`:2564-2577`), отдельный `CameraTransition` (`:2694-2700`) и отдельный
   `ArcadeJourney` (`:2708-2723`) — их данные теперь даёт `session`.
3. **В кадровом цикле** (`while (true)` с `:2763`) один раз за кадр, до
   `render_screen`, вызвать `session.tick(load_map)`. `world.step()` идёт
   только внутри `tick` и только в `kBattle`.
4. **Рендер карты**: `screen_bases[2]` перерисовывать, когда фаза/кадр/камера
   изменились; `session.sync_camera(camera)` до `project_point`/
   `offscreen_anchor`; убрать `D = R + 1300` (`:2583`) и `spawn_demo` (`:2565`).
   `render_screen(2, ...)` копирует уже обновлённый `screen_bases[2]`, поэтому
   достаточно перерисовать базу до вызова `render_screen`.
5. Опционально: при активной аркаде всегда рисовать карту фоном под UI, а не
   только на экране 2; это решение оформить отдельно.

Псевдокод кадрового цикла:

```cpp
while (true) {
  sceCtrlReadBufferPositive(0, &pad, 1);
  session.tick(load_map);
  if (session.arcade_dirty()) {          // фаза / D / позиция / кадр
    redraw_arcade_map(session);          // в screen_bases[2]
  }
  // ... существующая UI-логика ...
  ui_texture = render_screen(ui_screen, ...);
  renderer.begin_frame();
  renderer.draw(ui_texture, ...);
  // ...
}
```

`load_map` не должен зависеть от `arcade_package`, который разрушается в конце
загрузочного `try`: либо держать пакет живым до конца цикла, либо использовать
fallback `out = session.map` (рекомендуется для A9b16).

### 4.3 Логи

Добавить `arcade_phase_name(ArcadePhase)` со строками
`battle|victory|reachedexit|defeat|zoomout|map|zoomin|battleexit`; логировать
фазу по имени, не по `int`.

```text
arcade phase: <battle|victory|zoomout|map|zoomin|battleexit|defeat> tick <n> space <id> D <x>
arcade transition: from <a> to <b> reason <n> zone <i> tick <t>
arcade camera: D <x> speed <s> phase <p>
arcade journey: from <id> next <id> battle <0|1> seed <n>
arcade exit: hull <n> screen <starmap|script> clear <0|1> surviving <n>
arcade space: enter <id> zones <n> ships <n>
```

Печатать `arcade phase` и `arcade camera` только при смене фазы либо раз в
N кадров, иначе 60 fps зальют лог. Сохранить `arcade map/render/nav/loop/
markers/offscreen/avoid/rewards/gai`; `arcade loop` собирать из `session.world`
на текущем тике.

### 4.4 Тесты и приёмка

Стиль `tests/game/arcade/transition_tests.cpp`: локальный `check`, без GPU,
реальных карт и GOG, явный seed, синтетический `ArcadeMap`/journey. База —
**63/63**.

| # | Проверка | Ожидание |
|---|---|---|
| T1 | значения старых `ArcadePhase`/`ExitReason` | не изменились; новые дописаны в конец |
| T2 | `request_exit(kZone)` дважды, затем `kBattleExit` | первый побеждает; второй `take` → `nullopt` |
| T3 | триггер `kind=2..4`, центр, `Pi*R*r/180` | ровно один `ExitEvent{kZone}`, не `kReachedExit`-ложняк |
| T4 | `kind=0/1/5`, первый `kind<5` перекрывает | события нет |
| T5 | `enter_space` в зону `next` | игрок в центре `next`; зоны/точки/линии заменены; exit/победа/снаряды очищены; `tick` не уменьшился |
| T6 | camera out/in от `R+near`/`R+far` | faithful шаги, ровно clamp, `D ∈ [R+near,R+far]` |
| T7 | полный сценарий | `kBattle→kZoomOut→kMapTravel→kZoomIn→kBattle`, без дублей фаз |
| T8 | roll=false, есть следующий сосед | остаётся `kMapTravel`, затем следующий бой |
| T9 | roll=false, все зоны посещены | `request_exit(kBattleExit)` → `kBattleExit` |
| T10 | 10000 тиков с переходами | одинаковый хеш `(state, velocity, health, tick, current_space, exit.reason, camera.D)`; нет NaN/Inf |
| T11 | анти-осцилляция `0↔1` | маршрут не повторяет посещённые зоны; конечное число тиков |

Совместимость:

- `transition_state_tests.cpp:14` — `CameraTransition{}.distance == 2300` и
  `zoom_out(2300) == true`.
- `transition_state_tests.cpp:17-28` — новые формулы укладываются в `≤100` и
  `≤10000` шагов.
- `transition_tests.cpp:38-49` — при новой формуле триггера `kind=1/0` с
  `radius_degrees=0` не срабатывают, триггер `kind=2` с `radius=100` срабатывает;
  тест остаётся валидным.
- `transition_tests.cpp:33` — `kill_ship(0)` валиден благодаря `source=-1`.
- `journey_tests.cpp` — старый `next_space(current)` сохраняет поведение.

Приёмка:

1. `ctest` Release: **63/63 + новые**, все зелёные.
2. ASan/UBSan: тот же набор, без `heap-buffer-overflow`, NaN/Inf.
3. Слайс печатает `arcade phase/transition/camera/journey/exit/space`; старые
   `arcade map/render/nav/markers/offscreen` сохранены.
4. Vita3K — **PASS**; VPK пересобран; лог проверен `verify_vita_run.py`.
5. Визуально: после входа в зону-выход камера уходит на `21000`, карта
   показывает перелёт к следующей зоне, затем `zoom-in` до `2300` и новый бой.

## 5. Открытые вопросы

1. **Модель journey.** Оставить текущий зональный граф (`next_space` по
   danger) или расширить до `ArcadeSpace/plan_route` из A9b12? Предложено
   первое: меньше ломает A9b13 и уже покрыто тестами.
2. **Длительность map-travel.** Фиксированные 24 тика (предложено) или
   `spherical_distance` центров зон / реальный `ShipPath`? От этого зависит
   число логов и ощущение скорости.
3. **Смена `D` на `EnterMapView`.** Резкий переход `21000 → 2300` (faithful)
   или плавная интерполяция в `kMapTravel`?
4. **Панель победы.** Автоподтверждение `kVictoryExit` (предложено, сохраняет
   тесты) или ждать ввод/N тиков?
5. **`BattleExitSnapshot`/`ReturnScreen`.** Включать сейчас (дёшево, нужно для
   `arcade exit`) или отложить вместе с UI панелей?
6. **Отдельные `.map` на пространство.** Каталог `ABMap/Portal/Priority/
   ActiveArcadeRequest` и `ArcadeSpace.map_path` отложены; сейчас fallback на
   `2Stars.map`. Подтвердить, что это допустимо для A9b16.
7. **Экран аркады.** Рисовать карту только на экране 2 или всегда фоном под UI?
   Влияет на то, где виден zoom/map-travel.
8. **Единицы урона зоны.** Триггер чинится на `Pi*R*r/180`; урон в `advance`
   всё ещё использует `radius_degrees + zone_radius + 5` (`world.cpp:99`).
   Чинить в этом же срезе или отдельным?
