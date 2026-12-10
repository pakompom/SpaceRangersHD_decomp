# D31 — прокачка корабля (`ShipImproveItems`)

## Что сделано

D30 оставил `ShipImproveItems` (16 живых вызовов) из-за цепочки
`ImproveRandomEquipment → GenerateAndApplyMicroModule → EvaluateItem`. D31
переносит `ShipImproveItems` и `TShip.ImproveRandomEquipment`
(`aShip.pas:719728`) с сокращениями там, где порт не моделирует
`EvaluateItem`/слоты/грузовой расчёт. Неизвестных функций в корпусе `110 → 109`;
биндингов `183 → 184`.

## Биндинг

`ShipImproveItems(ship[, count])` — `count` раз вызывает
`ImproveRandomEquipment(False)`, отвечает `0`. `RefreshDerivedStats(True)` в
порту — no-op, `GetDesiredCargoFreeSpace` для всех классов отвечает `0`, поэтому
adjustment `if GetDesiredCargoFreeSpace > CargoFreeSpace` (и правка веса/
`HullPoints`) никогда не срабатывает и не моделируется.

## ImproveRandomEquipment

Две фазы, как в оригинале:

1. Среди инвентаря (включая корпус в индексе 0) выбирается самый дорогой
   элемент с `NextRandomUnitFloat(RandomState) < 0.5`, годный
   (`IsEquipmentUsable`), типа `t_Hull..t_CustomWeapon`, установленный или
   корпус, `CanImprove`, с владельцем `oiMaloc..oiGaal`/`oiPirate` и (для
   оружия) `Availability <> waNotSoldAndNodeRepair`; затем `Improve`.
   `NextRandomUnitFloat` вызывается для каждой записи инвентаря (первый операнд
   `and`), поэтому поток случайности сдвигается на каждый элемент.
2. Если `Best` найден и `NextRandomUnitFloat < 0.3` и `MicroModuleIndex = 0`
   — `GenerateAndApplyMicroModule(Best, False)`; иначе третья фаза: снова самый
   дорогой годный установленный/корпусной элемент с `MicroModuleIndex = 0` и
   `NextRandomUnitFloat < 0.3`, и при `NextRandomUnitFloat < 0.9` —
   `GenerateAndApplyMicroModule`.

`RandomState` здесь — `TShip.RandomState` (`ShipInfo::random_state`, Cardinal),
а не `Galaxy.RandomState`; вся случайность периода идёт через него.

## GenerateAndApplyMicroModule

Цикл до 50 попыток / 3 принятых кандидатов:

- `Priority := Round(RemapClamped(Galaxy.TechLevel, 3, 7, 70, 0))`;
- `SelectMicroModuleForEquipment(Priority + Accepted*5,
  Min(Priority + 40 + Accepted*20, 100), AdvanceRandomSeed(RandomState), Self,
  Item)` — уже перенесён в D30 (без Context-гейтов; `seed` теперь by-value,
  как `Seed: Cardinal` в оригинале);
- фильтры `CanInstallMicroModule`, `FitsGeneratedModuleCapacity`,
  `AcceptDuplicate`;
- затем `ApplyMicroModule(BestModule, Item)`.

`FitsGeneratedModuleCapacity` считается по `GetCargoFreeSpace` =
`Hull.Weight − GetCarriedItemWeight − GetCargoGoodsWeight` (вес корпуса минус
инвентарь после индекса 0 и артефакты, минус `CargoGoods[0..7].Count`);
`AcceptDuplicate` отклоняет модуль, если установленный элемент уже несёт его и
`NextRandomIntRange(0,100,RandomState) > 65`.

## Что показал прогон

- host `ctest` — 38/38 (Release и ASan).
- Корпус: неизвестных функций `110 → 109`.
- Vita3K, блок `running ship improvement`:
  ```
  ship improvement: answer 0 armor 12 cost 2850 micro 76
  ```
  Свежий корпус (`RandomState 0`, `Galaxy.TechLevel 7`) после пяти проходов:
  Armor 0 → 12, Cost 1000 → 2850, поставлен микро-модуль 76.

## Проверка

- `script_fun_tests`: `test_ship_improve_items` (корпус получает Armor),
  `test_ship_improve_items_zero_count` (`count = 0` ничего не меняет).
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- `EvaluateMicroModuleGain`/`EvaluateItem`/`CalculateItemEffectiveness` не
  перенесены: они читают слоты корабля, таблицы оружия, `EvaluateStatBonus`,
  `EstimateWeaponDamageAgainstTypicalDefense`, `GetEquipmentEvaluationSynergyBonus`
  и прочие кривые, которых у порта нет. Вместо «лучшего по приросту» из ≤3
  кандидатов порт берёт кандидата с наибольшим `Priority` шаблона; множество
  допустимых кандидатов (для которых считается прирост) совпадает.
- `AutoEquipInventory` — слотовая процедура (переэкипировка по `EvaluateItem`),
  которой у порта нет; не вызывается. `DropCargoUntilNotOverloaded` вызывается
  только при `ResolveOverload = True`, а `ImproveRandomEquipment` всегда передаёт
  `False`.
- Улучшение фазы 1 всегда `ikAny`: оригинал повышает до `ikMajor`, когда
  `Galaxy.TechLevel > 6` и `GetPlayer`/`Self.StrengthInBestRanger` проходят
  пороги; модели рейтинга рейнджера в порту нет.
- `GetDesiredCargoFreeSpace → 0` (как `TShip`/`TKling`/`TPirate`), поэтому
  грузовая правка после цикла — no-op.
- `RandomState` эволюционирует иначе, чем оригинал, поскольку пропущенный
  `EvaluateItem` мог двигать поток; шаги `AdvanceRandomSeed` и `AcceptDuplicate`
  сохранены.
