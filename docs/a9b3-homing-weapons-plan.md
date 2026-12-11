# A9b3 — аркада: самонаводящиеся и многофазные снаряды (W01/W02/W05)

Планировочный документ, не срез: `port/cpp`, тесты и другие документы не
менялись, коммитов нет. Новый файл — только этот. Документ продолжает линию
A6/A8 и подпункт «оружие» из `docs/a9b-arcade-extensions-plan.md` §4, но
описывает только три поведенческих семейства поверх уже существующего
прямого снаряда: **W01** (самонаведение), **W02** (фазы «полёт → взведён →
взрыв») и **W05** (искривление `TurnDelta` + `Disrupt`). Веера, полная
таблица оружия, бонусы и урон-модификаторы остаются за границей.

Исследование — по `SRHDW-release-2025-10-13/source/arcade`
(`ab_W.pas`, `ab_W01.pas`, `ab_W02.pas`, `ab_W05.pas`, `ab_Object.pas`,
`ab_Hit.pas`, `ab_Ship.pas`, `ab_Global.pas`, `ab_MainForm.pas`) и
существующему порту (`world.hpp`, `world.cpp`, `sph.hpp`, `weapons_tests.cpp`).

Обозначения: `ab_W01.pas:105` — строка Pascal; `world.cpp:337` — строка
порта. Углы — градусы; долгота `[0,360)`, полярный `0..180`; курс
(`bearing`) — по часовой стрелке от «вверх». Расстояния — arc units на сфере
радиуса `SphereRadius` (`ab_Global.pas:95`, по умолчанию 1000). Один тик —
20 мс (`ab_MainForm.pas:590`).

> **Метка.** В `docs/a9b-arcade-extensions-plan.md` A9b3 — это манёвры ИИ,
> а оружие — A9b4 (`a9b-arcade-extensions-plan.md:624,647`). Имя файла
> `a9b3-homing-weapons-plan.md` выбрано по запросу; при сведении планов
> подфазу оружия стоит переименовать в **A9b4a** (см. §6, Q1).

## 0. Текущее состояние порта и границы

Сейчас в `srhd_game_arcade` есть только прямой снаряд:

- `Projectile` — `state`, `velocity_x/y`, `damage`, `source`, `expire_tick`,
  `active` (`world.hpp:30-38`);
- `Weapon` — `ammo`, `fire_interval_ticks`, `last_fire_tick`, `damage`,
  `projectile_speed`, `lifetime_ticks` (`world.hpp:19-26`);
- `World::fire(index)` сразу создаёт снаряд, копирует `state` и задаёт
  скорость по курсу (`world.cpp:184-209`);
- `advance_projectiles` двигает снаряд с постоянной скоростью и гасит его при
  `tick_ >= expire_tick` (`world.cpp:337-356`);
- `resolve_projectile_hits` на чётных тиках ищет первую цель, всегда
  пропускает владельца и снимает `health` (`world.cpp:358-387`);
- порядок тика: `++tick_ → update_ai → update_state → advance кораблей →
  advance снарядов → (чётный) hits` (`world.cpp:389-402`).

Этого достаточно для W03-подобного поведения, но недостаточно для W01/W02/W05:
нет `kind`, тяги/массы/сопротивления у снаряда, фаз, доворота, `Disrupt` и
явного взрыва. План расширяет существующие `Projectile`/`World`, не вводя
отдельные классы снарядов и не меняя публичный `World::step()`.

| Входит в A9b3 | Отложено |
|---|---|
| `ProjectileKind` + W01 homing | веера W04/W05×7/W11–W15 |
| W02 arm/seek/expire | полная таблица `ab_Weapon_Initialize` 50..67 |
| W05 `turn_delta` + `Disrupt` | боезапас/перезарядка/бонусы/авто-смена |
| явный `explode_ticks` | щит, дружественный огонь, автопилот, сложность |
| по-снарядный `find_collision` | стены, зоны, sweep, снаряды против снарядов |
| детерминированные тесты | анимации, звук, трейлы, `GAI`-спрайты |

## 1. W01 — самонаведение

### 1.1 Данные и создание

Поля `TabW01` (`ab_W01.pas:10-20`):

| Поле | Смысл | Строка |
|---|---|---|
| `Damage` | урон | `ab_W01.pas:13` |
| `Exploding` | идёт взрыв | `ab_W01.pas:15` |
| `ExpireTick` | абсолютный тик истечения | `ab_W01.pas:18` |
| `TurnSpeed` | предел доворота, градусы/тик | `ab_W01.pas:19` |
| `ValueB0` | `500`, в этом семействе не используется | `ab_W01.pas:12,37` |

