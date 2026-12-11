# A9b5 — аркада: переходы, выход из боя и награды (план реализации)

Планировочный документ, не срез: `port/cpp`, тесты и другие документы не
меняются, коммитов нет. Новый файл — только этот. Документ переводит
`docs/a9b5-transitions-rewards-plan.md` в конкретные правки поверх текущего
дерева (после A9b3 `world.cpp` уже содержит homing-снаряды).

Обозначения: `ab_MainForm.pas:2764` — строка из
`SRHDW-release-2025-10-13/source/arcade`; `world.cpp:421` — строка порта.
Углы — градусы, расстояния — arc units на сфере радиуса `SphereRadius`
(`ab_Global.pas:92`, по умолчанию 1000). Радиус зоны в units:
`Pi * SphereRadius * RadiusDegrees / 180` (`ab_Zone.pas:173`). Один тик — 20 мс.
Курс — по часовой стрелке от «вверх».

> **Нумерация.** A9b5 — подфаза аркадной линии, не пункт
> `docs/agent-execution-plan.md`. План-основание: §1–§5
> `docs/a9b5-transitions-rewards-plan.md`.

## 0. Сверка с текущим деревом

Номера строк в плане-основании частично сдвинуты относительно release-дерева.
Этот документ использует **фактические** строки; при реализации сверяться с
таблицей:

| Что | В плане | Фактически |
|---|---|---|
| триггер `Kind=2..4` | `ab_MainForm.pas:2791-2803` | `ab_MainForm.pas:2764-2777` |
| `BeginMapTransition` | `2055-2071` | `ab_MainForm.pas:2030-2045` |
| `EnterMapView` | `2074-2143` | `ab_MainForm.pas:2049-2117` |
| `EnterCurrentSpace` | `2146-2421` | `ab_MainForm.pas:2121-2398` |
| `TimerTakt` zoom-in/out | `2698-2724` | `ab_MainForm.pas:2671-2698` |
| `BeginBattleExit` | `3849-3890` | `ab_MainForm.pas:3817-3857` |
| `ShowVictory`/`CloseVictory` | `4405-4478` | `ab_MainForm.pas:4364-4437` |
| выход из панели победы | `696-722` | `ab_MainForm.pas:690-720` |
| `BuildSpaceRoute` | `3664-3738` | `ab_MainForm.pas:3633-3698` |
| `MapPath` по `Portal`/`Priority` | `1948-1990` | `ab_MainForm.pas:1941-1963` |
| вход в бой по `Danger` | `2612-2622` | `ab_MainForm.pas:2591-2594` |
| `GetRewardItem` | `105-204` | `ab_ShipAI.pas:104-202` |
| `ApplyDamage` | `206-370` | `ab_ShipAI.pas:206-376` |
| `FindContainingOrNearest` | `469-498` | `ab_Zone.pas:468-500` |
| `PopulateObjects` | `188-278` | `ab_Space.pas:187-277` |

Текущее состояние порта, важное для правок:

- `ObjectiveKind` — только `kActive/kVictory/kDefeat` (`world.hpp:29`);
  `objective()` считает статус на месте, отдельного поля нет
  (`world.cpp:287-301`).
- `step()`: `++tick → update_ai → update_state → advance → projectiles →
  hits`; попадания разрешаются только на чётных тиках
  (`world.cpp:421-434`, особенно `431-433`).
- Смерть от снаряда ставит `target.alive=false` прямо в
  `resolve_projectile_hits` (`world.cpp:405-409`); урон зоны в `advance`
  уменьшает только `health` и **не** ставит `alive`
  (`world.cpp:74-96`). Значит единая точка `kill_ship` обязательна.
- `hostiles_alive` смотрит только `alive` (`world.cpp:277-285`), а
  `update_ai`/`advance_projectiles` — ещё и `health>0`
  (`world.cpp:303-336, 338-388`).
- `spawn_demo` ставит игрока/ИИ в центр зоны, а не в
  `ab_Zone_RandomPosition` (`world.cpp:212-275`).
- `ArcadeMap` уже парсит зоны, связи, точки и линии
  (`map.hpp:28-62`, `map.cpp:126-160`); графа пространств нет.
- Слайс грузит `DATA/ABMap/2Stars.map` и запускает `spawn_demo`
  (`srhd_vita_slice.cpp:2391-2402, 2559-2573`).

## 1. Точные добавления состояния `World`

### 1.1 `world.hpp`: перечисления и события

`include/srhd/game/arcade/world.hpp`:

```cpp
// было: enum class ObjectiveKind { kActive, kVictory, kDefeat };  // :29
enum class ObjectiveKind { kActive, kReachedExit, kVictory, kDefeat };

enum class ExitReason {
  kNone,
  kZone,        // автоматический вход в Kind=2..4
  kVictoryExit, // подтверждение на панели победы
  kJumpHole,    // order_black_hole -> BeginBattleExit
  kBattleExit,  // принудительный выход из боя/конец маршрута
};

struct ExitEvent {
  ExitReason reason = ExitReason::kNone;
  int from_space = -1;  // World::current_space_ на момент latch
  int exit_zone = -1;   // индекс в zones_; -1 для панели/боевого выхода
  int tick = 0;         // World::tick_ на момент latch
};

enum class ReturnScreen { kNone, kStarMap, kScriptArcade };

struct BattleExitSnapshot {
  ExitReason reason = ExitReason::kNone;
  double hull_points = 0.0;         // PlayerArcadeShip.Health
  bool clear_in_hyperspace = false; // !(Order in [order_jump, order_black_hole])
  int surviving_ships = 0;          // ReportSurvivingShips; см. §3.1
  ReturnScreen return_screen = ReturnScreen::kNone;
};
```

Все четыре типа можно вынести в `world.hpp` рядом с `ObjectiveKind`; они не
тянут зависимостей. `ExitEvent` — latch, не очередь: одновременно живёт не
более одного события.

### 1.2 `world.hpp`: `WorldConfig`

Расширить `WorldConfig` (`world.hpp:10-17`):

