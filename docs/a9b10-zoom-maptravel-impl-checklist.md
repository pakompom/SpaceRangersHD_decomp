# A9b10 — zoom-out / map-travel / zoom-in: чек-лист реализации

Планировочный документ (read-only). Меняются **только** этот файл; `port/cpp`,
исходники и другие документы не трогаются, коммита нет. Продолжение
`docs/a9b9-zoom-maptravel-checklist.md`; ссылки — на текущее дерево.
Тик 20 мс, `R=SphereRadius=1000`, `near=SphereNearCameraOffset=1300`,
`far=SphereFarCameraOffset=20000`, `ArcadePathStep=4`, углы в градусах.
Натив: `ab_MainForm.pas` (`BeginMapTransition :2030`, `EnterMapView :2049`,
zoom `:2671-2698`, route `:3650-3698`, roll `:2591`).

## 0. Сверка с портом

- [x] `ArcadePhase {kBattle,kVictory,kReachedExit,kDefeat}` (`world.hpp:34`);
      `ExitReason` уже содержит `kBattleExit` (`world.hpp:35`).
- [x] Latch обновляется в `World::update_phase` (`world.cpp:445-467`),
      `kill_ship` (`:337`), `player_in_trigger_zone` (`:310`), `step` (`:640`).
- [x] Внутрикартовый `ZoneGraph` (`nav.hpp:9`) — для зон, не для journey.
- [ ] Нет `kZoomOut/kMapTravel/kZoomIn/kJumpHole`, `ExitEvent`/`take`,
      `current_space`, `enemies_defeated_`, `CameraTransition`, `ArcadeJourney`,
      `ArcadeSession`.
- [ ] Слайс: аркадный блок разовый (`srhd_vita_slice.cpp:2388`), камера
      `D=R+1300` (`:2580`), `spawn_demo` один раз (`:2563`).
- [ ] Дефект триггера: `radius_degrees + zone_radius` вместо units
      (`world.cpp:329`).

## 1. `ArcadePhase` и латч событий

### 1.1 Enum

- [ ] Дописать в конец `ArcadePhase`: `kZoomOut`, `kMapTravel`, `kZoomIn`,
      `kBattleExit` (натив `ArcadeViewMode 1/2/3/5`); значения не
      перенумеровывать, лог фазы — по имени, не по `int`.
- [ ] `kVictory` — панель внутри боя; `kReachedExit` оставить только для
      совместимости, новой логикой не использовать (вход в зону → `kZoomOut`).
- [ ] `ExitReason`: добавить `kJumpHole`; `kZone/kVictoryExit/kBattleExit` уже
      есть. `kBattleExit` ставится при смерти игрока, пустом маршруте,
      `active_arcade_request`.

### 1.2 Латч в `World`

- [ ] `struct ExitEvent { ExitReason reason; int from_space; int exit_zone; int tick; }`.
- [ ] `request_exit(reason)`: игнор `kNone`; писать только если текущий
      `reason==kNone` (первый побеждает, поля не меняются до `take`).
- [ ] `std::optional<ExitEvent> take_exit_event()`: копия → сброс; второй вызов
      `nullopt`.
- [ ] Доступ: `exit_event()`, `current_space()`, `enemies_defeated()`,
      `battle_exit_snapshot()`.
- [ ] `BattleExitSnapshot {reason,hull_points,clear_in_hyperspace,
      surviving_ships,return_screen}`; `ReturnScreen {kNone,kStarMap,kScriptArcade}`.
- [ ] `WorldConfig`: `jump_hole_exit`, `jump_order`, `ai_ship_count=3`,
      `active_arcade_request`, `script_return_screen=kStarMap`.
- [ ] `update_phase` переписать в `update_objective_and_exit()`; вызов
      последним в `step()` (`world.cpp:654`); приоритет:
      latch → поражение → победа → активно.
- [ ] `enemies_defeated_` — только в `kill_ship` (игрок жив, врагов 0);
      `hostiles_alive` дополнить `health>0`.
- [ ] `enter_space`/`enter_next_space`: сброс exit/победы/снарядов, замена
      зон/точек/линий, `tick_` не менять.

### 1.3 Таблица фаз

