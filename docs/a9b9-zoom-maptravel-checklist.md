# A9b9 — аркада: zoom-out / map-travel / zoom-in (чек-лист)

Планировочный документ (read-only). `port/cpp`, другие документы и исходники
**не меняются**; создан только этот файл. Источник — `docs/a9b6-transition-
state-machine-impl.md` и `docs/a9b7-transition-impl-checklist.md`. Сжатый
code-level чек-лист: фазы зума/карты, `CameraTransition`, `ArcadeJourney`,
интеграция в слайс. Один тик — 20 мс; `R=SphereRadius=1000`, `near=1300`,
`far=20000`, `ArcadePathStep=4`.

## 0. Исходное состояние (сверка)

- [x] В порте уже есть `ArcadePhase {kBattle,kVictory,kReachedExit,kDefeat}`
      (`world.hpp:34`), `ExitReason {kNone,kZone,kVictoryExit,kBattleExit}`
      (`world.hpp:35`), латч в `World::update_phase` (`world.cpp:410-434`),
      `kill_ship` (`world.cpp:337`), `player_in_trigger_zone` (`world.cpp:310`).
- [ ] Нет `kZoomOut/kMapTravel/kZoomIn/kBattleExit`, `kJumpHole`, `ExitEvent`,
      `current_space`, `enemies_defeated_`, `CameraTransition`, `ArcadeJourney`.
- [ ] Слайс: аркадный блок разовый (`srhd_vita_slice.cpp:2388`), камера
      `D=R+1300` (`:2580`), `spawn_demo` один раз (`:2563`).
- [ ] Дефект триггера: сравнение с `radius_degrees` вместо units (`world.cpp:329`).

## 1. `ArcadePhase` и события

### 1.1 Расширение enum

- [ ] Добавить фазы `kZoomOut`, `kMapTravel`, `kZoomIn`, `kBattleExit`
      (соответствие нативу `ArcadeViewMode 1/2/3/5`).
- [ ] Сохранить `kVictoryPanel` (UI внутри боя) и `kDefeat`; текущие
      `kVictory/kReachedExit` переименовать/развести: победа → панель,
      выход → `kZoomOut`.
- [ ] Добавить `ExitReason::kJumpHole` (`order_black_hole`/`ActiveArcadeRequest`).

### 1.2 События/latch (в `World`)

- [ ] `ExitEvent {reason, from_space, exit_zone, tick}` — один монотонный latch.
- [ ] `world.request_exit(reason)` — ставит только при `reason==kNone`.
- [ ] `world.take_exit_event()` — копия + обнуление; второй вызов `nullopt`.
- [ ] `exit_event()`/`current_space()`/`enemies_defeated()`/`battle_exit_snapshot()`.
- [ ] `BattleExitSnapshot {reason,hull_points,clear_in_hyperspace,
      surviving_ships,return_screen}`; `ReturnScreen {kNone,kStarMap,kScriptArcade}`.
- [ ] `WorldConfig`: `jump_hole_exit`, `jump_order`, `ai_ship_count`,
      `active_arcade_request`, `script_return_screen`.

### 1.3 Триггер и приоритет

- [ ] `find_containing_zone`: первая зона `kind<5`, порог
      `Pi*R*radius_degrees/180` (units), строго `<`; `player_in_trigger_zone`
      — обёртка `kind in 2..4`.
- [ ] `update_objective_and_exit()` последним в `step()` (`world.cpp:605-620`);
      приоритет: latch → поражение → победа → активно.
- [ ] `enemies_defeated_` ставить только в `kill_ship` (игрок жив, врагов 0);
      `hostiles_alive` дополнить `health>0`.
- [ ] `enter_space`/`enter_next_space` сбрасывают exit/победу/снаряды/корабли,
      меняют зоны/точки/линии, `tick_` не трогают.

### 1.4 Карта фаз

| Из | Событие | В | Место |
|---|---|---|---|
| `kBattle` | `take_exit(kZone/kVictoryExit)` | `kZoomOut` | сессия |
| `kBattle` | `take_exit(kJumpHole/kBattleExit)` | `kBattleExit` | сессия |
| `kZoomOut` | `D>=R+far` | `kMapTravel` | слайс |
| `kMapTravel` | прибытие + roll | `kZoomIn` | сессия |
| `kMapTravel` | маршрут пуст | `kBattleExit` | сессия |
| `kZoomIn` | `D<=R+near` | `kBattle` | слайс |

- [ ] Новый бой не начинается, пока `exit_event_.reason != kNone` до `take`.
- [ ] `tick_` только растёт; `D ∈ [R+near, R+far]`; ровно одна фаза на тик.

## 2. `CameraTransition` (отдельно от `World`)

Новый `include/srhd/game/arcade/transition.hpp` (+ `.cpp`):

- [ ] `struct CameraTransition { double distance; double speed; }`.
- [ ] `advance_camera_zoom_out(t, far)` / `advance_camera_zoom_in(t, near)` —
      чистые функции, `true` при достижении цели на тике.

### 2.1 Формулы

- [ ] Zoom-out: `step=1000`; `speed` к `step` по `+20/−5`; `D+=speed`;
      при `D>=R+far` clamp и `EnterMapView`.
- [ ] Zoom-in: `step=max(10,(D-(R+near))/20)`; `speed` по `+50/−10`; `D-=speed`;
      при `D<=R+near` clamp и `kBattle`.

### 2.2 Когда меняется `D`

- [ ] `start_zoom_out`: `phase=kZoomOut`, `speed=10`, `D=R+near` (2300).
- [ ] `kMapTravel`: `D=1000+near` (faithful) и не меняется; движение по маршруту.
- [ ] `start_zoom_in` после `enter_space`: `D=R+far`, `speed=500`, `phase=kZoomIn`.
- [ ] `kBattle`/`kBattleExit`: `D` фиксирован; слайс копирует `t.distance` в
      `ArcadeCamera::distance` (`camera.hpp:11`) каждый тик.

