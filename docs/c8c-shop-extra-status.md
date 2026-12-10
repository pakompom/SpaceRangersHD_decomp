# C8c — ремонт-робот, крюк, деф-генератор

## Что сделано

Расширены размеры/цены/сток/покупка на `RepairRobot`, `CargoHook`,
`DefGenerator` (слоты 4/5/6). `BugEquipmentAtLocation` берёт их в свободные
слоты. Слайс показывает рост стока и покупку всех семи слотов.

## Изменения

- `EquipmentConfig`: `repair_robot_base_size`, `def_generator_base_size`
  (загрузка `Items.RepairRobot/DefGenerator.AverageSize`); `cargo_hook` был в C1.
- `economy`: `repair_robot/cargo_hook/def_generator_generated_cost` — та же
  формула, что engine (`Remap(BaseSize/Weight,0.5,2,1,2)*Level²*500*Factor`).
- `generate_equipment_shop`: +3 типа (уровни изобретений 5/6/7), 1..2 предмета.
- `buy_equipment_at_planet`: слоты 4/5/6 для соответствующих типов.

## Слайс и проверка

`planet shop: items 15 first_cost 78950` → `equipment buy: count 7 money
979750` (заполнены fuel/engine/radar/scanner/repair/hook/def). Vita3K: **PASS**,
60 кадров, frame p50/p95 16 660/16 999 мкс, `heap_peak` 6 969 784 B; VPK
1 121 488 B.

## Тесты

`economy_tests`: `repair/cargo_hook/def(40,1,40,0)=460`.
`test_generate_equipment_shop`: сток 8..20 (8 видов). `test_buy_equipment_at_planet`
покрывает до 7 слотов. Release и ASan — **47/47**.

## Отложено (C8d)

- `EvaluateItem`/эффективность, `AdjustItemEvaluation`, перепродажа
  (`CalculateResaleValue`), замена оружия (`SelectReplacedWeapon`),
  `OptimizeInventory`, `RefreshDerivedStats`.
- Оружие: `CalculateGeneratedWeaponCost` + `WeaponInfos`, генерация оружия в стоке.
- Затем UI/экраны и аркада.