`TabW01.Create` (`ab_W01.pas:33-44`): `MaxSpeed = 100`, `TurnSpeed = 4`,
`Mass = 1`, `Thrust = 1.2`, `CollisionRadius = 1`, `Collidable = False`.

`TabW01.Launch` (`ab_W01.pas:68-88`):

```text
SourceObject := Owner
Damage := Amount
State := Owner.State
Velocity := Owner.Velocity
ExpireTick := ArcadeTickCount + 30
if Offset <> 0: сдвиг вбок по bearing+90°, курс сохраняется
```

Для Kind 0 `ab_Weapon_Fire` передаёт `Offset = 0` (`ab_W.pas:305-311`),
поэтому боковой сдвиг к W01 в этом срезе не относится.

### 1.2 Формула доворота

После `inherited Advance` и проверки коллизии, если снаряд не взрывается и
цели в этом тике нет, W01 доворачивает курс к ближайшему врагу владельца
(`ab_W01.pas:113-126`):

```text
Enemy := (SourceObject as TabShip).FindNearestEnemy(Self)
if Enemy <> nil:
    Bearing := BearingAndDistanceTo(Enemy)
    BearingDelta := clamp(Bearing.BearingDeltaDegrees, -TurnSpeed, +TurnSpeed)
    State.BearingDegrees := WrapHeadingDegrees(State.BearingDegrees + BearingDelta)
```

Существенные детали:

- `TurnSpeed = 4` — это **предел изменения курса за один тик**, а не скорость
  поворота вектора скорости. Меняется `State.BearingDegrees`; на следующем
  тике `TabObject.Advance` изменит тягу/направление (`ab_Object.pas:263-267`).
- `BearingDeltaDegrees` уже нормализован относительно текущего курса
  (`ab_Global.pas:258-281`), поэтому в C++ это
  `heading_difference(state.bearing, bearing_to(state, enemy.state))`.
- `FindNearestEnemy` выбирает минимальную дистанцию среди живых
  (`Health >= 1`) и видимых врагов (`ab_Ship.pas:276-299`); при равных
  дистанциях побеждает первый в списке `Enemies`.
- Ветка доворота выполняется только при `Collision = nil`
  (`ab_W01.pas:113`). Поскольку `FindCollision` на нечётных тиках всегда
  возвращает `nil` (`ab_Object.pas:222-226`), фактически доворот идёт каждый
  тик, когда нет попадания; на чётных тиках — только если попадания нет.
- Источник (`SourceObject`) исключается из коллизии вручную, и если
  `FindCollision` вернул именно владельца, результат обнуляется без поиска
  следующей цели (`ab_W01.pas:102-103`).

Оценка сходимости: при угле к цели больше 4° снаряд поворачивает ровно на 4°
за тик; при меньшем — на остаток. Это даёт монотонное (но не мгновенное)
наведение; ограничение по `TurnSpeed` не зависит от скорости снаряда.

### 1.3 Время жизни и взрыв

`ExpireTick = ArcadeTickCount + 30` в момент выстрела (`ab_W01.pas:77`).
Взрыв начинается при **строгом** `ArcadeTickCount > ExpireTick` **или** при
попадании (`ab_W01.pas:105-112`):

```text
if ((ArcadeTickCount > ExpireTick) or (Collision <> nil)) and not Exploding:
    if Collision <> nil: Collision.ApplyDamage(Damage, SourceObject, False)
    Exploding := True
    ... кадры взрыва ...
```

Следствия:

- на тике `ExpireTick` снаряд ещё жив; взрыв — на следующем;
- истечение не наносит урон (урон только при `Collision <> nil`);
- пока `Exploding`, коллизия и доворот не проверяются, но `inherited Advance`
  продолжает двигать снаряд (`ab_W01.pas:97`);
- удаление — `DeletionPending := Image.Finished` (`ab_W01.pas:128`), то есть
  длительность задаёт анимация. В headless-порте это заменяется явным
  `explode_ticks`/`projectile_explosion_ticks`.

## 2. W02 — многофазный снаряд (arm / seek / expire)

### 2.1 Данные, создание, запуск

Поля `TabW02` (`ab_W02.pas:10-16`): `Damage`, `Exploding`-эквивалента нет —
есть `Phase` (0 запуск, 1 взведён, 2 взрыв), `ExpireTick`, `ArmTick`.

`Create` (`ab_W02.pas:29-37`): `MaxSpeed = 100`, `Mass = 1`, `Thrust = 1`,
`CollisionRadius = 1`, `Collidable = False`.

