# C6 — цена корпуса (CalculateGeneratedHullCost)

## Что сделано

В `srhd_game_economy` перенесены `RoundAndTruncateToTens` и
`CalculateGeneratedHullCost` (`aItem.pas:2110`); корпус, создаваемый
`create_buy_ship`, получает сгенерированную стоимость, затем к ней применяется
`CostPercent` серии. Слайс логирует `cost`, VPK/verify обновлены.

## Формула

```
Factor = 1
radar==0 → ×0.7; scanner==0 → ×0.9; repair==0 → ×0.7; hook==0 → ×0.6;
def==0 → ×0.7; weapon: ×Remap(slots,W 2..5 → 0.5..1);
artefact: ×Remap(slots,0..4 → 0.7..1); afterburner==0 → ×0.85; min 0.2
cost = RTTT( Remap(Level,1,8,1,8) * 2000 * Factor *
             (max(Cap,250)*0.01−0.006) *
             (max(Cap,1000)*0.002−0.001) *
             (max(Cap,2000)*0.0005) )
```
`Level = clamp(Galaxy.TechLevel, 1, 8)`; `Factor` использует итоговые
`ShipInfo::slot_counts` как прокси `GetBaseHullSlotCount` (флагманский 0.05 не
применяется — расхождение).

## Слайс и проверка

Транспорт-лайнер (cap 350, серия 80) → `hull slots: fuel 1 radar 1 weapon 5 art 4
cost 13960`. `verify_vita_run.py` пинует форму. Vita3K: **PASS**, 60 кадров,
frame p50/p95 16 668/22 759 мкс, `heap_peak` 6 969 784 B; VPK 1 119 015 B.

## Тесты

`economy_tests`: `RTTT(1237)=1230`; `hull_generated_cost(500,1)=19960`,
`(500,8)=159720`, `(250,1)=9970`, рост с ёмкостью.
`test_buy_ship_builtins`: у корпуса пирата `cost > 0`. Release и ASan —
**47/47**.

## Отложено

- Стоимости топлива/двигателя/радара/сканера/оружия (`CalculateGenerated*Cost`,
  нужны `OwnerInfo[*].FuelPriceFactor`,`WeaponInfos`).
- Генерация магазина планеты и `BuyEquipmentAtLocation` (оценка/перепродажа/
  слоты/оптимизация).
- Радар/сканер-предметы и их дальность.
- `GetBaseHullSlotCount` по типу/владельцу, флагманский множитель.
- Затем UI/экраны и аркада.
