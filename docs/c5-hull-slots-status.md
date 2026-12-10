# C5 — слоты корпуса

## Что сделано

Добавлена модель слотов корпуса: `ShipInfo::slot_counts[11]` (по
`TShipSlotKind`: fuel/engine/radar/scanner/repair/hook/def/weapon/artefact/
forsage/unsupported). Заполняется при экипировке корпуса из
`DefaultHullSlotCounts` + `SlotBonuses` выбранной серии, с клампом в
`MinimumHullSlotCounts`. Загрузчик `HullType` теперь читает `Radar/Scaner/Droid/
Hook/Def/Weapon/Artefact/Forsage`. Слайс логирует слоты, VPK/verify обновлены.

## Поведение

- База: `EquipmentConfig::k_default_hull_slot_counts`
  `(1,1,1,1,1,1,1,5,4,1,0)`.
- При выбранной серии: `value = base + SlotBonuses[kind]`, кламп
  `[k_minimum_hull_slot_counts[kind], base]`.
- `k_minimum_hull_slot_counts = (1,1,0,0,0,0,0,1,0,0,0)`.

Расхождение: `GetBaseHullSlotCount` (зависит от hull type/owner) и микро-модули,
влияющие на слоты, не применяются — берётся `DefaultHullSlotCounts` как база.

## Слайс и проверка

`hull slots: fuel 1 radar 1 weapon 5 art 4` (серия 80 без бонусов).
`verify_vita_run.py` пинует форму. Vita3K: **PASS**, 60 кадров, frame p50/p95
16 664/17 057 мкс, `heap_peak` 6 969 784 B; VPK 1 117 483 B.

## Тесты

- `hull_series_tests`: `Weapon=-2`, `Radar=-1` читаются в `slot_bonuses`.
- `test_hull_series_scaling`: при серии `Weapon=-2`/`Radar=-1` —
  `slot_counts[7]==3`, `[2]==0` (кламп минимумом), `[0]==1`.
- Release и ASan — **47/47**.

## Отложено

- Цены/`BuyEquipmentAtLocation` (оценка/перепродажа/поиск слота) — нет таблиц цен
  и `EvaluateItem`.
- Радар/сканер-предметы (`ScriptItemClass`/дальность) — отдельный срез модели
  оборудования.
- `GetBaseHullSlotCount` по типу/владельцу, микро-модули на слотах.
- Затем UI/экраны и аркада.
