# C1 — загрузчик конфигурации оборудования (`Items.*`)

## Что сделано

Первый шаг «Main.dat/конфиг» из дорожной карты: перенесена половина
`LoadEquipmentConfiguration` (`aConst.pas:2412-2466`) — размеры и таблицы
`Items.*`, которые нужны фабрике кораблей (`HullBaseSize`, `FuelTanksBaseSize`,
`EngineBaseSize`, `RadarBaseSize`, `ScannerBaseSize`, `CargoHookBaseSize`).
Плюс константы `EquipmentSizeFactors` и `DefaultHullSlotCounts`. Слайс читает их
из реального `Lang.dat`, VPK/verify обновлены.

## Модуль

`include/srhd/game/config/equipment_config.hpp`,
`src/game/config/equipment_config.cpp` (`srhd_game_config`).

- `EquipmentConfig`: 6 `*_base_size`, `fuel_capacity[1..8]`,
  `engine_speed[1..8]`, `engine_jump[1..8]`.
- `k_size_factors = {2.0,1.5,1.0,0.7,0.5}` (`aConst.pas:1299`);
  `k_default_hull_slot_counts = {1,1,1,1,1,1,1,5,4,1,0}` (`:1111`).
- `load_equipment_config(ConfigTree)`: `Items.Hull/FuelTanks/Engine/Radar/
  Scaner/CargoHook.AverageSize` + `mCapacity`/`mSpeed`/`mJump`; без
  `Items.Hull` → `nullopt`.

## Слайс и проверка

В конфиг-блоке слайса — `equipment configuration: hull 500 fuel 40 engine 40
radar 30 scanner 30 hook 40` (значения из `Lang.dat`). `verify_vita_run.py`
пинует форму строки. Vita3K: **PASS**, 60 кадров, frame p50/p95
16 673/17 015 мкс, `heap_peak` 6 953 392 B; VPK 1 102 470 B.

## Тесты

`equipment_config_tests` (host): размеры, уровни топлива/двигателя, константы,
`nullopt` без `Items.Hull`. Release и ASan — **46/46**.

## Дальше / отложено

- Использовать размеры в `create_buy_ship` (реальный корпус/топливо/двигатель).
- `HullSeriesDefinitions` (`Galaxy.SelectHullSeries`), `EngineLevelStats.
  JumpRange` в `GetJumpRange`, цены/слоты `BuyEquipmentAtLocation` — следующие
  части конфига.
