# A9b6 — аркада: W02 (фазы) и W05 (TurnDelta/Disrupt) поверх W01

Планировочный документ (read-only): `port/cpp`, исходники, тесты и другие
документы не менялись; создан только этот файл. Задача — довести уже слитый
W01 (`Projectile::turn_speed`) до двух поведенческих семейств:

- **W02** — многофазный снаряд: `phase 0` полёт, `phase 1` взведён/перехват,
  `phase 2` взрыв (`ab_W02.pas:10-120`);
- **W05** — искривление `TurnDelta` и `Disrupt` при попадании
  (`ab_W05.pas:10-112`, `ab_Hit.pas:78-112,192-215`).

Документ продолжает `docs/a9b3-homing-weapons-plan.md` и
`docs/a9b3-homing-status.md`, но описывает **конкретные правки поверх текущего
кода** (`world.hpp:19-69`, `world.cpp:17-520`), а не общий рефакторинг из
A9b3. Веера W04/W05×7, таблица `ab_Weapon_Initialize`, бонусы, щит и
дружественный огонь остаются вне границ.

Исследование — по
`/home/ing156/projects/SRHDW-release-2025-10-13/source/arcade`
(`ab_W02.pas`, `ab_W05.pas`, `ab_Hit.pas`, `ab_W01.pas`, `ab_Object.pas`,
`ab_Ship.pas`, `ab_Global.pas`) и текущему порту.

Обозначения: `ab_W02.pas:91` — строка Pascal; `world.cpp:428` — строка порта.
Углы — градусы; курс (`bearing`) — по часовой стрелке от «вверх». Расстояния —
arc units на сфере радиуса 1000 (`ab_Global.pas:95`). `ArcadeTickCount`
инкрементируется **до** `UpdateState`/`Advance`; в порте это `++tick_` в начале
`World::step` (`world.cpp:507`). Один тик — 20 мс.

> **Метка.** `docs/a9b6-map-cache-offscreen-impl.md` уже использует A9b6.
> При сведении этот срез стоит пометить **A9b6b** (или A9b4c, см. Q1).

## 0. Краткий итог

| Вопрос | Решение |
|---|---|
| Идентификация снаряда | Добавить `Weapon::kind` и `Projectile::kind`; W01 по-прежнему выводится из `turn_speed > 0`, чтобы не сломать A8-тесты |
| W02 фазы | `phase=0` → `1` при `tick_ > arm_tick` (`launch+25`); `1` → `2` при попадании или `tick_ > expire_tick` (`launch+100`); урон только при попадании |
| W02 владелец | В фазе 0 владелец исключается; в фазе 1 **не** исключается (нативное поведение); в фазе 2 коллизии нет |
| W02 движение | Копировать скорость владельца, `thrust=1/max_speed=100`; при взведении обнулить скорость/тягу; при цели `<300` — мгновенный доворот, `thrust=2/max_speed=2`; без цели — стоп |
| W05 TurnDelta | `turn_delta = offset/5`; применять **после** шага тела, до коллизии: первый тик летит по исходному курсу |
| W05 попадание | `damage` — длительность `Disrupt`, HP всегда `-2`; владелец исключается всегда |
| Disrupt | `Ship::disrupt_until_tick`; при попадании `tick < until` — `until += amount`, иначе `until = tick + amount`; только при продлении игрок клампится 350 тиками |
| Замедление | Игрок `speed*0.7/turn*0.6`, остальные `0.5/0.4`; домножать на `movement_scale`, не затирать |
| Взрыв | `exploding` + `explode_ticks`; длительность задаётся `projectile_explosion_ticks`, урон наносится один раз |
| Тесты | Добавить сценарии в `tests/game/arcade/weapons_tests.cpp`; drag=0 для поведенческих проверок, порядок вставки кораблей фиксирован |

## 1. Исходное состояние: W01 и границы

### 1.1 Что уже есть

