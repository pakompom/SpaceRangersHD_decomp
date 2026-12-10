# D30 — модель `TEquipment` и биндинги специальных модулей

## Что сделано

D29 закрыл аксессоры, которые не трогают предмет, и оставил шесть функций
группы `Bonus*`, упирающихся в `TEquipment`. D30 переносит рантайм-модель
оборудования и **пять из шести** функций: расклад показал, что
`ShipImproveItems` требует ещё `GenerateAndApplyMicroModule → EvaluateItem`
и `Galaxy.SelectMicroModuleForEquipment`, поэтому он уходит в **D31**.

| Функция | Живых вызовов | Статус |
|---|---:|---|
| `ShipSpecialBonuses` | 62 | D30 |
| `CreateEquipmentWithSpecial` | 23 | D30 |
| `SpecialToEquipment` | 14 | D30 |
| `ModuleToEquipment` | 1 | D30 |
| `ItemImprovement` | 1 | D30 |
| `ShipImproveItems` | 16 | **D31** |

Итог D30: **101 из 117** вызовов группы. Неизвестных функций в корпусе
`115 → 110`.

## Конфигурация

`LoadMicroModuleConfiguration` (`aConst.pas:2582`) читает не только поля D27/D28.
`MicroModuleTemplate` (`micro_module.hpp`) получил 14 полей:

- `allowed_item_types` — `TItemTypeSelection`, 10-байтовый битсет `set of 0..79`;
- `offer_station_types` (`Ruins`, `TShipTypeMask`), `offer_station_names`
  (обёрнутые токены, `'<>'` = ни одной станции), `on_planets`;
- `allowed_hull_owner_mask` (`Owner`, `TOwnerMask`),
  `allowed_dominator_series_mask`, `allowed_custom_hull_factions`;
- `allowed_custom_weapon_types` (`Any` или список), `custom_faction`;
- `cost_percent`, `size_percent` (по умолчанию 100), `blocks_micro_module_slot`
  (`BlockMM`), `blocks_special_slot` (`BlockImp`), `weapon_damage_flags`
  (`WeaponMods`).

Лоадер разбирает токены `Owner`/`Equipments`/`Ruins` тем же
`ConsumeMicroModuleToken`, что и оригинал: `<Maloc>`, `<People>`, `<Kling>`,
`<NonKling>`, `<Blazer>/<Keller>/<Terron>`; для `Equipments` — `<Hull>`…
`<DefGenerator>`, `<W01>`…`<W18>` и классы урона `<WEnergy>/<WSplinter>/
<WMissile>`, раскрываемые по `WeaponInfos[Kind].DamageFlags`.

Новые файлы слоя конфигурации:

- `include/srhd/game/config/names.hpp` + `src/game/config/names.cpp` —
  `ItemTypeNames[0..75]` и `ShipTypeNames[0..13]` (`aConst.pas:396,647`);
- `include/srhd/game/config/weapon_info.hpp` + `.cpp` — `WeaponInfoTemplate` и
  `load_weapon_templates` (`LoadWeaponConfiguration`, `aConst.pas:2478`), читающие
  `Items.Weapon.Stats.<1..18>`: `DamageFlags`, `ShotType`, `ShotCount`,
  `Availability` (`W13..W15` = `waNotSoldAndNodeRepair`, `W16..W18` =
  `waPirateOnly`), `MaxDamage`, `AverageRadius`. Плюс
  `classify_weapon_damage_flags`.

## Модель

`ScriptItemObject` (`script_fun.hpp`) получил статы, которые читают и пишут
`Apply*`/`Remove*`/`Improve`:

`special_module_index`, `detail_improvement`, `armor` (Hull), `capacity`
(FuelTanks), `engine_speed`/`jump_range` (Engine), `radar_range`, `scan_power`,
`repair_points`, `pickup_power`/`hook_range`/`min_pull_speed`/`max_pull_speed`
(CargoHook), `damage_factor` (DefGenerator), `max_damage`/`weapon_range`/
`ammo_capacity` (Weapon), `custom_faction` (UTF-8), `extra_specials`
(`TEquipment.ExtraSpecials`).

`ShipInfo` получил `stat_bonus` — `std::array<std::int32_t, 43>`:
`SetStatBonus` держит не больше одной записи на `TEquipmentBonusKind`, удаляет
запись при нуле, `GetOwnStatBonus` читает последнюю запись, поэтому плотный
массив эквивалентен списку записей.

`ScriptFunState` получил `weapon_templates` (`WeaponInfos`), `current_turn`
(`Galaxy.CurrentTurn`) и `player_race` (`GetPlayer.PilotRace`, по умолчанию
`oiHuman`).

## Биндинги (итого 178 → 183)

- `ShipSpecialBonuses(ship, kind[, value | 'Total'])` — собственный бонус,
  запись бонуса, или суммарный бонус по оборудованию (`GetTotalStatBonus`).
- `CreateEquipmentWithSpecial(index[, weight, level, owner])` — тип из
  `Equipments`-маски через `PickRandomItemTypeFromSeed`, предмет через
  `CreateDefaultItemByType`/`CreateGeneratedEquipment`, затем
  `ApplySpecialMicroModule`.
