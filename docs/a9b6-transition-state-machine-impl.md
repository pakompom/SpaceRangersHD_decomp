# A9b6 — аркада: конечный автомат переходов и выхода (план реализации)

Планировочный документ (read-only). `port/cpp`, существующие документы и
исходники **не меняются**, коммитов нет; создан только этот файл. Он переводит
уже сделанный срез A9b5 (`docs/a9b5-transitions-rewards-status.md`) в
code-level план полного автомата переходов: бой → победа/выход → рост `D` →
карта/следующее пространство → бой, плюс `BeginBattleExit`.

Обозначения: `ab_MainForm.pas:2061` — строка release-дерева
`SRHDW-release-2025-10-13/source/arcade`; `world.cpp:315` — строка порта.
Углы — градусы, расстояния — arc units сферы радиуса `SphereRadius`
(`ab_Global.pas:95`, по умолчанию 1000). Один тик — 20 мс. Номера строк порта
зафиксированы на текущем дереве (после A9b5) и при реализации сверяются.

> **Границы.** A9b6 — подфаза аркадной линии, не пункт
> `docs/agent-execution-plan.md`. Параллельный срез A9b6 —
> `docs/a9b6-map-cache-offscreen-impl.md` (кэш карты/offscreen); он **не**
> входит сюда. Награды/предметы — остаток A9b5 и сюда не входят.

## 0. Краткий итог

| Вопрос | Решение |
|---|---|
| Фазы | `kBattle → kZoomOut → kMapTravel → kZoomIn → kBattle`, плюс `kVictoryPanel`, `kBattleExit`, `kDefeat` |
| Событие выхода | один latch `ExitEvent` в `World`, не очередь |
| Приоритет objective | выход (если latch) → поражение → победа → активно; детали §3.3 |
| Триггер | первая содержащая зона `Kind<5`, `distance < Zone.Radius` (units), затем `Kind∈2..4` |
| Камера | `D`-переход с формулами `ab_MainForm.pas:2698-2725`; `near=R+1300`, `far=R+20000` |
| Следующее пространство | обратный Дейкстра `cost(u→v)=u.Danger+0.001`, затем roll `1..100<=Danger` |
| Где живёт состояние | `World` — выход/победа/пространство; `ArcadeJourney` — маршрут; слайс — фаза, камера, загрузка `.map` |
| Отложено | реальный `ABMap`-каталог, цвета `ExitLink`, UI победы/поражения, Keller, награды/предметы |

## 1. Сверка с текущим деревом

`docs/a9b5-transitions-rewards-impl.md` — полный проект; фактически в дереве
реализован **урезанный** A9b5 (см. статус): есть `kReachedExit`,
`player_in_trigger_zone`, `kill_ship`, `reward_tier`, но нет `ExitEvent`,
`current_space`, `ArcadeJourney`, камеры перехода. Ниже — реальные точки, на
которые опирается план.

| Что | Сейчас в порте | Натив |
|---|---|---|
| `ObjectiveKind` | `kActive/kVictory/kDefeat/kReachedExit` (`world.hpp:29`) | `Kind=2..4` → выход (`ab_MainForm.pas:2791-2792`) |
| Триггер | прямой скан `Kind=2..4`, `distance <= radius_degrees + zone_radius` (`world.cpp:296-321`, сравнение `:315`) | первая `Kind<5`, `distance < Zone.Radius` (`ab_Zone.pas:483-491`) |
| Смерть | `kill_ship(index)` — health/alive/velocity (`world.cpp:323-332`), без latch победы | `Destroy` ставит `ArcadeEnemiesDefeated`, `ShowVictory` (`ab_Ship.pas:157-181`) |
| `objective()` | поражение → выход → победа (`world.cpp:342-359`) | выход имеет приоритет над панелью победы (§3.3) |
| Порядок тика | `++tick → ai → state → advance → projectiles → hits(even)` (`world.cpp:506-520`) | `IncTick → UpdateState → Advance → приход в зону` (`ab_MainForm.pas:2740-2804`) |
| Выход/пространство | нет полей | `ExitEvent`, `current_space`, `NextArcadeSpace` |
| Камера | фиксированная `D=R+1300` в слайсе (`srhd_vita_slice.cpp:2577-2580`) | `StartTransition/TransitionSpeed` (`ab_MainForm.pas:2698-2725`) |
| Граф пространств | нет; `ArcadeMap` только зоны/точки/линии (`map.hpp:53-62`) | `BuildSpaceRoute`, `NextArcadeSpace` (`ab_MainForm.pas:3665-3702, 2608-2637`) |
| Отложено в A9b5 | «полный state machine переходов/боевого выхода» (`a9b5-transitions-rewards-status.md:30-33`) | — |