| Элемент | Текущее состояние | Ссылка |
|---|---|---|
| `Weapon` | `ammo`, `fire_interval_ticks`, `last_fire_tick`, `damage`, `projectile_speed`, `lifetime_ticks`, `turn_speed` | `world.hpp:19-27` |
| `Projectile` | `state`, `velocity_x/y`, `damage`, `source`, `turn_speed`, `expire_tick`, `active` | `world.hpp:31-40` |
| `Ship` | `speed_scale`, `turn_speed_scale`, `movement_scale`, `is_player`, `team`, `health` | `world.hpp:42-69` |
| `fire` | копирует `state`, задаёт скорость по курсу, ставит `expire_tick`, `turn_speed` | `world.cpp:192-218` |
| W01 | при `turn_speed>0` находит ближайшего живого врага команды, доворачивает не более `turn_speed`, пересчитывает скорость | `world.cpp:434-464` |
| Истечение | `tick_ >= expire_tick` → `active=false` без взрыва | `world.cpp:428-431` |
| Попадание | на чётных тиках, владелец всегда пропускается, `distance <= collision_radius + 3.0`, сразу `active=false` | `world.cpp:475-504` |
| Порядок тика | `++tick_ → update_ai → update_state → advance кораблей → advance снарядов → (чёт) hits+repel` | `world.cpp:506-520` |
| Disrupt | отсутствует; `speed_scale = movement_scale`, `turn_speed_scale = movement_scale` | `world.cpp:17-28` |

### 1.2 Чего не хватает для W02/W05

- у снаряда нет `kind`, фаз, `arm_tick`, тяги/массы/`max_speed`, взрыва;
- W01-ветка не является общим телом `TabObject.Advance`, поэтому W02/W05
  нельзя получить простым добавлением флагов;
- `resolve_projectile_hits` не умеет исключать владельца только в фазе 0 и не
  знает про `Disrupt`;
- `Ship::speed_scale/turn_speed_scale` затираются, а не домножаются на
  disrupt-множитель;
- у `World::fire` нет параметра `offset`, нужного для `TurnDelta`.

### 1.3 Границы среза

Входит: W02 (фазы, владелец, тяга/скорость, взрыв), W05 (одиночный
`TurnDelta`, `Disrupt`, замедление), детерминированные тесты.

Отложено: веера W05×7 и W04, таблица оружия 50..67, перезарядка/бонусы, щит
`*0.4`, дружественный огонь `/4`, автопилот, сложность, невидимость, стены,
зоны, снаряд-против-снаряда, точная длительность анимации взрыва.

## 2. W02 — многофазный снаряд

### 2.1 Данные, создание, запуск

Поля `TabW02` (`ab_W02.pas:10-16`):

| Поле | Смысл | Строка |
|---|---|---|
| `Damage` | урон | `ab_W02.pas:12` |
| `Phase` | `0` запуск, `1` взведён, `2` взрыв | `ab_W02.pas:14` |
| `ExpireTick` | абсолютный тик истечения | `ab_W02.pas:15` |
| `ArmTick` | абсолютный тик взведения | `ab_W02.pas:16` |

`TabW02.Create` (`ab_W02.pas:29-37`): `MaxSpeed = 100`, `Mass = 1`,
`Thrust = 1`, `CollisionRadius = 1`, `Collidable = False`; `Phase` остаётся
нулём по умолчанию.

`TabW02.Launch` (`ab_W02.pas:53-65`):

```text
SourceObject := Owner
Damage := Amount
State := Owner.State
Velocity := Owner.Velocity
ExpireTick := ArcadeTickCount + 100      // ab_W02.pas:59
ArmTick := ArcadeTickCount + 25          // ab_W02.pas:60
if Offset <> 0: State := AdvanceSphericalStateOnCurrentSphere(State, Offset)
```

Для нативного Kind 1 `Offset = 0` (`ab_W.pas:312-318`), поэтому боковой сдвиг в
этом срезе не нужен. Важно: скорость копируется у владельца, а не задаётся как
`bearing * projectile_speed` (`ab_W02.pas:58`).

### 2.2 Машина фаз

`TabW02.Advance` (`ab_W02.pas:69-120`); порядок веток обязателен:

