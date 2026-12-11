# A8 — аркада: оружие и снаряды (минимальный план реализации)

Планировочный документ, не срез: `port/cpp` и другие документы не менялись,
коммитов нет. Новый файл — только этот. Опирается на
`docs/a6-arcade-weapons-design.md` (далее A6) и исходники
`SRHDW-release-2025-10-13/source/arcade`.

Цель A8 — минимальный вертикальный срез: **один прямой снаряд W03**
(`Kind = 2`, `ItemType = 52`), слоты оружия у корабля, выстрел по интервалу,
движение, попадание на чётном тике, вычитание здоровья, удаление после
взрыва. Всё остальное (W01-самонаведение, W02-фазы, веера W05/W12-W15,
звук/визуал, ИИ) откладывается.

Обозначения: `ab_W03.pas:34` — строка Pascal; `world.hpp:19` — строка порта.

> Расхождение с A6. В таблице A6 §2.2 перечислены только W01/W02/W05, поэтому
> там нет W03. Фактический W03 отличается от W01: `MaxSpeed = 12`, `Thrust = 1`,
> `Mass = 1`, радиуса 1, `Collidable = False`, **нет `ExpireTick`** — снаряд
> живёт до попадания (`ab_W03.pas:30-43`, `ab_W03.pas:70-88`,
> `ab_W03.pas:94-116`). Ниже выбран именно W03, а «истечение» сделано
> явным расширением порта (см. §2.3), иначе сценарий expire невозможно
> проверить headless-тестом.

## 1. Минимальная модель данных

### 1.1 `Weapon` (слот)

Новый `include/srhd/game/arcade/weapon.hpp`; поля — подмножество `TabWeapon`
(`ab_W.pas:11-23`), достаточное для W03:

```cpp
struct Weapon {
  std::uint8_t kind = 0;            // W03 -> 2
  std::uint8_t item_type = 0;       // W03 -> 52
  std::uint32_t slot_data = 0;      // пока не используется (младшие 7 бит + $80)
  int ammo = 0;
  int max_ammo = 0;
  int recharge_per_tick = 0;
  int ammo_cost = 0;
  int last_fire_tick = 0;           // 0, как ab_W.pas:77
  int fire_interval_ticks = 0;
  int damage = 0;
  double range = 0.0;               // для ИИ, в A8 не ограничивает жизнь
};
```

`initialize_weapon(Weapon&, std::uint8_t item_type)` для `item_type = 52`
заполняет `kind=2, ammo=1000, max_ammo=1000, recharge_per_tick=2,
ammo_cost=200, last_fire_tick=0, fire_interval_ticks=30, damage=12,
range=900` (`ab_W.pas:71-82`). Остальные 50..67 можно оставить
нереализованными или вернуть `false` — мне не нужны в A8.

### 1.2 `Ship`

В `Ship` (`world.hpp:19-40`) добавить только оружейные поля, не трогая
существующую физику:

```cpp
static constexpr int k_max_weapons = 5;   // ab_Ship.pas:21

std::array<Weapon, k_max_weapons> weapons{};
int weapon_count = 0;                     // ab_Ship.pas:20
int primary_weapon = -1;                  // ab_Ship.pas:22
int last_primary_weapon = -1;             // ab_Ship.pas:24
int last_primary_fire_tick = 0;           // ab_Ship.pas:25
std::array<int, 8> bonus_ticks{};         // индекс 3 = weapon lock, 5 = recharge
double damage_taken_scale = 1.0;          // ab_Object.pas:99
double weapon_damage_scale = 1.0;         // ab_Object.pas:94
double ammo_recharge_scale = 1.0;         // ab_Object.pas:95
bool collidable = true;                   // у корабля; у снаряда false
```

`health`, `max_health`, `collision_radius` уже есть (`world.hpp:32-34`).
В A8 `health` остаётся `double` (как сейчас), урон вычитается как `double`
от целого `damage`. Смена на `int` — отдельный рефакторинг, не входит.

### 1.3 `Projectile` и `World`

`Projectile` — в `world.hpp` (снаряд всё равно проверяется против
`std::vector<Ship>` мира, отдельный заголовок дал бы циклическую связь):