```cpp
struct WorldConfig {
  // ... существующие поля ...
  bool jump_hole_exit = false;      // GetPlayer.Order = order_black_hole
  bool jump_order = false;          // GetPlayer.Order = order_jump
  bool in_hyperspace = false;       // GetPlayer.InHyperspace
  bool player_owner_is_pirate = false;
  int ai_ship_count = 3;            // было жёстко 3 в spawn_demo
  bool rewards_enabled = true;      // !RandomRewardsDisabled
  unsigned int reward_seed = 1;
  bool active_arcade_request = false;
  ReturnScreen script_return_screen = ReturnScreen::kStarMap;
  RewardProfile reward;             // см. §4.5
};
```

`jump_hole_exit` соответствует проверке `GetPlayer.Order = order_black_hole`
(`ab_MainForm.pas:2768`, `ab_MainForm.pas:3827`); `jump_order` — `order_jump`
(`ab_MainForm.pas:3827`). `ReturnScreen` заполняется по
`ScriptArcadeReturnScreenId`/`screen_star_map` (`ab_MainForm.pas:3829-3837`).

### 1.3 `world.hpp`: публичный и приватный API

Добавить в `World` (после `objective()`/`step()`; текущий блок
`world.hpp:84-104`):

```cpp
// Состояние перехода.
const ExitEvent& exit_event() const noexcept { return exit_event_; }
std::optional<ExitEvent> take_exit_event();
void request_exit(ExitReason reason);
int current_space() const noexcept { return current_space_; }
BattleExitSnapshot battle_exit_snapshot() const;

// Маршрут/карта (без загрузки файлов: map уже разобран).
void set_journey(ArcadeJourney journey);
const ArcadeJourney& journey() const noexcept { return journey_; }
ArcadeJourney& journey() noexcept { return journey_; }
void enter_space(const ArcadeMap& map, int space_id, unsigned int seed,
                 int ai_ship_count);
void enter_next_space(const ArcadeMap& map, int ai_ship_count);

// Победа/награды.
bool enemies_defeated() const noexcept { return enemies_defeated_; }
void set_reward_resolver(RewardResolver* resolver) noexcept;
std::vector<RewardItem> take_rewards();
CampaignDelta take_campaign_delta();
void kill_ship(int ship_index, int source = -1); // идемпотентно; см. §1.5

private:
  int find_player_index() const;
  int find_containing_zone(const Ship& player) const;
  void update_objective_and_exit();
  void award_reward(const Ship& victim, int living_enemies);
  bool accept_reward(const RewardInput& in, const RewardItem& item, int attempt,
                     double scale) const;
  RewardInput make_reward_input(int living_enemies) const;
  void spawn_ships(unsigned int seed, int ai_ship_count);
  RewardResolver& resolver();
  std::uint32_t next_reward_random();
```

Новые члены рядом с `world.hpp:106-114`:

```cpp
ExitEvent exit_event_{};
bool enemies_defeated_ = false;
int current_space_ = -1;
ArcadeJourney journey_;
std::vector<RewardItem> rewards_;
CampaignDelta campaign_delta_;
std::uint32_t reward_rng_state_ = 1;
RewardResolver* reward_resolver_ = nullptr;
```

`world.hpp` получает `#include "srhd/game/arcade/journey.hpp"` и
`"srhd/game/arcade/reward.hpp"`, а также `<optional>`/`<cstdint>`.

`kill_ship` делается **публичным**: это единственная точка летального исхода,
её вызывают `resolve_projectile_hits`, сброс урона зон и host-тесты порядка
событий. Поведение остаётся идемпотентным (§1.5).

### 1.4 `world.cpp`: `kill_ship` и порядок latch

`resolve_projectile_hits` (`world.cpp:390-419`) перестаёт писать
`target.alive=false` напрямую:

```cpp
// world.cpp:405-409, было:
//   target.health = std::max(0.0, target.health - projectile.damage);
//   if (target.health <= 0.0) target.alive = false;
// станет:
target.health = std::max(0.0, target.health - projectile.damage);
if (target.health <= 0.0) kill_ship(static_cast<int>(index),
                                    projectile.source);
```

`kill_ship` (`world.cpp`, новая функция):

```cpp
void World::kill_ship(int index, int source) {
  if (index < 0 || static_cast<std::size_t>(index) >= ships_.size()) return;
  Ship& ship = ships_[static_cast<std::size_t>(index)];
  if (!ship.alive) return;          // ровно один раз
  if (ship.health > 0.0) return;    // не летальный исход

  ship.alive = false;

  const int player = find_player_index();
  const bool player_alive =
      player >= 0 && ships_[player].alive && ships_[player].health > 0.0;

  if (ship.is_player) return;       // натив: PlayerArcadeShip := nil
  if (player < 0 || ship.team == ships_[player].team) return;

  const int living = hostiles_alive(ships_[player].team);

  // 1) кампанийные статы (ab_ShipAI.pas:255-266)
  if (config_.jump_hole_exit) {
    ++campaign_delta_.black_hole_kills;
  } else {
    ++campaign_delta_.hyperspace_kills;
    if (config_.in_hyperspace && !config_.player_owner_is_pirate) {
      campaign_delta_.rank_points += 2;
    }
  }

  // 2) награда (ab_ShipAI.pas:271-364), только пока игрок жив
  if (player_alive) award_reward(ship, living);

  // 3) latch победы (ab_Ship.pas:154-181): только если игрок жив
  if (player_alive && living == 0 && !enemies_defeated_) {
    enemies_defeated_ = true;
    Ship& player_ship = ships_[player];
    player_ship.thrust = 0.0;       // StopThrust (ab_Ship.pas:368-373)
    player_ship.turn_input = 0.0;   // SetTurnInput(0) (ab_Ship.pas:354-359)
    campaign_delta_.no_shot_victory = !player_ship.has_fired_weapon;
  }
}
```

Порядок здесь — часть контракта:

1. `alive=false` ставится до подсчёта `living`, поэтому погибший не считается
   живым (`LivingEnemies` в нативе тоже исключает `Health<=0`,
   `ab_ShipAI.pas:151-155`).
2. Статы и награда — до latch победы, как в `ApplyDamage` до `Destroy`
   (`ab_ShipAI.pas:248-366`).