| Из | Событие | В | Кто |
|---|---|---|---|
| `kBattle` | `take_exit(kZone/kVictoryExit)` | `kZoomOut` | сессия |
| `kBattle` | `take_exit(kJumpHole/kBattleExit)` | `kBattleExit` | сессия |
| `kZoomOut` | `D>=R+far` | `kMapTravel` | сессия |
| `kMapTravel` | прибытие + roll | `kZoomIn` | сессия |
| `kMapTravel` | маршрут пуст | `kBattleExit` | сессия |
| `kZoomIn` | `D<=R+near` | `kBattle` | сессия |

- [ ] Новый бой не стартует, пока `exit_event_.reason != kNone`.
- [ ] Ровно одна смена фазы на тик; `D ∈ [R+near,R+far]`; `tick_` монотонен.

## 2. `CameraTransition` — поля и формулы

Новый `include/srhd/game/arcade/transition.hpp` + `src/game/arcade/transition.cpp`:

- [ ] `struct CameraTransition { double distance = 0.0; double speed = 0.0; }`.
- [ ] `bool advance_camera_zoom_out(CameraTransition&, double far_distance)`.
- [ ] `bool advance_camera_zoom_in(CameraTransition&, double near_distance)`.
- [ ] Чистые функции: без `World`, логов и глобального RNG; `true` — цель
      достигнута на этом тике, `distance` уже clamp-нут.

### 2.1 Формулы (тик)

```cpp
// zoom-out (ab_MainForm.pas:2685-2698)
double step = 1000.0;
step = step > t.speed ? std::min(step, t.speed + 20.0)
                      : std::max(step, t.speed - 5.0);
t.speed = step;
t.distance += step;
if (t.distance >= far_distance) { t.distance = far_distance; return true; }

// zoom-in (ab_MainForm.pas:2671-2684)
double step = std::max(10.0, (t.distance - near_distance) / 20.0);
step = step > t.speed ? std::min(step, t.speed + 50.0)
                      : std::max(step, t.speed - 10.0);
t.speed = step;
t.distance -= step;
if (t.distance <= near_distance) { t.distance = near_distance; return true; }
```

### 2.2 Начальные значения и где меняется `D`

- [ ] `start_zoom_out`: `phase=kZoomOut`, `distance=R+near=2300`, `speed=10`.
- [ ] `kMapTravel`: `distance=1000+near=2300` (faithful `EnterMapView`), далее
      не меняется; движение — по маршруту (`ArcadePathStep`).
- [ ] `start_zoom_in` (после `enter_space`): `distance=R+far`, `speed=500`,
      `phase=kZoomIn`.
- [ ] `kBattle`/`kBattleExit`: `distance` фиксирован; слайс каждый тик копирует
      `t.distance` в `ArcadeCamera::distance` (`camera.hpp:11`).
- [ ] Инвариант: `speed>=0`, нет NaN/Inf; при `distance<=near`/`>=far` только
      clamp, без перелёта.

## 3. `ArcadeJourney` — маршрут и roll

Новый `include/srhd/game/arcade/journey.hpp` + `src/game/arcade/journey.cpp`:

- [ ] `struct ArcadeSpace { int id=-1; std::string map_path; double danger=0;
      double approach_danger=0; bool boundary=false; double map_x=0,map_y=0;
      std::vector<int> links; }`.
- [ ] API: `set_spaces(spaces,start,end)`, `plan_route(from,to)`, `at_end()`,
      `next_space()`, `arrive()`, `should_enter_battle(space,seed)`,
      `seed_for(space)`, `space(id)`.
- [ ] `plan_route`: обратный Дейкстра от `to`; стоимость
      `cost(u→v)=u.danger+0.001`; tie-break — меньший `id`; `route_` без `from`,
      включает `to`; повторный вызов пересчитывает с нуля.
- [ ] `next_space()` = голова `route_` или `-1`; `arrive()` снимает голову и
      возвращает новую голову; `at_end()` = `route_.empty()`.
- [ ] `seed_for(space)` — отдельный детерминированный seed (например,
      `base_seed ^ (id*2654435761u)`); **боевой RNG не трогать**.
- [ ] Roll: `danger<=0 → false`; xorshift32; `1+(x%100) <= floor(danger)`
      (`ab_MainForm.pas:2591`); один seed — один ответ.
- [ ] `next_space()` → загрузка `space.map_path` → `enter_space` → `arrive`;
      пусто → `request_exit(kBattleExit)`, `current_space` не меняется.
- [ ] `World` владеет `journey_`; `enter_next_space(next_map,ai_count)` —
      крючок: `next<0 → request_exit(kBattleExit)`, иначе `enter_space(...)` +
      `arrive()`.
