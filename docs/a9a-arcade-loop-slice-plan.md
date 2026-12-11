# A9a — аркада: спавн, минимальный ИИ, цель, камера/маркеры/HUD

Планировочный документ, не срез: `port/cpp` и другие документы не менялись,
коммитов нет. Новый файл — только этот. A9a — первая половина среза A9
(`docs/a9-arcade-loop-impl-plan.md`); A9b перечислен в §8.

**Предусловие.** A8 уже реализован по `docs/a8-arcade-weapons-impl-plan.md`:
`Weapon`, `Projectile`, `Ship::weapons/weapon_count/primary_weapon`,
`World::projectiles_`, `World::fire_requests_`, `request_fire_primary`,
`can_fire_weapon`, `consume_fire_requests`, `advance_projectile`. В текущем
дереве A8 ещё не слит; имена ниже — контракт A8, A9a не реализует оружие
заново. Заглушка `placeholder_fire` из первоначального A9-плана **не нужна**:
AI и игрок стреляют через A8.

Исследование — по `SRHDW-release-2025-10-13/source/arcade`:
`ab_MainForm.pas`, `ab_ShipAI.pas`, `ab_Ship.pas`, `ab_Space.pas`,
`ab_Zone.pas`, `ab_StopLine.pas`, `ab_Global.pas`, `ab_Object.pas`; порт —
`port/cpp/include/srhd/game/arcade/{world,map,sph,collision}.hpp`,
`port/cpp/src/game/arcade/{world,sph,collision}.cpp`,
`port/cpp/tools/srhd_vita_slice.cpp`,
`port/cpp/tests/game/arcade/{world,collision,map}_tests.cpp`.

Обозначения: `ab_MainForm.pas:2743` — строка Pascal из release-дерева;
`world.cpp:183` — строка порта. Углы — градусы; долгота `[0,360)`, полярный
`0..180`; курс (`bearing`) — по часовой стрелке от «вверх»; единицы — arc
units на сфере радиуса `SphereRadius` (`ab_Global.pas:95`, по умолчанию 1000).

## 0. Цель A9a и граница с A9b

A9a замыкает играбельный цикл на уже существующих A5/A6/A8:

1. игрок (`team=0`) и 3 ИИ (`team=1`) появляются в зонах карты;
2. ИИ каждый тик выбирает ближайшего врага, идёт на сближение, стреляет из
   A8-W03 и объезжает близкие stop-линии;
3. победа — все враждебные ИИ уничтожены; выход — игрок жив и внутри зоны
   `Kind=2..4`; поражение — игрок мёртв и countdown 150 тиков истёк;
4. камера следует за игроком, поверх карты рисуются маркеры, HUD показывает
   HP, число врагов и состояние цели.

В A9a **не входит**: сглаживание камеры, переход `D=21000→2300`, реальный
переход карты по `Kind=2..4`, маршруты `FollowRoute`, пять боевых манёвров,
стены/барьеры, предметы, звук/спрайты, offscreen-маркеры, кампанийные статы.

## 1. Точные добавления в World/ядро

### 1.1 Новый `ai.hpp`

`port/cpp/include/srhd/game/arcade/ai.hpp`:

```cpp
#pragma once

namespace srhd::game::arcade {

enum class AiMode { kApproach, kAvoid };

struct ShipAi {
  int target = -1;                    // индекс в World::ships_
  double target_absolute_bearing = 0; // bearing_to(self, target)
  double target_bearing_delta = 0;    // heading_difference(self.bearing, abs)
  double target_distance = 1e20;
  bool path_clear = false;
  AiMode mode = AiMode::kApproach;
  double clear_forward = 1e20;        // clearance(self.bearing)
  double clear_right = 1e20;          // clearance(self.bearing + 45)
  double clear_left = 1e20;           // clearance(self.bearing - 45)
};

} // namespace srhd::game::arcade
```

`ShipAi` хранится в `World` параллельно `ships_`; это не ломает host-тесты
A5/A8, которые создают `Ship` вручную. `ai()` — только чтение для тестов и
слайса; менять AI-состояние может лишь `World`.

### 1.2 `world.hpp`

Добавить include `ai.hpp` и следующие типы/поля (существующие поля не
переименовывать):

```cpp
struct InputState {
  bool thrust = false;       // UP
  bool reverse = false;      // DOWN
  bool brake = false;        // SQUARE
  bool turn_left = false;    // LEFT
  bool turn_right = false;   // RIGHT
  bool fire_primary = false; // CROSS
};

enum class ObjectiveState {
  kActive,
  kVictory,
  kReachedExit,
  kDefeat,
};

struct WorldConfig {
  // ... существующие поля world.hpp:10-17 ...
  int ai_ship_count = 3;      // A9a: фиксировано, без Danger
  std::uint32_t seed = 1;     // xorshift32; 0 заменяется на 0x9E3779B9
};

struct Ship {
  // ... существующие поля world.hpp:19-41 ...
  bool alive = true;          // выставляется в конце каждого step
  int team = 0;               // 0 — игрок, 1 — все ИИ
  bool ai_enabled = false;
  // A8: std::array<Weapon, 5> weapons; int weapon_count; int primary_weapon;
};
```

В `World` (`world.hpp:43-69`) добавить публичные методы/поля:

```cpp
void set_map(const ArcadeMap& map);       // zones + points/lines + radius
std::uint32_t rng_next() noexcept;        // xorshift32
int rng_range(int min, int max) noexcept; // включительно
double rng_unit() noexcept;               // [0,1)

bool spawn_player();                      // false, если игрок уже есть
int populate_ai(int count);               // сколько реально создано

void step();                              // A5/A8-совместимый путь
void step(const InputState& input);       // A9a-цикл

ObjectiveState objective() const noexcept;
int hostiles_alive() const noexcept;
bool defeat_started() const noexcept;
int defeat_ticks_left() const noexcept;
int player_index() const noexcept;
double stop_line_clearance(const SphericalState& state,
                           double bearing) const noexcept;
const std::vector<ShipAi>& ai() const noexcept;
```

