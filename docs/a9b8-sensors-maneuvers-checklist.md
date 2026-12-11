# A9b8 (A9b4b) — сенсоры и манёвры: code-level чек-лист

Планировочный документ (read-only): `port/cpp`, тесты и другие документы не
меняются; создан только этот файл. Продолжение
`docs/a9b4b-sensors-maneuvers-impl.md`; здесь — короткий чек-лист правок поверх
текущего кода. Ссылки: `ab_*.pas` — натив
(`SRHDW-release-2025-10-13/source/arcade`), `world.*` — порт. В текущем порте
строки сдвинуты относительно impl-документа: `update_ai` —
`world.cpp:361-394`, `step` — `world.cpp:532-547`.

## 1. Поля и функции

### 1.1 `ShipAi` (`include/srhd/game/arcade/ai.hpp`, новый файл)

```cpp
enum class CombatManeuver : int {
  kUnselected = -1, kApproach = 0, kCloseEvasion = 1,
  kFlank = 2, kReverseTurn = 3, kFollowReverse = 4,
};

struct ShipAi {
  int target = -1;

  // цель/обратный пеленг, считаются после движения
  double target_bearing_delta = 0.0;
  double target_distance = 0.0;
  double reverse_target_bearing_delta = 0.0;
  double reverse_target_distance = 0.0;
  bool target_path_clear = false;

  // навигация (A9b4a)
  int current_zone = -1;
  bool inside_current_zone = false;
  double current_zone_bearing = 0.0;
  double current_zone_angular_radius = 0.0;
  bool heading_inside_current_zone = false;
  int route_zone = -1;
  double route_bearing = 0.0;
  double route_angular_radius = 0.0;
  bool heading_inside_route = false;

  // манёвр: scores не кэшируются, пересчитываются каждый тик
  CombatManeuver maneuver = CombatManeuver::kUnselected;
  int maneuver_until_tick = 0;
  bool incoming_threat = false;

  // сенсоры
  std::array<double, 8> obstacle_distances{};
  std::array<int, 8> obstacle_levels{};
  int next_obstacle_scan_tick = 0;
  double outer_avoidance_distance = 30.0;
  double middle_avoidance_distance = 30.0;
  double inner_avoidance_distance = 30.0;

  // per-ship LCG, не World::rng_state_
  std::uint32_t random_state = 1;
};
```

- [ ] Имена натива: `ObstacleDistances`/`ObstacleLevels`/`NextObstacleScanTick`
      (`ab_Ship.pas:33-35`), `CombatManeuver`/`ManeuverUntilTick`/
      `IncomingThreat` (`ab_ShipAI.pas:26-46`).
- [ ] `target_bearing_delta` = `Δ`; `reverse_target_bearing_delta` = `revΔ`
      (`ab_ShipAI.pas:422-423`).

### 1.2 Функции (`src/game/arcade/ai.cpp`)

```cpp
void update_ai_nav(const World&, Ship&, ShipAi&);
void update_obstacle_sensors(const World&, Ship&, ShipAi&);
void avoid_immediate_obstacle(const Ship&, ShipAi&);
void follow_route(const World&, Ship&, ShipAi&);
bool is_blocked(const World&, const Ship&, int route_zone);
void ai_think(const World&, Ship&, ShipAi&);

int score_approach(const Ship&, const ShipAi&);
int score_close_evasion(const Ship&, const ShipAi&);
int score_flanking(const Ship&, const ShipAi&);
int score_reverse_turn(const Ship&, const ShipAi&);
int score_reverse_following(const Ship&, const ShipAi&);

void apply_maneuver(const World&, Ship&, ShipAi&);
int random_range(ShipAi&, int a, int b);   // включительно
double weapon_min_range(const Ship&);      // 1e20 без оружия
double weapon_max_range(const Ship&);      // 0 без оружия
```

- [ ] `Weapon` (`world.hpp:19-27`) не имеет `range`. Рекомендуется helper
      `projectile_speed * lifetime_ticks` (для спавна A9a — 360), а не правка
      сериализации (`ab_Ship.pas:542-561`).
- [ ] `random_range`: 32-bit LCG `16807/127773/2836`, результат
      `a + |state-1| mod (b-a+1)` (`ab_Object.pas:378-391`).