**Ключевой дефект, который нужно закрыть первым.** `player_in_trigger_zone`
сравнивает arc-расстояние с `radius_degrees` (градусы как units,
`world.cpp:315`), тогда как натив сравнивает с `Zone.Radius =
Pi*SphereRadius*RadiusDegrees/180` (`ab_Zone.pas:174,486`). С `RadiusDegrees=100`
порог в порте ≈105 units вместо ≈1745. Кроме того, скан `Kind=2..4` не
учитывает перекрывающую `Kind=0/1`, которая в нативе выбирается первой.

## 2. Фазы, события и latch-и

### 2.1 Нативные режимы `ArcadeViewMode`

| `ArcadeViewMode` | Роль | Вход/выход | Строки |
|---|---|---|---|
| `0` | бой | `ResetBattleControls` (`:2050`); тик боя `:2740-2805` | `ab_MainForm.pas:2740-2805` |
| `1` | рост `D` (zoom-out) | `BeginMapTransition` ставит `1`, `TransitionSpeed=10` | `:2061,2070`; тик `:2712-2725` |
| `2` | карта/движение по маршруту | `EnterMapView` ставит `2` | `:2087`; движение `:2592-2637` |
| `3` | падение `D` (zoom-in) | `EnterCurrentSpace` ставит `3`, `D=R+far`, `speed=500` | `:2168,2416-2417`; тик `:2698-2711` |
| `4` | диалог Keller | `BeginKellerDialogTransition` | `:3845` (отложено) |
| `5` | выход из боя | `BeginBattleExit` ставит `5` | `:3882`; прогресс `:2726-2739` |

### 2.2 Предлагаемые фазы

Новый `include/srhd/game/arcade/transition.hpp` (header-only или `.cpp`):

```cpp
enum class ArcadePhase {
  kBattle,       // World::step, ввод/ИИ/снаряды
  kVictoryPanel, // бой остановлен, панель победы (слайс/UI)
  kZoomOut,      // D: R+near -> R+far
  kMapTravel,    // движение по маршруту к NextArcadeSpace
  kZoomIn,       // D: R+far -> R+near
  kBattleExit,   // BeginBattleExit: снимок и return screen
  kDefeat,       // поражение/обратный отсчёт (отложено)
};
```

Соответствие нативу: `kBattle↔0`, `kZoomOut↔1`, `kMapTravel↔2`,
`kZoomIn↔3`, `kBattleExit↔5`; `kVictoryPanel` — UI-состояние внутри `0`
(панель открывается в `Destroy`, `ab_Ship.pas:180`), `kDefeat` — ветка
`:2511-2538`.

### 2.3 События и latch-и

| Событие | Источник | Latch/поле | Потребитель |
|---|---|---|---|
| Вход в `Kind=2..4` | `ab_MainForm.pas:2791-2792` | `ExitEvent{reason=kZone/kJumpHole}` | `update_objective_and_exit` §3 |
| Подтверждение победы | `ab_MainForm.pas:703-708` | `request_exit(kVictoryExit)` | `BattleKeyDown` → слайс |
| Победа в бою | `ab_Ship.pas:166-180` | `enemies_defeated_` | `kill_ship` §3 |
| Конец маршрута | `ab_MainForm.pas:2639-2646, 2655-2668` | `request_exit(kBattleExit)` | слайс |
| `D` достиг `R+far` | `ab_MainForm.pas:2720-2723` | `CameraTransition.distance` | `EnterMapView` |
| Прибытие в узел | `ab_MainForm.pas:2605-2611` | `journey_.arrive()` | roll боя |
| `D` достиг `R+near` | `ab_MainForm.pas:2706-2709` | — | `ResetBattleControls` → `kBattle` |
| Поражение | `ab_MainForm.pas:2511-2538` | `ObjectiveKind::kDefeat` | отложено |

**Инварианты latch-ей.**

1. `ExitEvent` ставится **один раз**: `update_objective_and_exit` и
   `request_exit` не перезаписывают ненулевой `reason`.
2. `take_exit_event()` возвращает копию и обнуляет latch; второй вызов —
   `std::nullopt`.
3. `enemies_defeated_` ставится только из `kill_ship`, не из внешней записи
   `alive/health`.
4. `enter_space` обнуляет `exit_event_`, `enemies_defeated_`,
   `projectiles_`, `ships_`; `tick_` **не** уменьшается (детерминизм).
5. Пока `exit_event_.reason != kNone`, фазовые переходы не начинают новый бой
   (`enter_space` не вызывается) до `take_exit_event()`.

### 2.4 Порядок боевого тика

Текущий порядок (`world.cpp:506-520`) сохраняется, добавляется только
финальная проверка выхода:

```text
++tick_
update_ai()
for ship in ships: update_state(ship)
for ship in ships: advance(ship)          // zone-damage -> kill_ship(ship, -1)
advance_projectiles()
if ((tick_ & 1) == 0):
    resolve_projectile_hits()             // kill_ship(target, projectile.source)
    repel_overlaps()
update_objective_and_exit()               // §3.3
```

