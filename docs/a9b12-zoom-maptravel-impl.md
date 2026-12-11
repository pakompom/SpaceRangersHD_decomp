# A9b12 — аркада: zoom-out / map-travel / zoom-in — code-level план

Планировочный документ (read-only). `port/cpp`, другие документы и исходники
**не меняются**, коммита нет; создан только этот файл. База — текущее дерево
после A9b11. Ссылки на строки даны по этому дереву; при реализации номера
сверяются заново. Один тик — 20 мс, `R = SphereRadius = 1000`,
`near = SphereNearCameraOffset = 1300`, `far = SphereFarCameraOffset = 20000`,
`ArcadePathStep = 4`, углы в градусах.

Продолжение `docs/a9b9-zoom-maptravel-checklist.md`,
`docs/a9b10-zoom-maptravel-impl-checklist.md` и
`docs/a9b6-transition-state-machine-impl.md`. Отличие от чек-листов: в порте
уже есть `CameraTransition`, но с линейной формулой без `speed`; его API
расширяется, а не создаётся заново.

## 0. Сверка с текущим портом

| Что | Сейчас | Файл/строки |
|---|---|---|
| `ArcadePhase` | `{kBattle,kVictory,kReachedExit,kDefeat}` | `world.hpp:35` |
| `ExitReason` | `{kNone,kZone,kVictoryExit,kBattleExit}` | `world.hpp:36` |
| `WorldConfig` | только физика/поворот | `world.hpp:11-17` |
| `World` | нет exit-latch, journey, current space | `world.hpp:93-139` |
| Триггер | `Kind=2..4`, порог `radius_degrees + zone_radius` | `world.cpp:310-335`, сравнение `:329` |
| `kill_ship` | только `health/alive/velocity` | `world.cpp:337-346` |
| `objective` | поражение → выход → победа | `world.cpp:356-373` |
| `update_phase` | пишет `phase_/exit_reason_`, латч | `world.cpp:520-544` |
| `step` | `update_phase()` последним | `world.cpp:715-733` |
| `CameraTransition` | `distance=2300`, линейный `update()/zoom_out()/zoom_in()` | `transition.hpp:6-12`, `transition.cpp:7-23` |
| `ZoneGraph` | внутрикартовые зоны/ссылки | `nav.hpp:9-27` |
| Слайс | аркадный блок один раз при загрузке | `srhd_vita_slice.cpp:2389-2704` |
| Кадровый цикл | начинается после загрузки | `srhd_vita_slice.cpp:2707-2716` |
| CMake | `srhd_game_arcade` | `CMakeLists.txt:252-263` |
| Тесты | `arcade_transition_state_tests`, `arcade_transition_tests`, `arcade_world_tests` | `CMakeLists.txt:435-479` |

Дефект, который закрывается первым: `player_in_trigger_zone` сравнивает
сферическое расстояние в arc units с `zone.radius_degrees`, тогда как натив
сравнивает с `Pi * R * radius_degrees / 180` (`ab_Zone.pas:174,486`), строго
`<`. Для `radius_degrees=100` это ~1745 units вместо ~105.

## 1. `ArcadePhase`, `ExitEvent` и владение состоянием

### 1.1 Решение по владению

Не дублировать phase между `World` и сессией.

| Состояние | Владелец | Комментарий |
|---|---|---|
| Боевой тик, `exit_event_`, `enemies_defeated_`, `current_space_`, `journey_` | `World` | факты боя; нужны `enter_space`/`enter_next_space` |
| `ArcadePhase` переходов, `CameraTransition`, текущий `ArcadeMap`, `BattleExitSnapshot`, `ReturnScreen`, прогресс движения по карте | `ArcadeSession` | presentation/transition state, не боевая логика |
| `ZoneGraph` | остаётся отдельно | внутрикартовые зоны; с `ArcadeJourney` не смешивать |

`World::phase_` сохраняется для обратной совместимости и существующих тестов,
но представляет только боевой результат (`kBattle/kVictory/kReachedExit/kDefeat`).
Новые фазы `kZoomOut/kMapTravel/kZoomIn/kBattleExit` выставляет **только**
`ArcadeSession`; `World` их не пишет.

### 1.2 Enum: только дописывать в конец