### 1.3 `World` (`world.hpp`)

- [ ] Добавить `set_map(const ArcadeMap&)` (зоны, связи, точки, линии, граф);
      `set_zones` оставить, но очищать связи и граф (A9a-тесты).
- [ ] Добавить `const ZoneGraph& zone_graph() const`, `void ensure_ai()`.
- [ ] Приватные `update_ai_nav`, `update_obstacle_sensors`, `ai_think`;
      убрать `update_ai` (`world.hpp:111`).
- [ ] Поля: `std::vector<ArcadeZoneLink> zone_links_raw_; ZoneGraph zone_graph_;
      std::vector<ShipAi> ai_;`.
- [ ] `ensure_ai()` в начале `step`: `ai_.resize(ships_.size())`; индексы
      стабильны (`alive=false`, не удаление).
- [ ] `set_stop_map` (`world.hpp:99-102`) не менять.

### 1.4 `collision.*`

```cpp
void get_stop_line_distances(const SphericalState& source,
                             const std::vector<ArcadePoint>& points,
                             const std::vector<ArcadeLine>& lines,
                             double sphere_radius,
                             double& forward, double& backward);
bool stop_line_blocked(const SphericalState& source,
                       const SphericalState& target,
                       double sphere_radius);
```

- [ ] Добавить после `collide_and_reflect` (`collision.hpp:14`,
      `collision.cpp:11-32`); общий код не выделять.
- [ ] Нет коллизионных линий → `forward = backward = 1e20`.
- [ ] Для каждого конца: `D = spherical_distance`, `β = heading_difference`,
      `θ = D/R`; пропускать линию, если `θ >= π/2` (оба конца дальше 90°).
- [ ] `x = R*sin(θ)*sin(β)`, `y = R*sin(θ)*cos(β)`; пересечение `x1/x2` с осью
      даёт `hit`; `hit <= 0` → `forward = min(forward, -hit)`, иначе
      `backward = min(backward, hit)`.
- [ ] Перевод только при `d < 1e15 && d != 0`:
      `degrees(asin(clamp(d/R, 0, 1))) * (π*R/180)`.
- [ ] `stop_line_blocked` = `forward < spherical_distance(source, target)`
      (`ab_StopLine.pas:595-604`).
- [ ] Натив: `ab_StopLine.pas:520-593`.

## 2. Сенсоры и перезапись поворота

### 2.1 Сэмплирование (раз в 4 тика, после движения)

```text
if tick >= ai.next_obstacle_scan_tick:
    ai.next_obstacle_scan_tick = tick + 4
    пересчитать Outer/Middle/Inner
    4 x get_stop_line_distances -> 8 направлений
    level[i] по порогам
```

- [ ] Фаза: при `next_obstacle_scan_tick = 0` и `++tick_` сканы идут на тиках
      **1, 5, 9, …** (интервал, не `tick % 4 == 0`).
- [ ] `ab_Ship.pas:779-798`; порт — `update_obstacle_sensors`, после
      `advance` каждого корабля (натив `ab_Ship.pas:636`).
- [ ] Вызовы (`ab_Ship.pas:787-790` / `ab_Ship.pas:786-789`):
      `bearing` → `[0]/[4]`, `+45` → `[1]/[5]`, `+90` → `[2]/[6]`,
      `+135` → `[3]/[7]`.
- [ ] Направления: `[0]` вперёд, `[1]` передний правый, `[2]` правый,
      `[3]` задний правый, `[4]` назад, `[5]` задний левый, `[6]` левый,
      `[7]` **передний левый**. Метки `[3]/[7]` в
      `docs/a9b-arcade-extensions-plan.md:204` перепутаны — приоритет у натива.

### 2.2 Пороги и уровни

```text
TurnSpeed = 0: Outer = Middle = Inner = 30
иначе:
  Outer  = 180 / (TurnSpeed * TurnSpeedScale) * (5 * MaxSpeed)     / Pi * 2
  Middle = 180 / (TurnSpeed * TurnSpeedScale) * (5 * MaxSpeed / 4) / Pi * 2
  Inner  = 60

level = 0 if d > Outer
      = 1 if d > Middle
      = 2 if d > Inner
      = 3 otherwise
```