Приватные члены/методы:

```cpp
private:
  void run_tick(const InputState* input);
  void apply_player_input(const InputState& input);
  void ai_think(std::size_t index);
  void follow_direct_destination(Ship& ship, ShipAi& ai);
  void avoid_immediate_obstacle(Ship& ship, ShipAi& ai);
  void update_objective();
  void refresh_alive_flags();
  void sync_ai_slots();
  void brake(Ship& ship);
  Ship* player() noexcept;
  const Ship* player() const noexcept;

  std::uint32_t rng_state_ = 0x9E3779B9u;
  std::vector<ShipAi> ai_;
  int player_index_ = -1;
  ObjectiveState objective_ = ObjectiveState::kActive;
  bool defeat_started_ = false;
  int defeat_ticks_left_ = 0;
```

`set_map` копирует `zones`, `points`, `lines`; если `map.sphere_radius > 0`,
выставляет `config_.sphere_radius` (как сейчас делает слайс,
`srhd_vita_slice.cpp:2514-2517`). `step()` остаётся путём без ввода: A5/A8
тесты, которые не вызывают `spawn_player`, не получают игрока и objective.

### 1.3 Минимальный `get_stop_line_distances` в `collision.hpp/cpp`

`collision.hpp` сейчас содержит только `Vec2`/`collide_and_reflect`
(`collision.hpp:5-14`). Для A9a нужен только запрос расстояния, без нового
отражения. Добавить (include `map.hpp`, `sph.hpp`, `<vector>`):

```cpp
struct StopLineDistances {
  double forward = 1e20;
  double backward = 1e20;
};

StopLineDistances get_stop_line_distances(
    const std::vector<ArcadePoint>& points,
    const std::vector<ArcadeLine>& lines,
    const SphericalState& source,   // source.bearing — направление луча
    double sphere_radius) noexcept;
```

Это подмножество `ab_StopLine_GetDistances` (`ab_StopLine.pas:520-588`):
только `line.collidable`, в порядке `map.lines`, пересечение луча в
касательной плоскости, результат — длина дуги, при отсутствии — `1e20`.
`World::stop_line_clearance` делает копию `state`, ставит
`bearing = wrap_heading(bearing)` и возвращает `forward`. Отражение в
`world.cpp:131-174` A9a не трогает.

### 1.4 Порядок `World::run_tick`

A8 уже задаёт порядок «`++tick`, fire-запросы, `update_state`, `advance`
кораблей, `advance` снарядов, `sweep_removed`»
(`docs/a8-arcade-weapons-impl-plan.md` §4.3). A9a вставляет AI и цель так:

```text
++tick_
sync_ai_slots()
if (input != nullptr) apply_player_input(*input)
consume_fire_requests()                 // выстрелы игрока
for (Ship& s : ships_) update_state(s)
for (Ship& s : ships_) advance(s)
refresh_alive_flags()
for (i : живые ИИ) ai_think(i)          // пишет управление на следующий тик
consume_fire_requests()                 // выстрелы ИИ
for (Projectile& p : projectiles_) advance_projectile(p)
if (player_index_ >= 0) update_objective()
refresh_alive_flags()
sweep_removed()                         // только снаряды (A8)
```

Следствия:

- ввод игрока действует в текущем тике, как `ab_MainForm.pas:2744-2766`;
- `ai_think` вызывается после `advance`, поэтому решение ИИ применяется в
  `update_state` **следующего** тика — как `TabShipAI.Advance`
  (`ab_ShipAI.pas:397,432`);
- AI-снаряды, поставленные в очередь в `ai_think`, спавнятся до
  `advance_projectile` и получают первый шаг в этом же тике;
- корабли не удаляются: A8 использует индексы `Projectile::source`, а
  `remove_dead`/`erase` сломает их. Мёртвые остаются в `ships_` с
  `alive=false`; objective и маркеры их пропускают. Это осознанное отличие
  от `ab_MainForm.pas:2779-2790` (там удаляются `DeletionPending`).

## 2. Спавн: зоны, количество, команды, RNG

### 2.1 Нативные правила

| Правило | Значение | Источник |
|---|---|---|
| Зона игрока | случайная `Kind=1`; если нет — случайная `Kind=0` | `ab_MainForm.pas:2299-2301` |
| Зона ИИ | случайная `Kind=0` | `ab_MainForm.pas:2303` |
| Случайная зона | `RandomIntRange(0, CountKind-1)` | `ab_Zone.pas:456-458` |
| Позиция в зоне | bearing `RandomIntRange(0,360)`, дуга `Random*R/2 + R/4` | `ab_Zone.pas:463-465` |
| Радиус зоны | `Pi*SphereRadius*RadiusDegrees/180` | `ab_Zone.pas:174` |
| Количество ИИ | 0…5 от `Danger`; при 0 убийств — 1 | `ab_Space.pas:189-212` |
| Статы игрока | `MaxSpeed=11`, `TurnSpeed=3.3`, `Mass=10`, `Health=200` | `ab_MainForm.pas:442-443`, `ab_Global.pas:103`, `ab_Ship.pas:101-102,227` |
| Статы ИИ | `MaxSpeed` 5…7, `TurnSpeed` 2…4, `Health` 150…525 | `ab_Space.pas:234-242` |
| Команды | `team=0` — игрок, `team=1` — все ИИ; ИИ против ИИ не враждует | `ab_MainForm.pas:2303`, `ab_Ship.pas:43` |

