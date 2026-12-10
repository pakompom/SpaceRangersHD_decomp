# G1 — генерация галактики: раскладка звёзд

## Что сделано

Первый срез большой подсистемы генерации галактики
(`docs/galaxy-generation-implementation-plan.md`). Создан автономный модуль
`srhd_game_generation` с чистой детерминированной генерацией 73 звёзд. Срез
standalone: `script_fun`/слайс/VPK не менялись, тестов стало **43**
(`generation_tests`).

## Модуль

`include/srhd/game/galaxy/generation.hpp` + `src/game/galaxy/generation.cpp`,
библиотека `srhd_game_generation` (только STL).

- `GeneratedStar` (id, x/y, control_faction, random_state, constellation),
  `GeneratedGalaxy` (generation_seed, galaxy_random_state, stars),
  `GenerationConfig` (73/145×100/20, player_race).
- `generate_galaxy(seed, config)` — чистая, без глобального RNG.

### Два потока RNG

- **Поток A** (`GalaxyRng`) — точная рекуррентность `Galaxy.RandomState`
  (`NextRandomIntRange`: `Seed*7981+567+Seed div 7981`, fallback
  `*7281+517+…`); даёт `random_state` каждой звезды (как `TStar.Create`) и
  финальный `galaxy_random_state`.
- **Поток B** (`DelphyRandom`) — фиксированный 32-битный LCG `0x08088405`,
  замена недоступного Delphi `System.Random`; используется для перестановки
  ячеек и джиттера координат. Помечено расхождением.

### Раскладка

73 звезды раскладываются по сетке 11×7 (77 ячеек) в границах
`[8, size_x-8]×[5, size_y-8]` с джиттером ±2: горизонтальный шаг ячеек
≥ ~12.9, поэтому после джиттера соседи различаются по X не меньше 7 и
расстояние ≥ 4 — запрещённые пары `|dx|<7 && |dy|<2` исключены по построению.
`control_faction = sfCoalition`, `battle = 0`, `constellation = -1`.

## Проверка

- `generation_tests`: 73 звезды, id 1..73 без пропусков, координаты в границах,
  попарное расстояние ≥ 4, нет запрещённых пар, `random_state != 0`,
  детерминизм (тот же seed — та же галактика, другой — другая).
- host Release и ASan — **43/43**.

## Отложено / дальше

- **G2**: 20 созвездий (центры, членство, упрощённое симметричное соседство,
  `visible`/tier).
- **G3**: планеты (количество/исключения, владелец/раса, орбиты, наука/экономика,
  `map_diameter`).
- **G4**: мост `apply_generated_galaxy` → `ScriptFunState` + слайс.
- Точная геометрия `GenerateGalaxyLayout` (полигоны/контуры), `InitGenerated`,
  `HideSpecialConstellation`, `Main.dat`-имена, save/load — позже.
- VPK/`verify_vita_run.py` не менялись: модуль пока не подключён к слайсу.
