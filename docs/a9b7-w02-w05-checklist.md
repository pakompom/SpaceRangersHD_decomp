# A9b7 — W02/W05: code-level чек-лист

Планировочный документ (read-only): `port/cpp`, тесты и другие документы не
меняются; создан только этот файл. Продолжение
`docs/a9b6-w02-w05-impl.md`; здесь — короткий чек-лист правок поверх текущего
кода. Ссылки: `ab_*.pas` — натив, `world.*` — порт.

## 1. Поля (world.hpp)

- [ ] `ProjectileKind` (`world.hpp:31`, перед `Projectile`):
      `kStraight, kW01, kW02, kW05`.
- [ ] `Weapon::kind = ProjectileKind::kStraight` (`world.hpp:19-27`).
- [ ] `Projectile` (`world.hpp:31-40`):

| Поле | Тип | Default | Назначение |
|---|---|---|---|
| `kind` | `ProjectileKind` | `kStraight` | ветка поведения |
| `mass` | `double` | `1.0` | `ab_W02/W05` Create |
| `thrust` | `double` | `0.0` | W02 1→2, W05 1.2 |
| `max_speed` | `double` | `100.0` | кламп тела |
| `collision_radius` | `double` | `1.0` | замена `+3.0` |
| `distance_travelled` | `double` | `0.0` | как у Ship |
| `exploding` | `bool` | `false` | взрыв |
| `explode_ticks` | `int` | `0` | headless `Image.Finished` |
| `phase` | `int` | `0` | W02: 0 launch / 1 armed / 2 boom |
| `arm_tick` | `int` | `0` | W02 `launch+25` |
| `turn_delta` | `double` | `0.0` | W05 градусы/тик |
| `disrupt` | `bool` | `false` | W05 `ApplyDamage(..., True)` |

- [ ] `Ship::disrupt_until_tick = 0` (`world.hpp:42-69`).
- [ ] `WorldConfig::projectile_explosion_ticks = 5` (`world.hpp:10-17`).
- [ ] `World::fire(int, double offset = 0.0)` (`world.hpp:84`).

## 2. Порядок тика и формулы

### 2.1 `World::step` (`world.cpp:506-520`)

```text
++tick_                                  // world.cpp:507
update_ai()
update_state(ship) для всех              // масштабы Disrupt
advance(ship) для всех
advance_projectiles()                    // движение + фазы + попадания
if (tick_ & 1) == 0: repel_overlaps()    // world.cpp:516-519
```

- [ ] попадания новых видов считать внутри `advance_projectiles` только при
      `(tick_ & 1) == 0` (`ab_Object.pas:222-226`); `kStraight` не менять.
- [ ] `kStraight`/`kW01` оставить как `world.cpp:423-473` + `475-504`.

### 2.2 Общее тело `advance_projectile_body(p)`

Вынести физику из `Ship::advance` (`world.cpp:34-126`), без гравитации/зон/
игрока:

```text
force = (sin(bearing), -cos(bearing)) * thrust
velocity += force / mass
speed = hypot(vx,vy); speed = min(speed, max_speed)
drag  = remap_clamped(speed, 0, max_speed,
                      config_.low_speed_drag, config_.high_speed_drag)  // :114-116
speed = max(0, speed - drag); scale (vx,vy) до speed
travel = degrees(atan2(vx, -vy))
state = advance_and_travel_bearing(state, travel, speed, sphere_radius) // :185-188
distance_travelled += speed
```

### 2.3 W02 — фазы (`ab_W02.pas:69-120`)

Порядок строгий: тело → попадание → `arm` → `expire` → seek:

```text
body(p)
if phase != 2 and even(tick):
    hit = find_projectile_hit(p)          // owner skip только при phase==0
    if hit: damage; phase=2; begin_explosion; return
if exploding: tick_explosion; return
if phase == 0 and tick_ > arm_tick:
    phase=1; velocity=(0,0); thrust=0      // ab_W02.pas:91-95
elif phase == 1 and tick_ > expire_tick:
    phase=2; begin_explosion               // без урона, ab_W02.pas:97-103
elif phase == 1 and source >= 0:
    enemy = nearest enemy with bearing
    if enemy and dist < 300:
        bearing = wrap(bearing + delta)    // МГНОВЕННО, не turn_speed
        thrust = 2; max_speed = 2          // ab_W02.pas:104-111
    else:
        velocity=(0,0); thrust=0           // ab_W02.pas:114-117
```

- [ ] `fire`: `kW02` → `velocity=ship.velocity`, `thrust=1`, `max_speed=100`,
      `phase=0`, `arm_tick=tick_+25`, `expire_tick=tick_+100` (`ab_W02.pas:53-65`).

### 2.4 Владелец (коллизия)

| Вид | Владелец | Ссылка |
|---|---|---|
| `kStraight`, `kW01`, `kW05` | исключать всегда | `ab_W01.pas:100-103`, `ab_W05.pas:100-101` |
| `kW02` phase 0 | исключать | `ab_W02.pas:80-81` |
| `kW02` phase 1 | **не** исключать (мина бьёт своего) | `ab_W02.pas:80-81` |
| `kW02` phase 2 | коллизий нет | `ab_W02.pas:78,83` |

- [ ] если первый коллайдер — исключаемый владелец, вернуть `nullopt` и **не
      искать** следующего (нативное «обнулить»).