```cpp
enum class ProjectileKind : std::uint8_t { kW03 = 2 };

struct Projectile {
  ProjectileKind kind = ProjectileKind::kW03;
  SphericalState state;
  double velocity_x = 0.0;      // В порте уже double (world.hpp:21-22)
  double velocity_y = 0.0;
  double mass = 1.0;            // ab_W03.pas:35
  double thrust = 1.0;          // ab_W03.pas:36
  double max_speed = 12.0;      // ab_W03.pas:34
  double speed_scale = 1.0;
  double movement_scale = 1.0;
  double distance_travelled = 0.0;
  double collision_radius = 1.0; // ab_W03.pas:37
  bool collidable = false;       // ab_W03.pas:38
  bool exploding = false;
  bool deletion_pending = false;
  std::optional<std::size_t> source;  // индекс корабля, не указатель
  int damage = 0;
  int expire_tick = 0;          // 0 = без истечения (нативный W03)
  int explode_ticks = 0;        // замена Image.Finished
};
```

В `World` (`world.hpp:42-62`) добавить:

```cpp
struct FireRequest { std::size_t ship; bool secondary; };
std::vector<Projectile> projectiles_;
std::vector<FireRequest> fire_requests_;
```

`WorldConfig` (`world.hpp:10-17`) дополнить двумя константами порта:

```cpp
int projectile_explosion_ticks = 5;   // длительность анимации взрыва, A6 Q1
int projectile_lifetime_ticks = 0;    // 0 = как W03 (жить до попадания)
```

## 2. Условие, момент выстрела и spawn

### 2.1 Порядок тика

Нативный `TimerTakt` (`ab_MainForm.pas:2743-2790`): `Inc(ArcadeTickCount)`,
ввод игрока и `FirePrimary/FireSecondary` (`ab_MainForm.pas:2764-2766`),
затем `UpdateState` всех (`ab_MainForm.pas:2772-2776`), затем `Advance` всех
и удаление `DeletionPending` (`ab_MainForm.pas:2779-2790`). Снаряд
добавляется в конец списка (`ab_Object.pas:397-405`), поэтому в тике
выстрела он уже получает `Advance`.

Следствия для порта:

- запрос огня обрабатывается **до** `update_state` и до поворота корабля;
- `Projectile` копирует `state`/`velocity` владельца на момент выстрела
  (`ab_W03.pas:74-75`), то есть до `update_state`/`advance` текущего тика;
- новый снаряд добавляется в конец `projectiles_` и получает
  `advance_projectile` в этом же тике;
- `tick_` инкрементируется до всех фаз, поэтому чётность
  (`tick_ & 1`) уже относится к текущему тику.

### 2.2 `can_fire_weapon` и `FirePrimary`

`CanFireWeapon` (`ab_Ship.pas:532-539`), `FirePrimary` (`ab_Ship.pas:390-435`):

```text
health > 0
and weapon_count > 0
and bonus_ticks[3] <= 0                     # abkWeaponLock
and 0 <= index < weapon_count
and weapons[index].ammo_cost <= weapons[index].ammo
and tick - weapons[index].last_fire_tick >= weapons[index].fire_interval_ticks
```

Для W03 `last_fire_tick = 0`, `fire_interval_ticks = 30`, тик начинается с 1,
поэтому первый выстрел возможен на тике **30** (`ab_W.pas:77`,
`ab_Ship.pas:537`). Задержку смены слота игрока (60 тиков,
`ab_Ship.pas:396-397`, `ab_Global.pas:146`) в A8 не реализуем: слот один.

При выстреле (`ab_Ship.pas:401-409`):

```text
last_primary_weapon = primary_weapon
last_primary_fire_tick = tick
weapons[slot].last_fire_tick = tick
weapons[slot].ammo -= weapons[slot].ammo_cost
damage_on_fire = Round(weapons[slot].damage * weapon_damage_scale)
spawn_projectile(source_ship_index, damage_on_fire)
```

`Round` — паскалевское округление к ближайшему (при равенстве к чётному),
в C++ `std::nearbyint`/`std::rint`, не `std::lround`.

Важно: `update_state` этого же тика затем **добавит перезарядку**. Для W03:
`1000 - 200 + 2 = 802` после первого выстрела, а не 800
(`ab_Ship.pas:573-588`). Тест обязан это учитывать.

`update_state` дополнить формулой перезарядки по слотам
(`ab_Ship.pas:581,586`):

```text
bonus = bonus_ticks[5] > 0 ? 2 : 1          # AmmoRechargeBonusScale
ammo = min(max_ammo,
           ammo + nearbyint(recharge_per_tick * ammo_recharge_scale * bonus))
```

### 2.3 `spawn_projectile`

Аналог `TabW03.Launch` (`ab_W03.pas:70-88`) и `TabW03.Create`
(`ab_W03.pas:30-43`):