Попадания остаются на чётных тиках (`world.cpp:516`); тест на тик смерти
должен либо звать `kill_ship`, либо ставить `health=0`, а не ждать снаряд на
нечётном тике. `update_objective_and_exit` — строго последним, после всех
летальных исходов.

### 2.5 Порядок тика перехода (слайс)

```text
switch phase:
  kBattle:
    world.step()
    ev = world.take_exit_event()
    if ev: on_exit(ev)                    // §3.4
  kVictoryPanel:
    if confirm: world.request_exit(order==soJumpHole || active_request
                                   ? kJumpHole : kVictoryExit)
  kZoomOut:
    advance_camera_zoom_out(cam, R+far)
    if cam.distance >= R+far: cam.distance=1000+near; phase=kMapTravel
  kMapTravel:
    advance_map_travel()                  // 4 units/tick, §5.3
    on_arrival: roll → enter_space → phase=kZoomIn, либо следующий узел,
                либо request_exit(kBattleExit)
  kZoomIn:
    advance_camera_zoom_in(cam, R+near)
    if reached: phase=kBattle; reset_controls()
  kBattleExit:
    snapshot = world.battle_exit_snapshot(); apply_campaign(snapshot)
```

## 3. `ExitEvent`, причины и приоритет

### 3.1 Типы (в `world.hpp` рядом с `ObjectiveKind`, `world.hpp:29`)

```cpp
enum class ExitReason {
  kNone,
  kZone,        // автоматический вход в Kind=2..4
  kVictoryExit, // подтверждение панели победы
  kJumpHole,    // order_black_hole -> BeginBattleExit
  kBattleExit,  // конец маршрута/принудительный выход
};

enum class ReturnScreen { kNone, kStarMap, kScriptArcade };

struct ExitEvent {
  ExitReason reason = ExitReason::kNone;
  int from_space = -1;  // current_space_ на момент latch
  int exit_zone = -1;   // индекс в zones_; -1 для панели/боевого выхода
  int tick = 0;
};

struct BattleExitSnapshot {
  ExitReason reason = ExitReason::kNone;
  double hull_points = 0.0;          // PlayerArcadeShip.Health
  bool clear_in_hyperspace = false;  // !(Order in [soJump, soJumpHole])
  int surviving_ships = 0;           // ReportSurvivingShips; пока 0
  ReturnScreen return_screen = ReturnScreen::kNone;
};
```

`ExitEvent` — latch, а не очередь: одновременно живёт не более одного события.

### 3.2 `request_exit` / `take_exit_event`

```cpp
void World::request_exit(ExitReason reason) {
  if (reason == ExitReason::kNone) return;
  if (exit_event_.reason != ExitReason::kNone) return; // монотонный latch
  exit_event_ = ExitEvent{reason, current_space_, -1, tick_};
}

std::optional<ExitEvent> World::take_exit_event() {
  if (exit_event_.reason == ExitReason::kNone) return std::nullopt;
  ExitEvent event = exit_event_;
  exit_event_ = {};
  return event;
}
```

### 3.3 Триггер и приоритет objective

Faithful-поиск первой содержащей зоны `Kind<5` (`ab_Zone.pas:483-491`):

```cpp
int World::find_containing_zone(const Ship& player) const {
  for (std::size_t i = 0; i < zones_.size(); ++i) {
    const ArcadeZone& zone = zones_[i];
    if (zone.kind >= 5) continue;                       // ab_Zone.pas:483
    SphericalState center;
    center.longitude = zone.longitude;
    center.polar = zone.polar_angle;
    const double radius =
        k_pi * config_.sphere_radius * zone.radius_degrees / 180.0; // :174
    if (spherical_distance(player.state, center, config_.sphere_radius) <
        radius) {                                       // :486
      return static_cast<int>(i);
    }
  }
  return -1;
}

void World::update_objective_and_exit() {
  if (exit_event_.reason != ExitReason::kNone) return;  // latch
  const int player = find_player_index();
  if (player < 0) return;
  const Ship& ship = ships_[static_cast<std::size_t>(player)];
  if (!ship.alive || ship.health <= 0.0) return;        // :2791
  const int zone_index = find_containing_zone(ship);
  if (zone_index < 0) return;
  const ArcadeZone& zone = zones_[static_cast<std::size_t>(zone_index)];
  if (zone.kind < 2 || zone.kind > 4) return;           // :2792
  exit_event_ = ExitEvent{
      config_.jump_hole_exit ? ExitReason::kJumpHole : ExitReason::kZone,
      current_space_, zone_index, tick_};
}
```

