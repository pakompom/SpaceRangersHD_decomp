# A9b7 — аркада: чек-лист реализации автомата переходов

Планировочный документ (read-only). Код `port/cpp`, существующие документы и
исходники **не меняются**; создан только этот файл. Источник проекта —
`docs/a9b6-transition-state-machine-impl.md`; здесь — сжатый code-level
чек-лист для `World` + сессии слайса.

Ссылки: `source/arcade/*` — текущее дерево (номера могут отличаться от
release-дерева в A9b6 на несколько строк); `world.cpp:315` — строка порта.
Один тик — 20 мс, углы — градусы, дистанции — arc units при `R=SphereRadius`.

> **Границы.** Только автомат переходов: latch выхода, победа/поражение,
> `D`-zoom, маршрут/следующее пространство. Награды/предметы (A9b5), кэш
> карты/offscreen (A9b6-map-cache), UI панелей, Keller и реальный каталог
> `ABMap` — не входят.

## 0. Инварианты

1. `World` владеет latch-ем `exit_event_`, флагом `enemies_defeated_`,
   номером `current_space_` и маршрутом `journey_`. Фаза, камера и загрузка
   `.map` живут в сессии слайса.
2. Одновременно существует не более одного `ExitEvent`; latch монотонный —
   первый `reason` побеждает, второй `request_exit` не перезаписывает.
3. `take_exit_event()` отдаёт копию и обнуляет latch; повторный вызов —
   `std::nullopt`.
4. `tick_` только растёт. `enter_space` его **не** сбрасывает.
5. `kill_ship` — единственная точка смерти; прямые записи `alive/health` не
   ставят latch победы (совместимость с `ai_tests.cpp:59-69`).

## 1. `World`: типы, поля, сброс/latch

### 1.1 Типы (после `ObjectiveKind`, `world.hpp:29`)

```cpp
enum class ExitReason {
  kNone,
  kZone,        // автоматический вход в Kind=2..4
  kVictoryExit, // подтверждение панели победы
  kJumpHole,    // Order=order_black_hole / ActiveArcadeRequest
  kBattleExit,  // конец маршрута / принудительный выход
};

enum class ReturnScreen { kNone, kStarMap, kScriptArcade };

struct ExitEvent {
  ExitReason reason = ExitReason::kNone;
  int from_space = -1;  // current_space_ на момент latch
  int exit_zone = -1;   // индекс zones_; -1 для панели/боевого выхода
  int tick = 0;
};

struct BattleExitSnapshot {
  ExitReason reason = ExitReason::kNone;
  double hull_points = 0.0;          // PlayerArcadeShip.Health
  bool clear_in_hyperspace = false;  // !(Order in [soJump, soJumpHole])
  int surviving_ships = 0;           // пока 0
  ReturnScreen return_screen = ReturnScreen::kNone;
};
```

### 1.2 `WorldConfig` (`world.hpp:10-17`)

```cpp
bool jump_hole_exit = false;      // GetPlayer.Order = order_black_hole
bool jump_order = false;          // GetPlayer.Order = order_jump
int ai_ship_count = 3;            // вместо жёстких 3 (world.cpp:259)
bool active_arcade_request = false;
ReturnScreen script_return_screen = ReturnScreen::kStarMap;
```

### 1.3 Публичный API (`world.hpp:86-101`)

```cpp
const ExitEvent& exit_event() const noexcept;
std::optional<ExitEvent> take_exit_event();
void request_exit(ExitReason reason);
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

Подключить `journey.hpp`, `<optional>`, `<cstdint>`.

### 1.4 Приватные методы/члены (`world.hpp:103-118`)

```cpp
int find_player_index() const;
int find_containing_zone(const Ship& player) const;
void update_objective_and_exit();
void spawn_ships(unsigned int seed, int ai_ship_count);