### 2.2 Решение A9a

- **Игрок:** `team=0`, `ai_enabled=false`, `is_player=true`,
  `max_speed=11`, `turn_speed=3.3`, `mass=10`, `health=max_health=200`,
  `gravity_enabled=zone_damage_enabled=wall_collision_enabled=true`
  (как демо `srhd_vita_slice.cpp:2520-2533`). `collision_radius=6`,
  `zone_radius=5.4` — текущие дефолты `world.hpp:34-35`; нативные радиусы
  от `VisualDiameter` отложены в A9b.
- **ИИ:** фиксировано `ai_ship_count=3`; `team=1`, `ai_enabled=true`,
  `is_player=false`, `max_speed=6`, `turn_speed=2.5`, `mass=10`,
  `health=max_health=200`, те же флаги и радиусы. Это попадает в нативные
  диапазоны `ab_Space.pas:239-242`, но не воспроизводит `PopulateObjects`.
- **Оружие:** и игроку, и каждому ИИ — один слот A8
  `initialize_weapon(weapons[0], 52)` (W03), `weapon_count=1`,
  `primary_weapon=0`, `last_primary_fire_tick=0`. Первый возможный выстрел —
  тик 30 (`docs/a8-arcade-weapons-impl-plan.md` §2.2).
- **Порядок:** `spawn_player()` первым, затем `populate_ai(3)`. Игрок —
  `ships_[0]`, `player_index_=0`; ИИ — индексы `1..3`. Порядок вставки
  сохраняется.
- **`spawn_player` при повторном вызове** возвращает `false` и не добавляет
  второго игрока.
- **`populate_ai(0)`** возвращает 0 и ничего не добавляет. Если зон `Kind=0`
  нет, `populate_ai` создаёт 0 кораблей и пишет лог; fallback «любая зона»
  для ИИ не применяется, чтобы не спавнить врагов в exit-зонах.

### 2.3 Детерминированный RNG

RNG — только внутри `World`, без глобального `Random`:

```cpp
std::uint32_t World::rng_next() noexcept {
  std::uint32_t x = rng_state_;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  rng_state_ = x;
  return x;
}

double World::rng_unit() noexcept {
  return static_cast<double>(rng_next() >> 8) * (1.0 / 16777216.0); // [0,1)
}

int World::rng_range(int min, int max) noexcept { // включительно
  const std::uint32_t span = static_cast<std::uint32_t>(max - min + 1);
  return min + static_cast<int>(rng_unit() * span);
}
```

Конструктор: `rng_state_ = config.seed != 0 ? config.seed : 0x9E3779B9u`.
Порядок потребления RNG фиксирован:

1. игрок: индекс зоны `Kind=1` (`rng_range(0,count-1)`), bearing
   (`rng_range(0,360)`), дуга (`rng_unit()`);
2. каждый ИИ в порядке `0..count-1`: индекс зоны `Kind=0`, bearing, дуга.

Для `seed=1` первые значения: `rng_next()=0x00042021`,
`rng_range(0,360)=0`, затем `rng_unit()≈0.015747428`. Это можно закрепить
тестом, но основной тест — совпадение двух миров с одним seed.

### 2.4 Выбор зоны и позиция

```text
spawn_player:
  candidates = зоны kind==1
  fallback1  = candidates.empty(); if empty: candidates = зоны kind==0
  fallback2  = candidates.empty(); if empty: candidates = все зоны
  if candidates.empty():
      state = {longitude=0, polar=90, bearing=0}; лог "no zones"
  else:
      zone = candidates[rng_range(0, candidates.size()-1)]
      state = random_position(zone)

populate_ai(count):
  for i in 0..count-1:
      candidates = зоны kind==0
      if candidates.empty(): лог; break
      zone = candidates[rng_range(0, candidates.size()-1)]
      ship.state = random_position(zone)
```

`random_position(zone)` — точный порт `ab_Zone_RandomPosition`
(`ab_Zone.pas:463-465`):

```text
R_zone = pi * config_.sphere_radius * zone.radius_degrees / 180
bearing = rng_range(0, 360)                    // 361 значение, как натив
arc     = rng_unit() * R_zone / 2 + R_zone / 4
seed    = {zone.longitude, zone.polar_angle, bearing}
return advance_along_bearing(seed, bearing, arc, config_.sphere_radius)
```

`advance_along_bearing` (`sph.cpp:133-142`) при `seed.bearing=travel_bearing`
возвращает `state.bearing=bearing`, как нативный
`AdvanceSphericalStateOnCurrentSphere`. Важно: `Zone.Radius` — длина дуги,
а не градусы (`ab_Zone.pas:174`); в формулу идёт `radius_degrees`.

Fallback-ветки обязаны логироваться, чтобы битая карта не маскировалась.

## 3. `ai_think`: цель, сближение, обход, огонь

### 3.1 Выбор цели

Каждый тик, после `advance` кораблей и обновления `alive`:

```text
best = -1; best_dist = 1e20
for j in 0..ships_.size()-1:
    if j == self or !ships_[j].alive: continue
    if ships_[j].team == self.team: continue
    d = spherical_distance(self.state, ships_[j].state, R)
    if d < best_dist: best_dist = d; best = j
ai.target = best
```

Это `FindNearestEnemy` (`ab_Ship.pas:277-298`): `Health >= 1`, команда
отличается. Невидимость/`RevealTicks` в A9a не моделируются. В отличие от
натива, который хранит цель до её смерти (`ab_ShipAI.pas:416-419`), A9a
пересчитывает ближайшего врага каждый тик — детерминированно и проще для
тестов.