```text
p.kind = kW03
p.state = ships[source].state            # ab_W03.pas:74
p.velocity_x/y = ships[source].velocity_x/y  # ab_W03.pas:75
p.mass = 1; p.thrust = 1; p.max_speed = 12    # ab_W03.pas:34-36
p.collision_radius = 1; p.collidable = false  # ab_W03.pas:37-38
p.source = source
p.damage = damage_on_fire
p.expire_tick = lifetime_ticks > 0 ? tick + lifetime_ticks : 0
p.exploding = false; p.deletion_pending = false
```

`Offset` в `Launch` есть, но `ab_Weapon_Fire` передаёт `0`
(`ab_W.pas:323`), поэтому сдвиг вбок не нужен. `Explode` при создании не
вызывается. Ограничение «не больше 30 W03» (`ab_W03.pas:40-49`) —
отложить; в A8 оно не влияет на детерминированный тест.

## 3. Движение, попадание, урон

### 3.1 Шаг снаряда

`TabObject.Advance` (`ab_Object.pas:254-362`); у W03 нет гравитации зон,
зонного урона и игрового дрейфа, только базовая физика:

```text
force = thrust * movement_scale * (sin(bearing), -cos(bearing))
velocity += force / mass

arc = |velocity|
if arc > max_speed * speed_scale: arc = max_speed * speed_scale   # ab_Object.pas:314
arc = max(0, arc - remap_clamped(arc, 0, max_speed,
                                 low_speed_drag, high_speed_drag)) # ab_Object.pas:315
travel = degrees(atan2(velocity_x, -velocity_y))
if arc > 0:
    state = advance_and_travel_bearing(state, travel, arc, sphere_radius)
    distance_travelled += arc                                       # ab_Object.pas:348
    velocity = (sin(travel)*arc, -cos(travel)*arc)                  # ab_Object.pas:349-350
else:
    velocity = 0
```

Константы drag уже в `WorldConfig` (`world.hpp:12-13`,
`ab_Global.pas:107-108`), сферическая математика — в `sph.hpp:23-32`.
Кламп использует `max_speed * speed_scale`, drag — **не** масштабированный
`max_speed` (`ab_Object.pas:314-315`).

После `inherited Advance` W03 делает (`ab_W03.pas:94-116`):

```text
if distance_travelled > 500: max_speed = 8    # ab_W03.pas:100, со следующего тика
```

Порядок как в нативе: движение → проверка `> 500` → коллизия. Поэтому на
тике пересечения порога 500 скорость ещё старая.

### 3.2 Попадание на чётном тике

`FindCollision` (`ab_Object.pas:218-236`):

```text
if (tick & 1) != 0: return no_hit          # ab_Object.pas:222
for target in ships_ in insertion order:   # порядок ab_Object_Add
    if target is this projectile: skip
    if !collides_with(p, target): continue
    return first target
return no_hit
```

`collides_with` (`ab_Object.pas:196-213`):

```text
if p.collision_radius <= 0 or target.collision_radius <= 0: false
if !p.collidable and !target.collidable: false
if target.health <= 0: false
return p.collision_radius + target.collision_radius
       >= spherical_distance(p.state, target.state, sphere_radius)
```

Для W03 `collidable = false`, у корабля `true`, поэтому пара проходит
проверку `not both`. Дистанция — `spherical_distance` (`sph.hpp:15-16`),
не дублировать формулу. Sweep-а нет: при `MaxSpeed = 12` и радиусах 1…6
проскок возможен так же, как в оригинале (A6 §2.4).

Владелец исключается вручную и только пока снаряд рядом
(`ab_W03.pas:104-105`):

```text
hit = find_first_collision()
if distance_travelled < 500 and hit == source: hit = none
```

Это именно «обнулить и не искать следующую цель», а не «пропустить
владельца и продолжить». После 500 units W03 может попасть в собственный
корабль — сохранить это поведение.

### 3.3 Урон и взрыв

Упрощённый `ApplyDamage` (`ab_Hit.pas:78-112`), только кламп здоровья:

```text
if target.health <= 0: return
target.health = max(0, target.health - damage)   # ab_Hit.pas:112
```

Урон уже посчитан на выстреле (`Round(Weapon.Damage * DamageScale)`,
`ab_W.pas:323`), повторно масштабы не применять. Щит `*0.4`, дружественный
огонь `/4`, автопилот, сложность, `Disrupt` — отложены (A6 §3.2).
Импульс цели `Collision.Velocity := Velocity / 2` (`ab_W03.pas:110-111`)
тоже отложен: он меняет физику цели и заслуживает отдельного теста.

При попадании **или** истечении:

```text
p.exploding = true
p.explode_ticks = config.projectile_explosion_ticks
```

