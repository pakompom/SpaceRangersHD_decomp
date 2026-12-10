# D51 — подключение модуля хрупкости (`HullDamageSuspectibility`)

## Что сделано

По `docs/hull-fragility-design.md` модуль хрупкости (D50) связан с загрузчиком
таблиц из `Lang.dat` и тонким биндингом. Неизвестных функций по-прежнему 44
(в 40 миссиях функции нет), биндингов `259 → 260`, тестов `41 → 42`
(`hull_fragility_tests`).

## Что добавлено

- `MicroModuleTemplate`: `fragility_factor`, `fragility_by_damage_class[3]` —
  разбор `Fragility` (процент/100, по умолчанию 1) и `Fragility<Class>`
  (fallback на `Fragility`) в `load_micro_module_templates`.
- `game::config::load_hull_fragility(language, modules)` — читает
  `Items.Hull`: `mFragilityByLevel<Class>`/`mFragilityByOwner<Class>` (по 8),
  `mFragilityByShipType` (11) через `ExtractDecimalToSingleW`; серии корпуса
  пока пусты. Без `Items.Hull` — `nullopt`.
- `ScriptFunState::hull_fragility_tables` (`std::optional`).
- Биндинг `HullDamageSuspectibility(ship|hull, kind)` =
  `Round(hull_fragility(fields, 1<<kind) * 100)`; `0` без таблиц/nil/damage kind
  вне 0..31. Поля корпуса берутся из `ScriptItemObject`, `extra_specials` —
  из `ScriptItemObject::ExtraSpecial`.

`CMake`: `srhd_game_config` теперь линкует `srhd_game_item`.

## Что показал прогон

- host `ctest` — 42/42 (Release и ASan).
- Vita3K: строка конфигурации теперь `... hull fragility 1`; блок
  `running hull fragility`:
  ```
  hull fragility: suspect 94 loaded 1
  ```
  (реальный `Lang.dat`: корпус типа 1, уровень 1, владелец 1, energy → 94).

## Проверка

- `hull_fragility_tests` (config): `Items.Hull` парсится (by-type/level/owner),
  нет `Items.Hull` → `nullopt`, поля `Fragility`/`FragilityEnergy` модуля.
- `script_fun_tests`: `test_hull_fragility` — `150` (`2*0.5*1.5*100`) по
  синтетическим таблицам, `0` для класса с нулевым фактором, `0` без таблиц.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- `HullSeriesDefinitions` (множитель серии) не загружается — `by_series` пуст;
  `hull_series != -1` даёт `0` в чистой функции.
- `HullType`-блоки (`Fragility`/`Fragility<Class>`) не грузятся: они в формулу
  `THull.GetFragilityFactor` не входят (`HullFragilityByType` берётся из
  `Items.Hull`).
- `SF_ItemFragility` (среднее по классам) не привязан; таблицы в контейнерные
  `ScriptFunState` не раздаются (в корпусе 0 вызовов) — только в D51-блоке и
  тестах.
- `MicroModuleTemplate` вырос на два поля — влияет на память, но не на
  поведение прежних D27/D30 потребителей (дефолты 1).