3. Latch победы — только при живом игроке. Поэтому:
   - `kill_ship(enemy)` → затем `kill_ship(player)`: `enemies_defeated_`
     остаётся `true`, `objective()` вернёт `kVictory`;
   - `kill_ship(player)` → затем `kill_ship(enemy)`: latch не ставится,
     `objective()` вернёт `kDefeat`.
   Это воспроизводит нативную зависимость от порядка `Destroy`
   (`ab_Ship.pas:154-181`).
4. `kill_ship(player)` ничего не чистит и не обнуляет `enemies_defeated_`.

`Ship` получает одно поле (рядом с `alive`, `world.hpp:65`):

```cpp
bool has_fired_weapon = false; // ab_Ship.pas:45; ставится в World::fire
```

В `World::fire`, после успешного выстрела (`world.cpp:197-198`), добавить
`ship.has_fired_weapon = true;`. Поле нужно для `CampaignDelta::no_shot_victory`
(`ab_MainForm.pas:4417-4422`); квитанция достижений остаётся слайсу.

### 1.5 Инварианты latch

- `ExitEvent` ставится один раз: `update_objective_and_exit` и
  `request_exit` не перезаписывают уже ненулевой `reason`.
- `take_exit_event()` возвращает копию и обнуляет `exit_event_`:
  ```cpp
  std::optional<ExitEvent> World::take_exit_event() {
    if (exit_event_.reason == ExitReason::kNone) return std::nullopt;
    ExitEvent event = exit_event_;
    exit_event_ = {};
    return event;
  }
  ```
- `request_exit(kBattleExit)` при уже latched `kZone` игнорируется; слайс в
  этом случае читает `battle_exit_snapshot()` напрямую (§3.1).
- `enemies_defeated_` ставится только из `kill_ship`, не из внешних
  манипуляций `alive/health`; `objective()` сохраняет обратную совместимость
  для существующего `ai_tests` через `hostiles_alive` (§2.3).
- `enter_space` и `set_journey` сбрасывают `exit_event_`, `enemies_defeated_`,
  `rewards_`, `campaign_delta_`; `tick_` не сбрасывается.

### 1.6 `ArcadeJourney`

Новый `include/srhd/game/arcade/journey.hpp` + `src/game/arcade/journey.cpp`
(или header-only). Содержимое — из плана §4.3, с уточнением стоимости:

```cpp
struct ArcadeSpace {
  int id = -1;
  std::string map_path;
  double danger = 0.0;           // CurrentArcadeSpace.Danger
  double approach_danger = 0.0;  // TabSpace.ApproachDanger
  bool boundary = false;         // BoundaryKind=1 (старт/финиш)
  std::vector<int> links;        // исходящие id
};

class ArcadeJourney {
 public:
  void set_spaces(std::vector<ArcadeSpace> spaces, int start, int end);
  bool plan_route(int from, int to);
  bool at_end() const;              // route_ пуст
  int next_space() const;           // -1, если пуст
  int arrive();                     // снимает голову, возвращает её id
  bool should_enter_battle(int space, unsigned int seed) const;
  unsigned int seed_for(int space) const;
  bool has_space(int space) const;
  const ArcadeSpace& space(int space) const;
  int start() const noexcept;
  int end() const noexcept;
 private:
  std::vector<ArcadeSpace> spaces_;
  std::vector<int> route_;
  int start_ = -1;
  int end_ = -1;
};
```

`plan_route` — обратный Дейкстра, как `BuildSpaceRoute`
(`ab_MainForm.pas:3633-3698`). Важно: нативная стоимость ребра — **danger
источника**, а не цели:

```text
cost(u -> v) = u.danger + 0.001      // ab_MainForm.pas:3661-3666
```

При равенстве выбирается узел с меньшим `id` (детерминированный tie-break;
натив идёт по порядку связей). `plan_route` строит `route_` без `from`,
включая `to` (как `RouteSpaces` в `ab_MainForm.pas:3677-3697`).

`should_enter_battle(space, seed)` — аналог
`RandomRange(1,100) <= CurrentArcadeSpace.Danger`
(`ab_MainForm.pas:2591`), но на локальном детерминированном xorshift от
`seed`, не трогая `World::rng_state_`:

```text
if space.danger <= 0 -> false
r = seed ? seed : 1; xorshift(r); roll = 1 + r % 100
return roll <= floor(space.danger)
```

`seed_for(space)` — детерминированный микс `space.id` (например FNV-1a или
`id * 2654435761u`); тесты проверяют одинаковый результат при одинаковом id,
а не конкретную константу.

`World::enter_next_space` (сессия вызывает после `ExitEvent`):

```cpp
void World::enter_next_space(const ArcadeMap& map, int ai_ship_count) {
  const int next = journey_.next_space();
  if (next < 0) { request_exit(ExitReason::kBattleExit); return; }
  const unsigned int seed = journey_.seed_for(next);
  enter_space(map, next, seed, ai_ship_count);
  journey_.arrive();
}
```

### 1.7 `enter_space`

```cpp
void World::enter_space(const ArcadeMap& map, int space_id, unsigned int seed,
                        int ai_ship_count) {
  ships_.clear();
  projectiles_.clear();
  rewards_.clear();
  campaign_delta_ = {};
  exit_event_ = {};
  enemies_defeated_ = false;
  current_space_ = space_id;
  reward_rng_state_ = mix(config_.reward_seed, seed);
  zones_ = map.zones;
  stop_points_ = map.points;
  stop_lines_ = map.lines;
  spawn_ships(seed, ai_ship_count);   // бывший spawn_demo, §1.8
  // tick_ не меняется; objective() вычисляется на месте
}
```

`mix(a, b)` — детерминированный микс (например `a ^ (b*2654435761u)`), не
равный нулю; если ноль, подставляется 1.

Загрузка `.map`, каталог `ABMap` и камера остаются в слайсе. `enter_space`
принимает уже разобранный `ArcadeMap` (`map.hpp:53-62`).

### 1.8 `spawn_demo` → `spawn_ships`

Правки в `spawn_demo` (`world.cpp:212-275`):

- число ИИ — `config_.ai_ship_count` вместо жёсткой `3` (`world.cpp:250`);
- позиция игрока — `ab_Zone_RandomPosition` для первого `Kind=1`, fallback
  `Kind=0` (`ab_MainForm.pas:2272-2277`);