- [ ] Сравнения строгие; ровно `Outer` → 1, ровно `Middle` → 2, ровно `60` → 3.
- [ ] `ab_Ship.pas:763-777` (пороги), `ab_Ship.pas:791-795` (уровни).
- [ ] Гистерезис A9a `60/80` удалить: в нативе его нет.
- [ ] Порог и уровень считать по текущим `turn_speed * turn_speed_scale`;
      поэтому `update_state` идёт до `advance` и до сенсоров
      (порт `world.cpp:17-28`).

### 2.3 `avoid_immediate_obstacle` (последним в `ai_think`)

```text
if Thrust <= 0: return
if not (Levels[0] >= 3 || Levels[1] >= 3 || Levels[7] >= 3): return
if Levels[1] < Levels[7]:      turn_input = +100  // вправо свободнее
else if Levels[7] < Levels[1]: turn_input = -100  // влево свободнее
// равенство — turn_input не меняется
```

- [ ] Меняет **только** `turn_input`, тягу не трогает.
- [ ] Вызывается последним, после манёвра/маршрута/огня, поэтому
      перезаписывает поворот (`ab_ShipAI.pas:631`, `ab_ShipAI.pas:691-698`).
- [ ] Кламп до `turn_speed * turn_speed_scale` — позже, в `update_state`
      (`world.cpp:17-28`), не в avoidance.
- [ ] Старый безусловный `turn_input = ±100` (`world.cpp:385`) удалить вместе
      с `update_ai`.

## 3. Пять манёвров

### 3.1 Включение, выбор, удержание

- [ ] `TargetPathClear` считается после движения:
      `TargetPathClear = target_distance < forward` для луча на цель; без цели
      — `false` (`ab_ShipAI.pas:425-430`).
- [ ] Только при `TargetPathClear` (`ab_ShipAI.pas:501-551`):
      `tick > until` → `kUnselected`; удерживаемый манёвр сбрасывается при
      `score < 0` (score пересчитывается каждый тик).
- [ ] Если `maneuver < 0`, scores в порядке
      `Approach → CloseEvasion → Flank → ReverseTurn → FollowReverse`;
      `BestScore = 0`, сравнение строго `>` (score 0 не выбирается, при
      равенстве побеждает ранний).
- [ ] Новый манёвр: `until = tick + 100`; `kFollowReverse` — `tick + 500`
      (`ab_ShipAI.pas:517,524,531,538,544`); при удержании не продлевать.
- [ ] `TargetPathClear == false` → `kUnselected`, `until = 0`,
      `follow_route` (`ab_ShipAI.pas:553-558`).
- [ ] Если все scores `<= 0` — routine не вызывать; прежние `thrust`/
      `turn_input` сохранить, затем всё равно `avoid_immediate_obstacle`.

### 3.2 Scores

| Score | Формула | Натив |
|---|---|---|
| `ScoreApproach` | `1 + RandomRange(-1,1)`; диапазон `0..2` | `ab_ShipAI.pas:780-785` |
| `ScoreCloseEvasion` | `0`; `2` если `Distance<200 && \|Δ\|<40`; иначе `-1` если `\|Δ\|>90` | `ab_ShipAI.pas:798-808` |
| `ScoreFlanking` | `RandomRange(0,2)`; если `\|revΔ\|<30 && Distance<500`: `+1`, ещё `+1` если `\|Δ\|>\|revΔ\|`, `+1` если игрок и `Health<round(Max*0.4)`, `+1` если `IncomingThreat`, `+RandomRange(-1,1)`; затем `-1` если `Distance>500`, `-2` если `Health>Max*0.7` | `ab_ShipAI.pas:822-836` |
| `ScoreReverseTurn` | `0`; если `\|Δ\|>120` и (`Levels[3]==0` или `[4]==0` или `[5]==0`): `+3`, `+1` игроку при низком HP, `+RandomRange(-2,2)`; иначе `-1` | `ab_ShipAI.pas:848-860` |
| `ScoreReverseFollowing` | `0`; если `\|Δ\|<20 && \|revΔ\|<30 && Levels[4]<=1 && target.thrust<0`: `+2`, `+2` если `MaxRange*0.7<Distance`, `+RandomRange(-1,1)`; иначе `-1` | `ab_ShipAI.pas:870-882` |

