# T2 — поля ходового цикла

## Что сделано

Второй срез ходового цикла: добавлены поля, которые читают движения/прыжки
(`docs/grand-systems-roadmap.md`, T2), и прокинуты из генератора и моста.
Поведение/лог не менялись; VPK пересобран ради проверки на Vita3K.

## Поля

- `GeneratedStar`/`StarInfo`: `generation_seed` (`TStar.GenerationSeed`,
  прокси — `random_state`) и `map_diameter` (`TStar.MapDiameter`,
  `ComputeMapDiameter`); генератор считает диаметр по последней планете звезды
  (`Round(last.orbit + last.radius + 800)*2`), иначе `(system_radius+800)*2`.
- `PlanetInfo::radius` — `TPlanet.Radius`; мост копирует из
  `GeneratedPlanet::radius`.
- `ShipInfo::seed` (`TNormalShip.Seed`), `engine` (`TShip.GetEngine`),
  `jump_range` (`TShip.JumpRange`) — добавлены с дефолтами; заполнение
  двигателя/прыжка — в T3/T4.

## Правки

`include/srhd/game/galaxy/generation.hpp` (+`generation_seed`,`map_diameter`);
`generation.cpp` (генерация); `script_fun.hpp` (поля `StarInfo`/`PlanetInfo`/
`ShipInfo`); `bridge.cpp` (копирование); тесты `generation_tests`/
`galaxy_bridge_tests`.

## Проверка

- `generation_tests`: у каждой звезды `map_diameter` по формуле и
  `generation_seed == random_state`.
- `galaxy_bridge_tests`: мост копирует `generation_seed`/`map_diameter` и
  `radius`.
- host Release и ASan — **45/45**; Vita3K — **PASS** (60 кадров, frame p50/p95
  16 667/16 959 мкс), VPK 1 095 959 B.

## Дальше

- **T3**: `OrderTakeOff`/`MakeShipEnterStar` (геометрия/RNG), использование
  `map_diameter`.
- **T4**: `ShipCanJump`/`ShipFreeFlight` на `engine`/`jump_range`.