- позиция ИИ — `ab_Zone_RandomPosition(ab_Zone_RandomKind(0))`
  (`ab_MainForm.pas:2278`);
- `ab_Zone_RandomPosition` (`ab_Zone.pas:462-465`) — равномерный курс
  `RandomIntRange(0,360)` и расстояние `Random * Radius/2 + Radius/4` от
  центра зоны. В порте это два вызова локального xorshift: `bearing` и
  `0.25 + 0.5 * unit_random()`, затем
  `advance_along_bearing(zone_center, bearing, distance, R)`.
- `current_space_`/`journey_` не трогаются в `spawn_demo`; их ставит
  `enter_space`/`set_journey`.

`spawn_demo(zones, seed)` сохраняется как обёртка:
`set_zones(zones); spawn_ships(seed, config_.ai_ship_count);`.

## 2. Детекция триггера и приоритет objective

### 2.1 Поиск содержащей зоны

Натив сначала выбирает **первую содержащую зону `Kind<5`**, затем проверяет её
`Kind` (`ab_ShipAI.pas:383`, `ab_MainForm.pas:2764-2765`), а не сканирует
сразу `Kind=2..4`:

```cpp
int World::find_containing_zone(const Ship& player) const {
  for (std::size_t i = 0; i < zones_.size(); ++i) {
    const ArcadeZone& zone = zones_[i];
    if (zone.kind >= 5) continue;                    // ab_Zone.pas:482
    SphericalState center;
    center.longitude = zone.longitude;
    center.polar = zone.polar_angle;
    const double radius =
        k_pi * config_.sphere_radius * zone.radius_degrees / 180.0;
    if (spherical_distance(player.state, center, config_.sphere_radius) <
        radius) {                                      // ab_Zone.pas:485
      return static_cast<int>(i);
    }
  }
  return -1;
}
```

Это сохраняет нативный нюанс: перекрывающая зона `Kind=0/1` с меньшим
индексом «перекрывает» выход, если игрок внутри неё. Прямой скан `Kind=2..4`
из плана §1.4 — упрощение; здесь выбирается точное поведение. Сравнение
строго `<`, радиус — units (`ab_Zone.pas:173, 485`), не
`radius_degrees + zone_radius + 5`, как в уроне зоны (`world.cpp:84-85`).

### 2.2 `update_objective_and_exit`

Новая приватная функция, вызов в конце `step()` (§5.1):

```cpp
void World::update_objective_and_exit() {
  if (exit_event_.reason != ExitReason::kNone) return; // latch

  const int player = find_player_index();
  if (player < 0) return;
  const Ship& ship = ships_[player];
  if (!ship.alive || ship.health <= 0.0) return;       // ab_MainForm.pas:2764

  const int zone_index = find_containing_zone(ship);
  if (zone_index < 0) return;
  const ArcadeZone& zone = zones_[zone_index];
  if (zone.kind < 2 || zone.kind > 4) return;          // ab_MainForm.pas:2765

  exit_event_ = ExitEvent{
      config_.jump_hole_exit ? ExitReason::kJumpHole : ExitReason::kZone,
      current_space_, zone_index, tick_};
}
```

`request_exit` (панель победы/скрипт/конец маршрута):

```cpp
void World::request_exit(ExitReason reason) {
  if (reason == ExitReason::kNone) return;
  if (exit_event_.reason != ExitReason::kNone) return; // монотонный latch
  exit_event_ = ExitEvent{reason, current_space_, -1, tick_};
}
```

Слайс вызывает `request_exit(kVictoryExit)` после подтверждения на панели
(`ab_MainForm.pas:700-707`, «не jump hole» ветка) и
`request_exit(kBattleExit)` на конце маршрута/для `soJumpHole`
(`ab_MainForm.pas:2641`, `ab_MainForm.pas:2768`).

### 2.3 `objective()`: приоритет

Текущую проверку (`world.cpp:287-301`) заменить на:

```cpp
ObjectiveKind World::objective() const {
  if (exit_event_.reason != ExitReason::kNone) return ObjectiveKind::kReachedExit;

  const int player = find_player_index();
  const bool player_alive =
      player >= 0 && ships_[player].alive && ships_[player].health > 0.0;

  if (!player_alive) {
    return enemies_defeated_ ? ObjectiveKind::kVictory
                             : ObjectiveKind::kDefeat;
  }
  const int player_team = ships_[player].team;
  if (enemies_defeated_ || hostiles_alive(player_team) == 0) {
    return ObjectiveKind::kVictory;
  }
  return ObjectiveKind::kActive;
}
```

Смысл:

1. `kReachedExit` имеет приоритет над `kVictory`, но `enemies_defeated()`
   остаётся наблюдаемым флагом (план §1.4).
2. `!player_alive && enemies_defeated_` даёт победу — это и есть
   нативная зависимость от порядка `Destroy`.
3. `hostiles_alive(0)==0` без latch (прямая установка `alive=false` в
   существующих тестах) по-прежнему даёт `kVictory`, пока игрок жив; после
   смерти игрока без latch — `kDefeat` (`ai_tests.cpp:59-69`).
4. `hostiles_alive` (`world.cpp:277-285`) расширить до
   `ship.alive && ship.health > 0.0 && ship.team != team`: это убирает
   зависимость от того, успел ли `kill_ship` обработать урон зоны.

## 3. Выход из боя и выбор следующей карты

### 3.1 `battle_exit_snapshot`

```cpp
BattleExitSnapshot World::battle_exit_snapshot() const {
  BattleExitSnapshot snapshot;
  snapshot.reason = exit_event_.reason;

  const int player = find_player_index();
  if (player >= 0) {
    snapshot.hull_points = ships_[player].health;            // 3826
    snapshot.clear_in_hyperspace =
        !(config_.jump_order || config_.jump_hole_exit);     // 3827
  }
  snapshot.surviving_ships = 0; // метки кораблей/ReportSurvivingShips — §5.2
  snapshot.return_screen =
      config_.active_arcade_request ? ReturnScreen::kScriptArcade
                                    : ReturnScreen::kStarMap; // 3829-3837
  return snapshot;
}
```

Сопоставление с нативом (`ab_MainForm.pas:3817-3857`):

