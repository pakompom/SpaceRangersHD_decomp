# C3 — серии корпусов (HullSeriesDefinitions/SelectHullSeries)

## Что сделано

Третий шаг конфига: загрузчик `HullType` и `SelectHullSeries`, подключённые к
спавну кораблей. Из реального `Lang.dat` читается **89** серий. Цены/слоты
`BuyEquipmentAtLocation` и радар/сканер отложены (документировано).

## Модуль

`include/srhd/game/config/hull_series.hpp`, `src/game/config/hull_series.cpp`.

- `HullSeriesDefinition`: `system_name`, `sort_key`, `allowed_owners` (0..4 биты),
  `allowed_ship_types` (`ht_*` 0..9), `slot_bonuses[11]`, `size_percent`,
  `cost_percent`, `fragility_factor`, `fragility_by_class[3]`, `year`,
  `probability_weight`.
- `load_hull_series(HullType)`: блоки, кроме `HullOldfag`, сортировка по
  числовому суффиксу; `Race`/`ShipType` в маски (`Any` → все).
- `select_hull_series(table, owner, hull_type, min, max, tech, seed)` — точный
  `TGalaxy.SelectHullSeries` (`aGalaxy.pas:8640`): тасование `Indices` бросками
  `NextRandomIntRange`, фильтры owner/ship-type, год
  (`Year <= Remap(Tech,2,8,0,80)+rand(0,20)`), редкость и
  `NextRandomUnitFloat <= 1/Probability`. Возвращает индекс или -1.

## Подключение

- `ScriptFunState::hull_series` (`HullSeriesTable`).
- `create_buy_ship(..., hull_size_index, hull_type)`: при непустой таблице
  выбирает серию по `pilot_race`/`hull_type` и пишет `hull_object->hull_series`;
  seed — `ScriptFunState::random_state` (аналог `Galaxy.RandomState`).
  `hull_type`: пират/воин-пират 2, воин 1, транспорт/лайнер/дипломат 3/4/5,
  рейнджер 0.
- Масштабирование `SizePercent`/`CostPercent` и цену пока не применяем
  (вес/`verify` стабильны).

## Слайс и проверка

Конфиг-блок логирует `hull series: count 89`; `buy_state` получает таблицу,
спавн берёт серию. `verify_vita_run.py` пинует форму. Vita3K: **PASS**, 60
кадров, frame p50/p95 16 674/17 050 мкс, `heap_peak` 6 969 784 B; VPK
1 115 852 B.

## Тесты

`hull_series_tests` (host): сортировка/исключение `HullOldfag`, маски Race/
ShipType, size/cost/year/probability, выбор при permissive-серии и сдвиг seed,
`nullopt` без `HullType`. `test_buy_ship_builtins`: у корпуса транспорта
`hull_series == 0`. Release и ASan — **47/47**.

## Дальше

- Цены (`CostPercent`), `SizePercent` в весе, слоты и `BuyEquipmentAtLocation`,
  радар/сканер-предметы — следующие шаги конфига.
- Затем UI/экраны и аркада.