## 3. `ArcadeJourney` и next-space

Новый `include/srhd/game/arcade/journey.hpp` + `src/game/arcade/journey.cpp`:

- [ ] `ArcadeSpace {id,map_path,danger,approach_danger,boundary,map_x,map_y,links}`.
- [ ] `set_spaces`, `plan_route(from,to)`, `at_end`, `next_space`, `arrive`,
      `should_enter_battle(space,seed)`, `seed_for(space)`, `space(id)`.
- [ ] `plan_route`: обратный Дейкстра, `cost(u→v)=u.danger+0.001`, tie-break
      меньший `id`; `route_` без `from`, включает `to`.
- [ ] Roll боя: `danger<=0 → false`; `xorshift(seed)`; `1+r%100 <= floor(danger)`;
      **отдельный** seed, боевой RNG не трогать.
- [ ] Выбор узла: `next_space` → загрузка `space.map_path` → `enter_space` →
      `arrive`; пусто → `request_exit(kBattleExit)`, `current_space` не меняется.
- [ ] `World::enter_next_space(next_map, ai_ship_count)` — крючок поверх journey.
- [ ] Владение: `World` держит `journey_` (открытый вопрос §6).

## 4. Слайс и логи

- [ ] Вынести аркадный блок из загрузки (`srhd_vita_slice.cpp:2388-2677`) в
      кадровый цикл; разбор `.map` оставить при загрузке.
- [ ] `ArcadeSession {World world; ArcadeJourney journey; ArcadeMap map;
      ArcadePhase phase; CameraTransition camera; BattleExitSnapshot exit_snapshot;
      ReturnScreen return_screen;}`.
- [ ] Каждый кадр: `session.update_phase()`; рендер `screen_bases[2]` с
      `camera.distance` вместо константы `:2580`.
- [ ] Методы: `step_battle`, `on_exit`, `start_zoom_out`, `advance_map_travel`,
      `start_zoom_in`, `settle_camera`, `begin_battle_exit`.
- [ ] Сохранить `arcade loop` (`:2567`), `arcade markers` (`:2656`),
      `arcade offscreen` (`:2655`), `arcade render`/`nav`/`exit`.
- [ ] `CMakeLists.txt`: `journey.cpp`/`transition.cpp` в `srhd_game_arcade`
      (`:252-259`); новый тест рядом с `arcade_transition_tests` (`:434-437`).
- [ ] Логи (минимум `arcade phase`, `arcade transition`, `arcade exit`):

```text
arcade phase: <battle|victory|zoomout|map|zoomin|battleexit|defeat> tick <n> space <id> D <x>
arcade transition: from <a> to <b> reason <n> zone <i> tick <t>
arcade camera: D <x> speed <s> phase <p>
arcade journey: next <id> battle <0|1> seed <n>
arcade exit: hull <n> screen <starmap|script> clear <0|1> surviving <n>
arcade space: enter <id> zones <n> ships <n>
```

## 5. Тесты и приёмка

Стиль `tests/game/arcade/transition_tests.cpp`: свой `check`, без GOG/GPU/реальных
карт, явный seed, синтетический `journey`.

- [ ] T1–T4: триггер `Kind=2..4` → один `ExitEvent{kZone}`; `Kind=0/1/5/10` —
      нет; первый `Kind<5` перекрывает; мёртвый игрок — нет события.
- [ ] T5–T7: `jump_hole_exit`→`kJumpHole`; latch не меняется до `take`; первый
      `request_exit` побеждает.
- [ ] T8–T9: победа+выход в один тик; `kill_ship(враг→игрок)`=победа, обратно=поражение.
- [ ] T10–T11: `battle_exit_snapshot` hull/clear/screen; `active_arcade_request`→script.
- [ ] T12–T14: zoom-out `+20`, ровно `R+far`; zoom-in `max(10,…)`, ровно
      `R+near`; `D∈[R+near,R+far]`, детерминизм, конечное число тиков.
- [ ] T15–T17: маршрут по `u.danger+0.001`/tie-break; пустой маршрут→`kBattleExit`;
      roll `danger 0→false, 100→true`, один seed — один ответ.
- [ ] T18–T19: `enter_space` чистит/заменяет, `tick` не уменьшается; полный
      сценарий `kBattle→kZoomOut→kMapTravel→kZoomIn→kBattle`; 10 000 тиков —
      одинаковый хеш, нет NaN/Inf.
- [ ] Приёмка: `ctest` Release и ASan зелёные (текущие **60/60** + новые);
      поправить фикстуру `transition_tests.cpp:38-49` (триггер не совпадает с `Kind=1`);
      логи печатаются; Vita3K **PASS**; VPK пересобран.

## 6. Открытые вопросы

1. Где живёт фаза: оставить `World::phase_/exit_reason_` (как сейчас) или
   перенести фазу в `ArcadeSession`, оставив в `World` только latch?
2. `EnterMapView` при входе в `kMapTravel`: faithful `D=1000+near` или
   нормализовать к `R+near`?
3. `kMapTravel` в headless: реальные `4 units/tick` или мгновенный переход к узлу?
4. Панель победы: ждать ввод или авто-подтверждение через N тиков?
5. Roll боя: отдельный `journey`-seed или нативный общий `RandomRange(1,100)`?
6. Чинить ли единицы урона зоны (`world.cpp:99`) в этом же срезе?
7. `kJumpHole`/`BattleExitSnapshot` включать сейчас или отложить вместе с UI
   панелей и кампанийным профилем?