| Поле | Натив | Строка |
|---|---|---|
| `hull_points` | `GetPlayer.GetHull.HullPoints := PlayerArcadeShip.Health` | `3826` |
| `clear_in_hyperspace` | `if not (Order in [order_jump, order_black_hole]) then InHyperspace := False` | `3827` |
| `return_screen` | `ActiveArcadeRequest` → `ScriptArcadeReturnScreenId`, иначе `screen_star_map` | `3829-3837` |
| `surviving_ships` | `ReportSurvivingShips` только помеченные `ScriptLabel` | `1513-1538` |
| конец маршрута | `Next/CurrentArcadeSpace := EndArcadeSpace` | `3850-3851` |

`surviving_ships` в A9b5 остаётся 0: у `Ship` нет `script_label`, а без меток
натив ничего не репортит (`ab_MainForm.pas:1523, 1532`). Точная семантика —
в §5.2.

`CampaignDelta` (см. §4.7) намеренно **не** дублирует hull/InHyperspace:
единственный источник для выхода — `BattleExitSnapshot`, чтобы не было двух
значений на один момент.

### 3.2 Ветвление `ExitEvent`

| `ExitEvent.reason` | Действие сессии | Натив |
|---|---|---|
| `kZone` | map transition → следующее пространство | `ab_MainForm.pas:2775` |
| `kVictoryExit` | map transition после панели победы | `ab_MainForm.pas:706` |
| `kJumpHole` | `BeginBattleExit`, новая карта не грузится | `ab_MainForm.pas:2768` |
| `kBattleExit` | `BeginBattleExit`, новая карта не грузится | `ab_MainForm.pas:2641, 3849-3857` |

`kJumpHole` и `kBattleExit` — не переходы по маршруту: сессия применяет
`BattleExitSnapshot` и уходит на `return_screen`. `kZone`/`kVictoryExit` —
переход.

### 3.3 Выбор следующего пространства

Натив после `CurrentArcadeSpace := NextArcadeSpace`
(`ab_MainForm.pas:2578-2584`) может войти в бой, если в пространстве есть
корабли и `RandomRange(1,100) <= Danger` (`ab_MainForm.pas:2591-2594`).
Рекомендуемая последовательность сессии:

```text
event = world.take_exit_event()
if event.reason in {kJumpHole, kBattleExit}:
    apply(world.battle_exit_snapshot()); phase = kBattleExit
else:
    next = world.journey().next_space()
    if next < 0:
        world.request_exit(kBattleExit); phase = kBattleExit
    else:
        seed = world.journey().seed_for(next)
        battle = world.journey().should_enter_battle(next, seed) &&
                 config.ai_ship_count > 0
        map = map_catalog.load(world.journey().space(next).map_path)
        world.enter_space(map, next, seed,
                          battle ? config.ai_ship_count : 0)
        world.journey().arrive()
        if !battle && world.current_space() == world.journey().end():
            world.request_exit(kBattleExit)   // ab_MainForm.pas:2641
```

После победы в бою на последнем пространстве
(`world.current_space() == journey().end()`) сессия вызывает
`request_exit(kBattleExit)`, иначе `request_exit(kVictoryExit)`.

`MapPath` в A9b5 задаётся синтетическим `ArcadeJourney` (адаптер/тест). В
нативе он выбирается из конфигурации `ABMap` по числу исходящих связей
(`Portal`) и весу `Priority`, кроме `BoundaryKind=1`
(`ab_MainForm.pas:1941-1963`); это отложено (§5.2).

## 4. Награды

### 4.1 `GetRewardItem`: точные поля и ветки

Источник — `ab_ShipAI.pas:104-202`:

| Шаг | Условие | Строки |
|---|---|---|
| guard | нужны `GetPlayer` и `PlayerArcadeShip` | `115` |
| `RewardObject` | артефакт из скрипта; при `Preview=False` отдаётся и обнуляется | `116-123` |
| отключение | `RandomRewardsDisabled=True` и нет `RewardObject` → `nil` | `124` |
| subportal | `UsedSubportal` + `RepeatPenalty` по событиям | `128-149` |
| живые враги | `LivingEnemies` = `TabShip` с `Health>0` в `Enemies` | `151-155` |
| RNG | сохранить `RandomState`, поставить `InitialRandomSeed`, выключить `ChaoticRandom`, сохранить `NextItemId` | `157-168` |
| jump-hole loot | `KellerDefeats=0`, нет Keller, `Order=order_black_hole`, `(LivingEnemies=0 or Preview)`, лимит убийств → `CreateRandomLootItem(loot_arcade_battle, 6, ...)` | `167-192` |
| restore | вернуть `RandomState`/`ChaoticRandom`/`NextItemId`; при `Preview` id не расходуется | `193-200` |
| subportal event | `AddGalaxyEvent('PlayerJumpsThroughSubportal')` только при реальной выдаче | `199` |

В headless-ядре `RewardObject`, `ChaoticRandom`, `NextItemId` и Галактические
события не реализуются; их место — `RewardResolver` и слайс (§4.5, §5.2).

### 4.2 Шанс и `RewardScale`

Шанс считается в `ApplyDamage` **до** генерации (`ab_ShipAI.pas:298-300`):

```text
chance =
  LivingEnemies = 0
  or (LivingEnemies = 1 and roll * LuckScale > 50)
  or (LivingEnemies >= 2 and roll * LuckScale > 60)
```

`roll` — `RandomRange(0,100)`. При `RandomRewardsDisabled` вся ветка
отключена (`ab_ShipAI.pas:300`), а `GetRewardItem` отдельно проверяет флаг
(`:124`).

Масштаб (`ab_ShipAI.pas:303-310`):

```text
scale = drop_value_modifier
      * RemapClamped(LivingEnemies, 0, 5, 1.56, 0.26)
      * difficulty_reward_scale
if jump_hole:
    scale *= (LivingEnemies == 0) ? 3.0 : 1.2
else:
    scale *= RemapClamped(Danger + ApproachDanger, 50, 250, 0.3, 2.0)
```

jump-hole loot-путь (`:167-192`) выполняется **до** этой формулы и возвращает
`CreateRandomLootItem`, поэтому `scale` для него не считается. Для нормальной
ветки `scale` — вход в фильтр цены/богатства (§4.4).