Если цели нет: `thrust=0`, `turn_input=0`, `ai.target=-1`, выход. ИИ не
атакует ИИ (у всех `team=1`), поэтому после смерти игрока AI просто
останавливается.

### 3.2 Пеленг, дистанция, `path_clear`

```text
ai.target_absolute_bearing = bearing_to(self.state, target.state)
ai.target_bearing_delta = heading_difference(self.state.bearing,
                                             ai.target_absolute_bearing)
ai.target_distance = spherical_distance(self.state, target.state, R)
ai.path_clear = ai.target_distance <
                stop_line_clearance(self.state, ai.target_absolute_bearing)
```

- `bearing_to` — `sph.cpp:65-87`; `heading_difference` — `sph.cpp:33-43`;
  `spherical_distance` — `sph.cpp:52-63`.
- `clearance` — `forward` из `get_stop_line_distances` (§1.3), луч идёт по
  **абсолютному** пеленгу на цель, как в `ab_ShipAI.pas:428-430`.
- Сравнение строгое `<` (`ab_ShipAI.pas:430`); при отсутствии линий
  `1e20`, поэтому `path_clear=true`.

### 3.3 `follow_direct_destination`

Нативное правило (`ab_ShipAI.pas:678-686`):

```text
if path_clear:
    turn_input = target_bearing_delta
    if |delta| < 45:
        thrust = remap_clamped(|delta|, 0, 45, 2.5, 0)
    else:
        thrust = 0
```

`turn_input` передаётся сырым; `update_state` клампит его до
`±turn_speed*turn_speed_scale` (`world.cpp:16-23`), как нативный
`SetTurnInput` (`ab_Ship.pas:355-360`). `remap_clamped` — `sph.cpp:45-50`.

**A9a D1 (отклонение).** Маршрутов `FollowRoute` в A9a нет. Чтобы ИИ не
замирал, если цель за линией, функция применяется всегда, но при
`!path_clear` тяга ограничивается:

```text
turn_input = target_bearing_delta
thrust = |delta| < 45 ? remap_clamped(|delta|, 0, 45, 2.5, 0) : 0
if (!path_clear) thrust = min(thrust, 1.0)
```

A9b заменяет это на `FollowRoute`/`IsBlocked` (`ab_ShipAI.pas:720-761`).

### 3.4 `avoid_immediate_obstacle`

Нативные сенсоры (`ab_Ship.pas:779-797`):

- обновление раз в 4 тика (`ab_Ship.pas:783-785`);
- дистанции вперёд/назад для `0,+45,+90,+135` (`ab_Ship.pas:787-790`);
  `ObstacleLevels[0]` — вперёд, `[1]` — +45 (вправо), `[7]` — назад от
  +135, то есть −45 (влево);
- `InnerAvoidanceDistance = 60` (`ab_Ship.pas:774`);
- уровень 3 — `distance <= 60` (`ab_Ship.pas:791-795`);
- реакция только при `Thrust > 0` и уровне 3 у `[0],[1],[7]`
  (`ab_ShipAI.pas:691-697`).

A9a использует непрерывные дистанции вместо уровней, но сохраняет порог и
знак:

```text
clear_forward = stop_line_clearance(state, bearing)
clear_right   = stop_line_clearance(state, bearing + 45)
clear_left    = stop_line_clearance(state, bearing - 45)
min_clear = min(clear_forward, clear_right, clear_left)

if (min_clear <= 60.0) mode = kAvoid
else if (mode == kAvoid && min_clear >= 80.0) mode = kApproach

if (mode == kAvoid && thrust > 0):
    if (clear_right > clear_left)      turn_input = +100
    else if (clear_left > clear_right) turn_input = -100
    // равенство: turn_input не меняется (как натив при равных уровнях)
```

Отклонения A9a:

- запрос сенсоров каждый тик, а не раз в 4 тика (`ab_Ship.pas:783-785`);
- уровни заменены расстояниями; при равенстве расстояний поворот не
  меняется;
- гистерезис `60/80` — A9a-добавка; натив гистерезиса не имеет. Он нужен,
  чтобы ИИ не дёргался на границе.

### 3.5 Огонь ИИ

Нативное условие (`ab_ShipAI.pas:632-656`): для каждого врага, при
`PrimaryWeapon >= 0` и `Abs(BearingDeltaDegrees) < 5`, с исключением
`WeaponsRestrictedWhileCruising = [1,2,6,8]`: нельзя стрелять, если
`Thrust > 1.25` и `Abs(TurnInput) < 0.01`. W03 имеет `Kind=2`, поэтому
условие сохраняется:

```text
if primary_weapon >= 0
   && |target_bearing_delta| < 5.0
   && (thrust <= 1.25 || |turn_input| >= 0.01)
   && can_fire_weapon(self, primary_weapon, tick_):
     request_fire_primary(index)
```

`can_fire_weapon` и `request_fire_primary` — A8. Запрос попадает в
`fire_requests_` и обрабатывается в `run_tick` после `ai_think` (§1.4).
Игрок стреляет по `CROSS` тем же `request_fire_primary(player_index_)` в
`apply_player_input`.

## 4. Цель: state machine, победа, поражение, приоритет

### 4.1 Состояния

```cpp
enum class ObjectiveState { kActive, kVictory, kReachedExit, kDefeat };
```

`objective_` — latch: после `kVictory`/`kReachedExit`/`kDefeat` переходов
больше нет. `defeat_started_` и `defeat_ticks_left_` живут отдельно, потому
что во время countdown состояние ещё `kActive`.

### 4.2 Выход в `Kind=2..4`

