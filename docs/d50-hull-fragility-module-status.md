# D50 — автономный модуль хрупкости корпуса

## Что сделано

По `docs/hull-fragility-design.md` собран **отдельный** чистый модуль математики
хрупкости (без слайса, `ConfigTree` и сейвов). Он готовит будущий биндинг
`HullDamageSuspectibility` и `GetFragilityFactor`. Пока standalone: биндингов и
корпусных функций не добавлено (`44 → 44`), VPK не меняется, тестов стало **41**
(`fragility_tests`).

## Модуль

`include/srhd/game/item/fragility.hpp` + `src/game/item/fragility.cpp`,
библиотека `srhd_game_item` (только `<cmath>`/`<vector>`).

- `DamageClass` (energy/splinter/missile), `classify_weapon_damage_flags`
  (missile > splinter > energy).
- `HullFragilityFields` / `HullFragilityTables` / `ModuleFragility` /
  `ExtraSpecialCount`.
- `hull_fragility_for_class` — один проход `THull.GetFragilityFactor`:
  `by_hull_type[t] * by_level[class][tech-1] * by_owner[class][owner]`, затем
  PirateBuilt (`by_owner[class][7]`), micro, special, extra (при `count>1` —
  `pow`, factor≈1 пропускается), серия; вычисления в `float` (Single).
- `hull_fragility` — пустые флаги дают среднее трёх **полных** классовых
  коэффициентов, иначе один класс.
- `equipment_fragility` — другая формула `TEquipment.GetFragilityFactor`:
  `1 / max(0.001, OwnerDurabilityFactor[owner])` × скалярные факторы модулей
  (захардкоженная таблица `k_owner_equipment_durability_factor`).
- Невалидные индексы → `0` (осознанное отличие от OOB оригинала).

## Проверка

- `fragility_tests`: классификация флагов (включая приоритет missile), один класс
  (`2*0.5*1.5=1.5`), pirate (`×2`), micro (`×0.5`), extra `count=2`
  (`pow(2,2)=4`), пустые флаги (`0.9`), невалидные индексы (`0`), equipment
  (`1/0.7`, `×0.5`). host Release и ASan — **41/41**.

## Отложено

- Загрузчик таблиц (`load_hull_fragility`) из `Lang.dat` (`Items.Hull`,
  `HullType`, `HullSeriesDefinitions`, `MicroModuls`): модуль принимает готовые
  таблицы.
- Тонкий биндинг `HullDamageSuspectibility` в `script_fun` (нужны загруженные
  таблицы в `ScriptFunState`).
- `ShipStatistic` kind 12 / `CalculateMass`, полная модель серий корпуса.
- VPK/`verify_vita_run.py` не менялись: модуль не подключён к слайсу.
