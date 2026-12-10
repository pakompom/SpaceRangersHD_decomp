# C4 — масштаб серии корпуса

## Что сделано

`create_buy_ship` применяет `SizePercent`/`CostPercent` выбранной серии корпуса:
вес и `hull_points` масштабируются, стоимость — по `CostPercent` (базовая цена
пока 0, таблицы цен нет). Слайс логирует выбранную серию, VPK/verify обновлены.

## Поведение

- После `select_hull_series` (C3), если серия найдена:
  `weight = Round(hull_size * SizePercent/100)`, `hull_points = weight`,
  `ship.hull_weight`/`hull_points` синхронны;
  `cost = Round(cost * CostPercent/100)`.
- `SizePercent/CostPercent` по умолчанию 100 (без изменений).

## Слайс и проверка

Слайс показывает базовый размер корпуса (`equipment spawn: hull 350 …`) и выбор
серии (`hull series pick: index 80 size 100`). `verify_vita_run.py` пинует обе
формы (индекс/размер — цифры). Vita3K: **PASS**, 60 кадров, frame p50/p95
16 657/16 918 мкс, `heap_peak` 6 969 784 B; VPK 1 116 474 B.

## Тесты

`test_hull_series_scaling` (host): серия `SizePercent=80`, `CostPercent=150` →
корпус 500 → **400**; Release и ASan — **47/47**.

## Отложено

- Цены/`BuyEquipmentAtLocation` (оценка, перепродажа, слоты, оптимизация) — нет
  таблиц цен/слотов и `EvaluateItem`.
- Радар/сканер-предметы — нет `ScriptItemClass`/поля дальности; нужен
  отдельный срез модели оборудования.
- Базовые цены корпуса (сейчас 0), `Speed`/`jump` по уровню выше 1.
- Затем UI/экраны и аркада.