Не перенумеровывать существующие значения (их печатают логи/тесты, на них могут
опираться будущие сериализации). Лог фазы — по имени, не по `int`.

```cpp
enum class ArcadePhase {
  kBattle, kVictory, kReachedExit, kDefeat,   // существующие, не трогать
  kZoomOut, kMapTravel, kZoomIn, kBattleExit  // новые, значения только растут
};

enum class ExitReason {
  kNone, kZone, kVictoryExit, kBattleExit,    // существующие, не трогать
  kJumpHole                                   // дописать в конец
};
```

`kVictory` остаётся панелью внутри боя. В этом срезе панель не реализуется:
событие `kVictoryExit` обрабатывается как автоподтверждение, чтобы не менять
поведение текущих тестов. `kReachedExit` сохраняется как legacy-фаза `World`,
новой логикой не выставляется; вход в `Kind=2..4` теперь даёт `kZoomOut`.

### 1.3 Типы и конфиг

Добавить в `world.hpp` рядом с `ExitReason`:

```cpp
enum class ReturnScreen { kNone, kStarMap, kScriptArcade };

struct ExitEvent {
  ExitReason reason = ExitReason::kNone;
  int from_space = -1;   // current_space_ на момент latch
  int exit_zone = -1;    // индекс в zones_; -1 для панели/боевого выхода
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

`WorldConfig` (`world.hpp:11-17`) дополнить:

```cpp
bool jump_hole_exit = false;      // игрок вошёл в дыру/black hole
bool jump_order = false;          // Order = jump; для InHyperspace
int ai_ship_count = 3;            // вместо жёсткой 3 в spawn_demo
bool active_arcade_request = false;
ReturnScreen script_return_screen = ReturnScreen::kStarMap;
```

### 1.4 API `World`

Публично (`world.hpp` после `objective()`):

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
void enter_next_space(const ArcadeMap& next_map, int ai_ship_count);

void kill_ship(int index, int source = -1);
```

Приватно: `find_player_index()`, `find_containing_zone(const Ship&)`,
`update_objective_and_exit()`, `spawn_ships(unsigned int seed, int ai_count)`.
Подключить `<optional>`, `<cstdint>` и `journey.hpp`. Поле `exit_reason_`
заменить на `ExitEvent exit_event_`; `exit_reason()` вернуть
`exit_event_.reason`, чтобы не было двух источников истины. Добавить
`bool enemies_defeated_ = false; int current_space_ = -1; ArcadeJourney journey_;`.

### 1.5 Latch: первый побеждает

```cpp
void World::request_exit(ExitReason reason, int exit_zone) {
  if (reason == ExitReason::kNone) return;
  if (exit_event_.reason != ExitReason::kNone) return;  // монотонный latch
  exit_event_ = ExitEvent{reason, current_space_, exit_zone, tick_};
}

std::optional<ExitEvent> World::take_exit_event() {
  if (exit_event_.reason == ExitReason::kNone) return std::nullopt;
  ExitEvent event = exit_event_;
  exit_event_ = {};
  return event;
}
```

`take_exit_event()` возвращает копию и обнуляет latch; второй вызов — `nullopt`.
Пока `exit_event_.reason != kNone`, сессия не начинает новый бой и не вызывает
`enter_space` без `take`.

### 1.6 Триггер, objective и смерть

`find_containing_zone` — faithful-скан первой зоны `kind < 5`:

```cpp
int World::find_containing_zone(const Ship& player) const {
  for (std::size_t i = 0; i < zones_.size(); ++i) {
    const ArcadeZone& zone = zones_[i];
    if (zone.kind >= 5) continue;
    SphericalState center;
    center.longitude = zone.longitude;
    center.polar = zone.polar_angle;
    const double radius =
        3.14159265358979323846 * config_.sphere_radius *
        zone.radius_degrees / 180.0;
    if (spherical_distance(player.state, center, config_.sphere_radius) < radius)
      return static_cast<int>(i);
  }
  return -1;
}
```