`Launch` (`ab_W02.pas:53-65`):

```text
SourceObject := Owner
Damage := Amount
State := Owner.State
Velocity := Owner.Velocity
ExpireTick := ArcadeTickCount + 100
ArmTick := ArcadeTickCount + 25
Phase := 0                       // неявно: Create
if Offset <> 0: State := AdvanceSphericalStateOnCurrentSphere(State, Offset)
```

Для Kind 1 `Offset = 0` (`ab_W.pas:312-318`), сдвиг не нужен.

### 2.2 Машина фаз

`TabW02.Advance` (`ab_W02.pas:69-120`), порядок веток важен:

```text
inherited Advance                                  // движение всегда, даже Phase=2
Collision := nil
if Phase <> 2:
    Collision := FindCollision
    if (Phase = 0) and (Collision = SourceObject): Collision := nil

if (Collision <> nil) and (Phase <> 2):
    Collision.ApplyDamage(Damage, SourceObject, False)
    Phase := 2                                     // взрыв от попадания
else if (Phase = 0) and (ArcadeTickCount > ArmTick):
    Phase := 1
    Velocity := (0, 0)
    Thrust := 0
else if (Phase = 1) and (ArcadeTickCount > ExpireTick):
    Phase := 2                                     // взрыв по времени, без урона
else if (Phase = 1) and (SourceObject <> nil):
    Enemy := (SourceObject as TabShip).FindNearestEnemyWithBearing(Self, Bearing)
    if (Enemy <> nil) and (Bearing.Distance < 300):
        State.BearingDegrees := WrapHeadingDegrees(
            State.BearingDegrees + Bearing.BearingDeltaDegrees)   // без лимита 4°
        Thrust := 2
        MaxSpeed := 2
    else:
        Velocity := (0, 0)
        Thrust := 0
else if Phase = 2:
    DeletionPending := Image.Finished
```

Ключевые отличия от W01:

- **Phase 0 → 1**: строго `ArcadeTickCount > ArmTick`; на самом `ArmTick`
  снаряд ещё летит. При переходе скорость и тяга обнуляются, снаряд
  «зависает» в точке взведения (`ab_W02.pas:91-96`).
- **Phase 1**: поиск врага в радиусе `< 300`; доворот **мгновенный**, на весь
  `BearingDeltaDegrees`, без ограничения `TurnSpeed=4`. При найденной цели
  `Thrust = 2`, `MaxSpeed = 2`; иначе снаряд стоит. Это фактически
  «мина-перехватчик», а не самонаводящаяся ракета.
- **Владелец**: исключается только в Phase 0 (`ab_W02.pas:80-81`). В Phase 1
  взведённая мина может попасть в собственный корабль — это нативное
  поведение, не баг порта.
- **Phase 1 → 2 по времени**: только в фазе 1 и строго
  `ArcadeTickCount > ExpireTick` (`ab_W02.pas:97-99`); урон при этом не
  наносится.
- **Phase 2**: `inherited Advance` по-прежнему выполняется в начале каждого
  тика; если взрыв начался от попадания в Phase 0, остаточная скорость может
  двигать снаряд, пока не закончится анимация (`ab_W02.pas:75,119`).
- Удаление — по `Image.Finished` (`ab_W02.pas:119`), в порте — `explode_ticks`.

### 2.3 Тайминги W02

| Событие | Условие | Строка |
|---|---|---|
| Взведение | `Phase=0 && tick > ArmTick` (`launch+25`) | `ab_W02.pas:60,91` |
| Поиск/перехват | `Phase=1 && enemy.Distance < 300` | `ab_W02.pas:104-112` |
| Взрыв по времени | `Phase=1 && tick > ExpireTick` (`launch+100`) | `ab_W02.pas:59,97` |
| Взрыв от попадания | `Phase<>2 && Collision<>nil` | `ab_W02.pas:83-90` |
| Удаление | `Phase=2 && Image.Finished` | `ab_W02.pas:119` |

## 3. W05 — TurnDelta и Disrupt

### 3.1 Данные и запуск

Поля `TabW05` (`ab_W05.pas:10-19`): `Damage`, `Exploding`, `ExpireTick`,
`TurnDelta`.

`Create` (`ab_W05.pas:32-41`): `MaxSpeed = 100`, `Mass = 1`, `Thrust = 1.2`,
`CollisionRadius = 1`, `Collidable = False`.

`Launch` (`ab_W05.pas:65-86`):

```text
SourceObject := Owner
Damage := Amount
State := Owner.State
Velocity := Owner.Velocity
ExpireTick := ArcadeTickCount + 25
TurnDelta := Offset / 5
if Offset <> 0: сдвиг вбок по bearing+90° на |Offset|, курс сохраняется
```