### 4.3 Размеры/уровни

`ab_ShipAI.pas:311-314`:

```text
MinSize  = RemapClamped(TechLevel, 3, 8, EquipmentSizeFactors[4], EquipmentSizeFactors[5])
MaxSize  = RemapClamped(TechLevel, 3, 8, EquipmentSizeFactors[2], EquipmentSizeFactors[4])
MinLevel = Round(RemapClamped(TechLevel, 3, 8, 0, 0.75) * 7 + 1)
MaxLevel = Round(RemapClamped(TechLevel, 1, 7, 0.5, 1) * 7 + 1)
```

`EquipmentSizeFactors` в нативе — 1-based `array[1..5]` со значениями
`(2.0, 1.5, 1.0, 0.7, 0.5)` (`source/game/aConst.pas:80, 1316`). В порте
`EquipmentConfig::k_size_factors` — 0-based (`equipment_config.hpp:16`),
поэтому при переносе:

`[2] → k_size_factors[1]` (1.5), `[4] → [3]` (0.7), `[5] → [4]` (0.5).

Ошибка на единицу здесь сразу меняет диапазон веса и уровня.

### 4.4 Генерация и фильтры

`ab_ShipAI.pas:315-364`:

1. `SavedNextItemId := Galaxy.NextItemId` (`:315`).
2. В цикле до `Attempts > 10000`:
   - `if RandomRange(1, 110) > 70` → оружие, иначе оборудование
     (`:318-333`). Это **≈36%** оружия (40 из 110), а не «~70%» из
     плана §3.3.
   - `ConditionPercent := SeededRandomFloatRange(Item.Id * (Attempts+11) * 123,
     10, 100)` (`:334`) — отдельный поток от id, не `reward_rng`.
   - принудительная выдача после 10000 попыток (`:336-344`);
   - отказ по cargo hook: `0 < HookPower < Weight` и
     `BlackHoleKills + HyperspaceKills < 17` (`:345-351`);
   - отказ по цене/богатству (`:352-361`):
     ```text
     accept = cost < Max(800, Wealth * RemapClamped(Attempts, 0, 500,
                                                   0.01*scale, 0.03*scale))
              and (cost > Wealth * 0.008 * scale or Attempts > 500)
     ```
   - при отказе `Item.Free` и `Galaxy.NextItemId := SavedNextItemId`
     (`:362-363`).
3. `ArcadeKellerDefeats` (`:366`) и галактические события — отложены.

### 4.5 Предлагаемый C++ resolver

`include/srhd/game/arcade/reward.hpp`:

```cpp
enum class RewardKind { kWeapon, kEquipment, kArtefact };

struct RewardItem {
  RewardKind kind = RewardKind::kEquipment;
  std::uint32_t id = 0;
  int item_type = 0;
  int level = 0;
  int weight = 0;
  int condition_percent = 100;
  int cost = 0;               // condition-adjusted; заполняет resolver
  bool preview = false;
};

struct RewardProfile {
  int tech_level = 3;
  int wealth = 0;
  int base_cargo_hook_power = 0;
  int black_hole_kills = 0;
  int hyperspace_kills = 0;
  bool random_rewards_disabled = false;
  bool keller_present = false;
  int keller_defeats = 0;
  int repeat_penalty = 0;
  double luck_scale = 1.0;
  double drop_value_modifier = 1.0;
  double difficulty_reward_scale = 1.0;
  std::array<double, 5> size_factors{2.0, 1.5, 1.0, 0.7, 0.5};
};

struct RewardInput {
  int living_enemies = 0;
  double danger = 0.0;
  double approach_danger = 0.0;
  bool jump_hole = false;
  bool preview = false;
  RewardProfile profile;
};

struct RewardRoll {
  bool should_roll = false;
  bool artefact_path = false;
  double scale = 0.0;
  double min_size = 0.0, max_size = 0.0;
  int min_level = 0, max_level = 0;
};

RewardRoll compute_reward_roll(const RewardInput& in, int chance_roll,
                               int jump_hole_roll);

class RewardResolver {
 public:
  virtual ~RewardResolver() = default;
  virtual RewardItem make_weapon(const RewardInput&, const RewardRoll&,
                                 std::uint32_t& reward_rng) = 0;
  virtual RewardItem make_equipment(const RewardInput&, const RewardRoll&,
                                    std::uint32_t& reward_rng) = 0;
  virtual RewardItem make_artefact(std::uint32_t& reward_rng) = 0;
  virtual void discard(const RewardItem&) {}  // откат NextItemId
};
```

`compute_reward_roll` — чистая функция (без RNG), реализует §4.2–4.3:

```text
artefact_path =
    !profile.random_rewards_disabled
    and jump_hole and profile.keller_defeats == 0 and !profile.keller_present
    and (living_enemies == 0 or preview)
    and (living_enemies + profile.black_hole_kills < 20
         or jump_hole_roll > profile.repeat_penalty + 30)

should_roll = !profile.random_rewards_disabled
    and (living_enemies == 0
         or (living_enemies == 1 and chance_roll * profile.luck_scale > 50)
         or (living_enemies >= 2 and chance_roll * profile.luck_scale > 60))

if artefact_path or !should_roll: scale = 0; size/level = 0
else: scale = ... (§4.2); min/max size/level = ... (§4.3)
```

Заглушка (host-тесты без GOG/`script_fun`):

```cpp
class StubRewardResolver final : public RewardResolver {
 public:
  RewardItem make_weapon(const RewardInput& in, const RewardRoll& roll,
                         std::uint32_t& rng) override {
    return RewardItem{RewardKind::kWeapon, next_id(rng), 1,
                      roll.min_level, static_cast<int>(roll.min_size), 100,
                      static_cast<int>(roll.min_size), false};
  }
  // make_equipment/make_artefact — аналогично; id = next_id(rng)
 private:
  static std::uint32_t next_id(std::uint32_t& rng);
};
```

Если `set_reward_resolver(nullptr)` (по умолчанию), `World` использует
встроенную заглушку с `id = reward_rng % 16`, чтобы `arcade_*_tests` не
зависели от экономики.

### 4.6 RNG-изоляция и hook в `kill_ship`

