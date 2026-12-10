# C7 — цены топлива/двигателя/радара/сканера

## Что сделано

В `srhd_game_economy` перенесены `CalculateGenerated{FuelTanks,Engine,Radar,
Scaner}Cost` (`aItem.pas:2517-3014`) и `OwnerInfo[*].FuelPriceFactor`
(`aConst.pas:801`, значения `0.7,0.9,1.0,1.15,1.3,1.0,1.0,0.8`).
`create_buy_ship` создаёт предметы топлива/двигателя/радара/сканера нужного
размера, ставит им уровень/владельца/цену и слот. Слайс логирует цены,
VPK/verify обновлены.

## Формулы

- Топливо: `RTTT(Weight / FuelTanksBaseSize * Level² * 500 * Factor)`.
- Двигатель/радар/сканер:
  `RTTT(Remap(BaseSize/Weight, 0.5, 2, 1, 2) * Level² * 500 * Factor)`,
  `BaseSize` — `Engine/Radar/ScannerBaseSize`, `Factor` — `FuelPriceFactor`
  владельца. `Level = clamp(Galaxy.TechLevel, 1, 8)`, `RTTT` — округление до
  десятков.

## Спавн

- Корпус (C2–C6) в `inventory[0]`/`equipped_hull`.
- Топливо (`ESF[5]`), двигатель (`ESF[1]`), радар и сканер (`ESF[2]`) — предметы
  `kEquipment` с `equipped_flag` и `assigned_slot` 0..3; `ship.fuel`,
  `jump_range`, `speed`, `engine` по уровню.
- Инвентарь спавна: корпус + 4 предмета.

## Слайс и проверка

`equipment costs: engine 500 radar 550` (транспорт-лайнер). `verify_vita_run.py`
пинует форму. Vita3K: **PASS**, 60 кадров, frame p50/p95 16 662/16 966 мкс,
`heap_peak` 6 969 784 B; VPK 1 119 666 B.

## Тесты

`economy_tests`: факторы владельцев; `fuel(40,1,40,0)=350`, `engine/radar/
scanner(40,1,40,0)=460`. `test_buy_ship_builtins`: инвентарь 5 (корпус+4), цена
двигателя >0. Release и ASan — **47/47**.

## Отложено

- Генерация магазина планеты и `BuyEquipmentAtLocation`
  (`EvaluateItem`/перепродажа/оптимизация слотов) — нужна модель магазина.
- Цены оружия (`CalculateGeneratedWeaponCost` + `WeaponInfos`) и микро-модулей.
- Радар/сканер-дальность и эффекты.
- Затем UI/экраны и аркада.