```text
inherited Advance                                   // движение всегда, даже phase 2
Collision := nil
if Phase <> 2:
    Collision := FindCollision
    if (Phase = 0) and (Collision = SourceObject): Collision := nil

if (Collision <> nil) and (Phase <> 2):             // ab_W02.pas:83-90
    Collision.ApplyDamage(Damage, SourceObject, False)
    Phase := 2
else if (Phase = 0) and (ArcadeTickCount > ArmTick): // ab_W02.pas:91-96
    Phase := 1
    Velocity := (0, 0)
    Thrust := 0
else if (Phase = 1) and (ArcadeTickCount > ExpireTick): // ab_W02.pas:97-103
    Phase := 2                                      // без урона
else if (Phase = 1) and (SourceObject <> nil):      // ab_W02.pas:104-118
    Enemy := (SourceObject as TabShip).FindNearestEnemyWithBearing(Self, Bearing)
    if (Enemy <> nil) and (Bearing.Distance < 300):
        State.BearingDegrees := WrapHeadingDegrees(
            State.BearingDegrees + Bearing.BearingDeltaDegrees)  // без лимита
        Thrust := 2
        MaxSpeed := 2
    else:
        Velocity := (0, 0)
        Thrust := 0
else if Phase = 2:
    DeletionPending := Image.Finished
```

Ключевые следствия:

- попадание имеет приоритет над всеми переходами, включая взведение;
- `ArmTick` и `ExpireTick` строгие: на самом `ArmTick` снаряд ещё в фазе 0, на
  `ExpireTick` — ещё в фазе 1;
- при взведении скорость и тяга обнуляются, снаряд «зависает» в точке
  взведения (`ab_W02.pas:94-95`);
- в фазе 1 доворот **мгновенный**, на весь `BearingDeltaDegrees`, а не на
  `TurnSpeed` (`ab_W02.pas:109`);
- при цели `Thrust = 2`, `MaxSpeed = 2`; при потере цели скорость и тяга
  обнуляются, но `MaxSpeed` обратно не возвращается (остаётся 2);
- в фазе 2 `inherited Advance` продолжает двигать снаряд; тяга не обнуляется,
  поэтому остаточное движение/ускорение сохраняется (`ab_W02.pas:75,119`);
- удаление — по `Image.Finished` (`ab_W02.pas:119`), в headless-порте —
  `explode_ticks`.

### 2.3 Владелец по фазам

| Фаза | Владелец в коллизии | Поведение | Ссылка |
|---|---|---|---|
| 0 launch | исключается | если первым коллайдером оказался `SourceObject`, `Collision := nil` без поиска следующей цели | `ab_W02.pas:80-81` |
| 1 armed | **не** исключается | взведённая мина может нанести урон своему кораблю | `ab_W02.pas:80-81` |
| 2 explosion | коллизии нет вообще | `Phase <> 2` в проверке `FindCollision` и в ветке урона | `ab_W02.pas:78,83` |

Это не баг порта, а нативное поведение. Тест обязан зафиксировать оба случая
(§5, W2-4/W2-5).

### 2.4 Тяга, скорость, движение

| Событие | `velocity` | `thrust` | `max_speed` | Ссылка |
|---|---|---|---|---|
| `Create` | — | `1` | `100` | `ab_W02.pas:32-36` |
| `Launch` | `Owner.Velocity` | `1` | `100` | `ab_W02.pas:58` |
| `phase 0 → 1` (взведение) | `(0,0)` | `0` | `100` | `ab_W02.pas:94-95` |
| `phase 1`, цель `<300` | ускоряется телом | `2` | `2` | `ab_W02.pas:110-111` |
| `phase 1`, цели нет | `(0,0)` | `0` | `2` (если уже был поиск) | `ab_W02.pas:114-117` |
| `phase 2` | сохраняется | сохраняется | сохраняется | `ab_W02.pas:75` |

В порте для W02 нужен общий шаг тела (тяга/масса/сопротивление/кламп),
повторяющий `TabObject.Advance` (`ab_Object.pas:262-315`): тяга по курсу,
`force/mass`, кламп `max_speed`, drag через
`remap_clamped(speed, 0, max_speed, low_speed_drag, high_speed_drag)`,
`advance_and_travel_bearing`, пересчёт `velocity`. Существующие константы уже
есть в `WorldConfig` (`world.hpp:12-13`), дублировать формулы нельзя.
W01 и `kStraight` можно оставить на текущей постоянной скорости.

## 3. W05 — TurnDelta и Disrupt

### 3.1 Данные и запуск

Поля `TabW05` (`ab_W05.pas:10-19`): `Damage`, `Exploding`, `ExpireTick`,
`TurnDelta`.

`TabW05.Create` (`ab_W05.pas:32-41`): `MaxSpeed = 100`, `Mass = 1`,
`Thrust = 1.2`, `CollisionRadius = 1`, `Collidable = False`.

`TabW05.Launch` (`ab_W05.pas:65-86`):