- [ ] Не путать с `ZoneGraph`: journey — межкартовый граф `ArcadeSpaceLink`,
      `ZoneGraph` — внутрикартовые зоны; общий код не сливать.

## 4. Слайс, логи, тесты

### 4.1 Интеграция

- [ ] Вынести аркадный блок из загрузки (`srhd_vita_slice.cpp:2388-2677`) в
      кадровый цикл; разбор `.map` оставить при загрузке.
- [ ] `ArcadeSession { World world; ArcadeJourney journey; ArcadeMap map;
      ArcadePhase phase; CameraTransition camera; BattleExitSnapshot exit_snapshot;
      ReturnScreen return_screen; }`.
- [ ] Каждый кадр: `session.update_phase()`; `world.step()` только в `kBattle`;
      рендер `screen_bases[2]` с `camera.distance` вместо `:2580`.
- [ ] Методы: `step_battle`, `on_exit`, `start_zoom_out`, `advance_map_travel`,
      `start_zoom_in`, `settle_camera`, `begin_battle_exit`.
- [ ] Сохранить `arcade loop` (`:2567`), `arcade markers` (`:2656`),
      `arcade offscreen` (`:2655`), `arcade render/nav/exit`.
- [ ] CMake: `journey.cpp`/`transition.cpp` в `srhd_game_arcade`
      (`CMakeLists.txt:252-259`); новый тест рядом с `arcade_transition_tests`
      (`:434-437`).

### 4.2 Логи

```text
arcade phase: <battle|victory|zoomout|map|zoomin|battleexit|defeat> tick <n> space <id> D <x>
arcade transition: from <a> to <b> reason <n> zone <i> tick <t>
arcade camera: D <x> speed <s> phase <p>
arcade journey: next <id> battle <0|1> seed <n>
arcade exit: hull <n> screen <starmap|script> clear <0|1> surviving <n>
arcade space: enter <id> zones <n> ships <n>
```

### 4.3 Тесты/приёмка

Стиль `tests/game/arcade/transition_tests.cpp`: свой `check`, без GPU и
реальных карт, явный seed, синтетический journey.

- [ ] T1–T4 триггер: `Kind=2..4` → один `ExitEvent{kZone}`; `Kind=0/1/5/10` —
      нет; первый `Kind<5` перекрывает; мёртвый игрок — нет события.
- [ ] T5–T7 latch: `kJumpHole`; latch не меняется до `take`; первый
      `request_exit` побеждает.
- [ ] T8–T11: победа+выход в один тик; `kill_ship` порядок; snapshot
      hull/clear/screen; `active_arcade_request → kScriptArcade`.
- [ ] T12–T14 zoom: out `+20`, ровно `R+far`; in `max(10,…)`, ровно `R+near`;
      `D∈[R+near,R+far]`, детерминизм, конечное число тиков.
- [ ] T15–T17 journey: `u.danger+0.001`/tie-break; пустой маршрут →
      `kBattleExit`; roll `danger 0→false, 100→true`, seed детерминирован.
- [ ] T18–T19: `enter_space` чистит/заменяет, `tick` не уменьшается; полный
      сценарий `kBattle→kZoomOut→kMapTravel→kZoomIn→kBattle`; 10 000 тиков —
      одинаковый хеш, нет NaN/Inf.
- [ ] Приёмка: `ctest` Release и ASan (текущие **60/60** + новые) зелёные;
      поправить фикстуру `transition_tests.cpp:38-49` (триггер `Kind=2` не
      должен совпадать с игроком `Kind=1`); логи печатаются; Vita3K **PASS**;
      VPK пересобран.

## 5. Открытые вопросы

1. Фаза: оставить в `World` (`phase_/exit_reason_`) или перенести в
   `ArcadeSession`, оставив в `World` только latch?
2. `EnterMapView`: faithful `D=1000+near` или нормализовать к `R+near`?
3. `kMapTravel` headless: реальные `4 units/tick` или мгновенный переход к узлу?
4. Панель победы: ждать ввод или авто-подтверждение через N тиков?
5. Roll: отдельный journey-seed или нативный общий `RandomRange(1,100)`?
6. Включать `kJumpHole`/`BattleExitSnapshot` сейчас или отложить с UI панелей?
7. Чинить единицы урона зоны (`world.cpp:99`) в этом же срезе?
