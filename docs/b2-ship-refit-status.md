# B2 — ShipRefit

## Что сделано

Второй срез плана `docs/economy-buy-implementation-plan.md`. Биндинг
`ShipRefit` (`aScriptFun.pas:12669`) портирован как «дешёвая оболочка» без
фабрики кораблей. Изменён `script_fun.cpp`, добавлен тест, слайс упражняет
`ShipRefit`, VPK/verify обновлены.

## Поведение

`ShipRefit(ship[, hull_target[, money_target]])`:
- `require_min_argc(…,1)`, `av[0]=0`;
- `nil`-корабль → исключение (`require_ship`), как разыменование в оригинале;
- если есть 3-й аргумент: при `money_target > ship.money` —
  `ship.money = clamp(money_target, 0, 100000000)` (кламп `SetMoney`);
- `BuyEquipmentAtLocation(True)` — **явный no-op** (в порте нет магазина);
- если есть 2-й аргумент: `hull = ItemObjectFor(ship.equipped_hull)`; при
  `hull && !freed && hull.weight < hull_target` — `weight = hull_points =
  hull_target` (только вверх);
- `RefreshDerivedStats(True)` — **явный no-op** (нет производных статов);
- `av[0]=1`; `record_call("ShipRefit")`.

Расхождения: отсутствуют `BuyEquipmentAtLocation` и `RefreshDerivedStats` —
задокументированы в комментарии и здесь.

## Слайс и проверка

В `srhd_vita_slice.cpp` — блок `running ship refit`: создаётся корабль и корпус
(250), деньги 1000, затем `ShipRefit(ship, 400, 200000000)`; лог
`ship refit: answer 1 money 100000000 weight 400`. `verify_vita_run.py` получил
маркер и строку. Прогон Vita3K: **PASS**, 60 кадров, frame p50/p95
16 668/16 770 мкс, `heap_peak` 6 953 392 B; VPK 1 087 826 B.

## Тесты

`test_ship_refit` (host): `av[0]=1`; деньги растут только при большем аргументе и
клампятся сверху до 100000000; отрицательный аргумент игнорируется;
`weight`/`hull_points` растут только вверх; понижение игнорируется;
`CallCount("ShipRefit")==4`; `nil` — исключение. Release и ASan — **45/45**.

## Дальше

- **B3**: фабрика «корабль от планеты» + `BuyPirate/BuyWarrior/BuyTransport`,
  линковка `srhd_game_economy` в `script_fun`.
- **B4**: `BuyRanger`.
