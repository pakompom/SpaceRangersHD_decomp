# D42 — планетная наука (`FindPlanetByAdvancement`, `PlanetEco`)

## Что сделано

Планетный кластер почти весь уже был перенесён (D21/D26/D35); из живых функций
остались `FindPlanetByAdvancement` (30) и `PlanetEco` (1). D42 переносит их по
`docs/planet-science-design.md`. Неизвестных функций `61 → 59`, биндингов
`241 → 243`.

## Модель

`PlanetInfo` получил `invention_levels[20]` (`TPlanet.InventionLevels`) и
`economy` (`TPlanet.Economy`). У планет, созданных портом, уровни нулевые — как
и прочие генерируемые поля; тесты выставляют их напрямую.

## Семантика

- `FindPlanetByAdvancement(percent[, faction])` — `CalcValue` планеты:
  `Σ levels[0..19] + 2·Σ levels[0..7] + 8·levels[7] + 4·levels[0] + 2·levels[5]`
  (веса 7/3/…/5/…/11/…/1). Считаются только планеты с
  `OwnerId <> oiUninhabited` у звёзд фракции (`faction < 0` — любые, иначе
  `ControlFaction = faction` и пустой `CustomFaction`). `Target = MinScore +
  Round(percent·(MaxScore−MinScore)/100)`; ответ — планета с минимальным
  `|Score − Target|` (первая при равенстве), иначе `0`.
- `PlanetEco(planet[, eco])` — `TPlanet.Economy`, чтение/запись.

## Что показал прогон

- host `ctest` — 40/40 (Release и ASan).
- Корпус: `61 → 59`.
- Vita3K, блок `running planet advancement`:
  ```
  planet advancement: high 1 eco 2
  ```

## Проверка

- `script_fun_tests`: `test_planet_advancement` — `FindPlanetByAdvancement(100,0)`
  берёт планету с бо́льшим счётом, `(0,0)` — с меньшим, фильтр фракции, и
  `PlanetEco` round-trip.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- `invention_levels` у портовых планет нулевые (нет генерации науки), поэтому
  `FindPlanetByAdvancement` в реальном прогоне часто возвращает первую планету;
  формула и выбор верны, но данные фиктивные до модуля науки.
- `StarListToTransitPlanetList` (21) и `BuildListOfQuestPossibleLocations` (26)
  не вошли: первый требует точной записи в массив и сортировки, второй —
  `Star.Battle`, видимости созвездий, `KellerTargetStar`, `OrderTarget`.
- `PlanetBoostInventions` — симуляция науки, отложена.