- [ ] первый подходящий корабль в порядке вставки; `health<=0` пропускать;
      `distance <= p.collision_radius + target.collision_radius`.

### 2.5 W05 — TurnDelta и попадание (`ab_W05.pas:90-112`)

```text
body(p)
bearing = wrap(bearing + turn_delta)      // ПОСЛЕ тела, кажый тик
if exploding: tick_explosion; return
if even(tick):
    hit = find_projectile_hit(p)          // owner исключается всегда
    if hit: apply_damage(disrupt=true); begin_explosion; return
if tick_ > expire_tick: begin_explosion
```

- [ ] `fire`: `kW05` → `offset/5` в `turn_delta`, `velocity=ship.velocity`,
      `thrust=1.2`, `max_speed=100`, `expire_tick=tick_+25`, `disrupt=true`
      (`ab_W05.pas:65-86`). Боковой сдвиг при `offset!=0`:
      `advance_along_bearing(state, wrap(bearing+90), offset, radius)`.

### 2.6 Disrupt (`ab_Hit.pas:78-112,192-215`)

```text
amount = int(p.damage)
if tick_ < target.disrupt_until_tick:
    target.disrupt_until_tick += amount
    if target.is_player and target.disrupt_until_tick - tick_ > 350:
        target.disrupt_until_tick = tick_ + 350        # только при продлении
else:
    target.disrupt_until_tick = tick_ + amount         # без клампа
target.health = max(0, target.health - 2)
if health <= 0: kill_ship(index)                       # world.cpp:323-332
```

- [ ] `update_state` (`world.cpp:25-27`) домножать, а не затирать:
      `disrupt_speed/turn` = игрок `0.7/0.6`, иначе `0.5/0.4`, при
      `tick_ < disrupt_until_tick`; затем `* movement_scale`.
- [ ] `turn_input` применять в начале, используя масштабы прошлого тика
      (`world.cpp:17-24`).

## 3. Детерминированные тесты (`tests/game/arcade/weapons_tests.cpp`)

`low_speed_drag = high_speed_drag = 0`; порядок вставки кораблей фиксирован.

- [ ] **W2-1** `tick==ArmTick` → `phase=0`; `+1` → `phase=1`, `velocity=0`,
      `thrust=0`.
- [ ] **W2-2** phase 0, владелец в радиусе → `health` не меняется.
- [ ] **W2-3** phase 1, владелец в радиусе (чётный тик) → урон, `phase=2`.
- [ ] **W2-4** phase 1, враг `<300` → курс равен целевому (не `turn_speed`),
      `thrust=2`, `max_speed=2`.
- [ ] **W2-5** phase 1, враг `>300`/нет → стоит (`velocity=0`, `thrust=0`).
- [ ] **W2-6** `tick==ExpireTick` → `phase=1`; `+1` → `phase=2`, урона нет.
- [ ] **W5-1** `offset=5` → первый шаг по исходному курсу, `bearing` ровно `+1°`.
- [ ] **W5-2** `offset=0` → `bearing` не меняется.
- [ ] **W5-3** `tick==ExpireTick` → не `exploding`; `+1` → `exploding`, урона нет.
- [ ] **W5-4** попадание → `health-=2`, `disrupt_until_tick=tick+damage`.
- [ ] **W5-5** второе попадание до истечения → `until += damage`, HP ещё `-2`.
- [ ] **W5-6** игрок, `damage=200` затем `400` → остаток `until-tick <= 350`.
- [ ] **W5-7** под Disrupt: игрок `0.7/0.6`, не игрок `0.5/0.4` × `movement_scale`.
- [ ] **W5-8** Disrupt истёк → scales `== movement_scale`.
- [ ] **W5-9** W05 владелец — первый коллайдер → урона нет, следующая цель не
      ищется.
- [ ] **DET** два `World` на одном сценарии: `tick`, число снарядов, `phase`,
      `bearing`, `health`, `disrupt_until_tick` совпадают (`<=1e-12`).
- [ ] **REG** W01-тест (`weapons_tests.cpp:59-78`) и `kStraight` без регрессий.

Точные числа: `weapon.damage=20` → `200->198`, `until=tick+20`; повтор — `196`
и `+20`. Для W5-6: `damage=200` (без клампа), затем `damage=400` → кламп 350.

### Acceptance

- [ ] W2-*, W5-*, DET, REG зелёные в Release и ASan/UBSan.
- [ ] `-Wall -Wextra -Wpedantic` без предупреждений.
- [ ] допуски: логика фаз/курса `1e-9`, golden с нативным drag `1e-3…1e-4`.

```sh
cmake -S port/cpp -B /tmp/srhd-a9b7-w02w05-build
cmake --build /tmp/srhd-a9b7-w02w05-build
ctest --test-dir /tmp/srhd-a9b7-w02w05-build --output-on-failure
```

## 4. Открытые вопросы

1. Метка: A9b6 занят кэшем карты — оставить A9b7 или переименовать?
2. `Weapon::kind` нужен публично или достаточно выводить W01 из `turn_speed`,
   а W02/W05 — из новых полей?
3. `projectile_explosion_ticks=5` — эталон или брать из анимации?
4. Заменять `+3.0` (`world.cpp:490`) на сумму радиусов для всех видов или только
   для W02/W05?
5. Истечение: у `kStraight` `>=` (`world.cpp:428`), у W02/W05 строго `>`;
   оставить разную семантику?
6. Disrupt-кламп 350 — только при продлении (нативно) или на любое попадание?