Натив: после `Advance`, если игрок жив, `InsideCurrentZone` и
`CurrentZone.Kind in [2..4]`, запускается переход/выход
(`ab_MainForm.pas:2791-2795`). `InsideCurrentZone` — результат
`ab_Zone_FindContainingOrNearest`, условие `Distance < Zone.Radius`
(`ab_Zone.pas:470-498`), где `Zone.Radius` — длина дуги
(`ab_Zone.pas:174`).

A9a:

```text
player_alive = player.health > 0
inside = any(zone.kind in {2,3,4}
             && spherical_distance(player.state, zone, R)
                < pi * R * zone.radius_degrees / 180)
if player_alive && inside && objective == kActive:
    objective = kReachedExit
```

Строгое `<`, как в нативе. Событие латчится; повторный тик внутри зоны
ничего не меняет. Реальный `BeginMapTransition`/повторный спавн — A9b.

### 4.3 Победа

Натив: `TabShip.Destroy` ищет в `PlayerArcadeShip.Enemies` живой
`TabShipAI`; если не нашёл — `StopThrust`, `SetTurnInput(0)`,
`ArcadeEnemiesDefeated=True` (`ab_Ship.pas:157-181`). Проверка не требует,
чтобы игрок был жив.

A9a:

```text
if no alive ship with team != player.team:
    objective = kVictory
    player.thrust = 0
    player.turn_input = 0
```

`hostiles_alive()` считает только `alive` и `team != player.team`. Стены не
моделируются, поэтому срез здоровья стен не нужен.

### 4.4 Поражение

Натив: `DefeatCountdownTicks=150` при входе в бой
(`ab_MainForm.pas:370`); когда игрок мёртв, счётчик уменьшается каждый тик,
на `<=0` записывается поражение (`ab_MainForm.pas:2511-2537`). До нуля
игрок ещё видит бой.

A9a:

```text
if player.health <= 0:
    if !defeat_started:
        defeat_started = true
        defeat_ticks_left = 150
    if defeat_ticks_left > 0:
        --defeat_ticks_left
    if defeat_ticks_left <= 0:
        objective = kDefeat
```

Состояние остаётся `kActive` все 150 тиков, чтобы HUD/маркеры работали.
После `kDefeat` ввод и `ai_think` игнорируются; физика может тикать для
визуала.

### 4.5 Порядок и приоритет (детерминированно)

`update_objective` вызывается после `advance_projectile` и до
`refresh_alive_flags/sweep_removed`:

1. если `hostiles_alive() == 0` → `kVictory`;
2. иначе если `player.health <= 0` → старт/продолжение countdown; при
   `defeat_ticks_left <= 0` → `kDefeat`;
3. иначе если игрок жив и внутри `Kind=2..4` → `kReachedExit`.

Приоритет 1→3 отражает натив: победа ловится в `Destroy` во время
`Advance` (`ab_Ship.pas:157-181`), а exit-триггер требует `Health > 0`
(`ab_MainForm.pas:2791-2792`). Случаи:

- «игрок и последний враг погибли в один тик» → `kVictory`;
- «все враги мертвы» и «игрок в `Kind=2..4`» → `kVictory`;
- «игрок мёртв» и «игрок в `Kind=2..4`» → поражение/countdown, не exit.

## 5. Камера, маркеры, HUD

### 5.1 `ArcadeCamera` (только слайс)

Камера живёт в `port/cpp/tools/srhd_vita_slice.cpp` в anonymous namespace,
не в `srhd_game_arcade`:

```cpp
struct ArcadeCamera {
  double longitude_deg = 0.0;
  double polar_deg = 90.0;
  double bearing_deg = 0.0;
  double sphere_radius = 1000.0;
  double camera_distance = 2300.0;
  double fov_deg = 88.0;
  double projection_scale = 960.0;
  double viewport_width = 960.0;
  double viewport_height = 544.0;

  bool project(double lon_deg, double polar_deg, double radius,
               double& x, double& y, double& depth, bool& front) const;
};
```

Константы — ровно текущие и нативные:

| Параметр | Значение | Источник |
|---|---|---|
| `sphere_radius` | `map.sphere_radius>0 ? map.sphere_radius : 1000` | `srhd_vita_slice.cpp:2405-2407` |
| `camera_distance` | `R + 1300` (=2300) | `ab_Global.pas:96-97`, `srhd_vita_slice.cpp:2408` |
| `near` | `D - R - 100` | `ab_Global.pas:318`, `srhd_vita_slice.cpp:2409` |
| `far` | `D + R + 100` | `ab_Global.pas:319`, `srhd_vita_slice.cpp:2410` |
| `fov` | `88°` | `ab_Global.pas:99`, `srhd_vita_slice.cpp:2411` |
| `scale` | `960` | `srhd_vita_slice.cpp:2412` |
| center | `(480,272)` | `srhd_vita_slice.cpp:2431-2432` |

Формула — свёрнутая A4 §2.2, View + roll в view-space:

```text
p  = spherical_to_vector(lon, polar, radius)
c  = spherical_to_vector(lon_v, polar_v, 1)
f  = -c
uh = spherical_to_vector(lon_v, polar_v + 90, 1)
r  = normalize(cross(uh, f))
u  = normalize(cross(f, r))
xv = dot(p,r); yv = dot(p,u); zv = D - dot(p,c)
b  = radians(bearing_v)
xr =  cos(b)*xv + sin(b)*yv
yr = -sin(b)*xv + cos(b)*yv
k  = scale * cot(radians(fov)/2)
depth = (zv - near) / (zv * (1 - near/far))
front = depth < horizon_depth
x = 480 + k*xr/zv
y = 272 - k*yr/zv
```

