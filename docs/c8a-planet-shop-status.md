# C8a — сток магазина планеты

## Что сделано

Первый подшаг магазина: `ScriptFunState::generate_equipment_shop` заполняет
`PlanetInfo::equipment_shop` корпусом/топливом/двигателем/радаром/сканером по
`Items.*` и уровням изобретений планеты, с ценами. Покупка/экипировка
(`BuyEquipmentAtLocation`) — следующий подшаг. Попутно `kSceModuleDataGap`
увеличен до `0x1000` (velf переполнился на 2040 B).

## Поведение

- Только обитаемая планета (`owner != oiUninhabited`) и непустой
  `Items.Hull.AverageSize`; иначе сток пуст.
- Для каждого типа: количество `NextRandomIntRange(lo,hi)` (корпус 1..5,
  топливо 1..2, двигатель 1..3, радар/сканер 1..2), вес
  `NextRandomIntRange(base*ESF[5], base*ESF[1])`, уровень
  `NextRandomIntRange(1, InventionLevels[slot])`, владелец `planet.owner`.
- Предметы: корпус `kHull` (`hull_points=weight`), прочее `kEquipment`;
  цены — `hull/engine/radar/scanner/fuel_tanks_generated_cost` (C6/C7).
- RNG — `planet.random_state` (два-три броска на предмет в порядке источника).

Расхождения: оружие (`SelectWeaponInfo`/`CreateGeneratedWeapon`), ремонт-робот/
крюк/деф-генератор и точные квоты `CalculateEquipmentShopTargetCount` не
портируются; берётся упрощённый набор пяти типов.

## Слайс и проверка

`planet shop: items 9 first_cost 78950` (owner human, race 2, seed 424242,
`InventionLevels=3`). `verify_vita_run.py` пинует форму. Vita3K: **PASS**,
60 кадров, frame p50/p95 16 660/16 997 мкс; VPK 1 121 249 B.

## Тесты

`test_generate_equipment_shop`: сток 5..14, у всех предметов цена/вес/уровень
(1..3) и класс корректны; необитаемая планета — пусто. Release и ASan —
**47/47**.

## Дальше (C8b)

- `BuyEquipmentAtLocation`: оценка (`EvaluateItem`), перепродажа, поиск слота,
  оптимизация инвентаря, генерация предложений (`BuildEquipmentOfferBatch`).
- Цены оружия (`CalculateGeneratedWeaponCost` + `WeaponInfos`), ремонт-робот/
  крюк/деф.
- Затем UI/экраны и аркада.
