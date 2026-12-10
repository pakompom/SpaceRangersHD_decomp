# Оружие корабля: слоты, `ShipCntWeapon`/`ShipWeapon`, `ShipCanJump`

Проектный документ (read-only исследование, без изменений кода). Задача —
разложить оружейный кластер `script_fun` на дешёвые полевые/слотовые биндинги и
на то, что требует боевого или ходового движка, и предложить порядок переноса.
Код порта не менялся; новый файл — только этот.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source` (release ref
`origin/build-2025-10-13`), ссылки на порт — по `port/cpp`. Смежные разборы:
`docs/combat-stats-design.md` (боевые статистики и `HullDamageSuspectibility`),
`docs/hull-fragility-design.md` (хрупкость корпуса, отдельный дизайн),
`docs/orders-travel-design.md` и `docs/travel-simulation-design.md`
(`ShipCanJump` как часть приказов/перемещения).

## Что уже есть в порту

### Конфигурация `WeaponInfos`

`game::config::WeaponInfoTemplate` (`include/srhd/game/config/weapon_info.hpp:52-62`)
и загрузчик `load_weapon_templates` (`src/game/config/weapon_info.cpp:60-...`)
уже читают строки `Items.Weapon.Stats.<1..18>`:

| Поле порта | Оригинал (`aConst.pas:2490-2527`) |
|---|---|
| `config_name` | `ConfigName` (`ItemTypeNames[Kind]`, `W01`…) |
| `damage_flags` | `DamageSet` → `DamageFlags` |
| `shot_type` | `ShotType` (`wstNormal..wstRocket`) |
| `availability` | `Availability` (`W13..15`, `W16..18`) |
| `max_damage` | `MaxDamage` |
| `average_range` | `AverageRadius` → `AverageRange` |
| `shot_count` | `ShotCount` (цепь/ракета/торпеда) |

Чего в шаблоне **нет**, но что читают оружейные функции:
`TechLevel`, `MinDamage`, `AttackCount`, `DamageScaleByLevel[1..8]`
(`aConst.pas:1323-1358,2494-2527`). `load_weapon_templates` их не разбирает.

### Модель предмета `ScriptItemObject`

`include/srhd/game/script_fun/script_fun.hpp:275-352`:

- `item_type` (`TItemType`), `level` (`TEquipment.TechLevel`), `owner`,
  `broken`, `condition_percent`, `equipped_flag`, `assigned_slot`;
- `micro_module_index`, `special_module_index`, `extra_specials`,
  `armor`, `capacity` (`TFuelTanks.Capacity`), `engine_speed`, `jump_range`,
  `radar_range`, `scan_power`, `repair_points`, `damage_factor`;
- оружейные: `max_damage`, `weapon_range`, `ammo_capacity`
  (`script_fun.hpp:332-334`).

Чего у предмета **нет**: `min_damage` (`TWeapon.MinDamage`), `attack_count`
(`TWeapon.GetAttackCount`), `ammo` (`TWeapon.Ammo`), `target`
(`TWeapon.Target`), `fuel` у топливного бака (`TFuelTanks.Fuel`).

Важно: `create_generated_equipment` (`script_fun.cpp:1717-1737`) заполняет
только `weight`/`level`/`owner` (и `hull_points` для корпуса). Генераторы
`TWeapon.Init` (`aItem.pas:3669-3686`) — `Range`, `MinDamage`, `MaxDamage`,
`AmmoCapacity`, `Ammo` — не портированы, поэтому у созданного оружия
`max_damage`/`weapon_range`/`ammo_capacity` пока нулевые и растут только от
модулей (`script_fun.cpp:1198-1204`).

### Модель корабля `ShipInfo`

`include/srhd/game/script_fun/script_fun.hpp:366-514`:

- `inventory` (`TShip.Inventory`, хендлы `ScriptItemObject`),
  `artefacts` (`TShip.Artefacts`), `equipped_hull` (`TShip.GetHull`);
- `fuel`, `fuel_capacity` (поля D18/D33, читаемые `ShipFuelLow`/`ShipFuel`/
  `ShipRefuel`);
- `stat_bonus` (`TShip.StatBonuses`), `enemy_ship`, `owner`, `speed`, `x`/`y`.

Чего у корабля **нет**:

- `weapons[1..5]` и `weapon_count` (`TShip.Weapons`/`WeaponCount`,
  `aShip.pas:124-126`);
- кэша слотов оборудования `Slots[43..49]` (`Hull/FuelTanks/Engine/...`,
  `aShip.pas:116-123`);
- `usable_weapon_count`, `tech_knowledge` (`TShip.TechKnowledge`).

Комментарии D25 прямо фиксируют это: список слотов оружия намеренно не
моделируется, пока его не читает ни один биндинг (`script_fun.hpp:496-504`,
`docs/d25-ship-container-status.md`).

### Хелперы и биндинги

Уже есть чистая работа с оружием как с предметом:

- `weapon_info_at` (`script_fun.cpp:885-896`), `weapon_damage_flags`,
  `weapon_shot_type`, `weapon_shot_uses_ammo`, `weapon_damage_bonus`,
  `weapon_shot_count` (`script_fun.cpp:901-955`);
- `equipment_usable` (`TShip.IsEquipmentUsable`, `script_fun.cpp:962-969`);
- `equipment_stat_bonus`, `ship_total_stat_bonus` (`script_fun.cpp:983-1371`);
- `create_generated_equipment`, `create_default_item_by_type`
  (`script_fun.cpp:1717-1766`).

Зарегистрированные биндинги, связанные с этой моделью:

| Биндинг | Где | Что делает |
|---|---|---|
| `AddItemToShip` | `script_fun.cpp:5633` | товары/стопки/корпус/артефакты/оборудование в инвентарь |
| `GetItemFromShip` | `script_fun.cpp:5688` | вынимает из инвентаря, сбрасывает `equipped_hull` |
| `ItemIsInUse` | `script_fun.cpp:6210` | `AssignedSlotData+1`; 4-арг форма ставит только `equipped_flag`/`assigned_slot` |
| `ShipItems`/`ShipArts` | `script_fun.cpp:5688-5815` | инвентарь/артефакты |
| `ShipFuelLow`/`ShipFuel`/`ShipRefuel` | `script_fun.cpp:3124-3172` | `ShipInfo::fuel`/`fuel_capacity` |
| `ShipRepairEq` | `script_fun.cpp:3174-3201` | чинит экипированные предметы |
| `ShipSpecialBonuses` и D30/D26 `ItemImprovement`/`ItemIsInUse` | `script_fun.cpp:6607-6824` | статы/модули |

**Не зарегистрированы** (grep по `script_fun.cpp` не находит):
`ShipCntWeapon`, `ShipWeapon`, `ShipEqInSlot`, `ShipAverageDamage`,
`WeaponTarget`, `GetEquipmentStats`, `SetEquipmentStats`,
`WeaponAmmunition`, `WeaponMaxAmmunition`, `MissileWeaponID`,
`FireWeapon`, `WeaponHit`, `HullDamageSuspectibility`.

### Численное ядро боя

Есть три чистых библиотеки, не привязанных к кораблям/слотам:

- `srhd_game_combat`: `compute_weapon_damage`, `compute_shock_damage`
  (`include/srhd/game/combat/weapon_damage.hpp:20-74`), статусы
  (`combat_status.hpp`);
- `srhd_game_combat_schedule`: `CombatWeapon`/`CombatTargetKind`/
  `build_combat_events` (`include/srhd/game/combat_schedule/combat_schedule.hpp:20-90`).
  Используется только тестами, к `ShipInfo` не подключён;
- `srhd_game_simulation`: ходовое ядро/приказы, но без `NextDay` и без боя.

`ShipInfo` не хранит ни `Weapons[]`, ни цели, ни ракеты, ни `CurrentStanding`.
Это подтверждает `docs/combat-stats-design.md:9-15,66-80`.

## Живые вызовы в корпусе

Прогон `srhd_script_symbols` по `DATA/scripts.pkg` (40 контейнеров
`MS_*`/`PC_*`, как в `docs/d20-script-corpus-status.md`) и прямой скан
идентификаторов дают:

| Функция | Живых вызовов | Где |
|---|---:|---|
| `ShipCanJump` | **14** | все в `PC_fem_rangers.scr` |
| `ShipCntWeapon` | 0 | — |
| `ShipWeapon` | 0 | — |
| `ShipEqInSlot` | 0 | — |
| `ShipAverageDamage` | 0 | — |
| `WeaponTarget` | 0 | — |
| `GetEquipmentStats` / `SetEquipmentStats` | 0 | — |
| `WeaponAmmunition` / `WeaponMaxAmmunition` | 0 | — |
| `MissileWeaponID` | 0 | — |
| `FireWeapon` / `WeaponHit` | 0 | — |
| `HullDamageSuspectibility` | 0 в этом корпусе | в `docs/combat-stats-design.md:101` указано 4 (другой корпус/оценка) |

Все 14 вызовов `ShipCanJump` — трёхаргументные, без флага проверки топлива,
например `ShipCanJump(CurShip, quest_star, ShipStar(CurShip))`. То есть
топливная ветка этим корпусом не исполняется, но её всё равно надо
реализовать для честности.

Вывод по приоритету: единственная «живая» функция кластера — `ShipCanJump`;
`ShipCntWeapon`/`ShipWeapon` и весь остальной оружейный API в 40 миссиях не
вызываются. Это не отменяет их переноса, но первый срез должен быть минимальным
и не тянуть бой.

## Модель оригинала

### `TShip.Weapons`, `WeaponCount` и слоты оборудования

```
Weapons: array[1..5] of TWeapon;  // aShip.pas:124
WeaponCount: Byte;                // aShip.pas:125
UsableWeaponCount: Byte;          // aShip.pas:126
```

`Weapons[]` — упорядоченный список **экипированных** оружий (не «слоты
корпуса»), `WeaponCount` — сколько из них занято (0..5). Он независим от
`AssignedSlotData` предмета: `AssignedSlotData and EquipmentSlotIndexMask` —
это индекс слота оборудования, который пересчитывает
`RefreshAssignedItemSlots` (`aShip.pas:11726-11740`), а порядок `Weapons[]`
задаёт `EquipItem` (append) и `UnequipSlot` (сдвиг).

Заполняют/перестраивают `Weapons[]`:

- `TShip.EquipItem` (`aShip.pas:5893-5910`): оружие → `Inc(WeaponCount)` (если
  `< 5`), `Weapons[WeaponCount] := Item`, затем `Item.Equip` (ставит
  `EquippedFlag=1`); прочее оборудование → `Slots[ItemType]`;
- `TShip.UnequipSlot` (`aShip.pas:5912-5936`): оружие → `Weapons[i]:=nil`,
  сдвиг `Weapons[i..WeaponCount-1]`, `Dec(WeaponCount)`; прочее → `Slots=nil`;
- `TShip.RebuildEquipmentCache` (`aShip.pas:6439-6467`): обнуляет `Weapons[]` и
  `WeaponCount`, идёт по `Inventory[1..]`, для `EquippedFlag<>0` кладёт корпус в
  `Hull`, оборудование в `Slots`, оружие в `Weapons[Inc(WeaponCount)]`, считает
  `UsableWeaponCount`;
- `TShip.AutoEquip` (`aShip.pas:7799-7810`): обнуляет и заново
  `EquipItem` для оружия;
- `GetItemFromShip`/`ItemIsInUse` через `UnequipSlot`/`EquipItem`
  (`aScriptFun.pas:5730-5747,6425-6450`).

`IsEquipmentUsable` (`aShip.pas:5885-5891`) = `Item<>nil`, для
`t_FuelTanks..t_CustomWeapon` и `t_Satellite` — `BrokenFlag=0`, плюс
`CanUseEquipmentTech`. В порту `equipment_usable` (`script_fun.cpp:962-969`)
уже повторяет это в сокращённом виде (без `TechKnowledge`).

### `TWeapon` — поля и геттеры

`aItem.pas:390-399`:

```
TechLevel, Range, MinDamage, MaxDamage, Target: TObject,
LoadedTargetKind, Ammo, AmmoCapacity
```

Геттеры:

- `GetWeaponInfo` (`aItem.pas:4272-4278`) — `@WeaponInfos[Ord(ItemType)]`;
- `GetAttackCount` (`aItem.pas:4255-4270`) — `WeaponInfo.AttackCount` плюс
  `bonAttacks` от special/micro/extra;
- `GetShotCount` (`aItem.pas:4237-4253`) — `WeaponInfo.ShotCount`, добавки
  `bonShots` только для chain/missile/rocket;
- `NeedsAmmo` (`aItem.pas:4186-4191`) — `ShotType in [wstTorpedo..wstRocket]`
  и `Ammo < AmmoCapacity`;
- `GetDamageFlags` (`aItem.pas:4219-4235`) — флаги шаблона + модулей;
- `TWeapon.Init` (`aItem.pas:3669-3686`) генерирует `Range`, `MinDamage`,
  `MaxDamage` из шаблона и `DamageScaleByLevel`, а для ракет/торпед —
  `AmmoCapacity = TechLevel*5+25`, `Ammo = AmmoCapacity`.

### `ShipCntWeapon`, `ShipWeapon`, `ShipEqInSlot`

```
SF_ShipCntWeapon(ship): av[0] := Ship.WeaponCount;                    // aScriptFun.pas:3907-3912
SF_ShipWeapon(ship, I):                                               // aScriptFun.pas:3914-3926
  if (I <= 0) or (Ship.WeaponCount < I) then 0
  else Dword(Ship.Weapons[I]);
