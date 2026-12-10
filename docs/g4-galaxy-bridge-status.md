# G4 — мост генерации галактики в ScriptFunState

## Что сделано

Четвёртый и последний срез плана генерации (`docs/galaxy-generation-
implementation-plan.md`). Добавлен мост `apply_generated_galaxy` и подключён в
слайс: один раз сгенерировать галактику и применить её к `ScriptFunState`, затем
прочитать граф через биндинги. `docs/economy-buy-implementation-plan.md` (план
следующей крупной системы) лежит в репо отдельно.

## Мост

`include/srhd/game/script_fun/bridge.hpp`, `src/game/script_fun/bridge.cpp`
(в `srhd_game_script_fun`, линкует `srhd_game_generation`). `apply_generated_galaxy`:
- звёзды → `AddStar` (+ `random_state`, `control_faction`);
- планеты → `AddPlanet` (+ `star` = handle звезды, `owner`, `race`,
  `orbit_radius/angle`, `orbital_velocity`, `economy`, `invention_levels`,
  `coalition_owned` по маске `0x1F`);
- созвездия → `AddConstellation` (+ `visible`, `home_distance_tier`,
  двусторонняя привязка `AssignStarToConstellation`, `adjacent` — handle'ы);
- `main_pirate_planet` — handle помеченной планеты.

Имена синтезируются (`Star N`, `Planet N`, `Sector N`): `GenerationConfig` пока
не несёт пулов `Lang.dat`.

## Слайс и проверка

В `srhd_vita_slice.cpp` после загрузки `Lang.dat` — блок `generating galaxy`
(seed 123456) и прогон
`GalaxySectors/GalaxyStar/StarToCon/ConStars/SectorVisible/ConNear` по
сгенерированному графу. `verify_vita_run.py` получил маркер и regex-строку
`galaxy generation: stars 73 planets … sectors 20 galaxiesectors 20 …`.

Фактический прогон Vita3K: **stars 73, planets 332, sectors 20,
galaxiesectors 20, star0 1, sector0 406, stars0 4, visible 0, near 1,
main_pirate 395**; 60 кадров, frame p50/p95 16 672/16 960 мкс, `heap_peak`
6 953 392 B; `verify_vita_run.py → PASS`.

## Тесты

`galaxy_bridge_tests` (host, 44-й тест): число звёзд/планет/созвездий; звёзды ↔
созвездия согласованы в обе стороны; `adjacent` симметричны и разрешаются в
handle'ы; `main_pirate_planet` помечена и совпадает с handle; поля
owner/race/orbit/economy и `random_state`/`control_faction` скопированы.
Release и ASan — **44/44**.

## Осталось (за пределами G1..G4)

- Точная геометрия `GenerateGalaxyLayout`/контуры/`HideSpecialConstellation` и
  бит-в-бит Delphi `System.Random` — см. «G5+» в плане.
- Полная `TPlanet.InitGenerated` (спутники, кольца, товары, население, магазины),
  дом/спец-звезда на уровне `ScriptFunState` (сейчас — только `main_pirate_planet`).
- Имена из `Lang.dat` (`GenerationConfig`-пулы).
- Дальше по дорожной карте — экономика/`Buy*` (`docs/economy-buy-implementation-
  plan.md`, срезы B1..B4).
