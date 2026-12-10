# C2 — экипировка корабля по размерам

## Что сделано

Второй шаг конфига: `create_buy_ship` теперь создаёт реальные корпус/топливо/
двигатель из `EquipmentConfig` (`Items.*`), а `engine_jump[1]` задаёт
`ShipInfo::jump_range`. Слайс показывает размеры у созданного транспорта,
VPK/verify обновлены.

## Поведение

- `ScriptFunState::equipment` (`config::EquipmentConfig`) — источник размеров
  (заполняется в слайсе из `Lang.dat`; тесты задают вручную).
- Корпус: `Round(HullBaseSize * EquipmentSizeFactors[idx])`, `kHull`-предмет
  (`weight = hull_points = size`), кладётся в `inventory[0]`, ставится
  `equipped_hull`, `hull_weight`/`hull_points`.
  Индекс фактора: транспорт `ttTransport/ttLiner/ttDiplomat → 1.0/0.7/0.5`
  (0-based 2/3/4), пират/воин/рейнджер → `0.5` (индекс 4).
- Топливо: `Round(FuelTanksBaseSize * 0.5)` в `fuel`/`fuel_capacity`.
- Двигатель: уровень 1, `engine=1`, `jump_range=engine_jump[1]`,
  `speed=engine_speed[1]`.
- Цены, `HullSeriesDefinitions`, радар/сканер-слоты и `BuyEquipmentAtLocation`
  по-прежнему отложены.

## Слайс и проверка

Транспорт `BuyTransport(planet,1)` (liner → фактор 0.7): лог
`equipment spawn: hull 350 fuel 20 engine 1 jump 17`. `verify_vita_run.py`
пинует `hull 350 fuel 20 engine 1` и допускает любое `jump`. Vita3K: **PASS**,
60 кадров, frame p50/p95 16 667/16 798 мкс; VPK 1 102 541 B.

## Тесты

`test_buy_ship_builtins` (host): пират — корпус 250 (`HullBaseSize*0.5`),
топливо 20, двигатель 1, `jump_range=10`; транспорт — 500 (`*1.0`), liner — 350
(`*0.7`). Release и ASan — **46/46**.

## Дальше

- **C3**: `HullSeriesDefinitions`/`SelectHullSeries`, цены и слоты
  `BuyEquipmentAtLocation`, радар/сканер.