Для Kind 4 (`ab_W.pas:333-363`) создаётся 7 снарядов с `Offset` из
`-15, -10, -5, 0, 5, 10, 15`, то есть `TurnDelta` = `-3, -2, -1, 0, 1, 2, 3`
градуса/тик. Урон на снаряд — `Round(Damage * DamageScale / 7)`; при базовом
`Damage = 1400` это 200 на снаряд (`ab_W.pas:337-361`,
`ab_W.pas:95-106`). В этом срезе веер отложен, но одиночный W05 должен
принимать `offset`, чтобы проверить `TurnDelta`.

### 3.2 Искривление

`TabW05.Advance` (`ab_W05.pas:90-112`):

```text
inherited Advance
State.BearingDegrees := WrapHeadingDegrees(State.BearingDegrees + TurnDelta)
if not Exploding:
    Collision := FindCollision
    if Collision = SourceObject: Collision := nil
if ((ArcadeTickCount > ExpireTick) or (Collision <> nil)) and not Exploding:
    if Collision <> nil: Collision.ApplyDamage(Damage, SourceObject, True)  // Disrupt
    Exploding := True
else if Exploding:
    DeletionPending := Image.Finished
```

Существенно:

- `TurnDelta` применяется **после** шага (`ab_W05.pas:94-95`), поэтому первый
  тик снаряд летит по исходному курсу, а искривление начинает влиять на
  движение со следующего тика.
- `TurnDelta` применяется **безусловно**, даже когда `Exploding`; в порте это
  можно сохранить, но на взрыв это не влияет (взрыв не имеет коллизии).
- Владелец исключается всегда, как у W01 (`ab_W05.pas:100-101`).
- `ExpireTick = launch + 25` (`ab_W05.pas:74`), взрыв строго
  `tick > ExpireTick` (`ab_W05.pas:103`).
- Попадание передаёт `Disrupt = True` (`ab_W05.pas:105`) — единственное
  отличие урона W05 от W01.

### 3.3 Семантика Disrupt

`TabHit.ApplyDamage` (`ab_Hit.pas:78-112`):

```text
if Disrupt:
    if ArcadeTickCount < DisruptUntilTick:
        Inc(DisruptUntilTick, Amount)
        if PlayerArcadeShip = Self and DisruptUntilTick - ArcadeTickCount > 350:
            DisruptUntilTick := ArcadeTickCount + 350
    else:
        DisruptUntilTick := ArcadeTickCount + Amount
    Health := Max(0, Health - 2)
else:
    Health := Max(0, Health - Amount)
```

То есть `Damage` у W05 — это **длительность Disrupt в тиках**, а не прямой
урон: HP всегда уменьшается на 2, а `DisruptUntilTick` продлевается на
`Amount` (или выставляется `tick + Amount`). Повторное попадание до истечения
добавляет длительность; у игрока остаток клампится 350 тиками
(`ab_Hit.pas:101-111`).

Эффект замедления — в `TabHit.UpdateState` (`ab_Hit.pas:193-214`):

| Цель | `SpeedScale` | `TurnSpeedScale` |
|---|---:|---:|
| игрок | 0.7 | 0.6 |
| не игрок | 0.5 | 0.4 |
| вне Disrupt | 1.0 | 1.0 |

`TabShip.UpdateState` затем домножает масштабы на `MovementScale`
(`ab_Ship.pas:596-597`), поэтому в порте нельзя просто затирать
`speed_scale = movement_scale` (`world.cpp:25-27`); нужно домножать
disrupt-множитель на `movement_scale`.

## 4. Предлагаемые расширения C++

Соглашения порта: `snake_case`, `namespace srhd::game::arcade`, `double`
внутри тика; `Projectile` и `Weapon` пока живут в `world.hpp`
(`world.hpp:19-38`), отдельный `projectile.hpp` — открытый вопрос (§6, Q9).

### 4.1 `ProjectileKind` и поля `Projectile`

Добавить перечисление и поля, сохранив `kStraight` как поведение текущего
прямого снаряда (W03-подобного), чтобы не ломать A8-тесты:

```cpp
enum class ProjectileKind : std::uint8_t {
  kStraight,  // текущий прямой снаряд; нативный Kind 2/3-подобный
  kW01,       // нативный Kind 0
  kW02,       // нативный Kind 1
  kW05        // нативный Kind 4
};

struct Projectile {
  // существующие поля
  SphericalState state;
  double velocity_x = 0.0;
  double velocity_y = 0.0;
  double damage = 0.0;
  int source = -1;
  int expire_tick = 0;
  bool active = true;

  // новые поля поведения
  ProjectileKind kind = ProjectileKind::kStraight;
  double mass = 1.0;
  double thrust = 0.0;
  double max_speed = 100.0;
  double speed_scale = 1.0;
  double movement_scale = 1.0;
  double distance_travelled = 0.0;
  double collision_radius = 1.0;
  bool collidable = false;
  bool exploding = false;
  int explode_ticks = 0;
  int phase = 0;              // W02
  int arm_tick = 0;           // W02
  double turn_speed = 4.0;    // W01
  double turn_delta = 0.0;    // W05
  bool disrupt = false;       // W05
};
```

`damage` остаётся `double`, как сейчас (`world.hpp:34`), но для W05 в него
кладётся длительность `Disrupt` (см. §4.4). При переходе на `int` позже
понадобится `std::nearbyint`, а не `std::lround` (паскалевский `Round` —
к ближайшему, при равенстве к чётному).

В `WorldConfig` добавить только константу взрыва:

```cpp
int projectile_explosion_ticks = 5;  // замена Image.Finished; см. §6, Q4
```

### 4.2 `Weapon` и spawn по типу

Добавить в `Weapon` (`world.hpp:19-26`) нативный `Kind`, не меняя остальные
поля:

```cpp
std::uint8_t kind = 3;  // 0=W01, 1=W02, 4=W05; по умолчанию прямой
```

`World::fire` (`world.cpp:184-209`) оставить точкой входа, но вынести spawn:

```cpp
std::size_t World::spawn_projectile(std::size_t source,
                                    const Weapon& weapon,
                                    double offset);
```

Маппинг и начальные поля:

| Kind | `ProjectileKind` | `MaxSpeed` | `Thrust` | `Mass` | `Radius` | `ExpireTick` | `phase`/`arm` | `turn` |
|---:|---|---:|---:|---:|---:|---|---|---|
| 0 | `kW01` | 100 | 1.2 | 1 | 1 | `tick+30` | — | `turn_speed=4` |
| 1 | `kW02` | 100 | 1.0 | 1 | 1 | `tick+100` | `phase=0, arm=tick+25` | — |
| 4 | `kW05` | 100 | 1.2 | 1 | 1 | `tick+25` | — | `turn_delta=offset/5` |

Для W01/W02/W05 `state` и `velocity_x/y` копируются у корабля на момент
выстрела (`ab_W01.pas:74-76`, `ab_W02.pas:57-58`, `ab_W05.pas:71-73`), а не
задаются как `bearing * projectile_speed`. Это важно: снаряд стартует со
скоростью владельца и затем разгоняется тягой. `kStraight` сохраняет текущий
путь через `projectile_speed` и постоянную скорость.

### 4.3 По-тиковое обновление снаряда

Текущие `advance_projectiles` и `resolve_projectile_hits`
(`world.cpp:337-387`) объединить в по-снарядный проход, как в нативе, где
`Advance` каждого объекта сам проверяет коллизию (`ab_Object.pas:218-238`,
`ab_MainForm.pas:2776-2789`):

```cpp
void World::advance_projectile(Projectile& p) {
  if (!p.active) return;

  if (p.kind == ProjectileKind::kStraight) {
    advance_straight(p);                 // текущая логика: скорость, expire
    return;
  }

  advance_projectile_body(p);            // TabObject.Advance: thrust/drag/шаг
  if (p.kind == ProjectileKind::kW05) {
    p.state.bearing = wrap_heading(p.state.bearing + p.turn_delta);
  }

  if (p.exploding) {                     // взрыв уже идёт
    if (--p.explode_ticks <= 0) p.active = false;
    return;
  }

  const bool skip_collision = (p.kind == ProjectileKind::kW02 && p.phase == 2);
  const auto hit = skip_collision ? std::nullopt : find_projectile_hit(p);

  if (hit) {
    apply_projectile_damage(*hit, p);
    begin_explode(p);
    return;
  }

  switch (p.kind) {
    case ProjectileKind::kW01:
      if (tick_ > p.expire_tick) { begin_explode(p); return; }
      home_w01(p);
      break;
    case ProjectileKind::kW02:
      advance_w02_phases(p);
      break;
    case ProjectileKind::kW05:
      if (tick_ > p.expire_tick) begin_explode(p);
      break;
    case ProjectileKind::kStraight:
      break;
  }
}
```