`horizon_depth` — `ab_Global.pas:309-335` / A4 §6.4; для `R=1000,D=2300`
это `0.551176097`. Для маркеров `visible = finite(zv) && zv>near &&
zv<=far && front`; точка за горизонтом/на задней полусфере не рисуется.
Для карты A9a сохраняет текущий тест `wz < 0`
(`srhd_vita_slice.cpp:2422-2428`), чтобы не менять существующий кадр.

Golden-тест: при канонической камере (`lon=0,polar=90,bearing=0`) новый
`project` обязан совпасть с текущей формулой `srhd_vita_slice.cpp:2413-2434`
на таблице `docs/a4-arcade-projection-design.md` §6.2 (`max|Δ| < 1e-6`);
игрок `Sph(0,90,R)` → `(480,272)`.

### 5.2 Follow/каноническая камера

- после спавна `view = player.state; view.bearing = 0`
  (`ab_MainForm.pas:2414-2415`);
- `bool camera_follow = true` — флаг слайса. При follow каждый тик
  `view.longitude/polar = player.state.longitude/polar`, `view.bearing = 0`;
  сглаживание `CameraFollowStep=14` (`ab_Global.pas:100`,
  `ab_MainForm.pas:2819-2834`) — A9b, в A9a камера snapping;
- при `camera_follow=false` — каноническая камера `(0,90,0)`, как текущий
  слайс; это golden/debug-путь и fallback, если перепроекция карты не
  уложится в бюджет;
- переход `D=21000→2300` (`ab_Global.pas:98`) не нужен: A9a сразу стартует
  с `D=R+1300`.

### 5.3 Маркеры

Для каждого `ship.alive` (включая игрока):

```text
project(ship.state.lon, ship.state.polar, R, x, y, depth, front)
if !visible: continue
```

- игрок — 5×5 px, цвет `{255,220,80,255}`;
- ИИ — 4×4 px, цвет `{255,80,80,255}`;
- рисовать после карты; игрок при follow всегда в `(480,272)`;
- offscreen-стрелки, подписи, спрайты `GAI` — A9b.

Реализация: две текстуры 8×8 (игрок/враг) загружаются один раз, в кадре
вызывается `renderer.draw(texture, x-2, y-2, w, h)` как для
`art_texture`/`button_art` (`srhd_vita_slice.cpp:2698-2705`).

### 5.4 HUD

- HP: текст `HP 200/200`, полоса 120×8 px
  (`srhd::ui::draw_text`/`fill_rect`, `srhd_vita_slice.cpp:2232,2254`);
- цели: `HOSTILES 3`; при `kVictory` — `VICTORY`, при `kReachedExit` —
  `EXIT REACHED`, при `kDefeat` — `DEFEAT`;
- HUD — отдельная текстура `240×48`, перерисовывается только при изменении
  `health`, `hostiles_alive()` или `ObjectiveState`; маркеры рисуются каждый
  кадр отдельными текстурами;
- порядок: `ui_texture` (карта+UI) → маркеры → HUD. HUD читает только
  `World::{ships,objective,hostiles_alive,tick}`; `srhd_game_arcade` не
  зависит от `srhd::ui`/`srhd::render`.

### 5.5 Ввод и fixed-step в слайсе

- `bool arcade_active`; `SELECT` переключает режим. При `arcade_active`
  D-pad управляет кораблём, `CROSS` — огонь, `SQUARE` — тормоз; меню-D-pad и
  click-обработку `CROSS` на это время не применять
  (`srhd_vita_slice.cpp:2593-2626`).
- `InputState` собирается из `pad.buttons` каждый кадр:
  `UP/DOWN/SQUARE/LEFT/RIGHT/CROSS` (`srhd_vita_slice.cpp:2568-2601`).
- `apply_player_input` (начало тика, как `ab_MainForm.pas:2744-2766`):
  `thrust=2.5` (`ab_Ship.pas:362-366`), `reverse=-1.8`
  (`ab_Ship.pas:376-380`), иначе `thrust=0` (`ab_Ship.pas:369-373`);
  `turn_left → -100`, `turn_right → +100`, иначе `0`; `CROSS →
  request_fire_primary(player_index_)`. Если `player.health<=0` или
  `objective!=kActive`, ввод игнорируется и `thrust=turn_input=0`.
- `brake(Ship&)` — порт `TabObject.ChangeSpeed(-1)` (`ab_Object.pas:182-192`):
  `speed=|v|`; если `speed=0` — no-op; `angle=atan2(vx,-vy)`;
  `speed=max(0,speed-1)`; `vx=sin(angle)*speed`, `vy=-cos(angle)*speed`.
- Аккумулятор: нативный тик 20 мс (`ab_MainForm.pas:590`). В цикле кадров:

```text
accum += frame_interval_us; if (accum > 60000) accum = 60000;
int steps = 0;
while (accum >= 20000 && steps < 3) {
    world->step(input);
    accum -= 20000;
    ++steps;
}
```

Не более 3 шагов на кадр защищает от спирали смерти; удержание кнопки
сохраняется между тиками.

### 5.6 Замена демо-кода загрузки

Блок `srhd_vita_slice.cpp:2512-2549` (один корабль, 10 тиков) заменить на:

```cpp
std::optional<srhd::game::arcade::World> arcade_world;
// после parse_arcade_map(...)
WorldConfig wc;
wc.sphere_radius = arcade_map.sphere_radius > 0.0f
                       ? arcade_map.sphere_radius : 1000.0;
wc.seed = 1;
arcade_world.emplace(wc);
arcade_world->set_map(arcade_map);
arcade_world->spawn_player();
arcade_world->populate_ai(wc.ai_ship_count);
log_printf("arcade spawn: seed %u player %d ai %d",
           wc.seed, arcade_world->player_index(),
           arcade_world->hostiles_alive());
```