- `World::rng_state_` обслуживает только спавн/бой и не трогается наградой.
- `World::reward_rng_state_` — отдельный xorshift, инициализируется
  `config_.reward_seed` (или детерминированным миксом от seed пространства в
  `enter_space`) и вызывается **только** при реальной выдаче: не в
  `preview`, не при `random_rewards_disabled`, не при `artefact_path`-проверке.
- `compute_reward_roll` не потребляет RNG; `chance_roll` и `jump_hole_roll`
  передаются уже снятыми из `reward_rng_state_`.
- `ConditionPercent` считается от `id` (см. §4.4), а не из `reward_rng`.
- `discard(item)` позволяет слайсу откатить `NextItemId`, как
  `Galaxy.NextItemId := SavedNextItemId` (`ab_ShipAI.pas:349, 363`).

`award_reward` в `kill_ship`:

```text
in = make_reward_input(living)                 // danger/approach из journey
roll = compute_reward_roll(in, draw100(), draw100())
if roll.artefact_path:
    rewards_.push_back(resolver().make_artefact(reward_rng_state_)); return
if !roll.should_roll: return
for attempt in 0..9999:
    item = (draw(1,110) > 70) ? resolver().make_weapon(in, roll, reward_rng_state_)
                              : resolver().make_equipment(in, roll, reward_rng_state_)
    item.condition_percent = seeded_condition(item.id, attempt) // §4.4
    if accept(in, item, attempt, roll.scale):
        rewards_.push_back(item); return
    resolver().discard(item)
// после 10000 — принудительный accept (ab_ShipAI.pas:336-344)
```

`make_reward_input` берёт `danger/approach_danger` из
`journey_.space(current_space_)`, если пространство задано, иначе нули;
остальные поля — из `config_.reward`, причём
`profile.random_rewards_disabled = !config_.rewards_enabled`. `living` уже
посчитан после `alive=false` (§1.4).

### 4.7 `CampaignDelta`

```cpp
struct CampaignDelta {
  int hyperspace_kills = 0;
  int black_hole_kills = 0;
  int rank_points = 0;
  bool no_shot_victory = false;
  int keller_defeats = 0;
};
```

Заполняется в `kill_ship` (§1.4): `soJumpHole` → `black_hole_kills+1`,
иначе `hyperspace_kills+1`, плюс `rank_points+2` при `in_hyperspace` и
не-пирате (`ab_ShipAI.pas:255-266`); `no_shot_victory` — при latch победы.
`take_campaign_delta()` отдаёт и обнуляет. Hull и `InHyperspace` — только в
`BattleExitSnapshot` (§3.1). Применение дельты к `Player/Galaxy` — слайс.

## 5. Порядок шагов, тесты и отложенное

### 5.1 Изменения `World::step`

Текущий порядок (`world.cpp:421-434`) заменяется на:

```text
++tick_
update_ai()
for ship in ships: update_state(ship)
for ship in ships: advance(ship)
for i in ships: if (health <= 0 && alive) kill_ship(i, -1)   // урон зон
advance_projectiles()
if ((tick_ & 1) == 0) resolve_projectile_hits()              // kill_ship(source)
update_objective_and_exit()
```

Ключевые отличия:

- `kill_ship` вызывается после `advance` для урона зон и из
  `resolve_projectile_hits` для снарядов; повторный вызов безопасен.
- `update_objective_and_exit` — последним, после всех летальных исходов.
- Фаза попаданий остаётся на чётных тиках (`world.cpp:431`); тесты,
  завязанные на тик смерти, должны это учитывать (использовать
  `kill_ship`/прямой `health=0`, а не ждать снаряд на нечётном тике).
- `advance_projectiles` не вызывает наград: только `resolve_projectile_hits`
  и сброс урона зон.

### 5.2 CMake и тестовый таргет

Новые `.cpp` (`journey.cpp`, `reward.cpp`) добавить в
`srhd_game_arcade` (`CMakeLists.txt:252-261`). Новый тест — рядом с
`arcade_world_tests` (`CMakeLists.txt:453-456`):

```cmake
add_executable(arcade_transition_reward_tests
  tests/game/arcade/transition_reward_tests.cpp)
target_link_libraries(arcade_transition_reward_tests PRIVATE srhd_game_arcade)
target_compile_options(arcade_transition_reward_tests PRIVATE
  -Wall -Wextra -Wpedantic)
add_test(NAME arcade_transition_reward_tests
  COMMAND arcade_transition_reward_tests)
```

### 5.3 Детерминированные host-тесты

Все миры — с явным seed, `StubRewardResolver` или фиксированный resolver;
без GOG/GPU/реальных карт.

| # | Тест | Ожидание |
|---|---|---|
| T1 | `Kind=2/3/4`, игрок в центре зоны | ровно один `ExitEvent{reason=kZone}`; повторные `step` без `take` не меняют `tick`/зону |
| T2 | `Kind=0/1/5/10` | события нет, `objective()==kActive` |
| T3 | `health=0` игрока в `Kind=2` | события нет (`ab_MainForm.pas:2764`) |
| T4 | `jump_hole_exit=true` | `reason=kJumpHole` |
| T5 | `Kind=0` перекрывает `Kind=2` (меньший индекс) | события нет — проверка faithful `find_containing_zone` (§2.1) |
| T6 | последний враг убит, игрок в `Kind=2` в тот же тик | `objective()==kReachedExit`, `enemies_defeated()==true` |
| T7 | `kill_ship(enemy)` → `kill_ship(player)` | `objective()==kVictory` |
| T8 | `kill_ship(player)` → `kill_ship(enemy)` | `objective()==kDefeat` |
| T9 | `request_exit(kBattleExit)` | `battle_exit_snapshot().hull_points==player.health`, `return_screen=kStarMap` |
| T10 | `request_exit(kVictoryExit)` | reason отличается от `kBattleExit`; `take_exit_event()` очищает, второй вызов `nullopt` |
| T11 | journey `A→B→D` (10/10) vs `A→C→D` (20/1) | `plan_route` выбирает более дешёвый по `u.danger+0.001`; при равенстве — меньший id |
| T12 | `should_enter_battle` | `Danger=0 → false`, `Danger=100 → true`, один seed → один ответ |
| T13 | `enter_space` | зоны/линии заменены, корабли/снаряды/награды/exit очищены, `tick` не уменьшился, игрок в `Kind=1`, ИИ в `Kind=0` |
| T14 | `compute_reward_roll` | living `0→scale 1.56·base`, `5→0.26·base`; jump hole `0→×3`, `>0→×1.2`; danger `50→0.3`, `250→2.0` |
| T15 | `random_rewards_disabled=true` | `should_roll=false`, даже при living=0 |
| T16 | `preview=true` | не вызывает `make_*`, не двигает `reward_rng_state_`/`NextItemId` |
| T17 | один смертельный удар | ровно одна награда; два снаряда в тот же тик — одна |
| T18 | смерть от урона зоны | `kill_ship` ровно один раз, награда одна |
| T19 | resolver с фиксированным id | один seed → одинаковый `RewardItem`; разные seed → разные |
| T20 | reward hook не влияет на траекторию | два мира с разными resolver-ами дают одинаковый хеш `(state, velocity, health, tick)` |
| T21 | `CampaignDelta` | обычное убийство `hyperspace+1`, jump hole `black_hole+1`; `rank_points+2` при `in_hyperspace && !pirate`; `take_campaign_delta()` очищает |
| T22 | детерминизм | 10 000 тиков фиксированного ввода/seed → одинаковый хеш состояния и список наград; нет NaN/Inf |