`player_in_trigger_zone()` оставить обёрткой: `zi >= 0 && kind in 2..4`.
`update_phase` переименовать в `update_objective_and_exit()`, вызывать последним
в `step()` (`world.cpp:733`). Приоритет: latch → смерть игрока → триггер →
ноль врагов.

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
      request_exit(config_.jump_hole_exit ? ExitReason::kJumpHole
                                          : ExitReason::kZone,
                   zi);
      return;
    }
  }
  if (hostiles_alive(player.team) == 0) {
    phase_ = ArcadePhase::kVictory;
    request_exit(ExitReason::kVictoryExit);
  }
}
```

`hostiles_alive` (`world.cpp:300-308`) дополнить `ship.health > 0.0`.
`objective()` проверяет latch первым, затем смерть, затем триггер/победу.
`kill_ship` ставит `enemies_defeated_` только когда убит враг, игрок жив и
`hostiles_alive(player.team) == 0`; затем обнуляет у игрока `thrust/turn_input`.
Вызовы `kill_ship` обновить: зона (`world.cpp:109`) — `source=-1`, снаряды
(`world.cpp:702`) — `projectile.source`.

### 1.7 `enter_space` и `enter_next_space`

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
  spawn_ships(seed, ai_ship_count);
}
```

`tick_` не уменьшается. `spawn_demo` разбить на `spawn_ships(seed, ai_count)` и
обёртку `set_zones + spawn_ships`; `ai_ship_count` брать из конфига, а не `3`.
`enter_next_space` — крючок поверх journey:

```cpp
void World::enter_next_space(const ArcadeMap& next_map, int ai_ship_count) {
  const int next = journey_.next_space();
  if (next < 0) { request_exit(ExitReason::kBattleExit); return; }
  const unsigned int seed = journey_.seed_for(next);
  enter_space(next_map, next, seed, ai_ship_count);
  journey_.arrive();
}
```

### 1.8 Таблица фаз сессии

| Из | Событие | В | Кто |
|---|---|---|---|
| `kBattle` | `take_exit(kZone/kVictoryExit)` | `kZoomOut` | `ArcadeSession` |
| `kBattle` | `take_exit(kJumpHole/kBattleExit)` | `kBattleExit` | `ArcadeSession` |
| `kZoomOut` | `D >= R+far` | `kMapTravel` | `ArcadeSession` |
| `kMapTravel` | прибытие, roll=true | `kZoomIn` | `ArcadeSession` |
| `kMapTravel` | прибытие, roll=false, маршрут продолжается | `kMapTravel` | `ArcadeSession` |
| `kMapTravel` | маршрут пуст / достигнут конец | `kBattleExit` | `ArcadeSession` |
| `kZoomIn` | `D <= R+near` | `kBattle` | `ArcadeSession` |
| `kVictory` | автоподтверждение (legacy) | `kZoomOut` | `ArcadeSession` |

Не более одной смены фазы за тик. Если на прибытии roll=false и маршрут
закончился, сессия в этом тике ставит `request_exit(kBattleExit)`, а в
`kBattleExit` переходит на следующем тике.

## 2. `CameraTransition` и привязка к фазам

### 2.1 API без поломки текущих тестов

`transition.hpp` уже подключён слайсом и покрыт
`arcade_transition_state_tests`. Сохранить `distance` со значением по умолчанию
`2300.0` (иначе первый тест `transition_state_tests.cpp:14` перестанет быть
«already-at-target»), добавить `speed` и точные функции:

```cpp
struct CameraTransition {
  double distance = 2300.0;
  double speed = 0.0;

  // legacy-обёртки; новые вызовы идут через advance_camera_*.
  bool update(double target, double up, double down);
  bool zoom_out(double far_distance);
  bool zoom_in(double near_distance);
};

bool advance_camera_zoom_out(CameraTransition& t, double far_distance);
bool advance_camera_zoom_in(CameraTransition& t, double near_distance);
```

`zoom_out`/`zoom_in` реализовать через `advance_camera_*`; `update` оставить для
совместимости, новым кодом не использовать. Функции чистые: без `World`, логов
и глобального RNG.

### 2.2 Точные формулы (`ab_MainForm.pas:2671-2698`)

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

Инвариант: `speed >= 0`, нет NaN/Inf; при достижении цели только clamp, без
перелёта.

### 2.3 Начальные `D` и скорости

`start_zoom_out()` (сессия): `phase=kZoomOut`, `distance=R+near=2300`,
`speed=10`, закрыть панель победы.

`kMapTravel`: `distance=1000+near=2300` (faithful `EnterMapView`,
`ab_MainForm.pas:2116`), далее `D` не меняется; движение — по маршруту.