```text
SourceObject := Owner
Damage := Amount
State := Owner.State
Velocity := Owner.Velocity
ExpireTick := ArcadeTickCount + 25          // ab_W05.pas:74
TurnDelta := Offset / 5                     // ab_W05.pas:75
if Offset <> 0: сдвиг вбок по bearing+90° на |Offset|, курс сохраняется
```

Нативный Kind 4 создаёт 7 снарядов с `Offset = -15..15`, то есть
`TurnDelta = -3..3` (`ab_W.pas:333-363`). Веер в этот срез не входит; одиночный
W05 должен принимать `offset`, чтобы проверить `TurnDelta`. Для тестов
достаточно `offset = 5` (`turn_delta = 1`).

### 3.2 Порядок применения TurnDelta

`TabW05.Advance` (`ab_W05.pas:90-112`):

```text
inherited Advance                                           // ab_W05.pas:94
State.BearingDegrees := WrapHeadingDegrees(State.BearingDegrees + TurnDelta)  // :95
if not Exploding:
    Collision := FindCollision
    if Collision = SourceObject: Collision := nil           // :100-101
if ((ArcadeTickCount > ExpireTick) or (Collision <> nil)) and not Exploding:  // :103
    if Collision <> nil: Collision.ApplyDamage(Damage, SourceObject, True)     // :105
    Exploding := True
else if Exploding:
    DeletionPending := Image.Finished                        // :111
```

Существенно:

- `TurnDelta` применяется **после** шага тела: первый тик снаряд летит по
  исходному курсу/скорости, искривление влияет на тягу со следующего тика;
- `TurnDelta` применяется **безусловно**, даже когда `Exploding`; на взрыв это
  не влияет, потому что коллизии при взрыве нет;
- владелец исключается **всегда**, как у W01 (`ab_W05.pas:100-101`);
- `ExpireTick = launch + 25`, взрыв строго `tick > ExpireTick`
  (`ab_W05.pas:74,103`); истечение урона не наносит;
- попадание передаёт `Disrupt = True` (`ab_W05.pas:105`) — единственное
  отличие урона W05 от W01.

### 3.3 Disrupt: HP −2, DisruptUntilTick, замедление

`TabHit.ApplyDamage` (`ab_Hit.pas:78-112`):

```text
if Disrupt:
    if ArcadeTickCount < DisruptUntilTick:
        Inc(DisruptUntilTick, Amount)
        if (PlayerArcadeShip = Self) and (DisruptUntilTick - ArcadeTickCount > 350):
            DisruptUntilTick := ArcadeTickCount + 350          // только при продлении
    else:
        DisruptUntilTick := ArcadeTickCount + Amount           // без клампа на первом попадании
    if not Invulnerable:
        Health := Max(0, Health - 2)                           // ab_Hit.pas:110
else:
    Health := Max(0, Health - Amount)
```

То есть `Damage` у W05 — **длительность Disrupt в тиках**, а не прямой урон:
HP всегда уменьшается на 2, `DisruptUntilTick` продлевается на `Amount` (или
выставляется `tick + Amount`). Кламп 350 применяется **только** в ветке
продления, когда `tick < until`; первое попадание с большим `Amount` может
дать остаток больше 350 (`ab_Hit.pas:103-109`).

Замедление — `TabHit.UpdateState` (`ab_Hit.pas:192-215`):

| Цель | `SpeedScale` | `TurnSpeedScale` | Ссылка |
|---|---:|---:|---|
| игрок под Disrupt | 0.7 | 0.6 | `ab_Hit.pas:197-201` |
| не игрок под Disrupt | 0.5 | 0.4 | `ab_Hit.pas:202-206` |
| вне Disrupt | 1.0 | 1.0 | `ab_Hit.pas:210-211` |

`TabShip.UpdateState` затем домножает масштабы на `MovementScale`
(`ab_Ship.pas:595-597`), а `TurnInput` применяет **до** `inherited UpdateState`
(`ab_Ship.pas:588-595`). Поэтому в порте:

- `update_state` должен по-прежнему применять `turn_input` в начале, используя
  масштабы прошлого тика (нативный однoтиковый лаг);
- затем выставлять `speed_scale = disrupt_speed * movement_scale` и
  `turn_speed_scale = disrupt_turn * movement_scale`, а не затирать их
  (`world.cpp:25-27`);