В нативном W03 `ExpireTick` нет; порт добавляет `projectile_lifetime_ticks`
как явное расширение. Сравнение строгое `tick > expire_tick` (как у W01,
`ab_W01.pas:105`): на тике `expire_tick` снаряд ещё жив. Пока
`exploding`, коллизии не проверяются; каждый тик `--explode_ticks`, при
`<= 0` — `deletion_pending` (аналог `DeletionPending := Image.Finished`,
`ab_W03.pas:116`).

## 4. C++-сигнатуры и порядок `step`

### 4.1 Файлы и CMake

| Файл | Содержимое |
|---|---|
| `include/srhd/game/arcade/weapon.hpp` (новый) | `Weapon`, `initialize_weapon`, `can_fire_weapon` |
| `src/game/arcade/weapon.cpp` (новый) | таблица item 50..67 (минимум 52) |
| `include/srhd/game/arcade/world.hpp` | `Projectile`, `ProjectileKind`, поля `Ship`, `World` |
| `src/game/arcade/world.cpp` | fire, spawn, advance projectile, collision, sweep |
| `tests/game/arcade/weapon_tests.cpp` (новый) | A8-тесты |

Добавить `src/game/arcade/weapon.cpp` в `srhd_game_arcade`
(`CMakeLists.txt:252-259`), тест — по образцу `arcade_world_tests`
(`CMakeLists.txt:431-434`). Отдельный `projectile.cpp` не нужен: вся
коллизия требует `World::ships_`, поэтому снаряд живёт в `world.cpp`.

### 4.2 Сигнатуры

```cpp
// weapon.hpp
namespace srhd::game::arcade {
struct Ship;
struct Weapon { /* §1.1 */ };
void initialize_weapon(Weapon& weapon, std::uint8_t item_type);
bool can_fire_weapon(const Ship& ship, int index, int tick) noexcept;
} // namespace srhd::game::arcade
```

```cpp
// world.hpp
struct FireRequest { std::size_t ship; bool secondary; };

void request_fire_primary(std::size_t ship);
void request_fire_secondary(std::size_t ship);   // A8: no-op/отложено
std::vector<Projectile>& projectiles() noexcept;
const std::vector<Projectile>& projectiles() const noexcept;

private:
void consume_fire_requests();
bool try_fire(std::size_t ship_index, bool secondary);
std::size_t spawn_projectile(std::size_t source, int damage);
void advance_projectile(Projectile& projectile);
std::optional<std::size_t> find_projectile_hit(const Projectile&) const;
void apply_projectile_damage(std::size_t target, int amount);
void sweep_removed();
```

`request_fire_primary` только кладёт `FireRequest` в очередь; фактический
выстрел — в `consume_fire_requests` (аналог ввода до `UpdateState`).
`try_fire` использует `can_fire_weapon`, списывает заряд, пишет
`last_fire_tick`, спавнит снаряд. `request_fire_secondary` в A8 можно
сделать no-op, но сигнатуру оставить, чтобы не менять API позже.

### 4.3 `World::step`

```cpp
void World::step() {
  ++tick_;                                   // ab_MainForm.pas:2743
  consume_fire_requests();                   // fire до UpdateState, ab_MainForm.pas:2764-2766
  for (Ship& ship : ships_) update_state(ship);   // перезарядка + поворот
  for (Ship& ship : ships_) advance(ship);        // корабли раньше снарядов
  for (Projectile& p : projectiles_) advance_projectile(p);  // включая новые
  sweep_removed();                           // после всех Advance, ab_MainForm.pas:2779-2790
}
```

Существующий `update_state` (`world.cpp:14-25`) дополнить циклом по
`weapon_count` (§2.2); `advance` корабля (`world.cpp:27-134`) не менять.
`advance_projectile` вызывает `advance_projectile_body` (§3.1), затем
проверки §3.2-3.3. `sweep_removed` удаляет только `Projectile` с
`deletion_pending`; корабли с `health == 0` в A8 остаются в `ships_`, чтобы
индексы `source` не инвалидировались. Это осознанное упрощение (см. Q5).

## 5. Детерминированный тест-план

### 5.1 Сценарии `weapon_tests.cpp`

