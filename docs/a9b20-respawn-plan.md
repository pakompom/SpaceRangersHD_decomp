# A9b20 — респавн после zoom-in (план)

Причина бага: `ArcadeSession` в `kZoomIn` ставит `phase_=kBattle` и
`battle_started_=true` (`session.cpp:35-39`), но `World` не сбрасывается.
`phase_` мира защёлкнут (`world.cpp:562-563`), корабли/снаряды остались от
прошлого боя, поэтому следующий тик снова видит `world_->phase() != kBattle`
(`session.cpp:16`) и уходит в `kZoomOut`. `spawn_demo` (`world.cpp:234`)
только дописывает корабли в `ships_` — повторный вызов не годится.

Код `port/cpp` в этом плане не меняется; только этот документ.

## 1. Хук респавна и seed

- `World::reset_battle_state()` (private): очистить `ships_`,
  `projectiles_`, `pending_rewards_`; `tick_=0`; `phase_=ArcadePhase::kBattle`;
  `exit_reason_=ExitReason::kNone`; `rng_state_ = seed==0?1:seed`;
  `reward_rng_state_` — тоже от seed. Не трогать `zones_`,
  `stop_points_/stop_lines_` (карта статична).
- `spawn_demo(zones, seed)` вызывает `reset_battle_state()` первой строкой
  (идемпотентность), затем существующую логику спавна (`world.cpp:234-296`).
  Это чинит и двойной спавн в тестах/слайсе.
- Публичный хук `void World::respawn(unsigned int seed)`:
  `spawn_demo(zones_, seed)` — переиспользует уже загруженные зоны
  (`zones_`), не требует передавать `ArcadeMap`.
- Seed: детерминированно от базового и пространства/номера боя, например
  `seed = mix(base_seed, current_space_, battle_index_)`; `0` запрещён
  (нормализуется в `1`). База задаётся `ArcadeSession::set_seed(unsigned)`
  (default `1`), слайс передаёт `42u` рядом с текущим `spawn_demo(...,42u)`
  (`srhd_vita_slice.cpp:2568`).
- Экспорт `unsigned int seed() const`, чтобы лог/тесты видели текущий seed.

## 2. Сброс мира

- Один reset-путь на оба входа (первый бой и повторный): слайс может оставить
  первичный `spawn_demo`; дальше только `respawn`.
- `update_phase()` остаётся latched в пределах боя; сброс `phase_` делает
  только `reset_battle_state()`.
- Не обнулять `zones_` (иначе `respawn` без аргумента сломается); при смене
  пространства хук при необходимости принимает новые зоны отдельным
  `set_zones` до `respawn`.
- Восстановление здоровья стен/зон (`barrier_health`, `damage_per_tick`) —
  вне scope, если стены ещё не в `World`; см. открытые вопросы.

## 3. Интеграция в ArcadeSession

- Поля: `unsigned int base_seed_ = 1; int battle_index_ = 0;`.
- `kMapTravel` (`session.cpp:27-33`): после выбора `next` и обновления
  `current_space_` вызвать `world_->respawn(next_seed())`, затем
  `phase_=kZoomIn`. Так новый бой виден уже во время zoom-in.
- `kZoomIn` (`session.cpp:35-39`): перед `phase_=kBattle` проверить
  `world_->phase()==ArcadePhase::kBattle`; иначе не выставлять
  `battle_started_` и залогировать ошибку (не зацикливать zoom).
- `next_seed()`: `base_seed_` + `battle_index_++` через xorshift/mix;
  инкремент ровно один раз на переход карты.
- Поведение при `kDefeat`/`kReachedExit` — тот же респавн (следующее
  пространство); см. открытые вопросы.

## 4. Логи

- `arcade respawn: from <space> seed <n> zones <n> ships <n> tick 0 phase 0`.
- `arcade session: phase <0..3> space <n> world_phase <0..3> seed <n>`.
- `arcade respawn: skipped, world phase <n>` — если после хука фаза не
  `kBattle` (диагностика регрессии).
- Сохранить существующий `arcade session: phase` в слайсе
  (`srhd_vita_slice.cpp:2696-2699`), добавив `space`/`world_phase`.

## 5. Тесты

- `arcade_session_tests` (`session_tests.cpp`):
  - после полного цикла: `world.phase()==kBattle`, `ships().size()==4`,
    все `alive`, `projectiles().empty()`, `current_space()==1`;
  - `battle_started()` ровно один тик; следующие 2-3 тика остаются
    `Phase::kBattle` (нет повторного zoom-out);
  - два цикла подряд: размер `ships()` не растёт (нет дублей), tick сброшен;
  - поражение (`kill_ship(0)`): цикл тоже респавнит и возвращает `kBattle`;
  - детерминизм: два мира/сессии с одинаковым `base_seed_` дают равные
    `state/velocity/health` после респавна.
- `arcade_transition_tests`/`world_tests`: повторный `spawn_demo` не удваивает
  `ships_`, сбрасывает `phase_/tick_/projectiles_`; `respawn(seed)` без
  аргументов зон использует прежние `zones_`.
- CMake не меняется: цели `arcade_session_tests`, `arcade_transition_tests`
  уже есть (`CMakeLists.txt:451-470`).

## 6. Открытые вопросы

1. Респавн при поражении — то же пространство или `journey.next_space`?
2. Точная формула seed (base+space+battle vs xorshift) и нужен ли `set_seed`
   в слайсе, или seed берётся из `WorldConfig`.
3. Сбрасывать ли состояние стен/зон (урон, гравитация, `barrier_health`) на
   каждый бой и где хранить их исходные значения.
4. Респавн в `kMapTravel` или в конце `kZoomIn` (визуальный pop-in кораблей)?
5. Нужен ли `should_enter_battle(danger, seed)` для выбора боя вместо
   безусловного респавна на каждом переходе.
6. Загрузка новой карты/`ArcadeMap` между пространствами — вне A9b20 или
   включить в `respawn` уже сейчас.