- попадание приходит в фазе снарядов, то есть замедление вступит в силу на
  следующем `update_state`, как и в нативе.

## 4. Предлагаемые поля и порядок тика

### 4.1 Поля

`ProjectileKind` и поля `Projectile` (добавить к `world.hpp:31-40`):

```cpp
enum class ProjectileKind : std::uint8_t {
  kStraight,  // текущий прямой снаряд
  kW01,       // homing, уже есть через turn_speed
  kW02,       // фазы
  kW05        // TurnDelta + Disrupt
};

struct Projectile {
  // существующие
  SphericalState state;
  double velocity_x = 0.0;
  double velocity_y = 0.0;
  double damage = 0.0;
  int source = -1;
  double turn_speed = 0.0;
  int expire_tick = 0;
  bool active = true;

  // новые
  ProjectileKind kind = ProjectileKind::kStraight;
  double mass = 1.0;
  double thrust = 0.0;
  double max_speed = 100.0;
  double collision_radius = 1.0;
  double distance_travelled = 0.0;
  bool exploding = false;
  int explode_ticks = 0;     // тиков после начала взрыва
  int phase = 0;             // W02: 0 launch, 1 armed, 2 explosion
  int arm_tick = 0;          // W02
  double turn_delta = 0.0;   // W05, градусы/тик
  bool disrupt = false;      // W05
};
```

`Weapon` (добавить к `world.hpp:19-27`):

```cpp
ProjectileKind kind = ProjectileKind::kStraight;
```

`Ship` (добавить к `world.hpp:42-69`):

```cpp
int disrupt_until_tick = 0;
```

`WorldConfig` (добавить к `world.hpp:10-17`):

```cpp
int projectile_explosion_ticks = 5;  // замена Image.Finished; см. Q4
```

### 4.2 `fire` и spawn по типу

Сохранить `World::fire` точкой входа, добавив необязательный `offset`:

```cpp
bool fire(int ship_index, double offset = 0.0);
```

Определение вида снаряда:

```cpp
ProjectileKind kind = weapon.kind;
if (kind == ProjectileKind::kStraight && weapon.turn_speed > 0.0) {
  kind = ProjectileKind::kW01;  // обратная совместимость с A8-тестами
}
```

Маппинг:

| `kind` | `ProjectileKind` | `velocity` | `thrust` | `max_speed` | `expire_tick` | фазы/искривление |
|---:|---|---|---:|---:|---|---|
| 1 | `kW02` | `ship.velocity` | 1.0 | 100 | `tick_ + 100` | `phase=0`, `arm_tick=tick_+25` |
| 4 | `kW05` | `ship.velocity` | 1.2 | 100 | `tick_ + 25` | `turn_delta=offset/5`, `disrupt=true` |
| 0 / `turn_speed>0` | `kW01` | текущий `bearing*speed` | — | — | `tick_ + 30` | `turn_speed=4` (сохранить) |
| иначе | `kStraight` | текущий `bearing*speed` | — | — | `tick_ + lifetime_ticks` | — |

Для W05 боковой сдвиг при `offset != 0` повторяет `ab_W05.pas:76-82` и
реализуется через `advance_along_bearing`:

```cpp
const double heading = wrap_heading(ship.state.bearing + 90.0);
projectile.state =
    advance_along_bearing(ship.state, heading, offset, config_.sphere_radius);
```

Для W02 смещение (если появится) — вдоль текущего курса:
`advance_along_bearing(ship.state, ship.state.bearing, offset, radius)`.

### 4.3 Вспомогательные функции

```cpp
void World::advance_projectile(Projectile& p);
void World::advance_projectile_body(Projectile& p);   // thrust/mass/drag/step
void World::advance_w02_phases(Projectile& p);        // arm/expire/seek
std::optional<std::size_t> World::find_projectile_hit(const Projectile& p) const;
void World::apply_projectile_damage(std::size_t index, const Projectile& p);
void World::begin_explosion(Projectile& p);
```

`advance_projectile_body` повторяет общую физику `TabObject.Advance`
(`ab_Object.pas:262-315`) без гравитации/зон/игрока:

```cpp
double force_x = 0.0, force_y = 0.0;
if (p.thrust != 0.0) {
  const double b = radians(p.state.bearing);
  force_x = std::sin(b) * p.thrust;
  force_y = -std::cos(b) * p.thrust;
}
p.velocity_x += force_x / p.mass;
p.velocity_y += force_y / p.mass;
double speed = std::hypot(p.velocity_x, p.velocity_y);
if (speed > p.max_speed) speed = p.max_speed;
const double drag = remap_clamped(speed, 0.0, p.max_speed,
                                  config_.low_speed_drag,
                                  config_.high_speed_drag);
speed = std::max(0.0, speed - drag);
// масштабировать velocity до speed, затем:
double travel = degrees(std::atan2(p.velocity_x, -p.velocity_y));
p.state = advance_and_travel_bearing(p.state, travel, speed,
                                     config_.sphere_radius);
p.distance_travelled += speed;
```

`begin_explosion`: `p.exploding = true; p.explode_ticks =
config_.projectile_explosion_ticks;` (в тике начала счётчик не уменьшается).

### 4.4 По-тиковый порядок

`World::step` меняется минимально (`world.cpp:506-520`):

```cpp
void World::step() {
  ++tick_;
  update_ai();                                     // может стрелять W02/W05
  for (Ship& ship : ships_) update_state(ship);    // Disrupt-масштабы
  for (Ship& ship : ships_) advance(ship);
  for (Projectile& p : projectiles_) advance_projectile(p);
  projectiles_.erase(std::remove_if(projectiles_.begin(), projectiles_.end(),
                                    [](const Projectile& p) { return !p.active; }),
                     projectiles_.end());
}
```

`advance_projectile`:

```text
if !active: return
if kStraight: текущая логика (движение + expire + hit на чётных) ; return
if kW01:      текущая homing-логика ; return

move = tick_ > p.expire_tick ? ... (ниже)
advance_projectile_body(p)                  // движение до фаз/поворота

if kW05:
    p.state.bearing = wrap_heading(p.state.bearing + p.turn_delta)  // после шага
    if p.exploding: tick_explosion(p) ; return
    hit = (tick_ & 1) ? nullopt : find_projectile_hit(p)
    if hit: apply_projectile_damage(*hit, p); begin_explosion(p); return
    if tick_ > p.expire_tick: begin_explosion(p)
    return

if kW02:
    if p.phase != 2:
        hit = (tick_ & 1) ? nullopt : find_projectile_hit(p)
        if hit:
            apply_projectile_damage(*hit, p)
            p.phase = 2
            begin_explosion(p)
            return
    if p.exploding: tick_explosion(p) ; return
    advance_w02_phases(p)
    return
```

`tick_explosion`:

```cpp
if (--p.explode_ticks <= 0) p.active = false;
```

Порядок внутри W02 строго как §2.2: попадание → `arm` → `expire` →
поиск/остановка. Порядок внутри W05 строго как §3.2: тело → `TurnDelta` →
попадание → `expire`.

### 4.5 Коллизия, владелец, урон

`find_projectile_hit`:

- проверять только на чётных тиках: `(tick_ & 1) != 0 → nullopt`
  (`ab_Object.pas:222-226`);
- перебирать корабли в порядке вставки, вернуть первого подходящего
  (`ab_Object.pas:227-235`);
- пропускать `health <= 0`, проверять
  `distance <= p.collision_radius + target.collision_radius`
  (`ab_Object.pas:196-214`); текущий `+3.0` (`world.cpp:490`) заменить суммой
  радиусов для новых видов;
- владелец:
  - `kW01`, `kW05`, `kStraight` — исключать всегда
    (`ab_W01.pas:100-103`, `ab_W05.pas:100-101`);
  - `kW02` — только `phase == 0` (`ab_W02.pas:80-81`);
- если первым коллайдером оказался владелец и он исключается — вернуть
  `nullopt` и **не искать** следующую цель (нативное «обнулить, а не
  пропустить», `ab_W01.pas:102-103`).

`apply_projectile_damage`:

```cpp
void World::apply_projectile_damage(std::size_t index, const Projectile& p) {
  Ship& target = ships_[index];
  if (target.health <= 0.0) return;
  if (p.disrupt) {
    const int amount = static_cast<int>(p.damage);
    if (tick_ < target.disrupt_until_tick) {
      target.disrupt_until_tick += amount;
      if (target.is_player &&
          target.disrupt_until_tick - tick_ > 350) {
        target.disrupt_until_tick = tick_ + 350;
      }
    } else {
      target.disrupt_until_tick = tick_ + amount;
    }
    target.health = std::max(0.0, target.health - 2.0);
  } else {
    target.health = std::max(0.0, target.health - p.damage);
  }
  if (target.health <= 0.0) kill_ship(static_cast<int>(index));
}
```