`advance_projectile_body` повторяет `TabObject.Advance`
(`ab_Object.pas:262-315,334-351`): тяга по курсу, `force/mass`,
кламп `max_speed * speed_scale`, drag через
`remap_clamped(speed, 0, max_speed, low_speed_drag, high_speed_drag)`,
`advance_and_travel_bearing`, `distance_travelled += speed`, пересчёт
`velocity` из `travel`. В порте уже есть `sph.hpp` и те же drag-константы
(`world.hpp:12-13`), дублировать формулы нельзя.

`home_w01`:

```cpp
const Ship* target = nearest_enemy_for(p);
if (target == nullptr) return;
const double delta = heading_difference(
    p.state.bearing, bearing_to(p.state, target->state));
p.state.bearing = wrap_heading(
    p.state.bearing + std::clamp(delta, -p.turn_speed, p.turn_speed));
```

`advance_w02_phases` строго повторяет порядок §2.2: сначала попадание (уже
обработано выше), затем `arm`, затем `expire`, затем поиск/остановка. При
переходе в Phase 1: `velocity_x = velocity_y = 0`, `thrust = 0`; при поиске:
`bearing += full delta`, `thrust = 2`, `max_speed = 2`; иначе снова обнулить
скорость и тягу.

`begin_explode(p)`: `p.exploding = true; p.explode_ticks =
config_.projectile_explosion_ticks;` (в тике начала взрыва счётчик ещё не
уменьшается).

### 4.4 Коллизия, владелец и урон

`find_projectile_hit` должен повторять `FindCollision` + ручное исключение
владельца:

- проверка только на чётных тиках: `(tick_ & 1) != 0 → none`
  (`ab_Object.pas:222-226`);
- перебор кораблей в порядке вставки, вернуть **первого** подходящего
  (`ab_Object.pas:227-235`);
- `collides_with`: радиусы > 0; не «оба `collidable == false`»; цель с
  `health <= 0` пропускается; `distance <= p.collision_radius +
  target.collision_radius` (`ab_Object.pas:196-214`). Текущий `+3.0`
  (`world.cpp:373`) — приближение, его нужно заменить суммой радиусов;
- владелец:
  - W01/W05 — исключать всегда (`ab_W01.pas:102-103`,
    `ab_W05.pas:100-101`);
  - W02 — только `phase == 0` (`ab_W02.pas:80-81`);
  - `kStraight` — сохранить текущее поведение (пропуск владельца);
- если первым найден владелец, вернуть `none` и **не искать** следующую цель
  (нативное «обнулить, а не пропустить»).

```cpp
std::optional<std::size_t> World::find_projectile_hit(const Projectile& p) const;
```

`apply_projectile_damage` (минимально, без щита/дружественного огня):

```cpp
void World::apply_projectile_damage(std::size_t index, const Projectile& p) {
  Ship& target = ships_[index];
  if (target.health <= 0.0) return;
  if (p.disrupt) {
    const int amount = static_cast<int>(p.damage);
    if (tick_ < target.disrupt_until_tick) {
      target.disrupt_until_tick += amount;
    } else {
      target.disrupt_until_tick = tick_ + amount;
    }
    if (target.is_player && target.disrupt_until_tick - tick_ > 350) {
      target.disrupt_until_tick = tick_ + 350;
    }
    target.health = std::max(0.0, target.health - 2.0);
  } else {
    target.health = std::max(0.0, target.health - p.damage);
  }
  if (target.health <= 0.0) target.alive = false;
}
```

В `Ship` добавить `int disrupt_until_tick = 0;` и в `update_state`
(`world.cpp:17-28`) домножить, а не затереть масштабы:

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

Щит `*0.4`, дружественный огонь `/4`, автопилот, сложность, `DamageTakenScale`
и бонусы сюда не входят (A9b5).

### 4.5 Порядок `World::step`

Текущий `step` (`world.cpp:389-402`) меняется минимально:

```cpp
void World::step() {
  ++tick_;                                          // ab_MainForm.pas:2743
  update_ai();                                      // выстрелы ИИ пока здесь
  for (Ship& ship : ships_) update_state(ship);     // включая Disrupt
  for (Ship& ship : ships_) advance(ship);
  for (Projectile& p : projectiles_) advance_projectile(p);  // body+phase+hit
  projectiles_.erase(remove_if(!active), end);      // после всех Advance
}
```

- Глобальный `if ((tick_ & 1) == 0)` вокруг `resolve_projectile_hits`
  убирается: чётность проверяется внутри `find_projectile_hit`, иначе
  W01-доворот/фазы W02 не получат нечётные тики.
- Коллизия теперь считается **по каждому снаряду сразу после его шага**, а не
  после движения всех снарядов; это нативный порядок
  (`ab_MainForm.pas:2776-2789`).