- `SpecialToEquipment(special[, item[, level]])` — детерминированная ветка
  (в корпусе) ставит/снимает специальный модуль; случайная выбирает
  совместимый по приоритету.
- `ModuleToEquipment(module[, item[, level]])` — то же для микро-модуля через
  `ApplyMicroModule`/`CanInstallMicroModule`/`SelectMicroModuleForEquipment`.
- `ItemImprovement(item[, kind[, detail[, id]]])` — `Improve` по классу.

Хелперы в `script_fun.cpp`: `equipment_stat_bonus` (`TEquipment.GetStatBonus`),
`ship_total_stat_bonus`, `apply/remove_micro_module`,
`apply/remove_special_micro_module`, `can_install_micro_module`,
`bonus_compatible_with_equipment/hull/weapon`, `improve_equipment` (девять
переопределений `Improve`), `create_generated_equipment`,
`create_default_item_by_type`, `pick_random_item_type_from_seed`,
`select_micro_module_for_equipment`, плюс `seeded_random_unit_float`,
`seeded_random_float_range`, `round_and_truncate_to_tens`, `remap_clamped`.

`CreateEquipment` переиспользует общий `create_generated_equipment`, поведение
биндинга не меняется (ветка `t_Cistern` осталась в нём).

## Что показал прогон

- Реальный `CFG/Eng/Lang.dat`: `274` микро-модуля, `18` строк `WeaponInfos`,
  все новые поля разбираются без ошибок.
- Корпус: неизвестных функций `115 → 110` (`ShipImproveItems` оставлен на D31).
- Vita3K, блок `running equipment bindings`:
  ```
  equipment bindings: own 7 total 7 armor 4 weight 100 micro 1 special 0
  equipment special: type 42 special 80 weight 22 hull type 9
  ```
  `armor 4` — `ItemImprovement(hull, 2)` (`ikMajor`) на свежем корпусе,
  `micro 1` — `ModuleToEquipment(0, hull)`, `special 0` — снятый
  `SpecialToEquipment(-1, hull)`; `type 42`/`hull type 9` — специальный корпус
  из `CreateEquipmentWithSpecial`.

## Проверка

- `cmake --build` release, `ctest` — **38/38**; ASan-сборка — **38/38**.
- `micro_module_tests`: `test_d30_equipment_fields` (Owner/Equipments/Ruins/
  Cost/Size/BlockMM/CustomFaction, `W01`/`WEnergy` в масках) плюс реальный
  `Lang.dat` под `SRHD_GOG_ROOT`.
- `script_fun_tests`: `test_equipment_special_builtins` — чтение/запись
  `ShipSpecialBonuses`, `ItemImprovement`, `SpecialToEquipment` (ставить и
  снимать), `ModuleToEquipment`, `CreateEquipmentWithSpecial`.
- Vita-сборка `package-vita-test.sh` → VPK/ZIP; прогон Vita3K;
  `verify_vita_run.py` → `PASS` (60 кадров, p50/p95 16 660/16 778 мкс,
  heap peak 425 240 байт).

## Известные расхождения и что дальше

- `TShip.IsMicroModuleRaciallyRestricted` читает `ScriptShip.StateText`,
  `HasIndependentScriptFaction`, `TKling`/`TTranclucator`, `PilotRace`,
  `DominatorSeries` — их у порта нет, поэтому `GetEquipmentStatBonus`
  сводится к `TEquipment.GetStatBonus`, а флаг `RacialRestriction` учитывается
  только в `SelectMicroModuleForEquipment` (пропуск шаблона при пустом
  контексте).
- `CanUseEquipmentTech` сводится к `True`: нет `TechKnowledge` и `CustomRules`;
  `IsEquipmentUsable` проверяет только `BrokenFlag` на типах оборудования.
- `GetCombatStatusStrength(cseMagnetic) → 0`: нет боевого статуса, поправка
  `bonScan`/`bonDef` в `GetTotalStatBonus` — no-op.
- `TEquipment.HasStandardStats → True` (нет таблиц `CalculateGenerated*`),
  поэтому `ItemImprovement` отвечает `0` и `CanImprove` всегда истинно
  (плюс `BlockImp` не встречается в данных).
- `TWeapon.GetWeaponInfo` кастомного оружия читается как энергетическое
  (нет индекса по `ConfigName`); `Galaxy.AreOldMissileBonusesEnabled → False`,
  поэтому старая поправка урона ракет с микро-модулем выполняется.
- `SelectMicroModuleForEquipment` портирован без `Context`-гейтов
  (`TPlanet`/`TRuins`/`TKling`), которых у порта нет; приоритетное окно,
  `CanInstallMicroModule` и лестница попыток сохранены.
- `DamageFactor` хранится как `double`, а не нативный `Single`.
- `ShipImproveItems` (16 вызовов) и `GenerateAndApplyMicroModule`/
  `EvaluateItem`/`GetDesiredCargoFreeSpace` — **D31**.

> **Пометка после D31.** `ShipImproveItems` закрыт в D31
> (`docs/d31-ship-improve-status.md`): `ImproveRandomEquipment` перенесён,
> `GenerateAndApplyMicroModule` сокращён (`EvaluateItem`/`AutoEquipInventory` не
> моделируются, вместо прироста берётся максимальный `Priority`).