- [ ] `Δ = target_bearing_delta`, `revΔ = reverse_target_bearing_delta`.
- [ ] `IncomingThreat` — **только для игрока**: враг не текущая цель,
      `|Δ|<5`, `Distance<400` (`ab_ShipAI.pas:483-497`). У ИИ — `false`.
- [ ] В ветке `FollowReverse` натив не обновляет `BestScore`
      (`ab_ShipAI.pas:542-545`); для parity сохранить (на результат не влияет,
      манёвр последний).
- [ ] `MinimumWeaponRange`/`MaximumWeaponRange` — min/max по оружию
      (`ab_Ship.pas:542-561`).

### 3.3 Управление

| Манёвр | `turn_input` | Тяга | Натив |
|---|---|---|---|
| `kApproach` | `Δ` | если `MinRange*0.8 < Distance`: `thrust = remap(\|Δ\|,0,180,2.5,0) * remap(Distance,100,1000,0.5,1)`; иначе `-1.8` | `ab_ShipAI.pas:765-777` |
| `kCloseEvasion` | `\|revΔ\|<20 ? -Δ : Δ` | `-1.8` | `ab_ShipAI.pas:788-795` |
| `kFlank` | `Δ>0 ? Δ-65 : Δ+65` | `remap(Distance,100,1000,0.5,1) * 2.5` | `ab_ShipAI.pas:811-819` |
| `kReverseTurn` | `Δ` | `-1.8` | `ab_ShipAI.pas:839-845` |
| `kFollowReverse` | **не трогать** `turn_input` | `-1.8` | `ab_ShipAI.pas:863-867` |

- [ ] `StartThrust = 2.5`, `StopThrust = 0`, `StartReverseThrust = -1.8`;
      `SetTurnInput` только пишет поле (`ab_Ship.pas:355-380`).
- [ ] `kFollowReverse` сохраняет поворот от `follow_route`/
      `follow_direct_destination` (`ab_ShipAI.pas:678-685`).
- [ ] `remap_clamped` зажимает тягу approach к `[0,2.5]`, flank — к
      `[1.25,2.5]` для `Distance` вне `[100,1000]`.

## 4. Порядок `step` и тесты

### 4.1 Текущий порядок (`world.cpp:532-547`)

```text
++tick_
update_ai()                         // world.cpp:534, решение до движения
update_state(ship) для всех         // world.cpp:17-28
advance(ship) для всех              // world.cpp:30-190
advance_projectiles()
if (tick_ & 1) == 0: resolve_projectile_hits(); repel_overlaps()
update_phase()
```

### 4.2 Целевой порядок

```text
++tick_
ensure_ai()
for ship: update_ai_nav(ship, ai)            // CurrentZone до движения
for ship: update_state(ship)                  // поворот + scales
for ship: advance(ship)                       // движение
for ship: update_obstacle_sensors(ship, ai)   // раз в 4 тика, после движения
for ship: if ai_enabled && alive: ai_think(ship, ai) // решение на след. тик
advance_projectiles()
if (tick_ & 1) == 0: resolve_projectile_hits(); repel_overlaps()
update_phase()
```

- [ ] Решение ИИ переносится после движения (нативная задержка 1 тик);
      эффект — со следующего тика.
- [ ] `ai_think` после движения **всех** кораблей — детерминированнее натива
      (`ab_MainForm.pas:2777-2789`), но поздние корабли видят ранних;
      зафиксировать тестом I1/F4.
- [ ] Выбор цели (ближайший враг) и firing-гейт `|Δ|<5` перенести в `ai_think`
      после `avoid_immediate_obstacle` (`ab_ShipAI.pas:632-655`).
- [ ] Удалить `World::update_ai` (`world.cpp:361-394`, объявление
      `world.hpp:111`).
- [ ] `set_map` строит `zone_graph_` через `ZoneGraph::build`
      (`nav.hpp:13-14`, `nav.cpp:18-69`); на тике граф не перестраивать.

### 4.3 Тесты

Новые файлы: `tests/game/arcade/ai_sensor_tests.cpp`,
`ai_maneuver_tests.cpp`, `ai_integration_tests.cpp`; обвязка как
`ai_tests.cpp:1-14`; `low_speed_drag = high_speed_drag = 0`.