Дополнительно для слайса (после интеграции) — acceptance-логи:

```text
arcade transition: reason <n> from <id> zone <i> tick <t>
arcade exit: hull <n> screen <starmap|script> surviving <n>
arcade reward: scale <x> living <n> kind <weapon|equipment|artefact> id <n>
arcade journey: next <id> battle <0|1> seed <n>
```

### 5.4 Что отложено

- **Реальный каталог карт**: парсинг `ABMap` (`Portal`, `Priority`, `Path`),
  `SelectedMapName`, `ActiveArcadeRequest`, `BoundaryKind`, `ApproachDanger`,
  настоящий граф пространств (`ab_MainForm.pas:1941-1963`,
  `ab_Space.pas:552-593`). В A9b5 — синтетический `ArcadeJourney`.
- **Цвет выхода / `ExitLink`**: `ab_SpaceLink_FindExit` и `AppearanceIndex`
  (`ab_Space.pas:874-891`, `ab_MainForm.pas:2185-2226`). В A9b5 `Kind=2/3/4`
  равнозначны.
- **UI/ассеты**: панель победы `ShowVictory` (`ab_MainForm.pas:4364-4423`),
  звуки, спрайты, анимация цветов карты.
- **Кампанийный профиль**: `Galaxy`, `GalaxyDifficultyTuning`, `NextItemId`,
  `ChaoticRandom`, `SubportalRewardPenalty`, `ScoreScreen`, достижения,
  сейвы.
- **Полная генерация предметов**: `CreateRandomLootItem`,
  `CreateGeneratedWeapon/Equipment`, condition/cost/cargo-hook, превью
  анализатором (`ab_ShipAI.pas:317-364`).
- **`PopulateObjects`** по `Danger`/`HyperspaceKillCount`
  (`ab_Space.pas:187-277`) — в A9b5 только `config_.ai_ship_count`.
- **`RewardObject`/`RandomRewardsDisabled` на корабле**, скриптовые
  артефакты и Keller-награда (`ab_ShipAI.pas:116-123, 274-297`).
- **`ReportSurvivingShips`**: поле `surviving_ships` есть, но заполняется 0,
  пока у `Ship` нет `script_label` (`ab_MainForm.pas:1513-1538`).
- **Keller/боссы/`soJumpHole`-специфика** кроме выбора ветки выхода.
- **Поражение и 150-тиковый countdown** (`ab_MainForm.pas:2511-2538`).
- **Камера перехода** `D=21000→2300/2300→21000`
  (`ab_MainForm.pas:2671-2698`, `ab_Global.pas:93-95`) — слайс/A9b1.
- **Сглаживание камеры `CameraFollowStep=14`** (`ab_Global.pas:97`) и
  перепроекция каждый тик — A9b1/A9b2.

## 6. Открытые вопросы

1. **Поиск содержащей зоны.** Принят faithful-вариант «первая `Kind<5`», как
   `ab_Zone_FindContainingOrNearest` (`ab_Zone.pas:468-500`); он может
   блокировать выход перекрывающей `Kind=0`. Подтвердить, что это нужное
   поведение, а не упрощённый скан `Kind=2..4` из плана §1.4.
2. **Порядок objective при одновременной смерти.** Принят нативный порядок:
   `enemies_defeated_` может дать `kVictory` даже если игрок умер позже в том
   же тике; `kReachedExit` всё равно приоритетнее. Подтвердить для
   golden-тестов (T6–T8).
3. **RNG наград.** Отдельный `reward_rng_state_` вместо нативного
   save/restore `InitialRandomSeed` (`ab_ShipAI.pas:157-168, 193-200`).
   Решить: reseed на каждое пространство или один поток на мир; от этого
   зависят эталонные id в тестах.
4. **`RewardObject` и per-ship `RandomRewardsDisabled`.** Добавлять поля в
   `Ship` уже в A9b5 или оставить только глобальный
   `WorldConfig.rewards_enabled`? Сейчас план — только глобальный.
5. **Победа на последнем пространстве.** Входить в бой на `end_space`, если
   `should_enter_battle`, и выходить только после победы (как
   `ab_MainForm.pas:2591, 2641`), или сразу `BeginBattleExit`? Предложено
   первое.
6. **`hull_points`/`InHyperspace`.** Оставить только в
   `BattleExitSnapshot` (предложено) или дублировать в `CampaignDelta`, как
   в плане §3.5? Дублирование создаёт два источника истины.
7. **`surviving_ships` и script labels.** Добавлять `Ship::script_label`
   сейчас или отложить и держать 0? От этого зависит полнота
   `ReportSurvivingShips`.
8. **Реальная карта для приёмки.** Достаточно ли `2Stars.map` с зонами
   `Kind=2..4` (нужно проверить парсером), или для среза нужен второй
   `.map`? Синтетические `ArcadeMap` закрывают host-тесты в любом случае.