`update_state` (`world.cpp:17-28`) заменить строки 26-27 на:

```cpp
double disrupt_speed = 1.0;
double disrupt_turn = 1.0;
if (tick_ < ship.disrupt_until_tick) {
  disrupt_speed = ship.is_player ? 0.7 : 0.5;
  disrupt_turn = ship.is_player ? 0.6 : 0.4;
}
ship.speed_scale = disrupt_speed * ship.movement_scale;
ship.turn_speed_scale = disrupt_turn * ship.movement_scale;
```

Щит, дружественный огонь, автопилот, сложность и `DamageTakenScale` сюда не
входят (A9b5).

## 5. Детерминированные тесты и acceptance

### 5.1 Сценарии

Все тесты headless, без ассетов; `update_ai` не включается, цели и снаряды
ставятся вручную, порядок вставки фиксирован. Для поведенческих проверок
`low_speed_drag = high_speed_drag = 0`; отдельный golden-тест — с нативными
drag-константами.

| # | Сценарий | Ожидание |
|---|---|---|
| W2-1 | W02, шаги до `ArmTick`/`+1` | на `ArmTick` `phase=0`; на `ArmTick+1` `phase=1`, `velocity=0`, `thrust=0` |
| W2-2 | W02 Phase 0, владелец в радиусе | владелец игнорируется, `health` не меняется |
| W2-3 | W02 Phase 1, владелец в радиусе (чётный тик) | владельцу наносится урон, `phase=2` |
| W2-4 | W02 Phase 1, враг на `<300` | курс мгновенно равен целевому (не 4°), `thrust=2`, `max_speed=2` |
| W2-5 | W02 Phase 1, враг на `>300`/нет врага | снаряд стоит, `velocity=0`, `thrust=0` |
| W2-6 | W02, `tick == ExpireTick` / `+1` | на `ExpireTick` `phase=1`; на `+1` `phase=2`, урона нет |
| W5-1 | W05 `offset=5` (`turn_delta=1`) | первый шаг: позиция по исходному курсу, `bearing` ровно `+1°` |
| W5-2 | W05 `offset=0` | `bearing` не меняется |
| W5-3 | W05, `tick == ExpireTick` / `+1` | на `ExpireTick` не `exploding`; на `+1` `exploding`, урона нет |
| W5-4 | W05 попадание | `health -= 2`, `disrupt_until_tick = tick + damage` |
| W5-5 | W05 второе попадание до истечения | `disrupt_until_tick += damage`, HP ещё `-2` |
| W5-6 | W05 по игроку, повторное попадание с большим `damage` | остаток `disrupt_until_tick - tick <= 350` |
| W5-7 | замедление под Disrupt | игрок `0.7/0.6`, не игрок `0.5/0.4` × `movement_scale` |
| W5-8 | Disrupt истёк | `speed_scale = turn_speed_scale = movement_scale` |
| W5-9 | W05 владелец — первый коллайдер | попадания нет, урона нет, следующая цель не ищется |
| DET | два `World` с одинаковым сценарием | совпадают `tick`, число снарядов, `phase`, `bearing`, `health`, `disrupt_until_tick` (`<=1e-12`) |
| REG | `kStraight`/существующие `weapons_tests` | поведение прямого снаряда не изменилось |

Точные числа: для W05 в тесте удобно `weapon.damage = 20`; одно попадание
даёт `health 200 → 198`, `until = tick + 20`, второе до истечения — `196` и
`+20` к длительности. Для W5-6 первое попадание `damage=200` (без клампа),
второе до истечения `damage=400` → остаток клампится до 350. Нативные числа
Kind 4 (`Damage=1400`, на снаряд 200) — опциональный golden-тест.

### 5.2 Настройка тестов и допуски

- Снаряд W02/W05 после `fire` можно «закрепить»: `velocity=0`, `thrust=0`,
  `max_speed=0`, чтобы проверить фазы/владельца без дрейфа; это не меняет
  проверяемую логику.