`objective()` — рекомендуемая форма (совместима с уже сделанным срезом):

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
  if (enemies_defeated_ || hostiles_alive(ships_[player].team) == 0) {
    return ObjectiveKind::kVictory;
  }
  return ObjectiveKind::kActive;
}
```

Приоритет по нативу:

1. **Выход** — latch `ExitEvent` даёт `kReachedExit`.
2. **Поражение** — мёртвый игрок без latch победы.
3. **Победа** — `enemies_defeated_` или ноль живых врагов при живом игроке.
4. **Активно**.

Почему победа не перебивает выход: в одном тике `Destroy` последнего врага
открывает панель (`ab_Ship.pas:180`), но проверка зоны идёт **после**
`Advance` (`ab_MainForm.pas:2790-2803`), а `BeginMapTransition` сразу вызывает
`CloseVictory` (`:2057`). Поэтому `kReachedExit` приоритетнее `kVictory`, как
и в текущем `world.cpp:352-357`.

`enemies_defeated_` ставится в `kill_ship` только при живом игроке:

```cpp
void World::kill_ship(int index, int source) {
  (void)source;
  if (index < 0 || static_cast<std::size_t>(index) >= ships_.size()) return;
  Ship& ship = ships_[static_cast<std::size_t>(index)];
  if (!ship.alive && ship.health <= 0.0) return;        // идемпотентно
  ship.health = 0.0;
  ship.alive = false;
  ship.velocity_x = 0.0;
  ship.velocity_y = 0.0;

  if (ship.is_player) return;
  const int player = find_player_index();
  if (player < 0) return;
  Ship& player_ship = ships_[static_cast<std::size_t>(player)];
  if (!player_ship.alive || player_ship.health <= 0.0) return;
  if (ship.team == player_ship.team) return;
  if (hostiles_alive(player_ship.team) != 0) return;

  enemies_defeated_ = true;
  player_ship.thrust = 0.0;        // StopThrust (ab_Ship.pas:168)
  player_ship.turn_input = 0.0;    // SetTurnInput(0) (ab_Ship.pas:169)
}
```

Порядок в `kill_ship` — контракт: `alive=false` до подсчёта `living`; победа
только при живом игроке. Поэтому `kill_ship(враг)` → `kill_ship(игрок)` даёт
`kVictory`, обратный порядок — `kDefeat` (нативная зависимость от порядка
`Destroy`, `ab_Ship.pas:157-181`). Прямая запись `alive=false` в `ai_tests`
не ставит latch, и после смерти игрока остаётся `kDefeat` — существующий тест
`ai_tests.cpp:59-69` сохраняется.

### 3.4 `ExitReason` → действие сессии

| Reason | Действие | Натив |
|---|---|---|
| `kZone` | `kZoomOut` → маршрут → следующее пространство | `ab_MainForm.pas:2796-2802` |
| `kVictoryExit` | `kZoomOut` после подтверждения панели | `:707-708` |
| `kJumpHole` | `BeginBattleExit`, новая карта не грузится | `:2795` |
| `kBattleExit` | `BeginBattleExit`, новая карта не грузится | `:2639-2646, 2668, 3850-3890` |

`kJumpHole` и `kBattleExit` — не переход по маршруту: сессия применяет
`BattleExitSnapshot` и уходит на `return_screen`. `kZone`/`kVictoryExit` —
только переход.

### 3.5 `battle_exit_snapshot`

```cpp
BattleExitSnapshot World::battle_exit_snapshot() const {
  BattleExitSnapshot snapshot;
  snapshot.reason = exit_event_.reason;
  const int player = find_player_index();
  if (player >= 0) {
    snapshot.hull_points = ships_[player].health;              // :3859
    snapshot.clear_in_hyperspace =
        !(config_.jump_order || config_.jump_hole_exit);       // :3860
  }
  snapshot.surviving_ships = 0;  // нет script_label; отложено
  snapshot.return_screen =
      config_.active_arcade_request ? ReturnScreen::kScriptArcade
                                    : ReturnScreen::kStarMap;  // :3862-3870
  return snapshot;
}
```

`hull_points` и `InHyperspace` живут **только** здесь (один источник истины);
`CampaignDelta`/очки не дублируют их. `surviving_ships` остаётся 0, пока у
`Ship` нет `script_label` (`ab_MainForm.pas:1513-1538` отложен).

## 4. Камера `D`-перехода

### 4.1 Константы

| Имя | Значение | Источник |
|---|---|---|
| `SphereRadius` (`R`) | 1000 | `ab_Global.pas:95` |
| `SphereNearCameraOffset` (`near`) | 1300 | `ab_Global.pas:97` |
| `SphereFarCameraOffset` (`far`) | 20000 | `ab_Global.pas:98` |
| `ArcadePathStep` | 4 units/tick | `ab_Global.pas:111` |

Рабочие дистанции: `near_distance = R + 1300`, `far_distance = R + 20000`.
Камера в порте — `ArcadeCamera::distance` (`camera.hpp:11`); сама математика
проекции не меняется.

### 4.2 Рост `D` (zoom-out, режим 1)

`BeginMapTransition` ставит `ArcadeViewMode=1` и `TransitionSpeed=10`
(`ab_MainForm.pas:2061,2070`), `D` — текущая боевая `R+near`. Далее каждый тик
(`ab_MainForm.pas:2712-2725`):

```text
step = 1000
if step > speed: step = min(step, speed + 20)
else if step < speed: step = max(step, speed - 5)
speed = step
D += step
if D >= R + far: D = R + far; EnterMapView()
```

Смысл: скорость разгоняется от 10 до 1000 по +20, затем `D` добирает до
`R+far`; перелёт защёлкивается в `EnterMapView` (`:2723`).

### 4.3 Падение `D` (zoom-in, режим 3)

`EnterCurrentSpace` ставит `D=R+far`, `TransitionSpeed=500`
(`ab_MainForm.pas:2416-2417`) и `ArcadeViewMode=3`. Каждый тик
(`ab_MainForm.pas:2698-2711`):

```text
step = max(10, (D - (R + near)) / 20)
if step > speed: step = min(step, speed + 50)
else if step < speed: step = max(step, speed - 10)
speed = step
D -= step
if D <= R + near: D = R + near; ResetBattleControls()   // ArcadeViewMode=0
```

Это нелинейное торможение: `step` пропорционален оставшемуся пути, но не
меньше 10 и сглажен по `speed` (+50/−10). В конце — `D=R+near`, `kBattle`.

### 4.4 Нюанс `EnterMapView`

`EnterMapView` выставляет `SphereCameraDistance := 1000 + SphereNearCameraOffset`
(`ab_MainForm.pas:2116`) — это **не** `R+near`, а жёсткие 2300. При `R=1000`
совпадает; при другой `R` — расхождение. Для faithful-порта использовать
`1000.0 + near_offset` при входе в `kMapTravel`, а не `R+near`. Скорость
`TransitionSpeed` в `EnterMapView` не сбрасывается; в режиме 2 она не нужна.

### 4.5 Чистая функция (тестируемо без GPU)

`include/srhd/game/arcade/transition.hpp`:

```cpp
struct CameraTransition {
  double distance = 0.0;
  double speed = 0.0;
};

