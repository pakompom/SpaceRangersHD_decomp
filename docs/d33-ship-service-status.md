# D33 — обслуживание корабля

## Что сделано

После D32 в лидерах оставались крупные подсистемы (приказы, ходы, пиратский
клан, дыры), которые требуют симуляции, которой у порта нет. D33 берёт
самодостаточный кластер **обслуживания корабля** — он опирается на модель
предмета D30 и на грузовой/топливный расчёт, который уже есть. Неизвестных
функций `105 → 101`, биндингов `189 → 193`.

| Функция | Живых вызовов |
|---|---:|
| `ShipFreeSpace` | 22 |
| `ShipRefuel` | 19 |
| `ShipRepairEq` | 17 |
| `ShipFuel` | 2 |

## Биндинги

- `ShipFreeSpace(ship)` — `GetCargoFreeSpace` =
  `Hull.Weight − GetCarriedItemWeight − GetCargoGoodsWeight`, тот же
  `ship_cargo_free_space`, что D31 считает для `FitsGeneratedModuleCapacity`.
  `High(av) = 1`, nil-корабль оставляет ответ `0`.
- `ShipFuel(ship[, value])` — читает уровень топлива; при записи клампит
  отрицательное к нулю. Модель — те же `ShipInfo::fuel`/`fuel_capacity`, что и
  у `ShipFuelLow` из D18.
- `ShipRefuel(ship)` — `fuel := fuel_capacity`.
- `ShipRepairEq(ship)` — `TEquipment.Repair` (`ConditionPercent := 100`,
  `BrokenFlag := 0`) для установленных элементов инвентаря (индексы 1.., пропуск
  корпуса) и установленных артефактов.

## Модель

`ScriptItemObject` получил `condition_percent` (`TEquipment.ConditionPercent`,
по умолчанию 100). Ни один перенесённый биндинг его не понижает
(`NeedsRepair` не портирован), поэтому до `ShipRepairEq` он держится на 100, а
наблюдаемая часть ремонта — сброс `broken`.

## Что показал прогон

- host `ctest` — 38/38 (Release и ASan).
- Корпус: `105 → 101`.
- Vita3K, блок `running ship service` (корпус 100, установленный радар 20,
  установленный артефакт 5, `CargoGoods[0] = 10`, топливо 5/50):
  ```
  ship service: free 65 fuel 5 refuel 50 broken 0
  ```

## Проверка

- `script_fun_tests`: `test_ship_service` — `ShipFreeSpace = 65`, чтение/запись
  `ShipFuel` (с клампом отрицательного), `ShipRefuel` до ёмкости,
  `ShipRepairEq` чинит установленное оборудование и артефакт
  (`broken = false`, `condition_percent = 100`).
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- Оригинал `ShipFuel`/`ShipRefuel`/`ShipFuelLow` читают `GetFuelTanks.Fuel`/
  `.Capacity` установленного топливного бака; порт с D18 держит уровень на
  `ShipInfo::fuel`/`fuel_capacity`, и D33 следует той же модели, иначе
  `ShipFuelLow` и `ShipFuel` рассинхронизировались бы.
- `condition_percent` — только запись (100): понижающего `NeedsRepair`/
  `ApplyDamage` в порту нет.
- `ShipRefit` (20 вызовов) не перенесён: он зовёт `BuyEquipmentAtLocation`,
  большой магазинной процедуры у порта нет.
- Остальные крупные цели (`OrderMove` 31, `TruceBetweenShips` 32,
  `FindPlanetByAdvancement` 30, `MakeShipEnterStar` 27) требуют моделей
  приказов/стоянок/орбит — отдельные задачи.