`start_zoom_in()` после `enter_space`: `distance=R+far=21000`, `speed=500`,
`phase=kZoomIn`.

`kBattle`/`kBattleExit`: `distance` фиксирован; сессия каждый тик копирует
`camera.distance` в `ArcadeCamera::distance` (`camera.hpp:11`) перед
`project_point`/`offscreen_anchor`. Константы `near/far/path step` оформить в
`transition.hpp`/`session.hpp` как `constexpr`, чтобы тесты с другой `R` не
хардкодили 2300/21000.

## 3. `ArcadeJourney`: маршрут, roll и выбор следующего пространства

Новый `include/srhd/game/arcade/journey.hpp` + `src/game/arcade/journey.cpp`.
`ZoneGraph` (`nav.hpp`) не трогать: это внутрикартовые зоны, journey —
межкартовые `ArcadeSpaceLink`.

### 3.1 Типы

```cpp
struct ArcadeSpace {
  int id = -1;
  std::string map_path;
  double danger = 0.0;
  double approach_danger = 0.0;
  bool boundary = false;
  double map_x = 0.0;
  double map_y = 0.0;
  std::vector<int> links;  // исходящие id
};

class ArcadeJourney {
 public:
  void set_spaces(std::vector<ArcadeSpace> spaces, int start, int end,
                  unsigned int base_seed);
  bool plan_route(int from, int to);
  bool at_end() const;
  int next_space() const;
  int arrive();
  bool should_enter_battle(int space, unsigned int seed) const;
  unsigned int seed_for(int space) const;
  bool has_space(int space) const;
  const ArcadeSpace& space(int space) const;
  int start() const noexcept;
  int end() const noexcept;
 private:
  std::vector<ArcadeSpace> spaces_;
  std::vector<int> route_;
  int start_ = -1, end_ = -1;
  unsigned int base_seed_ = 1u;
};
```

`next_space()` — голова `route_` или `-1`; `arrive()` снимает голову и
возвращает новую голову; `at_end()` — `route_.empty()`.

### 3.2 Обратный Дейкстра

`plan_route(from,to)` каждый раз пересчитывает с нуля. Построить обратную
смежность `incoming[v] = {u | u.links содержит v}`. Стоимость ребра —
danger **источника**: `cost(u→v) = spaces_[u].danger + 0.001`
(`ab_MainForm.pas:3693-3696`).

```text
dist[to] = 0; next[to] = -1
heap = {(0, to)}
while heap:
  (d, v) = pop_min_by_(distance, id)      // tie-break: меньший id
  if d != dist[v]: continue
  for u in incoming[v]:
    cand = dist[v] + spaces_[u].danger + 0.001
    if cand < dist[u] или (cand == dist[u] и v < next[u]):
      dist[u] = cand; next[u] = v; push(cand, u)
```

Восстановление: идти `from → next[from] → … → to`, **не включая** `from`,
включая `to`, в `route_`. Если `from == to`, `route_` пуст; если путь
недостижим, вернуть `false` и очистить `route_` (сессия уйдёт в
`kBattleExit`). Небольшое `+0.001` нужно только для детерминированного
tie-break и не должно влиять на выбор при явно разной danger.

### 3.3 Roll боя и seed

`seed_for(space)` — изолированный детерминированный seed, боевой RNG не
трогать:

```cpp
unsigned int s = base_seed_ ^ (static_cast<unsigned int>(id) * 2654435761u);
return s == 0 ? 1u : s;
```

`should_enter_battle`:

```text
if danger <= 0: return false
s = seed ? seed : 1
s ^= s << 13; s ^= s >> 17; s ^= s << 5;     // xorshift32
return (1 + static_cast<int>(s % 100u)) <= static_cast<int>(std::floor(danger));
```

`danger >= 100` всегда true, `danger == 0` всегда false; один seed — один
ответ. Проверка `ai_ship_count > 0` — в сессии, не в journey.

### 3.4 Прибытие и выбор узла

Сессия на прибытии:

```text
next = world.journey().next_space()
if next < 0: world.request_exit(kBattleExit); -> kBattleExit

seed = world.journey().seed_for(next)
battle = ai_count > 0 && world.journey().should_enter_battle(next, seed)
map = load_map(world.journey().space(next).map_path)  // fallback: текущая карта
if load failed: world.request_exit(kBattleExit); -> kBattleExit

world.enter_space(map, next, seed, battle ? ai_count : 0)
world.journey().arrive()

if battle: start_zoom_in()
else if world.journey().at_end() || next == world.journey().end():
  world.request_exit(kBattleExit)         // ab_MainForm.pas:2641,2655-2668
else:
  остаться в kMapTravel и нацелиться на следующий next_space()
```

`current_space` при пустом маршруте не меняется. Загрузку `.map` делает слайс
(через `PackageReader`/`MapLoadFn`), `World` получает уже разобранный
`ArcadeMap`.

### 3.5 Движение по карте

В `ArcadeSession` хранить `map_x/map_y` и `travel_remaining`. На входе в
`kMapTravel`:

```text
travel_remaining = hypot(next.map_x - current.map_x, next.map_y - current.map_y)
```

Каждый тик `kMapTravel` уменьшать `travel_remaining` на `ArcadePathStep=4`
(headless-модель `ShipPath`, без GPU). При `travel_remaining <= 0` — прибытие и
§3.4. Если координаты совпадают, прибытие на следующем тике (детерминизм и
конечное число тиков). Реальную кривую `ShipPath` не портировать в этом срезе.

## 4. Интеграция в слайс, логи, CMake

### 4.1 Новые файлы и CMake

| Файл | Содержимое |
|---|---|
| `include/srhd/game/arcade/journey.hpp` + `src/.../journey.cpp` | `ArcadeSpace`, `ArcadeJourney` |
| `include/srhd/game/arcade/session.hpp` + `src/.../session.cpp` | `ArcadeSession`, `arcade_phase_name` |
| `tests/game/arcade/journey_tests.cpp` | маршрут/roll/пустой маршрут |
| `tests/game/arcade/session_tests.cpp` | полный сценарий фаз, `enter_space`, детерминизм |

`journey.cpp`/`session.cpp` добавить в `srhd_game_arcade`
(`CMakeLists.txt:252-263`); новые тесты — рядом с
`arcade_transition_tests` (`CMakeLists.txt:441-444`). `session.hpp` не должен
тянуть `PackageReader`: загрузка карты остаётся в слайсе.

### 4.2 `ArcadeSession`

```cpp
using MapLoadFn = std::function<bool(int space_id, ArcadeMap& out)>;

struct ArcadeSession {
  World world;
  ArcadeMap map;
  ArcadePhase phase = ArcadePhase::kBattle;
  CameraTransition camera;
  BattleExitSnapshot exit_snapshot;
  ReturnScreen return_screen = ReturnScreen::kNone;
  double map_x = 0.0, map_y = 0.0;
  double travel_remaining = 0.0;

  void begin(WorldConfig config, ArcadeJourney journey,
             const ArcadeMap& start_map, int start_space, unsigned int seed,
             int ai_count);
  void tick(const MapLoadFn& load_map);
  void sync_camera(ArcadeCamera& camera) const;  // camera.distance = this->camera.distance
};
```

Внутренние методы: `step_battle`, `on_exit`, `start_zoom_out`,
`advance_map_travel`, `on_arrival`, `start_zoom_in`, `begin_battle_exit`.
`begin`: `world.set_journey`, `world.enter_space(start_map, start_space, seed,
ai_count)`, `phase=kBattle`, `camera.distance=R+near`.

`tick` (ровно одна фазовая смена за вызов):

```text
kBattle:      world.step(); ev = world.take_exit_event(); if ev: on_exit(ev)
kZoomOut:     advance_camera_zoom_out(camera, R+far); если true -> kMapTravel
kMapTravel:   advance_map_travel(); при прибытии -> on_arrival() (roll/enter/arrive)
kZoomIn:      advance_camera_zoom_in(camera, R+near); если true -> kBattle
kVictory:     авто-подтверждение: request_exit(kVictoryExit) -> kZoomOut
kBattleExit:  ничего не тикает; snapshot уже снят
kDefeat:      при необходимости begin_battle_exit()
```

`on_exit(ev)`: `kZone/kVictoryExit` → `start_zoom_out`; `kJumpHole/kBattleExit`
→ `begin_battle_exit`. `begin_battle_exit`: `exit_snapshot =
world.battle_exit_snapshot()`, `return_screen = exit_snapshot.return_screen`,
`phase=kBattleExit`.