// true, если цель достигнута на этом тике.
bool advance_camera_zoom_out(CameraTransition& t, double far_distance);
bool advance_camera_zoom_in(CameraTransition& t, double near_distance);
```

Слайс вызывает их один раз на тик и переносит `t.distance` в
`ArcadeCamera::distance`. `kZoomOut`/`kZoomIn` завершаются за конечное число
тиков, `D` не выходит за `[R+near, R+far]`.

## 5. Следующее пространство и карта

### 5.1 Маршрут: обратный Дейкстра

`BuildSpaceRoute` (`ab_MainForm.pas:3665-3702`) считает стоимость ребра по
**danger источника**, а не цели:

```text
cost(u -> v) = u.Danger + 0.001        // :3693-3696
```

Отсюда `ArcadeJourney::plan_route(from, to)` строит `route_` без `from`,
включая `to`; при равенстве — меньший `id` (детерминированный tie-break).

### 5.2 Выбор `MapPath`

Для каждого пространства (кроме `BoundaryKind=1`, `:1955`) натив выбирает блок
`ABMap` по числу исходящих связей (`Portal = OutgoingCount`) и весу `Priority`
(`ab_MainForm.pas:1947-1988`); `ActiveArcadeRequest`/`KellerArcadeShip`
переопределяют путь (`:1962-1963`). В A9b6 это **не** реализуется: путь
берётся из синтетического `ArcadeSpace::map_path` (§5.5). Реальный каталог —
отложен.

### 5.3 Движение по карте и roll боя

После `EnterMapView` (`ArcadeViewMode=2`) игрок идёт по `ShipPath` к
`NextArcadeSpace` со скоростью `ArcadePathStep=4` (`ab_MainForm.pas:2598-2604`).
По прибытии (`:2605-2611`):

```text
CurrentArcadeSpace = NextArcadeSpace
RouteSpaces.Delete(NextArcadeSpace)
NextArcadeSpace = nil
if space has a TabShip and RandomRange(1,100) <= space.Danger:
    EnterCurrentSpace()                    // бой
else:
    продолжить маршрут или BuildSpaceRoute // :2623-2637