- Для W2-4/W2-5 снаряд ставится на расстоянии `100` от врага (внутри `<300`)
  или `400` (снаружи); радиусы подобрать так, чтобы коллизии не было.
- W5-1: после `fire(0, 5)` выставить `velocity_x = 1, velocity_y = 0`,
  `thrust = 0`; после шага `longitude` выросла, `polar` не изменился, `bearing
  == 1` (допуск `1e-9`). Это доказывает, что `TurnDelta` применён после шага.
- W5-4/W5-5: второй снаряд добавляется в `world.projectiles()` вручную либо
  выстрелом с `fire_interval_ticks = 0`.
- W5-7: `movement_scale = 1`; проверять `speed_scale`/`turn_speed_scale`
  после следующего `step`, с учётом однoтикового лага.
- Порядок перебора целей — порядок вставки в `ships_`; при равной дистанции
  выбирается первый (`ab_Ship.pas:276-325`). Нельзя использовать нестабильные
  контейнеры.
- `velocity` в порте — `double`; для golden-тестов с нативным drag допуск
  `1e-3…1e-4`, для логики фаз/курса — `1e-9`.

### 5.3 Acceptance

Тесты считаются принятыми, если:

1. все сценарии W2-*, W5-*, DET, REG проходят в Release и ASan/UBSan;
2. `-Wall -Wextra -Wpedantic` остаются нулевыми;
3. W01-тест (`weapons_tests.cpp:59-78`) и прямые снаряды не регрессировали;
4. при наличии лог-хука в срезе печатаются строки в стиле A9b:

```text
arcade projectile: kind 1 source 0 expire 100 phase 1 exploding 0
arcade w02: arm 25 phase 1 thrust 2 max_speed 2 target 1 dist 100
arcade w05: turn_delta 1 bearing 1.0
arcade disrupt: target 1 until 22 health 198 speed_scale 0.5 turn_scale 0.4
```

### 5.4 Команды проверки

```sh
cmake -S port/cpp -B /tmp/srhd-a9b6-w02w05-build
cmake --build /tmp/srhd-a9b6-w02w05-build
ctest --test-dir /tmp/srhd-a9b6-w02w05-build --output-on-failure
```

Отдельно — ASan/UBSan-сборка.

## 6. Открытые вопросы

1. **Метка.** A9b6 уже занят кэшем карты (`a9b6-map-cache-offscreen-impl.md`).
   Переименовать этот срез в A9b6b/A9b4c или оставить имя файла как есть?
2. **Идентификация оружия.** Добавлять `Weapon::kind`/`ProjectileKind` (как в
   §4.1) или продолжать выводить W01 из `turn_speed`, а W02/W05 — из новых
   флагов? Нужен ли `kind` в публичном `Weapon` или только в `Projectile`?
3. **Веер W05.** Оставить в этом срезе один снаряд с `offset` или сразу
   подключить 7 снарядов (`ab_W.pas:333-363`)? Сейчас веер отложен.
4. **Длительность взрыва.** В нативе удаление по `Image.Finished`
   (`ab_W02.pas:119`, `ab_W05.pas:111`); фиксированного числа тиков нет. Какое
   `projectile_explosion_ticks` считать эталоном (5 — произвольная константа)?
5. **Модель движения.** Вводить общий `advance_projectile_body` для W02/W05
   (ближе к нативу, меняет скорость/тягу W05) или оставить постоянную скорость
   W01-стиля и моделировать только фазы/искривление? Первое точнее, но требует
   больше кода и golden-допусков.
6. **Строгое истечение.** Для W02/W05 нужно `tick_ > expire_tick`; у
   `kStraight` сейчас `tick_ >= expire_tick` (`world.cpp:428`). Оставить
   разную семантику по видам или унифицировать?
7. **Радиус коллизии.** Заменять `collision_radius + 3.0` (`world.cpp:490`) на
   сумму радиусов только для новых видов или для всех, включая `kStraight`?
8. **W02: владелец и остаточное движение.** Подтвердить, что в Phase 1 мина
   действительно может нанести урон своему кораблю, а в Phase 2 сохраняются
   скорость и тяга (`ab_W02.pas:80-81,75`).
9. **Disrupt-кламп.** Оставлять нативное поведение, где кламп 350 применяется
   только при продлении (`ab_Hit.pas:103-109`), или клампить любое попадание
   игрока? Первое точнее, но контринтуитивно для первого большого `Amount`.