ExitEvent exit_event_{};
bool enemies_defeated_ = false;
int current_space_ = -1;
ArcadeJourney journey_;
```

### 1.5 Правила сброса и latch

| Сущность | Где | Правило |
|---|---|---|
| `exit_event_` | `request_exit`, `update_objective_and_exit` | ставится, только если `reason==kNone`; поля не меняются до `take` |
| `take_exit_event` | `world.cpp` | копия → `exit_event_={}`; второй вызов `nullopt` |
| `enemies_defeated_` | `kill_ship` | только если игрок жив и `hostiles_alive(player.team)==0` |
| `current_space_` | `enter_space` | `= space_id`; при `enter_next_space` без узла не меняется |
| `ships_/projectiles_` | `enter_space` | очищаются и спавнятся заново; `tick_` не трогать |
| `zones_/stop_points_/stop_lines_` | `enter_space` | заменяются из `ArcadeMap` |
| новый бой | сессия | не начинается, пока `exit_event_.reason != kNone` |
| `spawn_demo` | `world.cpp:220-284` | обёртка `set_zones` + `spawn_ships`; счётчик ИИ из `config_.ai_ship_count` |
| `hostiles_alive` | `world.cpp:286-294` | добавить `health > 0.0` |

`request_exit` и `take_exit_event`:

```cpp
void World::request_exit(ExitReason reason) {
  if (reason == ExitReason::kNone) return;
  if (exit_event_.reason != ExitReason::kNone) return;
  exit_event_ = ExitEvent{reason, current_space_, -1, tick_};
}

std::optional<ExitEvent> World::take_exit_event() {
  if (exit_event_.reason == ExitReason::kNone) return std::nullopt;
  ExitEvent event = exit_event_;
  exit_event_ = {};
  return event;
}
```

`kill_ship` (`world.cpp:323-332`) расширить до: idempotent, `health=0`,
`alive=false`, `velocity=0`; затем при живом игроке и нуле враждебных —
`player.thrust=0`, `player.turn_input=0`, `enemies_defeated_=true`
(натив `ab_Ship.pas:157-181`). Порядок `alive=false` до подсчёта живых —
контракт: `kill_ship(враг)→kill_ship(игрок)` = победа, обратный — поражение.

## 2. `update_phase()` и приоритеты

### 2.1 `World::update_objective_and_exit()` (конец `step()`, `world.cpp:506-520`)

Вызывать **последним**, после `resolve_projectile_hits()`; приоритет внутри —
latch → поражение → победа → активно.

```cpp
if (exit_event_.reason != ExitReason::kNone) return;      // latch
const int player = find_player_index();
if (player < 0) return;
const Ship& ship = ships_[player];
if (!ship.alive || ship.health <= 0.0) return;            // ab_MainForm.pas:2764
const int zi = find_containing_zone(ship);                // ab_Zone.pas:482-490
if (zi < 0) return;
const ArcadeZone& zone = zones_[zi];
if (zone.kind < 2 || zone.kind > 4) return;               // ab_MainForm.pas:2765
exit_event_ = ExitEvent{
    config_.jump_hole_exit ? ExitReason::kJumpHole : ExitReason::kZone,
    current_space_, zi, tick_};                           // ab_MainForm.pas:2768
```

`find_containing_zone` — faithful-скан **первой** содержащей зоны `Kind<5`,
порог `Pi*R*radius_degrees/180` (units), строго `<`:

```cpp
for (i in zones_)
  if (zone.kind < 5 && dist(player.state, zone) <
      k_pi * config_.sphere_radius * zone.radius_degrees / 180.0) return i;