```

В порте «есть ли `TabShip`» заменяется на `ai_ship_count > 0`; сам roll
детерминирован через `journey.should_enter_battle(space, seed)`
(локальный xorshift, не боевой RNG). Загрузка `.map` и `enter_space` — в слайсе
по `space.map_path`.

### 5.4 Конец маршрута

Если `current_space == end_space` и боя нет, натив уходит в `BeginBattleExit`
(`ab_MainForm.pas:2655-2668`); после победы на последнем пространстве сессия
также вызывает `request_exit(kBattleExit)` (`:2639-2646`). `BeginBattleExit`
не грузит новую карту, а ставит `Next/CurrentArcadeSpace := EndArcadeSpace`
(`:3883-3884`) и фазу `5`.

### 5.5 `ArcadeJourney`

Новый `include/srhd/game/arcade/journey.hpp` + `src/game/arcade/journey.cpp`:

```cpp
struct ArcadeSpace {
  int id = -1;
  std::string map_path;
  double danger = 0.0;            // CurrentArcadeSpace.Danger
  double approach_danger = 0.0;   // TabSpace.ApproachDanger
  bool boundary = false;          // BoundaryKind=1 (старт/финиш)
  double map_x = 0.0;             // TabSpace.MapPosition
  double map_y = 0.0;
  std::vector<int> links;         // исходящие id
};