SF_ShipEqInSlot(ship, ItemType[, SlotIndex]):                         // aScriptFun.pas:3928-3946
  for ItemType in [t_Hull..t_DefGenerator]: Slots[ItemType]
  else RefreshAssignedItemSlots; FindEquippedItemInSlot(ItemType, SlotIndex)
```

`ShipCntWeapon` и `ShipWeapon` — чистые читатели `WeaponCount`/`Weapons[]`.
`ShipEqInSlot` сложнее: для прямого оборудования он читает кэш `Slots`, а для
оружия/артефактов — `FindEquippedItemInSlot` (`aShip.pas:11742-11766`), которая
сканирует `Inventory`/`Artefacts` по `EquippedFlag` и
`AssignedSlotData and 0x7F` после `RefreshAssignedItemSlots`.

### `ShipAverageDamage` и урон

`SF_ShipAverageDamage` (`aScriptFun.pas:4115-4145`) идёт по
`Ship.Weapons[1..WeaponCount]`, проверяет `IsEquipmentUsable`, и для
`ShotType in [wstMissile, wstRocket]` умножает
`GetWeaponMin/MaxDamage * AttackCount * ShotCount`, иначе — без `ShotCount`.
`GetWeaponMinDamage` (`aShip.pas:4998-5004`) подменяет минимум максимумом при
флаге `DamageNoDeltaMask`; `GetWeaponMaxDamage` (`aShip.pas:5006-...`) берёт
`Max(MaxDamage, MinDamage)` и добавляет статбонусы корабля/модулей. Это чистая
математика по статам, без хода/боя.

### Цели оружия (`WeaponTarget`) и бой

`SF_WeaponTarget` (`aScriptFun.pas:5903-5920`) читает/пишет `TWeapon.Target`
только если `EquippedFlag <> 0`. `Target` — `TObject` (`aItem.pas:396`):
корабль/предмет/астероид/ракета; в сейве он хранится как ID + `LoadedTargetKind`
(`aItem.pas:3716-3745,3850-3866`).

Цели обслуживают боевые пути, которых в порту нет:

- `TShip.AssignWeaponTargetsInStar` (`aShip.pas:2185-2191`) — базовая версия
  просто обнуляет `Weapons[I].Target`; подклассы (`TWarrior` и др., вызовы
  `aShip.pas:5678-5719`) переопределяют;
- `ClearWeaponTargets`/`ClearUnequippedWeaponTargets` (`aShip.pas:5056-5060,
  4870-4885`);
- `SF_FireWeapon`/`SF_WeaponHit` (`aScriptFun.pas:12346-12410`) идут в
  `FireWeaponAtShip/Missile/Item/Asteroid`, `ApplyWeaponHit`/`ApplyDamage`;
- `SF_MissileWeaponID` (`aScriptFun.pas:9516-9521`) требует `TMissile`.

### `ShipCanJump` и jump range

```
SF_ShipCanJump(ship, star2, star3, ..., checkFuel?):   // aScriptFun.pas:1841-1877
  if (GetFuelTanks = nil) or (GetEngine = nil) then 0
  JumpRange := GetJumpRange
  if last arg is int 1: CheckFuel := True; Fuel := GetFuelTanks.Fuel; Dec(Count)
  for I := 2 to Count:
    Distance := Round(PointDistance(To.Position, From.Position))
    if CheckFuel: JumpRange := Min(JumpRange, Fuel); Dec(Fuel, Distance)
    if Distance > JumpRange then 0
  1
