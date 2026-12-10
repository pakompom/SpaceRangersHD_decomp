# D43 — список перелёта (`StarListToTransitPlanetList`)

## Что сделано

Из планетного кластера осталась функция с настоящей логикой на текущих полях —
`StarListToTransitPlanetList` (21). D43 переносит её. Неизвестных функций
`59 → 58`, биндингов `243 → 244`.

## Семантика

`StarListToTransitPlanetList(list, origin, destination, limit[, w0..w4
[, penaltyList, penalty]])` — переписывает массив `list` на месте:

- `Direct = Round(PointDistance(origin, destination))`, `Limit = 10 + arg`.
- Для каждой звезды `star` списка:
  `Detour = Round(dist(star, destination)) + Round(dist(star, origin)) - Direct + 10`.
  Для каждой её планеты с `OwnerId < 5` (малок…гаал):
  `Score = Detour * Weights[OwnerId] / 100`; при наличии `penaltyList` элемент,
  равный планете по handle **или** по `Planet.Id`, умножает `Score` на
  `penalty` (`arg/100`). Лучшая — минимальный `Score > 0`, не больше `Limit`
  (первый проход обязан уложиться в `Limit`).
- Звезда выпадает, если это `origin`/`destination` или у неё нет подходящей
  планеты; иначе ячейка заменяется handle лучшей планеты, а её `Score`
  запоминается.
- Выжившие сортируются по `Score` по возрастанию (устойчиво, как bubble
  оригинала), `av[0] = count`; при нуле в массив добавляется пустая ячейка.

Веса по умолчанию — 100; массив штрафов и `penalty` читаются только при
11+ аргументах.

## Что показал прогон

- host `ctest` — 40/40 (Release и ASan).
- Корпус: `59 → 58`.
- Vita3K, блок `running star transit list` (звёзды `(0,0)/(100,0)/(40,0)/(60,0)`,
  планеты владельцев 0 и 4, вес 4-го = 50):
  ```
  star transit: count 2 bestlow 1
  ```

## Проверка

- `script_fun_tests`: `test_star_transit_list` — origin/destination выпадают,
  планета с меньшим весом сортируется первой, `count = 2`; список только из
  origin/destination даёт `0`.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- `Penalty`/`Weights` целочисленные как в оригинале; `Score` считается в double
  (`Detour*W/100`).
- Оригинал оставляет выделенные ячейки `Scores` (утечка) — порт использует
  `std::vector`.
- При nil `origin`/`destination` оригинал разыменовывает nil; порт отвечает `0`.
- `BuildListOfQuestPossibleLocations` (26) по-прежнему отложен: нужны
  `Star.Battle`, видимость созвездий, `KellerTargetStar`, `OrderTarget`.