- Снаряд, созданный в `fire`/`update_ai`, получает `advance_projectile` в
  этом же тике (нативный порядок: выстрел до `UpdateState/Advance`,
  `ab_MainForm.pas:2764-2766,2772-2789`).
- Существующий `Projectile::expire_tick` текущий код сравнивает как
  `tick_ >= expire_tick` (`world.cpp:342`); для W01/W02/W05 нужно строгое
  `tick_ > expire_tick` (`ab_W01.pas:105`, `ab_W02.pas:97`,
  `ab_W05.pas:103`). Для `kStraight` можно сохранить текущее поведение,
  чтобы не сломать A8-тесты, но это надо зафиксировать явно (Q3).

## 5. Детерминированные тесты и что отложить

### 5.1 Сценарии

Все тесты headless, без ассетов и без `update_ai`; цель/снаряды ставятся
вручную, порядок вставки фиксирован. Для поведенческих тестов удобно
выставить `low_speed_drag = high_speed_drag = 0`, чтобы проверять только
поворот/фазы; отдельный golden-тест — с нативными drag-константами.

| # | Сценарий | Ожидание |
|---|---|---|
| W1 | W01, цель под 90° при курсе 0 | после шага `bearing` изменился ровно на +4°, не больше |
| W2 | W01, цель под 2° | доворот на 2°, а не на 4° |
| W3 | W01 без цели/с целью | `tick == ExpireTick` жив; `tick == ExpireTick+1` — `exploding`; через `explode_ticks` не `active`, урона нет |
| W4 | W01, владелец — первый коллайдер | попадания нет, урона нет, следующая цель не ищется |
| W5 | W02, шаги до `ArmTick`/`+1` | на `ArmTick` `phase=0`; на `ArmTick+1` `phase=1`, `velocity=0`, `thrust=0` |
| W6 | W02 Phase 0, владелец в радиусе | владелец игнорируется |
| W7 | W02 Phase 1, владелец в радиусе (чётный тик) | владельцу наносится урон (нативное поведение) |
| W8 | W02 Phase 1, враг на `<300` | курс мгновенно равен целевому (не 4°), `thrust=2`, `max_speed=2` |
| W9 | W02 Phase 1, враг на `>300` | снаряд стоит, `velocity=0`, `thrust=0` |
| W10 | W02, `tick == ExpireTick` / `+1` | на `ExpireTick` `phase=1`; на `+1` `phase=2`, урона нет |
| W11 | W05 offset 5 (`turn_delta=1`) | после первого шага `bearing` ровно `+1°`; позиция сдвинута по исходному курсу |
| W12 | W05 offset 0 | `bearing` не меняется |
| W13 | W05, `tick == ExpireTick` / `+1` | на `ExpireTick` жив; на `+1` `exploding`, урона нет |
| W14 | W05 попадание | `health -= 2`, `disrupt_until_tick = tick + damage` |
| W15 | W05 второе попадание до истечения | `disrupt_until_tick += damage`, HP ещё `-2` |
| W16 | W05 по игроку с большим `damage` | остаток `disrupt_until_tick - tick <= 350` |
| W17 | два `World` с одинаковым сценарием | совпадают `tick`, число снарядов, `phase`, `state`, `health` (побитово или `<=1e-12`) |
| W18 | `kStraight`/существующие `weapons_tests` | поведение прямого снаряда не изменилось |

Конкретные числа для W14/W15: W05 Kind 4 имеет `Damage = 1400`, на снаряд
`Round(1400/7) = 200`; значит при `weapon_damage_scale = 1` одно попадание
даёт `health 200 → 198`, `disrupt_until_tick = tick + 200`, второе до
истечения — `196` и `+200` к длительности.

### 5.2 Точность и детерминизм

- Порядок перебора целей — порядок вставки в `ships_`; при равной дистанции
  W01 выбирает первого (`ab_Ship.pas:285-295`). Нельзя использовать
  нестабильные контейнеры.
- `Ship::velocity`/`Projectile::velocity` в порте — `double`
  (`world.hpp:32-33,42-43`), в нативе `TPointF` — `Single`
  (`ab_Object.pas:17`). Для W01/W05 golden-тесты с нативными drag-константами
  должны иметь допуск `1e-3…1e-4` либо порт должен округлять на границе.
- `tick_` инкрементируется до всех фаз (`world.cpp:390`), поэтому
  `tick == ArmTick`, `tick == ExpireTick` проверяются ровно как в нативе.