### 4.3 Перенос аркадного блока из загрузки в кадровый цикл

Сейчас аркадный блок (`srhd_vita_slice.cpp:2389-2704`) выполняется один раз до
`log_message("entering frame loop")` (`:2707`). Разделить:

1. При загрузке: разобрать `2Stars.map`, создать `WorldConfig`, `ArcadeJourney`,
   стартовый `ArcadeMap`, `ArcadeSession`, вызвать `session.begin(...)`.
   Оставить логи `arcade map`, `arcade render`, `arcade nav` (это статические
   данные карты).
2. В кадровом цикле (`while (true)` с `:2716`): вызывать `session.tick(loader)`
   один раз за кадр (20 мс), до `render_screen`/`renderer.begin_frame`.
   `world.step()` выполняется только внутри `tick` и только в `kBattle`.
3. Рендер `screen_bases[2]`: каждый раз при изменении кадра/фазы очищать и
   перерисовывать карту; `session.sync_camera(camera)` до
   `project_point`/`offscreen_anchor`. Убрать константу `D=R+1300` (`:2581`) и
   разовый `spawn_demo` (`:2563`).
4. Сохранить существующие логи `arcade loop`, `arcade markers`,
   `arcade offscreen`, `arcade nav`, `arcade exit`; они теперь печатаются по
   текущему состоянию сессии, а не по одноразовому `loop_world`.

`MapLoadFn` в слайсе:

```cpp
auto load_map = [&](int space_id, ArcadeMap& out) {
  const ArcadeSpace& space = session.world.journey().space(space_id);
  if (space.map_path.empty()) { out = session.map; return true; }  // fallback
  try {
    const auto bytes = arcade_package.read_file(space.map_path);
    return parse_arcade_map(bytes, out);
  } catch (...) { return false; }
};
```

Реальный каталог `ABMap`/`Portal`/`Priority`/`ActiveArcadeRequest` отложен:
синтетический journey может указывать пустой `map_path`, тогда используется
текущая карта.

### 4.4 Логи (минимум)

```text
arcade phase: <battle|victory|zoomout|map|zoomin|battleexit|defeat> tick <n> space <id> D <x>
arcade transition: from <a> to <b> reason <n> zone <i> tick <t>
arcade camera: D <x> speed <s> phase <p>
arcade journey: next <id> battle <0|1> seed <n>
arcade exit: hull <n> screen <starmap|script> clear <0|1> surviving <n>
arcade space: enter <id> zones <n> ships <n>
```

`arcade_phase_name(ArcadePhase)` возвращает строку из первой колонки, не `int`.
Логи `arcade map/render/nav` сохраняются при загрузке; `arcade loop/markers/
offscreen` — из кадрового цикла.

## 5. Тесты и приёмка

Стиль `tests/game/arcade/transition_tests.cpp`: локальный `check`, без GOG/GPU/
реальных карт, явный seed, синтетический journey. Базовый прогон — текущие
**61/61** (A9b11); новые тесты добавляются, старые не удаляются.