```

Зависимости:

- `GetFuelTanks`/`GetEngine` (`aShip.pas:5787-5798`) — просто поля `FuelTanks`/
  `Engine`, которые заполняет `RebuildEquipmentCache` из экипированных
  предметов;
- `GetJumpRange` (`aShip.pas:6087-6093`) = `CalculateEngineJumpRange(Engine)`,
  для сломанного двигателя `Round(...*0.6)`;
- `CalculateEngineJumpRange` (`aShip.pas:7185-7204`) = `Engine.JumpRange` +
  `GetTotalStatBonus(bonJump)`; если `not CanUseEquipmentTech`, дальность
  делится на 2; при активных `t_ArtGiperJump` берётся
  `Max(Value, Round(Sqrt(count) * (HyperJumpArtefactRange + boost)))`;
- `TFuelTanks.Fuel`/`Capacity` (`aItem.pas:233-247`), `TEngine.JumpRange`
  (`aItem.pas:255-271`);
- геометрия звёзд: `TStar.Position` и `Round(PointDistance(...))`.

В порту уже есть `StarInfo::x/y` (`script_fun.hpp:567-573`), `delphi_round`
(`script_fun.cpp:528`), `space::point_distance` (используется в
`script_fun.cpp:3402-3408`), `ScriptItemObject::jump_range`/`broken`
и `ShipInfo::fuel`/`fuel_capacity`. Нет только связи «корабль → экипированный
движок/бак» и честной `GetJumpRange` (бонусы/износ/артефакт).

### `HullDamageSuspectibility`

Это отдельный кластер: `Round(THull.GetFragilityFactor([TDamageKind(av[2])]) *
100)` (`aScriptFun.pas:8911-8926`), требующий таблиц хрупкости из `Lang.dat`.
Подробности — в `docs/hull-fragility-design.md`; в этом документе он только
упомянут в таблице и **не** входит в оружейный срез.

## Кластер функций

«Живых» — по прогону корпуса (40 миссий). Вердикт: **поле** — чтение/запись
предмета/слота; **статы** — чистая арифметика по статам/конфигу; **бой** —
нужен ход/цели/ракеты/симуляция.

| Функция | Живых | Что читает/пишет | Вердикт |
|---|---:|---|---|
| `ShipCntWeapon(ship)` | 0 | `Ship.WeaponCount` | поле (число) |
| `ShipWeapon(ship, i)` | 0 | `Ship.Weapons[1..5]` → хендл | поле (слот-таблица) |
| `ShipEqInSlot(ship, type[, slot])` | 0 | `Slots[43..49]` или `FindEquippedItemInSlot` + `AssignedSlotData` | поле (слот-таблица + refresh) |
| `WeaponAmmunition(item[, n])` | 0 | `TWeapon.Ammo` | поле (стат предмета) |
| `WeaponMaxAmmunition(item[, n])` | 0 | `TWeapon.AmmoCapacity` | поле (стат предмета) |
| `GetEquipmentStats(item[, stat])` | 0 | `MaxDamage/MinDamage/Range/AttackCount/ShotCount/DamageFlags` | поле + статы |
| `SetEquipmentStats(item, v[, stat])` | 0 | `MaxDamage/MinDamage/Range` | поле (стат предмета) |
| `ShipAverageDamage(ship[, mode])` | 0 | `Weapons[]`, `IsEquipmentUsable`, min/max, attack/shot | статы (слот-таблица + конфиг) |
| `WeaponTarget(item[, target])` | 0 | `TWeapon.Target` при `EquippedFlag` | поле-хендл, но живёт только в бою |
| `MissileWeaponID(missile)` | 0 | `TMissile.WeaponId` | бой (нет `TMissile`) |
| `FireWeapon(ship, target, weapon)` | 0 | `FireWeaponAt*`, кино/урон | бой |
| `WeaponHit(ship, target, weapon[, range])` | 0 | `ApplyWeaponHit`/`ApplyDamage` | бой |
| `ShipCanJump(ship, star…[, fuel])` | 14 | двигатель/бак, `GetJumpRange`, позиции/топливо | статы + геометрия (без хода) |
| `HullDamageSuspectibility(obj, kind)` | 0 (4 в брифе) | `THull.GetFragilityFactor` + таблицы | отдельный конфиг/математика |
| `AssignWeaponTargetsInStar` (внутр.) | — | обнуление/выбор целей подклассами | бой |

## Дешёвый точный поднабор

### `ShipInfo::weapons[5]` + `weapon_count`

Да, для `ShipCntWeapon`/`ShipWeapon` модель
`std::array<std::uint32_t, 5> weapons` (хендлы `ScriptItemObject`, 0 = nil) +
`std::uint8_t weapon_count` наблюдательно эквивалентна оригиналу:

- `ShipCntWeapon` = `weapon_count`;
- `ShipWeapon(i)` = `i <= 0 || weapon_count < i ? 0 : weapons[i-1]`.

Дополнительно нужен только инвариант «массив поддерживается теми же
операциями, что и оригинал». Сейчас в порту таких операций нет:
`AddItemToShip` кладёт оружие в `inventory` и **не** экипирует
(`script_fun.cpp:5666-5680`), `GetItemFromShip` не трогает `Weapons[]`,
`ItemIsInUse` ставит только `equipped_flag`/`assigned_slot`
(`script_fun.cpp:6210-6238`). Если добавить `weapons[]` и не обновлять его в
этих трёх местах, он разойдётся с `equipped_flag`.

Полный `GetSlotCount(sskWeapon)` (число слотов корпуса, `aShip.pas:11607-11650`)
для этих двух функций **не нужен**: `EquipItem` ограничивает `WeaponCount`
пятёркой через `array[1..5]`, независимо от слотов корпуса. Он понадобится
только для `AutoEquip`/оценки корпуса, которых в порту нет.

### Взаимодействие с D24/D25

У `TShip` две ортогональные структуры: упорядоченный `Weapons[]` и
`AssignedSlotData` предмета. Чтобы не разъехались, нужны те же операции, что в
оригинале:

- **`AddItemToShip`** (`aScriptFun.pas:6360-6405`): оружие — просто
  `Inventory.Add`, без `EquipItem`; корпус при `GetHull=nil` — `EquipItem`,
  `RefreshAssignedItemSlots`. Порт это уже повторяет (корпус — отдельным
  `equipped_hull`); для оружия менять нечего.
- **`GetItemFromShip`** (`aScriptFun.pas:6407-6450`): если предмет экипирован и
  это оружие, оригинал находит его в `Ship.Weapons` и вызывает
  `UnequipSlot(t_Weapon1, idx)` (сдвиг массива, `Dec(WeaponCount)`); для
  прямого оборудования — `UnequipSlot(type, 0)`; для корпуса — обнуление
  `OwnerShip`/слота. Порт сейчас только удаляет из инвентаря и сбрасывает
  `equipped_hull` (`script_fun.cpp:5710-5720`), то есть после добавления
  `weapons[]` его надо научить сдвигать массив.
- **`ItemIsInUse`** (`aScriptFun.pas:5710-5760`): 4-арг форма — единственный
  скриптовый путь экипировки. Для оружия: `Ship.EquipItem` (append в `Weapons`
  + `Equip`), для снятия — поиск в `Weapons` и `UnequipSlot`; для прочего —
  `EquipItem`/`UnequipSlot`; затем `RefreshAssignedItemSlots` и
  `RefreshDerivedStats`. Порт сейчас это сокращает до флага
  (`script_fun.cpp:6210-6238`), поэтому при вводе слотов его нужно обновить,
  иначе `weapons[]` нечем заполнить.
- `ShipRepairEq` (`script_fun.cpp:3174-3201`) читает только `equipped_flag`, его
  слоты не касаются; `ShipItems`/`ShipArts` — тоже.

Вывод: дешёвый срез — это не только два новых поля, но и три обновлённых
биндинга (`GetItemFromShip`, `ItemIsInUse`, плюс новый `ShipEqInSlot`).
`AddItemToShip` остаётся как есть.

### Что нужно `ShipCanJump`

Кроме геометрии (`StarInfo::x/y`, `delphi_round`, `point_distance`, всё уже
есть), нужны:

1. **Наличие экипированного двигателя и топливного бака.** Оригинал читает
   поля `Engine`/`FuelTanks`, заполняемые `RebuildEquipmentCache` из
   инвентаря. В порту можно либо добавить `equipped_engine`/
   `equipped_fuel_tanks` (обновлять в equip/unequip/rebuild), либо завести
   хелпер `find_equipped_item(ship, kind)` — скан `inventory` по
   `equipped_flag` и `item_type`. Скан повторяет `FindEquippedItemInSlot(type,
   0)` и не требует новых полей, но его надо вызывать после `ItemIsInUse`.
2. **Дальность прыжка** `GetJumpRange`:
   `engine.jump_range + total_stat_bonus(bonJump)`; при `broken` —
   `Round(*0.6)`; при `not CanUseEquipmentTech` — `div 2`; при активных
   `t_ArtGiperJump` — `max` с формулой артефакта. В порту есть
   `jump_range`, `broken`, `ship_total_stat_bonus`, `delphi_round`; нет
   `tech_knowledge` и учёта `t_ArtGiperJump`/`HyperJumpArtefactRange`.
3. **Топливо.** Оригинал берёт `GetFuelTanks.Fuel`, а не поле корабля. В порту
   `ShipInfo::fuel`/`fuel_capacity` — самостоятельные поля, которые пишут
   `ShipFuel`/`ShipRefuel`; у `ScriptItemObject` есть `capacity`, но нет
   `fuel`. Нужно решение: либо добавить `ScriptItemObject::fuel` и читать/
   писать его в `ShipFuel`/`ShipCanJump`, либо явно оставить `ShipInfo::fuel`
   каноническим и задокументировать, что это сокращение.

Без честного двигателя `ShipCanJump` вернёт 0, и миссионная логика
`PC_fem_rangers` уйдёт в ветку «прыжок невозможен» — это главный риск среза.

## Что требует боевого/ходового движка

Следующее **не** моделируется без `NextDay`/боя и остаётся за пределами
дешёвого среза:

- `TWeapon.Target` как живой указатель и все его потребители:
  `AssignWeaponTargetsInStar` (и переопределения подклассов),
  `SelectEnemyShipInStar`, `EngageEnemyShip`, автонаведение,
  `ClearWeaponTargets`;
- `FireWeapon`/`WeaponHit`/`ApplyWeaponHit`/`ApplyDamage` — нужен бой,
  попадания, фильмы, `ScriptItemsAct`, дроп;
- ракеты/торпеды: `TMissile`, `MissileWeaponID`, `MissileTarget`, полёт,
  `InterceptorTarget`;
- расход `Ammo` и перезарядка в бою (`NeedsAmmo`/`CalculateAmmoRefillCost`);
- `AssignWeaponTargetsInStar` в `ShipFreeFlight` (`aShip.pas:12930`) —
  часть ходового `NextDay`.

Чистая математика (`compute_weapon_damage`, `combat_status`,
`combat_schedule`) уже есть, но она принимает параметры, а не `ShipInfo`/
`ScriptItemObject`; связывать её с кораблём имеет смысл только вместе с боевым
циклом.

## Предлагаемый дизайн порта

### Поля

`ShipInfo` (добавить):

| Поле | Тип | Оригинал |
|---|---|---|
| `weapons` | `std::array<std::uint32_t, 5>` (хендлы, 0 = nil) | `TShip.Weapons[1..5]` (`aShip.pas:124`) |
| `weapon_count` | `std::uint8_t` | `TShip.WeaponCount` (`aShip.pas:125`) |
| `equipped_engine` | `std::uint32_t` (хендл, 0 = nil) | `TShip.Engine` (`aShip.pas:118`) |
| `equipped_fuel_tanks` | `std::uint32_t` (хендл, 0 = nil) | `TShip.FuelTanks` (`aShip.pas:117`) |
| `tech_knowledge` | `std::int32_t` (опционально) | `TShip.TechKnowledge` (`aShip.pas:130`) |

`usable_weapon_count` можно добавить сразу (нужен будущим `GetWeaponDamageSummary`
и `ShipAverageDamage`-подобным), но для `ShipCntWeapon`/`ShipWeapon` он не
обязателен. Если выбирается скан-хелпер вместо `equipped_engine`/
`equipped_fuel_tanks`, эти два поля не нужны.

`ScriptItemObject` (добавить по мере среза):

| Поле | Тип | Оригинал | Когда нужно |
|---|---|---|---|
| `min_damage` | `std::int32_t` | `TWeapon.MinDamage` | `ShipAverageDamage`, `GetEquipmentStats` |
| `attack_count` | `std::int32_t` | `TWeapon.GetAttackCount` | `ShipAverageDamage`, `GetEquipmentStats` |
| `ammo` | `std::int32_t` | `TWeapon.Ammo` | `WeaponAmmunition` |
| `fuel` | `std::int32_t` | `TFuelTanks.Fuel` | `ShipCanJump` (если бак — источник) |
| `weapon_target` + kind | `std::uint32_t` + `std::int32_t` | `TWeapon.Target`/`LoadedTargetKind` | только бой; отложить |

`WeaponInfoTemplate` (расширить для статов/`ShipAverageDamage`):

- `tech_level` (`TechLevel`, нужен `CanUseEquipmentTech`),
- `min_damage` (`MinDamage`),
- `attack_count` (`AttackCount`, по умолчанию 1),
- `damage_scale_by_level[9]` (1..8, `mWeaponDamage`) — если переносить
  генерацию `TWeapon.Init`.

### Хелперы

В `script_fun.cpp` (внутренние, не библиотека):

```
std::uint8_t item_slot_kind(uint32_t item_type);          // ItemTypeToSlotKind
void ship_equip_item(ShipInfo&, ScriptItemObject&);       // EquipItem (оружие/слот)
void ship_unequip_slot(ShipInfo&, int item_type, int idx); // UnequipSlot (сдвиг)
void ship_rebuild_equipment_cache(ShipInfo&, state);      // RebuildEquipmentCache
void ship_refresh_assigned_item_slots(ShipInfo&, state);  // Reassign/Rrefresh
uint32_t ship_find_equipped_item_in_slot(state, ShipInfo&, int type, int idx);
uint32_t ship_get_engine(state, const ShipInfo&);          // Engine field
uint32_t ship_get_fuel_tanks(state, const ShipInfo&);      // FuelTanks field
int ship_jump_range(state, const ShipInfo&);               // GetJumpRange
int weapon_attack_count(state, const ScriptItemObject&);   // GetAttackCount
int weapon_min_damage(state, const ScriptItemObject&);     // GetWeaponMinDamage
int weapon_max_damage(state, const ScriptItemObject&);     // GetWeaponMaxDamage
```

Чистая боевая математика (`ClassifyWeaponDamageFlags`, урон, статусы) остаётся
в `srhd_game_combat`; слоты/инвентарь/экипировка — только в `script_fun`.
Конфигурационные загрузчики — в `srhd_game_config`.

### Первый срез и порядок

1. **Слоты и два биндинга (без боя, без конфига).**
   - добавить `weapons`/`weapon_count` (и `usable_weapon_count` при желании);
   - реализовать `ship_equip_item`/`ship_unequip_slot`/`ship_rebuild_equipment_cache`;
   - обновить `ItemIsInUse` (4-арг) и `GetItemFromShip`, чтобы они вели
     `weapons[]`, как оригинал;
   - зарегистрировать `ShipCntWeapon` и `ShipWeapon`.
   Это закрывает обе функции точно и не требует `WeaponInfos`/боя.

2. **`ShipCanJump` (без хода).**
   - `ship_get_engine`/`ship_get_fuel_tanks` (поле или скан) и
     `ship_jump_range`;
   - топливо: решение по `ScriptItemObject::fuel` vs `ShipInfo::fuel`;
   - геометрия — существующие `delphi_round`/`point_distance`;
   - зарегистрировать `ShipCanJump`, включая необязательный флаг топлива.

3. **Оружейные статы (чистая математика + конфиг).**
   - расширить `WeaponInfoTemplate` (`tech_level`/`min_damage`/`attack_count`/
     `damage_scale_by_level`) и `load_weapon_templates`;
   - заполнять `MinDamage`/`MaxDamage`/`Range`/`AmmoCapacity`/`Ammo` при
     создании/загрузке оружия (сейчас `create_generated_equipment` их не
     считает);
   - `min_damage`/`attack_count`/`ammo` в `ScriptItemObject`;
   - `GetEquipmentStats`/`SetEquipmentStats` (оружейная ветка),
     `WeaponAmmunition`/`WeaponMaxAmmunition`, `ShipAverageDamage`,
     `ShipEqInSlot`.
   Всё это — без боя; `ShipEqInSlot` требует уже сделанного refresh из шага 1.

4. **Отложить.** `WeaponTarget`, `MissileWeaponID`, `FireWeapon`,
   `WeaponHit`, автонаведение, `AssignWeaponTargetsInStar` — вместе с боевым
   циклом. `HullDamageSuspectibility` — отдельно по
   `docs/hull-fragility-design.md`.

## План тестов (детерминированные)

Уровень `script_fun_tests` (по образцу `test_ship_containers` и
`test_ship_equipment`, `tests/game/script_fun/script_fun_tests.cpp`):

### Слоты

- Создать 3 оружия и 1 корпус, `AddItemToShip`; проверить, что
  `ShipCntWeapon == 0` (в инвентаре, не экипировано).
- `ItemIsInUse(w1, ship, 1, 1)` → `ShipCntWeapon == 1`,
  `ShipWeapon(1)` = хендл `w1`; `ShipWeapon(0)`/`ShipWeapon(2)` = 0.
- Экипировать `w2`, `w3` → `ShipCntWeapon == 3`, `ShipWeapon(2/3)` = `w2/w3`.
- `ItemIsInUse(w2, ship, 0)` → массив сдвигается: `ShipCntWeapon == 2`,
  `ShipWeapon(1)==w1`, `ShipWeapon(2)==w3`.
- `GetItemFromShip(ship, w1)` → `ShipCntWeapon == 1`, `ShipWeapon(1)==w3`;
  `w1` больше не в инвентаре.
- Пятое оружие: `WeaponCount` не превышает 5; шестое не попадает в `Weapons[]`.
- Два корабля не делят массив; nil-корабль в `ShipCntWeapon` — ошибка, как
  чтение nil-указателя оригинала.

### `ShipCanJump`

Звёзды `A(0,0)`, `B(30,40)` (расстояние 50), `C(0,100)` (100), `D(0,101)`
(101). Двигатель с `jump_range=100`, бак с топливом.

- `ShipCanJump(ship, A, B)` = 1; `ShipCanJump(ship, A, D)` = 0.
- `ShipCanJump(ship, A, B, C)` = 1 (50 и 100 ≤ 100).
- Нет двигателя или нет бака → 0.
- Сломанный двигатель: `jump_range=100` → 60; `A→B` (50) = 1, `A→C` (100) = 0.
- `bonJump=+20` → дальность 120; `A→C` = 1.
- Топливная ветка: `ShipCanJump(ship, A, B, C, 1)` при `Fuel=75` → после `B`
  остаётся 25, `C` (100) > 25 → 0; при `Fuel=200` → 1.
- Проверить, что функция не двигает корабль/топливо (только читает).

### Статы (шаг 3)

- Оружие с `MinDamage=10`, `MaxDamage=20`, `AttackCount=1`, `ShotCount=1`:
  `ShipAverageDamage` = 15 (среднее), `mode=0` = 10, `mode=1` = 20.
- Ракета `ShotCount=2` → суммы умножаются на 2; обычное — нет.
- `BrokenFlag=1` у оружия → `IsEquipmentUsable` ложно, вклад 0.
- `GetEquipmentStats(item, 0/1/2/4/5/6)` возвращает
  `Max/Min/Range/AttackCount/ShotCount/DamageFlags`.
- `SetEquipmentStats(item, v, 0/1/2)` пишет `Max/Min/Range`.
- `WeaponAmmunition`/`WeaponMaxAmmunition` читают/пишут `Ammo`/
  `AmmoCapacity`.
- `ShipEqInSlot(ship, t_Weapon1, i)` находит экипированное оружие по
  `AssignedSlotData` после `RefreshAssignedItemSlots`; для `t_Engine` —
  из кэша `Slots`.

### Регресс D24/D25

- `AddItemToShip` оружия не меняет `weapons[]`/`weapon_count` (только
  инвентарь + `equipped_flag` при явной экипировке).
- `GetItemFromShip` оружия сдвигает массив и уменьшает счётчик.
- `ItemIsInUse` 1-арг форма по-прежнему читает `AssignedSlotData+1`.

### Боевое ядро

`weapon_damage_tests`/`combat_status_tests`/`combat_schedule_tests` не меняются:
срез не трогает чистую математику.

## Чек-лист интеграции

- Один последовательный срез в `src/game/script_fun/script_fun.cpp` и
  `include/srhd/game/script_fun/script_fun.hpp`; никаких правок общих
  документов (`acceptance-status.md`, `c2-performance-baseline.md`,
  `vita-test-kit.md`, `agent-execution-plan.md`) и `docs/d3x-*.md`.
- Конфигурация (`WeaponInfoTemplate`, загрузчик) — в `srhd_game_config`
  (`include/srhd/game/config/weapon_info.hpp`,
  `src/game/config/weapon_info.cpp`).
- Чистая математика урона/статусов/расписания — только в `srhd_game_combat`
  (`combat`, `combat_schedule`), не в `script_fun`.
- Загрузка новых полей `WeaponInfos` — в slice-хосте рядом с
  `micro_module_templates`/`weapon_templates`
  (`port/cpp/tools/srhd_vita_slice.cpp:519-524`).
- CMake: без новой библиотеки, если поля добавляются в существующие
  `srhd_game_config`/`srhd_game_script_fun`; тестовый бинарь — существующий
  `script_fun_tests`.
- Проверки: `cmake --build` (Release и ASan), `ctest` (сейчас 39/39), прогон
  `srhd_script_symbols` (счётчик неизвестных функций должен упасть ровно на
  число перенесённых), Vita3K-слайс + `verify_vita_run.py`.
- `git diff --check`; коммит не создавать.

## Известные пробелы и риски

- **Топливо.** `ShipInfo::fuel`/`fuel_capacity` не связаны с экипированным
  баком; `ScriptItemObject` не имеет `fuel`. Без решения `ShipCanJump` и
  `ShipFuel` будут расходиться с оригиналом. Это главный риск.
- **Двигатель.** `GetJumpRange` без `bonJump`/износа/`t_ArtGiperJump`/
  `CanUseEquipmentTech` — сокращение; надо явно задокументировать, какие
  множители опущены.
- **Две структуры слотов.** `weapons[]` (порядок) и `AssignedSlotData` (слот)
  независимы; если не обновлять оба в `ItemIsInUse`/`GetItemFromShip`/
  `RefreshAssignedItemSlots`, `ShipWeapon` и `ShipEqInSlot` разойдутся.
- **Генерация статов.** `create_generated_equipment` не считает
  `MinDamage`/`MaxDamage`/`Range`/`AmmoCapacity`; без этого
  `ShipAverageDamage` и `GetEquipmentStats` будут нулевыми.
- **Custom weapon.** `GetWeaponInfo` кастомного оружия идёт по
  `CustomInfo`, а не по `WeaponInfos[ItemType]`; `weapon_info_at` вернёт
  nullptr для `t_CustomWeapon` (`script_fun.cpp:885-896`).
- **`HullDamageSuspectibility`.** В корпусе 40 миссий 0 вызовов, хотя в
  `combat-stats-design.md` указано 4; расхождение корпусов надо учитывать при
  планировании. Отдельный конфиг хрупкости — по
  `docs/hull-fragility-design.md`.
- **Цели.** `TWeapon.Target` — полиморфный указатель (корабль/предмет/
  астероид/ракета); в порте нет ни одного из этих боевых объектов, поэтому
  `WeaponTarget` можно сделать только как мёртвый хендл, что бессмысленно до
  появления боя.

## Открытые вопросы

1. Делать `ShipInfo::fuel` каноническим или переносить топливо в
   `ScriptItemObject::fuel` и читать/писать его через `ShipFuel`?
2. Хранить `equipped_engine`/`equipped_fuel_tanks` явно или вычислять
   сканом инвентаря (как `FindEquippedItemInSlot`)?
3. Нужен ли `tech_knowledge` уже в первом срезе `ShipCanJump`, или принять
   сокращение «CanUseEquipmentTech всегда true для не-доминаторских
   двигателей»?
4. Включать ли `t_ArtGiperJump`/`HyperJumpArtefactRange` в `GetJumpRange` или
   отложить вместе с артефактами (в корпусе артефакты у миссионных кораблей
   редки)?
5. Переносить ли `ShipAverageDamage`/`GetEquipmentStats` (0 живых вызовов)
   до боевого среза, или ограничиться `ShipCntWeapon`/`ShipWeapon`/
   `ShipCanJump`?
6. Как представлять `TWeapon.Target` в сейве/скрипте, если бой появится:
   хендл `ScriptObject` + вид (корабль/предмет/астероид/ракета) или
   отдельный `CombatTargetKind`, как в `combat_schedule`?