`world` и `arcade_map` должны пережить блок загрузки: объявить
`std::optional<World>`/`ArcadeMap` в области видимости цикла кадров. Карта
рисуется либо один раз (canonical), либо перепроецируется каждый тик
(follow). Для follow вынести `project`/`draw_line`/`render_map` из
load-блока в отдельную функцию, принимающую `ArcadeCamera`; базу UI
(`screen_bases[2]`) скопировать один раз в `arcade_ui_base`, каждый тик:
`Image frame = arcade_ui_base; render_map(frame, arcade_map, camera);`
`. Это главный риск производительности (§9 Q3).

## 6. Детерминированные тесты A9a

Новый `port/cpp/tests/game/arcade/loop_tests.cpp`; CMake — рядом с
`arcade_world_tests` (`CMakeLists.txt:437-440`). Все миры — с явным seed,
без GOG-файлов; `step` не читает время. `S` — `SphericalState`.

### 6.1 Спавн

| # | Сценарий | Ожидание |
|---|---|---|
| S1 | карта с зонами `Kind=1,0` | игрок в зоне `Kind=1`; `team=0`, `is_player`, `player_index=0` |
| S2 | карта только с `Kind=0` | игрок в `Kind=0`, лог fallback |
| S3 | карта без зон | игрок в `S(0,90,0)`, без падения |
| S4 | 3 ИИ | `ships_.size()==4`, ИИ `team=1`, `ai_enabled`; игрок `team=0` |
| S5 | позиции | `spherical_distance(ship, zone, R) <= zone_radius + 1e-9` |
| S6 | два мира, `seed=1` | побитово равные `state` после спавна |
| S7 | `seed=1` и `seed=2` | `state` различаются |
| S8 | `populate_ai(0)` | 0 новых кораблей |
| S9 | повторный `spawn_player` | `false`, второй игрок не создан |
| S10 | нет `Kind=0` | `populate_ai(3)==0`, нет исключения |

### 6.2 ИИ

| # | Сценарий | Ожидание |
|---|---|---|
| A1 | два врага на разных дистанциях | `ai.target` — ближайший живой |
| A2 | убить цель, шаг | выбирается следующий живой враг |
| A3 | `delta=0`, `path_clear=true` | `thrust=2.5`, `turn_input≈0` |
| A4 | `|delta|=45` | `thrust=0` (граница remap) |
| A5 | `|delta|=90` | `thrust=0` |
| A6 | `turn_input=100`, `turn_speed=2.5` | после `step` `bearing` изменился не более чем на 2.5° |
| A7 | линия на 50 впереди, `thrust>0` | `mode=kAvoid`, знак поворота — в сторону большего `clear_*` |
| A8 | линия на 61 | `mode` остаётся `kApproach` |
| A9 | `kAvoid`, препятствие на 70 | `kAvoid` сохраняется |
| A10 | `kAvoid`, препятствие на 81 | `kApproach` |
| A11 | задержка 1 тик | после `spawn` первый `step` не меняет `velocity` ИИ от его нового решения; решение применяется на следующем тике |
| A12 | линия между ИИ и целью | `path_clear=false`, тяга не больше 1.0 (A9a D1) |
| A13 | W03 на прямой, `|delta|<5` | `request_fire_primary` попал в очередь, снаряд создан A8 |

### 6.3 Цель/победа/поражение

| # | Сценарий | Ожидание |
|---|---|---|
| O1 | игрок входит в `Kind=2` | `kReachedExit` ровно один раз; повторный тик внутри зоны не меняет |
| O2 | последний ИИ `health=0` | `kVictory`; `player.thrust=turn_input=0` |
| O3 | `player.health=0` | `defeat_started=true`, 149 тиков `kActive`; на 150-м `kDefeat` |
| O4 | игрок и последний ИИ мертвы в один тик | `kVictory` |
| O5 | игрок мёртв и внутри `Kind=2..4` | не `kReachedExit`; идёт countdown |
| O6 | все враги мертвы и игрок в `Kind=2..4` | `kVictory` |
| O7 | ИИ-ИИ | ИИ не выбирают друг друга целью (обе `team=1`) |

### 6.4 Камера/HUD (host, без GPU)

| # | Сценарий | Ожидание |
|---|---|---|
| C1 | canonical `lon=0,polar=90,bearing=0` | `project` совпадает с `srhd_vita_slice.cpp:2413-2434` на A4 §6.2; `max|Δ|<1e-6` |
| C2 | `Sph(0,90,R)` | `(480,272)`, `front=true` |
| C3 | follow `view=player.state` | игрок в `(480,272)`; ближайший ИИ `front=true` |
| C4 | точка за горизонтом | `visible=false` |
| C5 | `hostiles_alive` после смерти ИИ | HUD-снимок уменьшает `HOSTILES` |
| C6 | `health` после урона | HUD-снимок меняет `HP` |

### 6.5 Детерминизм/устойчивость

- 1000 тиков фиксированного `InputState` («вперёд и влево») с одним seed —
  хеш `(state, velocity, health, objective, tick)` совпадает у двух миров.
- 10 000 тиков случайных входов — все координаты конечны, нет `NaN/Inf`.
- 100 ИИ × 10 000 тиков — в горячем цикле нет аллокаций (`ai_` выделен на
  спавне; `sweep_removed` удаляет только снаряды).
- A5/A6/A8 тесты (`arcade_world_tests`, `arcade_collision_tests`,
  `arcade_map_tests`, `weapon_tests`) не меняются и проходят.

### 6.6 Команды и acceptance-логи

```sh
cmake -S port/cpp -B /tmp/srhd-a9a-build
cmake --build /tmp/srhd-a9a-build
ctest --test-dir /tmp/srhd-a9a-build -R arcade --output-on-failure
```

Срез — через Vita3K по `docs/vita3k-slice-test.md`; журнал приложения —
`ux0:data/srhd/srhd-slice.log`. Обязательные строки:

```text
arcade map: version ... points ... lines ... zones ... links ... polys ...
arcade spawn: seed 1 player 0 ai 3
arcade camera: lon <int> polar <int> bearing 0 D 2300
arcade world: tick <n> lon <int> polar <int> speed <int> hp <int> hostiles <n> objective <0..3>
arcade render: lines <n> polys <n> markers <n>
arcade hud: hp <n>/<max> hostiles <n> state ACTIVE|VICTORY|EXIT|DEFEAT
arcade objective: VICTORY tick <n>
arcade loop: ticks <n> terminal <0..3>
```

Acceptance A9a:

1. `arcade_world_tests`/`arcade_collision_tests`/`arcade_map_tests`/
   `arcade_weapon_tests` и новый `arcade_loop_tests` зелёные;
2. спавн даёт ровно 1 игрока + 3 ИИ, `HOSTILES 3`;
3. ИИ сближается, стреляет W03, объезжает линию на 50 и не застревает;
4. `kReachedExit`/`kVictory`/`kDefeat` срабатывают по §4.5 и видны в HUD;
5. маркеры игрока/ИИ проецируются камерой; игрок в центре при follow;
6. журнал не содержит `NaN`, `error`, повторного `spawn_player`;
7. ASan/UBSan-сборка без ошибок; предупреждения `-Wall -Wextra -Wpedantic`
   нулевые.

## 7. Что A9a не делает

- не реализует оружие/снаряды — это A8; A9a только просит
  `request_fire_primary`, проверяет `can_fire_weapon` и читает
  `projectiles()`;
- не удаляет корабли из `ships_` (индексы A8), только `alive=false`;
- не реализует `FollowRoute`, `IsBlocked`, `ScoreApproach/CloseEvasion/
  Flanking/ReverseTurn/FollowReverse` (`ab_ShipAI.pas:504-761`);
- не реализует невидимость, `RevealTicks`, retreat, damaged-zone avoidance,
  бонусы, `TabItem`;
- не реализует стены `Kind=5/6..8`, здоровье барьеров, `repel_overlaps`,
  отражение от stop-линий (отражение уже есть в `world.cpp:131-174`;
  A9a его не расширяет);
- не делает реальный `BeginMapTransition`/`BeginBattleExit`/повторный спавн
  по `Kind=2..4`;
- не делает сглаживание камеры `CameraFollowStep=14` и переход
  `D=21000→2300`;
- не рисует GAI-спрайты, хвосты, звук, offscreen-маркеры, подписи, палитры,
  `WorldImage`;
- не воспроизводит кампанийные статы (`Danger`, kill-count, tech-level,
  богатство, `GalaxyDifficultyTuning`).

## 8. A9b — после A9a

- `FollowRoute`/`IsBlocked` и маршруты по зонам (`ab_ShipAI.pas:720-761`);
- пять боевых манёвров и `Score*` (`ab_ShipAI.pas:504-551`);
- полное оружие W01–W18 и удаление ограничений A8-W03;
- стены/барьеры, `repel_overlaps`, отражение от stop-линий;
- реальный переход карты/выход из боя по `Kind=2..4`, повторный спавн;
- сглаживание камеры и переход `D=21000→2300`; профилирование
  перепроекции `13k` точек + `4.8k` линий;
- offscreen-стрелки/подписи, спрайты, звук, палитры, `WorldImage`;
- кампанийный `PopulateObjects` с `Danger`/kill-count/tech-level.

## 9. Открытые вопросы

1. **Зоны `2Stars.map`.** Есть ли в реальной карте `Kind=1`, `Kind=0` и
   `Kind=2..4` в нужном количестве? Без этого спавн/exit проверяются только
   на синтетике. Нужен прогон парсера на реальном `DATA/ABMap/2Stars.map`.
2. **Follow-камера в A9a.** Включать перепроекцию карты каждый тик сразу
   или оставить canonical по умолчанию, а follow включить после замера на
   Vita3K? План предлагает `camera_follow=true`, canonical — debug/fallback.
3. **A9a D1.** Ограничение тяги до 1.0 при `!path_clear` — достаточный
   обход без маршрутов, или лучше оставить нативную остановку и ждать A9b?
4. **Сенсоры 60/4 тика.** Оставить запрос каждый тик (план) или
   воспроизвести `NextObstacleScanTick = tick + 4`
   (`ab_Ship.pas:783-785`)?
5. **W03 и `WeaponsRestrictedWhileCruising`.** Сохранять нативное условие
   `(thrust <= 1.25 || |turn_input| >= 0.01)` для Kind=2 или упростить до
   «любой `|delta|<5`»? План сохраняет нативное.
6. **Радиусы кораблей.** Оставить `collision_radius=6`, `zone_radius=5.4`
   (текущие дефолты) или уже в A9a считать их от `VisualDiameter`, как
   `ab_Ship.pas:230-231`? План оставляет дефолты.
7. **Countdown.** 150 тиков включая тик смерти (план) или 150 тиков после
   него, как в нативном порядке `TimerTakt` (`ab_MainForm.pas:2511-2537`)?
8. **Удаление мёртвых.** A9a не удаляет корабли из-за индексов A8. Нужен
   ли отдельный `ObjectId` уже сейчас или это A9b?
9. **HUD-текстура.** Отдельная `240×48` поверх кадра (план) или встроить
   HUD в `screen_bases[2]` и перерисовывать только при изменении?