- После удаления снаряда индексы `ships_` не меняются (корабли пока не
  удаляются), поэтому `source`-индекс безопасен; `ObjectId` — отдельный
  вопрос (Q6).
- Тесты должны явно задавать `weapon.kind`; `initialize_weapon` и таблица
  50..67 в этот срез не входят.

### 5.3 Что отложено

| Область | Отложено |
|---|---|
| Веера | W04/W05×7, W11–W15, множественные `Offset` |
| Таблица оружия | `ab_Weapon_Initialize` 50..67, `AmmoCost`, перезарядка, авто-смена |
| Бонусы | `BonusTicks`, `DamageScale=1.5`, `AmmoRechargeBonusScale=2` |
| Урон | щит `*0.4`, дружественный `/4`, автопилот, сложность, `DamageTakenScale` |
| ИИ | выстрел внутри `Advance`, невидимость/`RevealTicks`, смена цели |
| Мир | стены, зоны, `sweep`, снаряды против снарядов, `repel_overlaps` |
| Смерть источника | обнуление `SourceObject` при удалении корабля (`ab_Object.pas:105-119`) |
| Визуал | `GAI`-спрайты, трейлы, звук, точная длительность анимации взрыва |
| W03-специфика | `distance_travelled > 500 → MaxSpeed = 8` (`ab_W03.pas:100`) |

### 5.4 Команды проверки

```sh
cmake -S port/cpp -B /tmp/srhd-a9b3-build
cmake --build /tmp/srhd-a9b3-build
ctest --test-dir /tmp/srhd-a9b3-build --output-on-failure
```

Отдельно — ASan/UBSan-сборка; `-Wall -Wextra -Wpedantic` должны остаться
нулевыми. Ожидаемые acceptance-строки (по образцу
`a9b-arcade-extensions-plan.md:663-669`):

```text
arcade projectile: kind <0|1|4> source <i> expire <tick> damage <n> phase <n> exploding <0|1>
arcade homing: target <i> turn <deg>
arcade weapon fire: slot <i> kind <n> ammo <n> spawn <n> projectiles <n>
arcade disrupt: until <tick> speed_scale <f> turn_scale <f>
```

## 6. Открытые вопросы

1. **Метка A9b3.** В `a9b-arcade-extensions-plan.md` A9b3 — манёвры, оружие —
   A9b4. Переименовать этот план в A9b4a/`a9b4-homing-weapons-plan.md` при
   сведении или оставить имя файла как есть?
2. **Список врагов.** В нативе W01/W02 ищут по `SourceObject.Enemies`
   (`ab_Ship.pas:276-325`), а в порте есть только `team` и линейный поиск
   (`world.cpp:302-335`). Использовать для самонаведения «ближайший живой
   враг по `team`» или вводить `Ship::enemies` уже сейчас? Как учитывать
   невидимость/`RevealTicks`?
3. **Строгое истечение.** W01/W02/W05 используют `tick > ExpireTick`, а
   текущий порт — `tick_ >= expire_tick` (`world.cpp:342`). Менять семантику
   глобально (включая `kStraight`) или оставить прямому снаряду старое
   поведение ради A8-тестов?
4. **Длительность взрыва.** В нативе удаление привязано к `Image.Finished`
   (`ab_W01.pas:128`, `ab_W02.pas:119`, `ab_W05.pas:111`); фиксированного
   числа тиков нет. Какое значение `projectile_explosion_ticks` считать
   эталоном (5 тиков — произвольная константа)?
5. **Физика `kStraight`.** Оставлять текущий прямой снаряд с постоянной
   скоростью или перевести и его на общий `advance_projectile_body`
   (тяга/drag)? Второе ближе к нативу, но меняет существующие golden-тесты.
6. **Disrupt сейчас или в A9b5.** W05 после попадания задуман как `Disrupt`;
   включать минимальную модель (−2 HP + `disrupt_until_tick` + масштабы) в
   этот срез или ограничиться флагом `disrupt` и отложить эффект до A9b5?
7. **Точность FP.** Оставлять `double` в `velocity` (текущий порт) или
   переходить на `float` ради `TPointF`? От этого зависит допуск W17.
8. **W02 и владелец.** Подтвердить, что в Phase 1 взведённая мина действительно
   может нанести урон своему кораблю (нативное поведение,
   `ab_W02.pas:80-81`), и что остаточное движение в Phase 2 сохраняется.
9. **Файловая раскладка.** Оставить `ProjectileKind`/`Projectile` в
   `world.hpp` или выделить `projectile.hpp/.cpp` (как предлагал A6 §4.1),
   приняв, что коллизия всё равно требует `World::ships_`?