class ArcadeJourney {
 public:
  void set_spaces(std::vector<ArcadeSpace> spaces, int start, int end);
  bool plan_route(int from, int to);   // cost(u->v)=u.danger+0.001
  bool at_end() const;                 // route_ пуст
  int next_space() const;              // -1, если пуст
  int arrive();                        // снимает голову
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
};
```

`should_enter_battle`:

```text
if space.danger <= 0 -> false
r = seed ? seed : 1; xorshift(r); roll = 1 + r % 100
return roll <= floor(space.danger)     // ab_MainForm.pas:2618
```

`World::enter_next_space` (сессия передаёт уже загруженную карту):

```cpp
void World::enter_next_space(const ArcadeMap& next_map, int ai_ship_count) {
  const int next = journey_.next_space();
  if (next < 0) { request_exit(ExitReason::kBattleExit); return; }
  const unsigned int seed = journey_.seed_for(next);
  enter_space(next_map, next, seed, ai_ship_count);
  journey_.arrive();
}
```

## 6. Предлагаемые правки C++

### 6.1 `world.hpp`

После `ObjectiveKind` (`world.hpp:29`) добавить `ExitReason`, `ReturnScreen`,
`ExitEvent`, `BattleExitSnapshot` (§3.1). В `WorldConfig` (`world.hpp:10-17`):

```cpp
bool jump_hole_exit = false;      // GetPlayer.Order = order_black_hole
bool jump_order = false;          // GetPlayer.Order = order_jump
int ai_ship_count = 3;            // было жёстко 3 в spawn_demo
bool active_arcade_request = false;
ReturnScreen script_return_screen = ReturnScreen::kStarMap;
```

В `World` (после `objective()/step()`, `world.hpp:84-101`):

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

Приватно (`world.hpp:103-109`) добавить `find_player_index`,
`find_containing_zone`, `update_objective_and_exit`, `spawn_ships`. Члены
(`world.hpp:111-118`): `ExitEvent exit_event_{}; bool enemies_defeated_=false;
int current_space_=-1; ArcadeJourney journey_;`. Подключить
`journey.hpp`, `<optional>`, `<cstdint>`.

### 6.2 `world.cpp`

- `find_containing_zone` (§3.3) заменить текущий скан `player_in_trigger_zone`
  (`world.cpp:296-321`). `player_in_trigger_zone()` оставить обёрткой:
  `zi = find_containing_zone(player); return zi>=0 && kind∈2..4;`.
- `kill_ship` (`world.cpp:323-332`) расширить до версии §3.3 с latch победы.
  Вызовы: зона (`world.cpp:99`) и снаряды (`world.cpp:493`) передают
  `source = -1`/`projectile.source`.
- `objective()` (`world.cpp:342-359`) — версия §3.3 (latch победы вместо
  проверки `hostiles_alive` после смерти игрока).
- `hostiles_alive` (`world.cpp:286-294`) дополнить `health > 0.0` — убирает
  зависимость от того, успел ли `kill_ship` обработать урон зоны.
- `step()` (`world.cpp:506-520`) — добавить `update_objective_and_exit()`
  последним; остальной порядок не трогать.
- `spawn_demo` (`world.cpp:220-284`) разделить: `spawn_ships(seed,
  ai_ship_count)` + `spawn_demo`-обёртка (`set_zones` + `spawn_ships`).
  Число ИИ — `config_.ai_ship_count` вместо `3` (`world.cpp:259`).
- `enter_space` (§6.3) сбрасывает выход/победу/снаряды, ставит зоны/точки/линии
  из `map`, `current_space_ = space_id`, `tick_` не меняет.

```cpp
void World::enter_space(const ArcadeMap& map, int space_id,
                        unsigned int seed, int ai_ship_count) {
  ships_.clear();
  projectiles_.clear();
  exit_event_ = {};
  enemies_defeated_ = false;
  current_space_ = space_id;
  zones_ = map.zones;
  stop_points_ = map.points;
  stop_lines_ = map.lines;
  spawn_ships(seed, ai_ship_count);
}
```

### 6.3 Новые файлы

| Файл | Содержимое |
|---|---|
| `include/srhd/game/arcade/journey.hpp` + `src/.../journey.cpp` | `ArcadeSpace`, `ArcadeJourney` (§5.5) |
| `include/srhd/game/arcade/transition.hpp` (+ `.cpp` при необходимости) | `ArcadePhase`, `CameraTransition`, `advance_camera_zoom_*` (§4.5) |
| `tests/game/arcade/transition_state_tests.cpp` | тесты §7.1 |

`CMakeLists.txt`: новые `.cpp` — в `srhd_game_arcade` (`CMakeLists.txt:252-262`);
новый тест — рядом с `arcade_transition_tests` (`CMakeLists.txt:434-437`).

### 6.4 Слайс/сессия

Состояние слайса (можно локально в `srhd_vita_slice.cpp` или в
`arcade_session.hpp`):

```cpp
struct ArcadeSession {
  World world;
  ArcadeJourney journey;
  ArcadeMap map;               // текущая загруженная карта
  ArcadePhase phase = ArcadePhase::kBattle;
  CameraTransition camera;
  BattleExitSnapshot exit_snapshot;
  ReturnScreen return_screen = ReturnScreen::kNone;
};
```

Методы: `step_battle`, `on_exit`, `start_zoom_out`, `advance_map_travel`,
`start_zoom_in`, `settle_camera`, `begin_battle_exit`. `start_zoom_out`:
закрыть панель победы, `phase=kZoomOut`, `camera.speed=10`.
`start_zoom_in` (после `enter_space`): `camera.distance=R+far`,
`camera.speed=500`, `phase=kZoomIn`. `begin_battle_exit`:
`exit_snapshot = world.battle_exit_snapshot()`, `phase=kBattleExit`,
`return_screen` из snapshot. Загрузка `.map` по `journey.space(next).map_path`
(каталог/`PackageReader`) остаётся в слайсе; `World::enter_space` принимает уже
разобранный `ArcadeMap`.

Текущий аркадный блок слайса (`srhd_vita_slice.cpp:2388-2659`) выполняется на
загрузке; его нужно вынести в кадровый цикл (аркадная ветка) и гонять
`ArcadeSession` вместо разового `loop_world.spawn_demo` (`:2563`).

## 7. Детерминированные тесты, логи, отложенное

### 7.1 Host-тесты (без GOG/GPU/реальных карт)

Все миры — с явным seed; `journey` — синтетический; награды не участвуют.

| # | Тест | Ожидание |
|---|---|---|
| T1 | `Kind=2/3/4`, игрок в центре зоны | ровно один `ExitEvent{kZone}`; второй `take` → `nullopt` |
| T2 | `Kind=0/1/5/10` | события нет, `objective()==kActive` |
| T3 | `Kind=0` (меньший индекс) перекрывает `Kind=2` | события нет — faithful `find_containing_zone` |
| T4 | игрок `health=0` в `Kind=2` | события нет (`ab_MainForm.pas:2791`) |
| T5 | `jump_hole_exit=true` | `reason=kJumpHole` |
| T6 | trigger, затем N `step()` без `take` | `tick` растёт, `from_space/exit_zone/tick` latch не меняются |
| T7 | `request_exit(kVictoryExit)` → `request_exit(kBattleExit)` | побеждает первый; latch не перезаписан |
| T8 | последний враг убит, игрок в `Kind=2` в тот же тик | `kReachedExit`, `enemies_defeated()==true` |
| T9 | `kill_ship(враг)` → `kill_ship(игрок)` / обратный порядок | `kVictory` / `kDefeat` |
| T10 | `request_exit(kBattleExit)` | `hull_points==player.health`, `clear_in_hyperspace` по Order, `return_screen=kStarMap` |
| T11 | `active_arcade_request=true` | `return_screen=kScriptArcade` |
| T12 | zoom-out от `R+near`, `speed=10` | монотонный рост, `speed` по +20, ровно `R+far`, без перелёта |
| T13 | zoom-in от `R+far`, `speed=500` | монотонное падение, `step=max(10,…)`, ровно `R+near` |
| T14 | `advance_camera_*` на разных стартах | `D∈[R+near,R+far]`, детерминизм, конечное число тиков |
| T15 | journey `A→B→D` (10/10) vs `A→C→D` (20/1) | дешевле по `u.danger+0.001`; равенство → меньший id |
| T16 | пустой маршрут → `enter_next_space` | `request_exit(kBattleExit)`, `current_space` не меняется |
| T17 | `enter_space` | зоны/точки/линии заменены; корабли/снаряды/exit/победа очищены; игрок в `Kind=1` (fallback `Kind=0`), ИИ в `Kind=0`; `tick` не уменьшился |
| T18 | `should_enter_battle` | `Danger=0→false`, `100→true`; один seed → один ответ |
| T19 | полный сценарий фаз | `kBattle→kZoomOut→kMapTravel→kZoomIn→kBattle`; порядок без дублей |
| T20 | детерминизм 10 000 тиков + переходы | одинаковый хеш `(state, velocity, health, tick, current_space, exit.reason, camera.D)`; нет NaN/Inf |

### 7.2 Acceptance-логи

```text
arcade phase: <battle|victory|zoomout|map|zoomin|battleexit|defeat> tick <n> space <id> D <x>
arcade transition: from <a> to <b> reason <n> zone <i> tick <t>
arcade camera: D <x> speed <s> phase <p>
arcade journey: next <id> battle <0|1> seed <n>
arcade exit: hull <n> screen <starmap|script> clear <0|1> surviving <n>
arcade space: enter <id> zones <n> ships <n>
```

Срез должен печатать минимум `arcade phase`, `arcade transition`, `arcade
exit`; строки `arcade loop`/`arcade markers` из A9a/A9b1 сохраняются.

### 7.3 Что отложено

- **Реальный каталог `ABMap`**: `Portal`, `Priority`, `Path`, `SelectedMapName`,
  `ActiveArcadeRequest`, `BoundaryKind`, настоящий граф `ABSpaceBuild`
  (`ab_MainForm.pas:1947-1988`); в A9b6 — синтетический `ArcadeJourney`.
- **Цвет выхода/`ExitLink`**: `ab_SpaceLink_FindExit`, `AppearanceIndex`
  (`ab_MainForm.pas:2194-2245`, `ab_Space.pas:874-891`); `Kind=2/3/4`
  равнозначны.
- **UI/ассеты**: панель победы/поражения (`ShowVictory/CloseVictory`,
  `ab_MainForm.pas:4406-4476`), 150-тиковый defeat countdown (`:2511-2538`),
  звуки, спрайты, анимация цветов карты, offscreen/кэш (A9b6-map-cache).
- **Кампанийный профиль**: `Galaxy`, `FinishCampaignTransition` (`:2997`),
  hull/`InHyperspace` применение, достижения, сейвы.
- **Награды/предметы**: `RewardResolver`, `GetRewardItem`
  (`ab_ShipAI.pas:104-202`), `PopulateObjects` по `Danger`
  (`ab_Space.pas:187-277`) — остаток A9b5.
- **Keller/boss/скриптовые энкаунтеры** и `soJumpHole`-специфика, кроме ветки
  выбора выхода.
- **Сглаживание камеры** `CameraFollowStep=14` (`ab_Global.pas:100`) и
  перепроекция каждый тик — A9b1/A9b2.

## 8. Открытые вопросы

1. **Приоритет при latch + смерти.** Оставить выход (`kReachedExit`) выше
   поражения, как в §3.3, или сохранить порядок статуса A9b5
   (`a9b5-transitions-rewards-status.md:6`: defeat → exit → victory)?
   Предлагается выход выше, но сессия потребляет latch в том же тике, поэтому
   на практике расхождения нет.
2. **`EnterMapView` и `R`.** Держать faithful `D = 1000 + near`
   (`ab_MainForm.pas:2116`) или нормализовать к `R + near`? При `R=1000`
   одинаково; выбор влияет на тесты с другой `R`.
3. **Владение маршрутом.** Хранить `ArcadeJourney` в `World` (предложено) или
   в `ArcadeSession`? В `World` удобнее для `enter_next_space`, но раздувает
   боевой класс.
4. **Скорость движения по карте.** Воспроизводить `ShipPath`/`ArcadePathStep=4`
   (`ab_MainForm.pas:2598-2604`) или в headless-срезе переходить к узлу
   мгновенно? От этого зависят длительность `kMapTravel` и логи.
5. **Панель победы.** Натив ждёт подтверждения (`ab_MainForm.pas:703-708`);
   должен ли слайс автоматически жать «продолжить» через N тиков, или всегда
   ждать ввода?
6. **Источник roll боя.** Оставить `journey.should_enter_battle` на отдельном
   seed (§5.5) или использовать нативный общий `RandomRange(1,100)`
   (`ab_MainForm.pas:2618`), рискуя сдвинуть боевой RNG?
7. **Радиус зон.** Триггер исправляется на `Zone.Radius` (units); урон зоны в
   `advance` всё ещё использует `radius_degrees + zone_radius + 5`
   (`world.cpp:89-90`). Чинить ли единицы урона в этом же срезе или отдельным?