| # | Проверка | Ожидание |
|---|---|---|
| T1 | `Kind=2..4`, игрок в центре, порог `Pi*R*r/180` | один `ExitEvent{kZone}`, второй `take` → `nullopt` |
| T2 | `Kind=0/1/5/10` | события нет, `objective()==kActive` |
| T3 | `Kind=0` (меньший индекс) перекрывает `Kind=2` | события нет: первая `Kind<5` побеждает |
| T4 | мёртвый игрок в `Kind=2` | события нет |
| T5 | `jump_hole_exit=true` | `reason=kJumpHole` |
| T6 | N `step()` без `take` | `tick` растёт, `from_space/exit_zone/tick` не меняются |
| T7 | `request_exit(kVictoryExit)` затем `kBattleExit` | первый побеждает, latch не перезаписан |
| T8 | последний враг убит при игроке в `Kind=2` в тот же тик | `kReachedExit`, `enemies_defeated()==true` |
| T9 | `kill_ship(враг)` → `kill_ship(игрок)` и наоборот | `kVictory` / `kDefeat` |
| T10 | `request_exit(kBattleExit)` | hull=player.health, clear по Order, `kStarMap` |
| T11 | `active_arcade_request=true` | `return_screen=kScriptArcade` |
| T12 | zoom-out от `R+near`, `speed=10` | `speed` по +20/−5, ровно `R+far`, без перелёта |
| T13 | zoom-in от `R+far`, `speed=500` | `step=max(10,…)`, ровно `R+near` |
| T14 | `advance_camera_*` на разных стартах | `D∈[R+near,R+far]`, детерминизм, конечное число тиков |
| T15 | journey `A→B→D` (10/10) vs `A→C→D` (20/1) | дешевле по `u.danger+0.001`, tie-break меньший id |
| T16 | пустой/недостижимый маршрут в `enter_next_space` | `request_exit(kBattleExit)`, `current_space` не меняется |
| T17 | roll `danger=0/100`, один seed | `false/true`, повтор даёт тот же ответ |
| T18 | `enter_space` | зоны/точки/линии заменены; корабли/снаряды/exit/победа очищены; игрок в `Kind=1`/fallback, ИИ в `Kind=0`; `tick` не уменьшился |
| T19 | полный сценарий | `kBattle→kZoomOut→kMapTravel→kZoomIn→kBattle` без дублей; roll=false продолжает `kMapTravel` |
| T20 | 10 000 тиков с переходами | одинаковый хеш `(state, velocity, health, tick, current_space, exit.reason, camera.D)`, нет NaN/Inf |

Совместимость тестов:

- `transition_state_tests.cpp:14` — сохранить `CameraTransition{}.distance == 2300`
  и `zoom_out(2300)` возвращает `true` (формула сначала добавляет step, затем
  clamp).
- `transition_state_tests.cpp:17-27` — новые формулы укладываются в лимиты
  `≤100` и `≤10000` шагов; проверить на CI.
- `transition_tests.cpp:38-49` — явно задать `radius_degrees` фикстур: у
  `Kind=1`/`Kind=0` — `0`, у триггера — `100`; иначе тест «первая `Kind<5`»
  зависит от дефолтного нуля и не проверяет перекрытие.
- `transition_tests.cpp:33` — сигнатура `kill_ship(0)` остаётся валидной
  благодаря `source = -1` по умолчанию.

Приёмка:

1. `ctest` Release: **61/61 + новые**, все зелёные.
2. ASan/UBSan: тот же набор, без `heap-buffer-overflow`/NaN.
3. Слайс печатает `arcade phase`, `arcade transition`, `arcade camera`,
   `arcade journey`, `arcade exit`; `arcade map/render/nav/loop/markers/offscreen`
   сохранены.
4. Vita3K — **PASS**; VPK пересобран; лог проверен `verify_vita_run.py`.

## 6. Открытые вопросы

1. **Фаза и владение.** Принять схему «`World` — latch/journey, `Session` —
   `ArcadePhase`/камера/карта» или перенести `phase_` целиком в сессию, оставив
   в `World` только `ExitEvent`? Предложено первое: меньше ломает A9b7-тесты.
2. **Движение по карте.** Реальные `4 units/tick` по синтетическим `map_x/map_y`
   (предложено) или мгновенное прибытие в headless-срезе? От этого зависит
   длительность `kMapTravel` и число логов.
3. **Панель победы.** Автоподтверждение в этом срезе (предложено, чтобы
   сохранить текущие тесты) или ждать ввод/`N` тиков и только потом
   `request_exit(kVictoryExit)`?
4. **Roll боя.** Отдельный journey-seed (предложено) или нативный общий
   `RandomRange(1,100)`, который может сдвинуть боевой RNG?
5. **`EnterMapView` и `R`.** Держать faithful `D = 1000 + near` или
   нормализовать к `R + near`? При `R=1000` одинаково; на тестах с другой `R`
   выбор виден.
6. **`kJumpHole`/`BattleExitSnapshot`.** Включать сейчас (предложено, дёшево)
   или отложить вместе с UI панелей и кампанийным профилем?
7. **Единицы урона зоны.** Триггер чинится на `Pi*R*r/180`; урон зоны в
   `advance` всё ещё использует `radius_degrees + zone_radius + 5`
   (`world.cpp:98-109`). Чинить в этом же срезе или отдельным?
