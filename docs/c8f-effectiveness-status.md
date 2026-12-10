# C8f — оценка по статам

## Что сделано

Введён `item_effectiveness` (C8f): оценка предмета по его основному стату с
фолбэком на `Cost / max(1, Weight)`. `buy_equipment_at_planet` выбирает лучшее
предложение и заменяет текущее по **эффективности** (а не только по цене).
Сток и спавн заполняют статы топлива (`capacity`) и двигателя
(`engine_speed`/`jump_range`) из уровневых таблиц.

## Эффективность

- hull: `weight + armor*10`;
- fuel: `capacity`; engine: `engine_speed + jump_range`; radar: `radar_range`;
  scanner: `scan_power`; repair: `repair_points`; hook: `pickup_power +
  hook_range`; def: `Round((1-damage_factor)*1000)`;
- weapon: `max_damage + weapon_range`;
- иначе: `cost / max(1, weight)`.

Замена: если `new_effectiveness > old_effectiveness` и
`money + resale >= new_cost` (resale = 50% старого), старый `freed`, новый
экипируется. Оружие — добор до `slot_counts[7]`.

Расхождения: точные `CalculateItemEffectiveness` (урон/фраг/размеры),
`AdjustItemEvaluation` (штрафы денег/веса), навык торговли в перепродаже,
`OptimizeInventory`, `RefreshDerivedStats` не портированы — оценка по статам с
фолбэком и фиксированная перепродажа 50%.

## Слайс и проверка

`equipment buy: count 11 money 922670`. Vita3K: **PASS**, 60 кадров, frame
p50/p95 16 660/16 825 мкс, `heap_peak` 6 970 064 B; VPK 1 124 286 B.

## Тесты

`test_buy_replacement`: (1) дороже и лучше по эффективности — замена;
(2) **дешевле, но с более сильным статом** (engine_speed 300 vs 200) — тоже
замена, деньги не меняются (resale 500 − cost 500). Release и ASan — **47/47**.

## Дальше

- Точные `EvaluateItem`/`CalculateItemEffectiveness`/`AdjustItemEvaluation`,
  навык торговли, `OptimizeInventory`, `RefreshDerivedStats`, приоритеты.
- Затем UI/экраны и аркада.
