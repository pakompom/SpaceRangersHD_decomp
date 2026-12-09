# Пакет D, шаг 7: оставшиеся шаги хода галактики

Дата: 2026-12-09. Продолжение `docs/d9-runtime-restore-status.md`.

## D10 — детерминированные kernel'ы `TGalaxy.NextDay`

Файлы: `port/cpp/{include/srhd/game/turn_extra,src/game/turn_extra,tests/game/turn_extra}`.

- `process_station_spawning`, `update_constellation_military_stats`,
  `compute_global_goods_price_bands` / `is_goods_price_band_turn`,
  `compute_ranger_spawn_quotas` / `is_ranger_quota_turn`,
  `try_dispatch_military_base_to_enemy_star`, `refresh_ranger_wealth_stats`,
  `refresh_ranger_strength_stats`, `refresh_ranger_rating_places`,
  `prune_planet_news`, `scale_int_by_tech_level`.
- `apply_remaining_turn_steps(state)` выполняет их в порядке `aGalaxy.pas:2365-2401`
  и возвращает журнал с `kExecuted`/`kSkipped` (D8-шаги помечены как skipped).
- Тесты: 365-й ход, пустые списки, quota caps/отрицательные значения,
  news age 30/31, детерминизм, границы RNG/дистанций; ASan/UBSan чистые.
- Источники: `aGalaxy.pas:8947,8964,8251,8343,8376,8383,8589,9676,9389,7890,7946,7990,8229`;
  дефолты `aConst.pas:234-264,2413-2417`, `aGalaxyStruct.pas:151-159`.

## Интеграция в `GalaxyRuntime`

`run_turn()` теперь после D8-шагов синхронизирует скаляры в `RemainingTurnState`,
вызывает `apply_remaining_turn_steps` и записывает обратно `random_state`, квоты,
stats рейнджеров (`ranger_spawn_quotas`, `average_ranger_capital`,
`max_ranger_wealth`, `average_ranger_strength`, `best_ranger_strength`).
При детерминированном восстановлении `turn_state.random_state` синхронизируется
с галактикой, поэтому hash continuing-after-restore остаётся прежним.

Не портировано: создание станций/воинов, news/локализация, `CheckPlatformModules`,
`TScript.RunTurnCode`, equipment cache, `CheckMemoryUsage`, chaotic RNG;
`kInflationMin/Max` и `kStockMin/Max` отсутствуют в исходниках — передаются
параметрами с нейтральными значениями 1.0.

## Интеграция и проверки

- CMake: `srhd_game_turn_extra`, тест `turn_extra_tests`; `srhd_game_runtime`
  связан с новой библиотекой.
- Host `ctest` — **31/31**; Vita-компиляция проходит; VPK пересобран
  (`ed93b980…7aa5a5c`) и обновлён в `.local/vita-test/`.
- `git diff --check` чистый; коммит не создавался.

## Дальше

Полный граф сущностей (создание станций/кораблей), рендер сцен, скрипты и
`matrixgame.dll` остаются вне порта; для приёмки нужны PC-reference сценарии
и физическая Vita.
