# C8d — оружие в магазине и покупке

## Что сделано

`WeaponInfoTemplate` получил `average_size`/`cost_factor` (из `AverageSize`/
`kCost`); в `economy` — `weapon_generated_cost`; `generate_equipment_shop`
добавляет свободное оружие (`availability=waFree`, размер/уровень/цена), а
`buy_equipment_at_planet` покупает оружие в слот 7 до `slot_counts[7]`.
Попутно исправлен диапазон веса предметов стока (`Round(base*ESF[5]) ..
Round(base*ESF[1])`, было `base*1..base*2`).

## Формула оружия

`RTTT(Remap(AverageSize/Weight,0.5,2,1,2) * Remap(Level,1,8,1,4)*CostFactor *
250 * FuelPriceFactor)` (`aItem.pas:742AC8`).

## Сток/покупка

- Оружие: `count = rand(2, max(2, InventionLevels[7]+2))`, тип — случайный
  свободный (`WeaponInfos` 0..17, `availability=waFree`), вес
  `rand(AvgSize*0.5, AvgSize*2)`, уровень `rand(1, InventionLevels[7])`,
  `kWeapon`, item_type `50+slot`.
- Покупка: оружие идёт в слот 7, пока экипированных `< slot_counts[7]`; цена
  списывается, предмет переезжает из стока в инвентарь.

## Слайс и проверка

`planet shop: items 19 first_cost 70790` → `equipment buy: count 11 money
925460` (7 слотов + 4 оружия). Vita3K: **PASS**, 60 кадров, frame p50/p95
16 670/16 942 мкс, `heap_peak` 6 970 064 B; VPK 1 123 049 B.

## Тесты

`economy_tests`: `weapon_generated_cost(40,1,40,1.0,0)=230`.
`test_generate_equipment_shop`/`test_buy_equipment_at_planet` проходят (сток
8..20 без загруженных weapon-шаблонов в тесте). Release и ASan — **47/47**.

## Отложено (C8e)

- `EvaluateItem`/`CalculateItemEffectiveness`/`AdjustItemEvaluation`, перепродажа
  старого (`CalculateResaleValue`), замена оружия (`SelectReplacedWeapon`),
  `OptimizeInventory`, `RefreshDerivedStats`, `BuildEquipmentOfferBatch`.
- Точный `SelectWeaponInfo` (доступность/тех-уровень) — сейчас случайный
  свободный тип.
- Затем UI/экраны и аркада.