return -1;
```

Натив: `ab_Zone.pas:173` (радиус), `:482-490` (первая `Kind<5`, `Distance <
Zone.Radius`). Текущий дефект: `world.cpp:315` сравнивает расстояние с
`radius_degrees + zone_radius`, а не с units, и сканирует только `Kind=2..4`.
`player_in_trigger_zone()` оставить обёрткой:
`zi = find_containing_zone(player); return zi>=0 && zones_[zi].kind in 2..4;`.

`objective()` (`world.cpp:342-359`) — форма A9b6:

```cpp
if (exit_event_.reason != ExitReason::kNone) return kReachedExit;
if (player missing/dead) return enemies_defeated_ ? kVictory : kDefeat;
if (enemies_defeated_ || hostiles_alive(player.team) == 0) return kVictory;
return kActive;
```

### 2.2 `Session::update_phase()` (слайс, раз в кадр)

```cpp
switch (phase) {
  case kBattle:
    world.step();
    if (auto e = world.take_exit_event()) on_exit(*e);
    else if (world.objective() == kDefeat) phase = kDefeat;
    else if (world.objective() == kVictory) phase = kVictoryPanel;
    break;
  case kVictoryPanel:
    if (confirm) world.request_exit(
        (config.jump_hole_exit || config.active_arcade_request)
            ? ExitReason::kJumpHole : ExitReason::kVictoryExit);
    break;                                  // latch заберёт kBattle
  case kZoomOut:
    if (advance_camera_zoom_out(cam, R + far)) {
      cam.distance = 1000.0 + near;         // ab_MainForm.pas:2090
      phase = kMapTravel;
    }
    break;
  case kMapTravel:
    if (advance_map_travel()) {             // 4 units/tick
      const int next = journey.next_space();
      if (next < 0) { world.request_exit(ExitReason::kBattleExit); break; }
      const bool battle = journey.should_enter_battle(next, journey.seed_for(next));
      if (battle) { load_map(journey.space(next).map_path);
                    world.enter_space(map, next, seed, ai);
                    world.journey().arrive();
                    start_zoom_in(); }
      else { world.journey().arrive(); /* следующий узел или kBattleExit */ }
    }
    break;
  case kZoomIn:
    if (advance_camera_zoom_in(cam, R + near)) { phase = kBattle; reset_controls(); }
    break;
  case kBattleExit:
    exit_snapshot = world.battle_exit_snapshot();
    return_screen = exit_snapshot.return_screen; // уход на экран
    break;
  case kDefeat:
    break;                                  // отложено
}
```

`on_exit`: `kZone/kVictoryExit` → `start_zoom_out`; `kJumpHole/kBattleExit` →
`begin_battle_exit` (снимок, новая карта не грузится). Источники: панель
победы — `ab_MainForm.pas:705-706`; `BeginMapTransition` — `:2030-2045`;
`EnterMapView` — `:2049-2090`; `EnterCurrentSpace` — `:2121-2145`;
`BeginBattleExit` — `:3817-3857`.

### 2.3 Приоритет

| # | Условие | Результат | Натив |
|---|---|---|---|
| 1 | `exit_event_.reason != kNone` | `kReachedExit`, сессия забирает latch | `ab_MainForm.pas:2764-2776` |
| 2 | игрок мёртв и нет latch победы | `kDefeat` | `:2513-2538` |
| 3 | `enemies_defeated_` или 0 живых врагов | `kVictory` / панель | `ab_Ship.pas:166-180` |
| 4 | иначе | `kActive` | — |

Выход выше победы: проверка зоны идёт после `Advance`
(`ab_MainForm.pas:2764-2776`), а `BeginMapTransition` сразу закрывает панель
(`:2034`). Внутри сессии latch выхода забирается раньше `objective()`.

## 3. Камера `D` и next-space

### 3.1 `CameraTransition` — отдельно от `World`

Новый `include/srhd/game/arcade/transition.hpp` (+ `.cpp`):

```cpp
struct CameraTransition { double distance = 0.0; double speed = 0.0; };
bool advance_camera_zoom_out(CameraTransition& t, double far_distance);
bool advance_camera_zoom_in(CameraTransition& t, double near_distance);
```

Константы: `R=1000`, `near=1300`, `far=20000`, `ArcadePathStep=4`
(`ab_Global.pas:92-95,108`). Рабочая камера — `ArcadeCamera::distance`
(`camera.hpp:11`); слайс переносит `t.distance` каждый тик.

Zoom-out (`ab_MainForm.pas:2685-2698`): `step=1000`; `speed` тянется к `step`
по `+20/-5`; `D += speed`; при `D >= R+far` — clamp и `EnterMapView`.
Zoom-in (`:2671-2684`): `step=max(10,(D-(R+near))/20)`; `speed` по `+50/-10`;
`D -= speed`; при `D <= R+near` — clamp и `ResetBattleControls`.

```cpp
// zoom-out
double step = 1000.0;
step = step > t.speed ? std::min(step, t.speed + 20.0)
                      : std::max(step, t.speed - 5.0);
