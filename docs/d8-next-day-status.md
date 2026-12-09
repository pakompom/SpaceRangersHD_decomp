# Пакет D, продолжение: ход галактики и планирование боя

Дата: 2026-12-09. Продолжение `docs/d7-ui-robot-status.md`.

## D8a — детерминированное ядро хода

Файлы: `port/cpp/{include/srhd/game/turn,src/game/turn,tests/game/turn}`.

- `GalaxyTurnState`, `TurnStageRecord`, `TurnAdvanceResult`, `liberation_cadence`,
  `advance_galaxy_turn(state)` — поднабор `TGalaxy.NextDay` (`aGalaxy.pas:2296-2409`)
  в порядке исходника: war balance → liberation cadence → group upkeep →
  pending wingmen → `Inc(CurrentTurn)` → counters → wingman penalty → event
  prune → tech refresh. Использованы существующие функции `srhd::game::simulation::turn_core`.
- `StarTurnState`, `StarShip`, `prepare_star_next_day(star, is_player_star)` —
  `TStar.PrepareNextDay` (`aGalaxy.pas:5365-5408`): счётчики визита/присутствия,
  `DaysSinceLastNpcShipSpawn`, очистка dock/takeoff приказов.
- Тесты: quirk `~PirateWinType`, disband 150/151, event prune 1825/1826,
  tech level 7/8, счётчики звёзд и детерминизм.

Не портировано: `CheckPlatformModules`, `TScript.RunTurnCode`, локализованные
новости, `RebuildEquipmentCache`, station spawning/constellation/ranger/dispatch,
создание групп и выбор звезды, реальные `NextDay` планет/астероидов/кораблей,
полный граф сущностей, chaotic RNG и таблица difficulty tuning.

## D8b — планирование боевых событий

Файлы: `port/cpp/{include/srhd/game/combat_schedule,src/game/combat_schedule,tests/game/combat_schedule}`.

- `movement_step_config` — 200 шагов/margin 30 для игрока, 50/margin 1 иначе
  (`aGalaxy.pas:10600-10613`).
- `CombatEvent`, `build_combat_events(ships, weapons, config, seed)` —
  `StepIndex := Round(GetShotDelayFactor * (MovementStepCount - ShotEndMargin))`,
  сортированная вставка, дубликаты для `GetAttackCount>1` кроме диапазона
  torpedo..rocket, износ через seeded RNG (`aGalaxy.pas:11593-11684`).
- `weapon_block_roll` (`aGalaxy.pas:12652-12660`).
- Тесты: 200/50 и margins, точное Round, duplicate gates, сортировка,
  детерминированность seed; ASan/UBSan чистые.

Не портировано: status/heat-события, `PrimaryFilm`, `TWeaponSE`, ammo/range gates,
kling-программы [7,11], износ с per-ship `RandomState` (используется общий seed).

## Интеграция и проверки

- CMake: `srhd_game_turn`, `srhd_game_combat_schedule` и три теста.
- Host `ctest` — **29/29**; Vita-компиляция новых библиотек проходит; VPK
  пересобран (`338e54a1…82e653e`) и обновлён в `.local/vita-test/`.
- `git diff --check` чистый; коммит не создавался.

## Осталось

Полный граф `TGalaxy.NextDay`/`TStar.NextDay`, UI/фильмы/скрипты, рендер сцен
и симуляция `matrixgame.dll` — без них играбельного порта нет. Для приёмки
нужны PC-reference сценарии и физическая Vita.