| # | Сценарий | Ожидание |
|---|---|---|
| T0 | `initialize_weapon(52)` | `kind=2, damage=12, range=900, interval=30, cost=200, recharge=2, ammo=max=1000` |
| T1 | `can_fire_weapon` на тиках 29/30 | 29 → false; 30 → true; индекс вне `[0,weapon_count)` → false; `ammo < cost` → false |
| T2 | 29 шагов с запросом огня | `projectiles().empty()`, ammo = 1000 |
| T3 | 30-й шаг с запросом огня | ровно 1 снаряд; `damage=12`; `source=0`; `state`/`velocity` равны состоянию корабля **до** шага; ammo = 802, `last_fire_tick = 30` |
| T4 | 31-й шаг | `distance_travelled > 0`; снаряд сместился вдоль bearing; `health` цели не менялся |
| T5 | цель на прямой, чётный тик | цель `health 200 → 188` ровно один раз; повторных вычитаний нет |
| T6 | тот же выстрел на нечётном тике | урона нет (`tick & 1`), снаряд жив |
| T7 | цель = владелец при `distance_travelled < 500` | урон 0, `health` = 200 |
| T8 | `projectile_lifetime_ticks = 5`, без цели | на тике 35 снаряд жив; на 36 — `exploding`; через `explosion_ticks` шагов удалён, урона нет |
| T9 | два `World` с одинаковыми запросами/целями | совпадают `tick`, число снарядов, `health`, `state` (побитово или `1e-12`) |
| T10 | существующие `arcade_world_tests` | не сломаны |

T5/T6 используют прямое заполнение `world.projectiles()` (mutable
accessor) либо выставление `weapons[0].last_fire_tick`, чтобы получить
нужную чётность без ожидания 30 тиков. T5 при попадании на тике 30 также
проверяет, что снаряд получает первый `advance` в тике выстрела (порядок
§4.3). Цель ставится на полярный угол чуть меньше 90° с большим
`collision_radius`, чтобы гарантированно попасть в радиус без sweep.

Критерий приёмки A8: детерминированный сценарий «корабль с item 52 →
выстрел на тике 30 → неподвижная цель на прямой» даёт на первом чётном
тике попадания `health == 188`, ровно один вычет, снаряд удаляется после
`projectile_explosion_ticks`. (В A6 §5.3 был пример Kind 0 с 196; здесь
W03 с уроном 12.)

### 5.2 Что отложено

- W01-самонаведение, W02-фазы/`ArmTick`, W05-веер/`TurnDelta`, W12-W15;
- несколько снарядов на выстрел, `Offset`, дочерние снаряды;
- столкновения снарядов со стенами, зонами и друг с другом;
- sweep по траектории (в оригинале его нет);
- щит, дружественный огонь `/4`, автопилот, сложность, `Disrupt`;
- импульс цели `Velocity / 2` (`ab_W03.pas:110-111`);
- звук, анимации, трейлы, лимит 30 W03;
- задержка смены слота игрока, авто-переключение при нехватке заряда,
  `AmmoModEnabled`;
- огонь ИИ внутри его `Advance` (`ab_ShipAI.pas:638-653`);
- `ObjectId` вместо индекса и удаление кораблей с `health == 0`.

### 5.3 Команды проверки

```sh
cmake -S port/cpp -B /tmp/srhd-a8-build
cmake --build /tmp/srhd-a8-build
ctest --test-dir /tmp/srhd-a8-build --output-on-failure
```

Отдельно — ASan/UBSan-сборка (как в существующих статус-документах),
предупреждения `-Wall -Wextra -Wpedantic` должны остаться нулевыми.

## 6. Открытые вопросы

1. **W03 или W01 первым?** W03 прямой, но не имеет `ExpireTick`; W01 проще
   для теста истечения (`tick + 30`), но требует решения по самонаведению.
   План выбирает W03 + конфиг `projectile_lifetime_ticks = 0`; подтвердить.
2. **Длительность взрыва.** `projectile_explosion_ticks = 5` — произвольная
   константа; в Pascal удаление привязано к `Image.Finished`
   (`ab_W03.pas:116`), точного числа тиков нет.
3. **Идентичность источника.** В A8 `std::optional<std::size_t>` и корабли
   не удаляются. Достаточно ли этого, или `ObjectId` нужен уже сейчас?
4. **Импульс цели.** Включать ли `Velocity / 2` в A8 (одна строка, но
   меняет физику и требует отдельного golden-теста) или отложить?
5. **Точность.** Оставлять `double` в `Ship::velocity`/`Projectile::velocity`
   (текущий порт) или переходить на `float` ради `TPointF`? От этого
   зависит допуск T9.
6. **Файловая раскладка.** Оставить `Weapon` в `weapon.hpp`, а `Projectile`
   в `world.hpp`, или выделить `projectile.hpp/.cpp` (как в A6 §4.1) даже
   ценой передачи коллизии обратно в `World`?
7. **Метка A8.** В `docs/agent-execution-plan.md` метки A5-A7 уже заняты;
   проверить, что A8 не конфликтует, перед сведением планов.