t.speed = step; t.distance += step;
if (t.distance >= far) { t.distance = far; return true; }
```

```cpp
// zoom-in
double step = std::max(10.0, (t.distance - near) / 20.0);
step = step > t.speed ? std::min(step, t.speed + 50.0)
                      : std::max(step, t.speed - 10.0);
t.speed = step; t.distance -= step;
if (t.distance <= near) { t.distance = near; return true; }
```

Старт: `start_zoom_out` — `phase=kZoomOut`, `cam.speed=10`, `D=R+near`
(`:2035,2044`); `start_zoom_in` после `enter_space` — `D=R+far`,
`cam.speed=500`, `phase=kZoomIn` (`:2389-2390`).

### 3.2 `ArcadeJourney` и крючок `World::enter_next_space`

`ArcadeJourney` (новый `journey.hpp/.cpp`) — тонкий граф без загрузки карт:

```cpp
struct ArcadeSpace { int id; std::string map_path; double danger;
                     double approach_danger; bool boundary;
                     double map_x, map_y; std::vector<int> links; };
class ArcadeJourney {
  void set_spaces(std::vector<ArcadeSpace>, int start, int end);
  bool plan_route(int from, int to);
  bool at_end() const; int next_space() const; int arrive();
  bool should_enter_battle(int space, unsigned int seed) const;
  unsigned int seed_for(int space) const;
  const ArcadeSpace& space(int) const;
};
```

- Маршрут: обратный Дейкстра, `cost(u→v)=u.danger+0.001`, tie-break —
  меньший `id` (`ab_MainForm.pas:3660-3698`).
- Roll: `danger<=0→false`; `xorshift(seed)`; `1+r%100 <= floor(danger)`
  (`ab_MainForm.pas:2591`); отдельный seed, боевой RNG не трогать.
- `World::enter_next_space`:

```cpp
const int next = journey_.next_space();
if (next < 0) { request_exit(ExitReason::kBattleExit); return; }
enter_space(next_map, next, journey_.seed_for(next), ai_ship_count);
journey_.arrive();
```

Владение: `World` держит `journey_` (удобно для `enter_next_space`); загрузка
`.map` и камера — в сессии. Пустой маршрут → `kBattleExit`, `current_space_`
не меняется.

## 4. Слайс и логи

Текущий аркадный блок выполняется один раз при загрузке
(`srhd_vita_slice.cpp:2388-2677`), включая `loop_world.spawn_demo`
(`:2562-2563`) и фиксированную камеру `D=R+1300` (`:2577-2580`). Вынести в
кадровый цикл:

1. Разбор `.map` оставить при загрузке (`:2388-2403`); `ArcadeMap` — в сессии.
2. Ввести `ArcadeSession { World world; ArcadeJourney journey; ArcadeMap map;
   ArcadePhase phase; CameraTransition camera; BattleExitSnapshot exit_snapshot;
   ReturnScreen return_screen; }`.
3. Каждый кадр: `session.update_phase()`, затем рендер `screen_bases[2]` с
   `camera.distance` вместо константы `:2580`; существующие маркеры/HUD
   (`:2609-2658`) не ломать.
4. `world.step()` заменить на сессию; текущие `arcade loop` (`:2567`),
   `arcade markers` (`:2656`), `arcade offscreen` (`:2655`) сохранить.
5. CMake: `journey.cpp`/`transition.cpp` в `srhd_game_arcade`
   (`CMakeLists.txt:252-259`); новый тест рядом с `arcade_transition_tests`
   (`CMakeLists.txt:434-437`).

Логи (минимум `arcade phase`, `arcade transition`, `arcade exit`):

```text
arcade phase: <battle|victory|zoomout|map|zoomin|battleexit|defeat> tick <n> space <id> D <x>
arcade transition: from <a> to <b> reason <n> zone <i> tick <t>
arcade camera: D <x> speed <s> phase <p>
arcade journey: next <id> battle <0|1> seed <n>
arcade exit: hull <n> screen <starmap|script> clear <0|1> surviving <n>
arcade space: enter <id> zones <n> ships <n>
```

## 5. Детерминированные тесты и приёмка

Стиль — как `tests/game/arcade/transition_tests.cpp`: свой `check`, без
GOG/GPU/реальных карт, всегда явный seed, синтетический `journey`.

| # | Тест | Ожидание |
|---|---|---|
| T1 | `Kind=2/3/4`, игрок в центре | один `ExitEvent{kZone}`; второй `take` → `nullopt` |
| T2 | `Kind=0/1/5/10` | события нет, `objective()==kActive` |
| T3 | `Kind=0` (меньший индекс) перекрывает `Kind=2` | события нет (faithful первый `Kind<5`) |
| T4 | игрок `health=0` в `Kind=2` | события нет (`ab_MainForm.pas:2764`) |
| T5 | `jump_hole_exit=true` | `reason=kJumpHole` |
| T6 | trigger, затем N `step()` без `take` | `tick` растёт; `from_space/exit_zone/tick` не меняются |
| T7 | `request_exit(kVictoryExit)`, затем `kBattleExit` | побеждает первый |
| T8 | последний враг и игрок в `Kind=2` в один тик | `kReachedExit`, `enemies_defeated()==true` |
| T9 | `kill_ship(враг)→kill_ship(игрок)` / наоборот | `kVictory` / `kDefeat` |
| T10 | `request_exit(kBattleExit)` | `hull_points=health`, `clear_in_hyperspace` по Order, `return_screen=kStarMap` |
| T11 | `active_arcade_request=true` | `return_screen=kScriptArcade` |
| T12 | zoom-out от `R+near`, `speed=10` | монотонный рост, `+20`, ровно `R+far`, без перелёта |
| T13 | zoom-in от `R+far`, `speed=500` | монотонное падение, `step=max(10,…)`, ровно `R+near` |
| T14 | маршрут `A→B→D` vs `A→C→D` | дешевле по `u.danger+0.001`; равенство → меньший `id` |
| T15 | пустой маршрут → `enter_next_space` | `request_exit(kBattleExit)`, `current_space` не меняется |
| T16 | `enter_space` | зоны/точки/линии заменены; корабли/снаряды/exit/победа очищены; `tick` не уменьшился |
| T17 | `should_enter_battle` | `Danger=0→false`, `100→true`; один seed — один ответ |
| T18 | полный сценарий | `kBattle→kZoomOut→kMapTravel→kZoomIn→kBattle`, без дублей |
| T19 | 10 000 тиков + переходы | одинаковый хеш `(state,velocity,health,tick,space,exit,camera.D)`; нет NaN/Inf |

**Приёмка:**

- `cmake` собирает новый тест; `ctest` — все тесты Release и ASan (текущие
  **60/60** + новые) зелёные.
- Существующие `arcade_transition_tests`/`arcade_ai_tests` проходят; при
  переходе на faithful `find_containing_zone` фикстуру
  `transition_tests.cpp:38-49` поправить (триггер `Kind=2` не должен совпадать
  по координатам с `Kind=1` игрока — иначе сработает первый `Kind<5`).
- Слайс печатает `arcade phase`, `arcade transition`, `arcade exit`; строки
  `arcade loop`/`arcade markers`/`arcade offscreen` сохранены.
- `D ∈ [R+near, R+far]`, `exit_event_` не более одного, `tick_` монотонен.
- Vita3K-прогон **PASS**, VPK пересобран.