- [ ] **S1–S6**: линия впереди; направления `[1]/[3]/[5]/[7]`; границы
      `Outer/Middle/Inner` (`0/1/2/3`, ровно порог → следующий уровень);
      темп сканов 1/5/9; `avoid` при `thrust<=0`, равенстве уровней, `±100`;
      `TurnSpeed=0 → все 30`.
- [ ] **A1–A4**: avoidance перезаписывает `turn_input`, но не `thrust`;
      `thrust=-1.8` → без изменений; равенство уровней → поворот манёвра;
      кламп `+100` до `turn_speed*scale`.
- [ ] **M1–M13**: score/управление всех пяти; `kFollowReverse` не меняет
      поворот; score `0` не выбирается; порядок при равенстве; удержание
      `+100`/`+500`; сброс по `score<0`; `TargetPathClear=false`;
      RNG-детерминизм.
- [ ] **I1–I5**: 1000 тиков — одинаковый hash при том же seed; 2–3 зоны по
      next-hop; 10 000 тиков без NaN/Inf; 100 кораблей без аллокаций в горячем
      цикле; задержка 1 тик.
- [ ] Регрессии: `arcade_ai_tests` (`ai_tests.cpp:52-57` — ИИ всё ещё
      поворачивает за 20 шагов), `arcade_world_tests`, `arcade_collision_tests`,
      `arcade_nav_tests`, `arcade_transition_tests`.
- [ ] CMake: `src/game/arcade/ai.cpp` в `srhd_game_arcade`
      (`CMakeLists.txt:252-262`); три таргета по образцу
      (`CMakeLists.txt:449-472`).
- [ ] Слайс: после `loop_world` 100 шагов (`srhd_vita_slice.cpp:2561-2574`)
      логи `arcade ai sensors/avoid/score/maneuver/threat`; рядом с
      `arcade nav` (`srhd_vita_slice.cpp:2660-2669`).

### 4.4 Приёмка

```sh
cmake -S port/cpp -B /tmp/srhd-a9b8-build
cmake --build /tmp/srhd-a9b8-build
ctest --test-dir /tmp/srhd-a9b8-build -R arcade --output-on-failure
```

- [ ] Release и ASan/UBSan; `-Wall -Wextra -Wpedantic` без предупреждений.
- [ ] Базовая линия — текущие 59/59 (`docs/a9b4-navigation-status.md:23`),
      плюс новые `arcade_ai_sensor_tests`, `arcade_ai_maneuver_tests`,
      `arcade_ai_integration_tests`.

## 5. Открытые вопросы

1. **Дистанции stop-линий.** Достаточно сферической аппроксимации
   `R*sin(θ)*sin/cos(β)` + `asin` или нужен точный look-at кадр на
   `SphereCameraDistance`? Допуск на `2Stars` и у полюсов?
2. **«256/60».** В нативе `Inner=60`, `Outer/Middle` динамические; считать ли
   «256/60» ошибочным требованием фиксированных порогов?
3. **Фаза скана.** Зафиксировать `1,5,9,…` (`tick % 4 == 1`) или `tick % 4 == 0`?
   Golden-replay зависит от абсолютной фазы.
4. **RNG.** Per-ship LCG (parity) или `World::rng_state_`? Если LCG — как
   выводить начальный seed каждого корабля?
5. **Дальность оружия.** Добавить `Weapon::range` или helper
   `projectile_speed * lifetime_ticks`? От этого зависят три score.
6. **`IncomingThreat` для ИИ.** Оставить `false` как в нативе или считать всем?
   Второе меняет `ScoreFlanking`.
7. **Округление HP.** Сравнивать `double` через `std::round(Max*0.4)` или
   хранить HP целым?
8. **Момент `ai_think`.** После всех `advance` (план) или внутри списка после
   каждого корабля (ближе к нативу)? Задержка 1 тик сохраняется в обоих.
9. **Удержание.** `until` от `tick_` (сброс на `t+101`) или от следующего тика?
10. **Нулевой score / потеря цели.** Порт не должен обнулять `thrust`/
    `turn_input`, иначе корабль «зависнет».
