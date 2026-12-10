# C8b — покупка оборудования (упрощённый BuyEquipmentAtLocation)

## Что сделано

`ScriptFunState::buy_equipment_at_planet(ship, planet)` — упрощённый
`TShip.BuyEquipmentAtLocation` (`aShip.pas:9121`): покупает первый доступный
предмет для каждого **свободного** слота (топливо/двигатель/радар/сканер) из
`planet.equipment_shop`, списывая деньги и перенося предмет в инвентарь как
экипированный. Слайс прогоняет покупку после генерации магазина, VPK/verify
обновлены.

## Поведение

- Для каждого предмета стока: тип → слот (`fuel 0/engine 1/radar 2/scanner 3`),
  остальные (корпус и пр.) пропускаются.
- Если слот уже занят экипированным предметом в инвентаре — пропуск.
- Если `money >= cost` — покупка: `money -= cost`, `equipped_flag=true`,
  `assigned_slot`, предмет переезжает из `equipment_shop` в `inventory`.
- Возвращает число покупок; один предмет на слот.

Расхождения (документировано): нет `EvaluateItem`/эффективности, перепродажи
старого предмета, замены оружия (`SelectReplacedWeapon`), `OptimizeInventory`,
`RefreshDerivedStats`, `BuildEquipmentOfferBatch` и генерации по квотам; корпус
не заменяется.

## Слайс и проверка

`planet shop: items 9 first_cost 78950` → `equipment buy: count 4 money 988400`
(покупатель с 1 000 000 добрал 4 слота за 11 600). `verify_vita_run.py` пинует
форму. Vita3K: **PASS**, 60 кадров, frame p50/p95 16 667/16 866 мкс, `heap_peak`
6 969 784 B; VPK 1 121 689 B.

## Тесты

`test_buy_equipment_at_planet`: покупка ≥1, инвентарь = числу покупок, деньги
уменьшились, сток уменьшился, каждый предмет в уникальном слоте; покупатель с
`money=0` не берёт ничего. Release и ASan — **47/47**.

## Отложено

- `EvaluateItem`/эффективность, перепродажа, замена оружия, оптимизация,
  генерация партий предложений.
- Цены оружия (`CalculateGeneratedWeaponCost` + `WeaponInfos`), ремонт-робот/
  крюк/деф.
- Затем UI/экраны и аркада.
