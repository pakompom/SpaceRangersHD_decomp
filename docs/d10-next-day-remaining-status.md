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

## D10b — закрытие остатков (2026-12-12)

Из списка «Не портировано» закрыто:

- **`GetPlayer.RebuildEquipmentCache`** (aGalaxy.pas:2344) —
  `ScriptFunState::rebuild_equipment_cache` (aShip.pas:6462): equipped-предмет,
  чей тип не имеет слота на корпусе, теряет флаг (пара fuel/engine никогда не
  снимается, как в оригинале). `ItemTypeToSlotKind` (aConst.pas:2019) добавлена
  как `item_type_to_slot_kind`. Порт не хранит кэш таблицу — применима только
  unequip-часть.
- **Chaotic random** (TGalaxy.IsChaoticRandomEnabled, aGalaxy.pas:9829) —
  `ScriptFunState::chaotic_random`; runtime публикует правило из
  `GalaxyState::custom_rules`, а `Rnd` (aMyFunction.pas:238) идёт по seeded или
  chaotic-ветке как в оригинале.
- **`CheckPlatformModules`** — задокументированный no-op (GR_Main.pas:760
  «Startup integrity checks are disabled in this build»); реализация не нужна.

Проверки: `script_engine_tests` (rebuild + chaotic Rnd + runtime sync);
Release/ASan — 82/82; Vita3K — PASS. Scope coverage и корпус — 0 missing по
всем трём счётчикам.

Остаётся: создание станций/воинов (полный граф сущностей), news/локализация,
equipment cache как хранимая таблица (для UI), `CheckMemoryUsage` (только
метрика), `matrixgame.dll`.
