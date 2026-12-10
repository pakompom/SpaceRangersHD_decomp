# Хрупкость корпуса: `HullDamageSuspectibility` и `GetFragilityFactor`

Проектный документ (read-only исследование, без изменений кода). Задача — разложить
`SF_HullDamageSuspectibility` и `THull.GetFragilityFactor` на чистую математику и
загрузку таблиц из `Lang.dat`, предложить отдельный модуль и порядок переноса.
Код порта не менялся; новый файл — только этот.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source`; ссылки на порт — по
`port/cpp/include/...` и `port/cpp/src/...`. Смежный обзор кластера есть в
`docs/combat-stats-design.md:186-207`; здесь формула и таблицы разобраны точнее.

## Что уже есть в порту

### Слой `script_fun`

`ScriptItemObject` уже содержит почти все поля, которые читает
`THull.GetFragilityFactor` (`script_fun.hpp:275-352`):

| Оригинал | Поле порта | Ссылка |
|---|---|---|
| `THull.HullType` | `hull_type` (`int32`) | `script_fun.hpp:290` |
| `THull.HullSeries` | `hull_series` (`int32`, `-1` = нет) | `script_fun.hpp:291` |
| `THull.TechLevel` | `level` (`int32`) | `script_fun.hpp:286` |
| `TEquipment.OwnerId` | `owner` (`uint32`) | `script_fun.hpp:282` |
| `THull.PirateBuilt` | `pirate_built` (`bool`) | `script_fun.hpp:300` |
| `TEquipment.MicroModuleIndex` | `micro_module_index` (`1`-based) | `script_fun.hpp:292` |
| `TEquipment.SpecialModuleIndex` | `special_module_index` (`1`-based) | `script_fun.hpp:318` |
| `TEquipment.ExtraSpecials` | `extra_specials` | `script_fun.hpp:340-344` |
| `THull.Weight` / `HullPoints` | `weight` / `hull_points` | `script_fun.hpp:284,289` |
| `THull.Armor` | `armor` | `script_fun.hpp:320` |

Корабль ссылается на корпус через `ShipInfo::equipped_hull`
(`script_fun.hpp:504`). `resolve_item` разворачивает `TItem`/`TScriptItem`
(`script_fun.cpp:236-255`), а `SF_HullType` уже показывает нужный способ
получения корпуса из корабля, голого предмета или script-item
(`script_fun.cpp:3353-3375`). Этот же разбор следует переиспользовать в
`HullDamageSuspectibility`.

В `ScriptFunState` уже лежат загруженные конфигурационные таблицы:
`micro_module_templates` (`script_fun.hpp:724`) и `weapon_templates`
(`script_fun.hpp:730`). Загрузчик `Lang.dat` в slice-хосте вызывает
`load_micro_module_templates`/`load_weapon_templates`
(`tools/srhd_vita_slice.cpp:519-524`).

### Слой моделей и сейвов

`models::Hull` (`models/hull.hpp:9-26`) хранит `tech_level`, `hull_type`,
`hull_series`, `hull_series_crc`, `pirate_built`, `armor`, `hull_points`.
`models::Item` (`models/item.hpp:11-23`) хранит только базовые поля предмета.
`micro_module_index`, `special_module_index` и `extra_specials` в моделях сейва
пока не сериализуются; они есть только в `ScriptItemObject` для предметов,
созданных/загруженных в script-fun.

### Чего нет

- Нет таблиц `HullLevelStats`, `HullFragilityByOwner`, `HullFragilityByType`,
  `HullSeriesDefinitions` и их загрузчиков. В `game/config` есть только
  `micro_module`, `names`, `weapon_info` (`CMakeLists.txt:184-188`).
- `MicroModuleTemplate` не содержит `FragilityFactor` и
  `FragilityFactorByDamageClass`; в комментарии прямо сказано, что эти поля
  остались вне подмножества (`config/micro_module.hpp:127-130`).
- Нет таблицы `OwnerInfo[].EquipmentDurabilityFactor`.
- Нет привязки `HullDamageSuspectibility` в `script_fun.cpp`.

## Модель оригинала

### Классы урона

```
TDamageKind = (dkEnergy = 0, dkSplinter = 1, dkMissile = 2,
               dkDroidBlock = 19);                    // aGalaxyStruct.pas:260
TDamageFlagSet = set of TDamageKind;                  // aGalaxyStruct.pas:261
TWeaponDamageClass = (wdcEnergy = 0, wdcSplinter = 1,
                      wdcMissile = 2);                // aConst.pas:117
```

`WeaponDamageClasses` — статический массив из трёх записей с `Kind`, `BonusKind`
и `Name` (`aConst.pas:1194-1198`).

```
function ClassifyWeaponDamageFlags(Flags): TWeaponDamageClass;  // aConst.pas:3314-3319
begin
  if dkMissile in Flags then Result := wdcMissile
  else if dkSplinter in Flags then Result := wdcSplinter
  else Result := wdcEnergy;
end;
```

То есть приоритет: missile, затем splinter, иначе energy. Любой другой
`TDamageKind` (decelerate, acid, ...) классифицируется как energy.

### `SF_HullDamageSuspectibility`

```
procedure SF_HullDamageSuspectibility(av, code);       // aScriptFun.pas:8912-8926
...
if High(av) < 2 then raise ...;
av[0].SetInt(0);
Obj := TObject(av[1].GetDword);
if Obj is TShip then Hull := TShip(Obj).GetHull
else if Obj is THull then Hull := THull(Obj)
else if (Obj is TScriptItem) and ((Obj as TScriptItem).Item is THull)
  then Hull := (Obj as TScriptItem).Item as THull
else Exit;
av[0].SetInt(Round(Hull.GetFragilityFactor([TDamageKind(av[2].GetDword)]) * 100));
```

Важные детали:

- третий аргумент — не набор флагов, а одно значение `TDamageKind`;
  `[TDamageKind(0)]` — это множество с битом energy, а **не** пустое множество;
- `0`, `3`, `4`, ... дают energy; `1` — splinter; `2` — missile;
- пустое множество (`[]`) сюда не передаётся, поэтому ветка «среднее по трём
  классам» в этой функции не срабатывает;
- неподдерживаемый объект даёт `0`;
- результат — `Round(Single * 100)`; `Round` в Delphi — банковское округление
  (half-to-even), в порте для этого есть `delphi_round`
  (`script_fun.cpp:528-530`).

### `THull.GetFragilityFactor` — полная формула

```
function THull.GetFragilityFactor(DamageFlags): Single;  // aItem.pas:2392-2421
begin
  if DamageFlags = [] then
  begin
    Result := 0;
    for DamageClass := wdcEnergy to wdcMissile do
      Result := GetFragilityFactor([TDamageKind(
        WeaponDamageClasses[Ord(DamageClass)].Kind)]) + Result;
    Result := Result / 3;
    Exit;
  end;

  DamageClass := ClassifyWeaponDamageFlags(DamageFlags);
  Result := HullFragilityByType[HullType]
          * HullLevelStats[TechLevel].Fragility[Ord(DamageClass)]
          * HullFragilityByOwner[Ord(DamageClass), OwnerId];

  if PirateBuilt then
    Result := Result * HullFragilityByOwner[Ord(DamageClass), 7];

  if MicroModuleIndex <> 0 then
    Result := Result * MicroModuleTemplates[MicroModuleIndex - 1]
      .FragilityFactorByDamageClass[Ord(DamageClass)];

  if SpecialModuleIndex <> 0 then
    Result := Result * MicroModuleTemplates[SpecialModuleIndex - 1]
      .FragilityFactorByDamageClass[Ord(DamageClass)];

  if ExtraSpecials <> nil then
    for I := 0 to ExtraSpecials.Count - 1 do
    begin
      Entry := ExtraSpecials[I];
      Factor := MicroModuleTemplates[Entry.ModuleIndexPlusOne - 1]
        .FragilityFactorByDamageClass[Ord(DamageClass)];
      if Abs(Factor - 1) > 0.000001 then
      begin
        if Entry.Count = 1 then Result := Result * Factor
        else Result := Power(Factor, Entry.Count) * Result;
      end;
    end;

  if HullSeries <> -1 then
    Result := Result * HullSeriesDefinitions[HullSeries]
      .FragilityByDamageClass[Ord(DamageClass)];
end;
```

Ключевые свойства:

- множитель `PirateBuilt` — это **дополнительное** умножение на строку
  владельца `7` (`oiPirate`), а не замена фактического владельца. Если
  `OwnerId = 7`, строка `7` применяется дважды;
- `MicroModuleIndex`/`SpecialModuleIndex` — индексы в отсортированном массиве
  `MicroModuleTemplates`, **1-based**;
- `ExtraSpecials[].ModuleIndexPlusOne` — тоже 1-based; при `Count > 1`
  множитель возводится в степень, а не умножается `Count` раз по одному;
- множитель, равный `1` (с точностью `1e-6`), пропускается;
- `HullSeries = -1` означает «серии нет»; иначе индекс в
  `HullSeriesDefinitions`;
- пустые флаги дают **среднее уже полностью посчитанных** коэффициентов для
  energy/splinter/missile (со всеми множителями, включая серию и модули), а не
  среднее базовых таблиц;
- `TechLevel` не зажимается: валидны `1..8`; `0` или `9` в оригинале — выход за
  границу массива, а не «нулевой» уровень;
- вычисления идут в `Single`, поэтому каждое присваивание `Result` округляет до
  `float`. Для побитового совпадения это надо сохранить.

### `TEquipment.GetFragilityFactor` — другая формула

```
function TEquipment.GetFragilityFactor(DamageFlags): Single;  // aItem.pas:1680-1697
begin
  Result := 1 / Max(0.001, OwnerInfo[OwnerId].EquipmentDurabilityFactor);
  if MicroModuleIndex <> 0 then
    Result := Result * MicroModuleTemplates[MicroModuleIndex - 1].FragilityFactor;
  if SpecialModuleIndex <> 0 then
    Result := Result * MicroModuleTemplates[SpecialModuleIndex - 1].FragilityFactor;
  if ExtraSpecials <> nil then
    for I := 0 to ExtraSpecials.Count - 1 do
    begin
      Entry := ExtraSpecials[I];
      Factor := MicroModuleTemplates[Entry.ModuleIndexPlusOne - 1].FragilityFactor;
      if Abs(Factor - 1) > 0.000001 then
      begin
        if Entry.Count = 1 then Result := Result * Factor
        else Result := Power(Factor, Entry.Count) * Result;
      end;
    end;
end;
```

Здесь `DamageFlags` **не используется вообще**, а модули берутся по скалярному
`FragilityFactor`, не по классу урона. Владелец влияет через
`OwnerInfo[OwnerId].EquipmentDurabilityFactor` (обратная величина), а не через
`HullFragilityByOwner`.

`TOwnerInfo` объявлен в `aConst.pas:773-784`; таблица `OwnerInfo` захардкожена
прямо в `aConst.pas:801-865`. Значения `EquipmentDurabilityFactor`:

| OwnerId | 0 Maloc | 1 Peleng | 2 People | 3 Fei | 4 Gaal | 5 Kling | 6 None | 7 PirateClan |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| фактор | 0.7 | 0.9 | 1.0 | 1.15 | 1.3 | 1.0 | 1.0 | 1.0 |

Это статические данные бинарника, не `Lang.dat`.

`SF_ItemFragility` вызывает `TEquipment(Item).GetFragilityFactor([])`
(`aScriptFun.pas:13345`) для любого оборудования. Для `THull` виртуальный вызов
попадает в `THull.GetFragilityFactor([])`, то есть возвращает среднее по трём
классам, а не формулу `TEquipment`. Это надо сохранить и в порте: ветвление по
классу предмета, а не одна общая функция.

### `ShipStatistic` kind 12 и `CalculateMass`

`SF_ShipStatistic` kind 12 — это `NormalShip.CalculateMass`
(`aScriptFun.pas:1987`), а не `THull.CalculateMass` напрямую.

```
function THull.CalculateMass: Integer;                  // aItem.pas:2385-2388
begin
  Result := Round(RemapClamped(TechLevel, 1, 8,
    Weight * 0.6, Weight * 0.8));
end;

function TShip.CalculateMass: Integer;                  // aShip.pas:5956-5970
begin
  Mass := GetHull.Weight - CargoFreeSpace + GetHull.CalculateMass;
  // антиграв, эффект здоровья Maloc, бонус bonMass и модуль корпуса
  ...
  Result := Round(Mass);
end;
```

К хрупкости это не относится. `THull.CalculateMass` — чистая арифметика от
`Weight` и `TechLevel` и может быть отдельным маленьким юнит-тестом, но
`TShip.CalculateMass` требует `CargoFreeSpace`, артефактов, health-эффекта и
статбонусов, которых в порте пока нет. Поэтому kind 12 в этот срез не входит;
его стоит отложить, как и записано в `docs/combat-stats-design.md`.

## Откуда берутся таблицы

### `HullLevelStats`, `HullFragilityByOwner`, `HullFragilityByType`

Это не константы, а глобальные `var`, заполняемые при старте:

```
HullLevelStats: THullLevelStatsTable;                         // aConst.pas:1458
HullFragilityByOwner: array[0..2, 0..7] of Single;            // aConst.pas:1463
HullFragilityByType: array[0..10] of Single;                  // aConst.pas:1464
```

`THullLevelStats` (`aConst.pas:111-115`) — запись `Armor: Byte` плюс
`Fragility: array[0..2] of Single` (energy, splinter, missile). Массив
индексируется технологическим уровнем `1..8`.

Загрузчик `LoadEquipmentConfiguration` (`aConst.pas:2421-2438`) читает блок
`Items.Hull`:

```
Block := LanguageDataConfig.GetBlockByPath('Items.Hull');     // aConst.pas:2425
Values := Block.GetParam('mAlloy');
for Level := 1 to 8 do
  HullLevelStats[Level].Armor := StrToInt(...);

for DamageKind := 0 to 2 do
begin
  Values := Block.GetParam('mFragilityByLevel' + WeaponDamageClasses[DamageKind].Name);
  for Level := 1 to 8 do
    HullLevelStats[Level].Fragility[DamageKind] := ExtractDecimalToSingleW(...);

  Values := Block.GetParam('mFragilityByOwner' + WeaponDamageClasses[DamageKind].Name);
  for Owner := 0 to 7 do
    HullFragilityByOwner[DamageKind, Owner] := ExtractDecimalToSingleW(...);
end;

Values := Block.GetParam('mFragilityByShipType');
for HullKind := 0 to 10 do
  HullFragilityByType[HullKind] := ExtractDecimalToSingleW(...);
```

То есть имена параметров:

- `mFragilityByLevelEnergy`, `mFragilityByLevelSplinter`,
  `mFragilityByLevelMissile` — по 8 значений через запятую (уровни `1..8`);
- `mFragilityByOwnerEnergy`, `mFragilityByOwnerSplinter`,
  `mFragilityByOwnerMissile` — по 8 значений (владельцы `0..7`);
- `mFragilityByShipType` — 11 значений (типы корпуса `0..10`).

Значения — десятичные дроби (`ExtractDecimalToSingleW`,
`core/EC_Str.pas:71,566`; накопление и результат в `Single`), а не проценты.

### `HullSeriesDefinitions`

```
HullSeriesDefinitions: array of THullTypeInfo;                  // aConst.pas:1512
HullSeriesCount: Integer;                                      // aConst.pas:1514
```

Загрузчик `LoadHullSeriesConfiguration` (`aConst.pas:3088-3230`) читает блок
`HullType`:

```
Block := LanguageDataConfig.GetBlock('HullType');              // aConst.pas:3145
```

Перед этим блоки перечисляются, блок с именем ровно `HullOldfag` исключается,
а остальные сортируются по числовому суффиксу имени пузырьковой сортировкой
(`aConst.pas:3120-3142`). Поэтому индекс `HullSeries` — это позиция в
**отсортированном** списке без `HullOldfag`, а не сырой индекс блока.

Для каждого блока:

```
Value := ReadHullSeriesParam('Fragility');
if Value = '' then FragilityFactor := 1
else FragilityFactor := StrToInt(AnsiString(Value)) * 0.01;

for DamageKind := 0 to 2 do
begin
  Value := ReadHullSeriesParam('Fragility' + WeaponDamageClasses[DamageKind].Name);
  if Value = '' then FragilityByDamageClass[DamageKind] := FragilityFactor
  else FragilityByDamageClass[DamageKind] := StrToInt(AnsiString(Value)) * 0.01;
end;
```

(`aConst.pas:3213-3221`). Здесь `Fragility` и `FragilityEnergy`/
`FragilitySplinter`/`FragilityMissile` — **целые проценты**, делённые на 100,
с фолбэком на скалярный `Fragility` и значением по умолчанию `1`.
`ReadHullSeriesParam` (`aConst.pas:3098-3114`) склеивает несколько вхождений
параметра через `CRLF`; для числовых полей это несущественно.

`THullTypeInfo` (`aConst.pas:1201-1216`) содержит и другие поля
(`SizePercent`, `CostPercent`, `Year`, `ProbabilityWeight`, ...), которые нужны
`ApplySeriesSizeAndCost` и генерации корпуса, но для хрупкости достаточно
`FragilityByDamageClass`.

### `MicroModuleTemplates`

```
FragilityFactor: Single;                                      // aConst.pas:1232
FragilityFactorByDamageClass: array[0..2] of Single;          // aConst.pas:1233
```

Загрузчик `LoadMicroModuleConfiguration` читает блок `MicroModuls`
(`aConst.pas:2601`) и заполняет:

```
Value := ReadMicroModuleParam('Fragility');
if Value = '' then FragilityFactor := 1
else FragilityFactor := StrToInt(AnsiString(Value)) * 0.01;

for DamageClass := 0 to 2 do
begin
  Value := ReadMicroModuleParam('Fragility' + WeaponDamageClasses[DamageClass].Name);
  if Value = '' then FragilityFactorByDamageClass[DamageClass] := FragilityFactor
  else FragilityFactorByDamageClass[DamageClass] := StrToInt(AnsiString(Value)) * 0.01;
end;
```

(`aConst.pas:2676-2683`). Как и у серий, это целые проценты, а не дроби.
`MicroModuleTemplates` сортируется по `ConfigNumber` устойчиво
(`aConst.pas:2640-2646`); `MicroModuleIndex` — 1-based индекс в этом
отсортированном массиве.

### `Lang.dat`

Все перечисленные блоки (`Items.Hull`, `HullType`, `MicroModuls`) — это
`LanguageDataConfig`, то есть `CFG/<Lang>/Lang.dat`. Загрузка:

```
LanguageDataConfig := TBlockParEC.Create;
LoadBlockDatConfig(LanguageDataConfig,
  'CFG\' + LanguageInstallConfig.GetParam('Lang') + '\Lang.dat');
```

(`GR_Main.pas:2589-2590`), затем поверх накладываются моды
(`GR_Main.pas:2597-2602`). `InitializeGameplayConfig` вызывает
`LoadEquipmentConfiguration`, `LoadMicroModuleConfiguration` и
`LoadHullSeriesConfiguration` (`aConst.pas:1601-1607`).

**Важно:** в выданном дереве `SRHDW-release-2025-10-13` нет ни одного `.dat`;
конкретных чисел таблиц в исходниках нет. Они лежат в `Lang.dat` установленной
игры. Поэтому в этом документе нет выдуманных «настоящих» значений, а тесты
ниже строятся на синтетическом `ConfigTree`.

### Сводка

| Таблица | Форма | Источник | Парсер |
|---|---|---|---|
| `HullFragilityByType` | `[0..10] Single` | `Items.Hull` → `mFragilityByShipType` | `ExtractDecimalToSingleW`, дроби |
| `HullLevelStats[1..8].Fragility[0..2]` | `[1..8]×[0..2] Single` | `Items.Hull` → `mFragilityByLevel<Class>` | `ExtractDecimalToSingleW`, дроби |
| `HullFragilityByOwner[0..2,0..7]` | `[0..2]×[0..7] Single` | `Items.Hull` → `mFragilityByOwner<Class>` | `ExtractDecimalToSingleW`, дроби |
| `HullSeriesDefinitions[].FragilityByDamageClass` | динамический массив×3 | `HullType.<block>` → `Fragility<Class>`/`Fragility` | `StrToInt * 0.01`, проценты |
| `MicroModuleTemplates[].FragilityFactor(ByDamageClass)` | массив×1/3 | `MicroModuls.<block>` → `Fragility<Class>`/`Fragility` | `StrToInt * 0.01`, проценты |
| `OwnerInfo[].EquipmentDurabilityFactor` | `[0..7] Single` | захардкожено в `aConst.pas:801-865` | статическая таблица |

## Предлагаемый модуль

### Чистая математика: `include/srhd/game/item/fragility.hpp`

Модуль не должен знать про `ConfigTree`, скрипты и сейвы. Он принимает уже
загруженные таблицы и поля корпуса.

```cpp
// include/srhd/game/item/fragility.hpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace srhd::game::item {

// TWeaponDamageClass (aConst.pas:117).
enum class DamageClass : std::uint8_t {
  kEnergy = 0,
  kSplinter = 1,
  kMissile = 2,
};

// Биты TDamageKind (aGalaxyStruct.pas:260).  Полный набор флагов живёт в
// game/config/weapon_info.hpp; здесь нужны только три бита, которые читает
// ClassifyWeaponDamageFlags.
inline constexpr std::uint32_t k_damage_flag_energy   = 1u << 0;
inline constexpr std::uint32_t k_damage_flag_splinter = 1u << 1;
inline constexpr std::uint32_t k_damage_flag_missile  = 1u << 2;

// TEquipment.ExtraSpecials: ModuleIndexPlusOne уже 1-based.
struct ExtraSpecialCount {
  std::int32_t module_index_plus_one = 0;
  std::int32_t count = 0;
};

// Подмножество TMicroModuleInfo: скалярный фактор для TEquipment и
// покалассные факторы для THull.  Массив modules хранится в том же
// отсортированном порядке, что и MicroModuleTemplates.
struct ModuleFragility {
  float factor = 1.0f;                             // FragilityFactor
  std::array<float, 3> by_class{1.0f, 1.0f, 1.0f}; // FragilityFactorByDamageClass
};

struct HullFragilityFields {
  std::int32_t hull_type = 0;            // THull.HullType, 0..10
  std::int32_t tech_level = 0;           // THull.TechLevel, 1..8
  std::int32_t owner = 6;                // TEquipment.OwnerId, 0..7
  bool pirate_built = false;             // THull.PirateBuilt
  std::int32_t hull_series = -1;         // THull.HullSeries, -1 = нет
  std::int32_t micro_module_index = 0;   // 1-based, 0 = нет
  std::int32_t special_module_index = 0; // 1-based, 0 = нет
  const ExtraSpecialCount* extra_specials = nullptr;
  std::size_t extra_special_count = 0;
};

struct HullFragilityTables {
  std::array<float, 11> by_hull_type{};             // [HullType]
  std::array<std::array<float, 8>, 3> by_level{};   // [class][level - 1]
  std::array<std::array<float, 8>, 3> by_owner{};   // [class][OwnerId]
  std::vector<std::array<float, 3>> by_series;      // [HullSeries][class]
  std::vector<ModuleFragility> modules;             // отсортированные MicroModuls
};

// ClassifyWeaponDamageFlags: missile > splinter > energy.  Нулевой flags тоже
// даёт kEnergy; специальная ветка «среднее» обрабатывается в hull_fragility.
DamageClass classify_weapon_damage_flags(std::uint32_t flags) noexcept;

// Один класс; соответствует одному проходу THull.GetFragilityFactor.
// Возвращает 0.0f для невалидных индексов (см. «Известные пробелы»).
float hull_fragility_for_class(const HullFragilityFields& hull,
                               DamageClass damage_class,
                               const HullFragilityTables& tables) noexcept;

// Публичная точка входа: flags == 0 — среднее по трём классам, как
// `if DamageFlags = []` в aItem.pas:2395-2401; иначе один класс.
// Внутри — float (Single), наружу — double по требованию API.
double hull_fragility(const HullFragilityFields& hull,
                      std::uint32_t damage_flags,
                      const HullFragilityTables& tables) noexcept;

// TEquipment.GetFragilityFactor (aItem.pas:1680-1697).  Отдельная функция,
// потому что формула другая и DamageFlags не участвует.
struct EquipmentFragilityFields {
  std::int32_t owner = 6;                // 0..7
  std::int32_t micro_module_index = 0;   // 1-based
  std::int32_t special_module_index = 0; // 1-based
  const ExtraSpecialCount* extra_specials = nullptr;
  std::size_t extra_special_count = 0;
};

// OwnerInfo[OwnerId].EquipmentDurabilityFactor, захардкожено в aConst.pas:801-865.
inline constexpr std::array<float, 8> k_owner_equipment_durability_factor{
    0.7f, 0.9f, 1.0f, 1.15f, 1.3f, 1.0f, 1.0f, 1.0f};

float equipment_fragility(const EquipmentFragilityFields& item,
                          const std::vector<ModuleFragility>& modules,
                          const std::array<float, 8>& owner_durability
                              = k_owner_equipment_durability_factor) noexcept;

} // namespace srhd::game::item
```

Семантика, которую нужно зафиксировать в `.cpp`:

- `hull_fragility_for_class` повторяет цепочку ровно в порядке оригинала:
  `by_hull_type[hull_type] * by_level[d][tech_level-1] * by_owner[d][owner]`,
  затем pirate, micro, special, extra, series;
- все промежуточные значения — `float`, как `Single`; наружу приводим к
  `double`;
- `hull_fragility` при `flags == 0` вызывает `hull_fragility_for_class` три
  раза (energy, splinter, missile), складывает в том же порядке и делит на 3.
  Это среднее **итоговых** коэффициентов, а не базовых таблиц;
- `Power(Factor, Count)` — `std::pow` с приведением к `float` после умножения;
  при `count == 1` — обычное умножение (как в оригинале);
- порог `Abs(Factor - 1) > 0.000001` сохраняется; фактор ровно `1` не трогает
  результат (важно для `float`, а не для математики);
- индексы проверяются: `hull_type` 0..10, `tech_level` 1..8, `owner` 0..7,
  `hull_series` -1 или `< by_series.size()`, `micro/special` 0 или
  `< modules.size()`, `extra.module_index_plus_one` 0 или `< modules.size()`;
  при нарушении — `0.0f` (осознанное отличие от OOB оригинала).

### Загрузчик: `include/srhd/game/config/hull_fragility.hpp`

```cpp
// include/srhd/game/config/hull_fragility.hpp
#pragma once

#include "srhd/game/item/fragility.hpp"
#include "srhd/resources/config_tree.hpp"

#include <optional>

namespace srhd::game::config {

// nullptr/отсутствие Items.Hull — nullopt; отсутствие отдельных параметров
// внутри Items.Hull даёт 0, как ExtractDecimalToSingleW('') в оригинале.
std::optional<game::item::HullFragilityTables> load_hull_fragility(
    const resources::ConfigTree& language,
    const std::vector<game::item::ModuleFragility>& modules);

// Только блок HullType: нужен, если MicroModuls грузятся отдельно.
std::vector<std::array<float, 3>> load_hull_series_fragility(
    const resources::ConfigTree& language);

} // namespace srhd::game::config
```

Загрузчик должен:

1. Прочитать `Items.Hull`; `mFragilityByLevel<Class>` (8 значений),
   `mFragilityByOwner<Class>` (8 значений), `mFragilityByShipType`
   (11 значений) — тем же `ExtractDecimalToSingleW`, что и оригинал
   (дроби, `Single`).
2. Прочитать `HullType`: перечислить блоки, исключить `HullOldfag`,
   отсортировать по числовому суффиксу (устойчиво, как пузырьковая сортировка
   `aConst.pas:3132-3142`), затем для каждого блока взять `Fragility` и
   `Fragility<Class>` как целые проценты `StrToInt * 0.01`, с фолбэком на
   `Fragility` и дефолтом `1`.
3. Для `MicroModuls` либо расширить существующий
   `MicroModuleTemplate` полями
   `float fragility_factor = 1.0f;`
   `std::array<float,3> fragility_by_damage_class{1,1,1};`
   и заполнять их в `load_micro_module_templates`
   (`src/game/config/micro_module.cpp:235-313`, рядом с разбором
   `Cost`/`Size` на `:304-313`), либо отдельным проходом,
   который **повторяет ту же сортировку** и даёт тот же порядок индексов.
   Первый вариант предпочтителен: `MicroModuleIndex` уже ссылается на этот
   массив, и рассинхронизация порядка — главный риск.
4. Вернуть `nullopt`, если нет `Items.Hull`; если `HullType` нет, `by_series`
   пуст, и любой `hull_series != -1` в чистой функции даст 0.

Замечание по слоям: `srhd_game_config` уже зависит от `srhd_resources`
(`CMakeLists.txt:184-192`). Если типы таблиц живут в `game/item`, то
`game_config` начнёт зависеть от нового `srhd_game_item` (только STL), а
`game_script_fun` будет линковать оба. Цикла нет; это чище, чем держать
`ConfigTree` в чистом модуле.

### Расширение `MicroModuleTemplate`

Сейчас комментарий прямо говорит, что `FragilityFactor...` остались вне
подмножества (`config/micro_module.hpp:127-130`). Для формулы нужны два поля:

```cpp
float fragility_factor = 1.0f;                          // Fragility
std::array<float, 3> fragility_by_damage_class{1, 1, 1}; // Fragility<Class>
```

Дефолты `1` сохраняют прежнее поведение всех D27/D30-потребителей. Загрузчик
обязан повторить фолбэк: если `FragilityEnergy` нет, взять `Fragility`; если и
его нет — `1`.

### Тонкая привязка в `script_fun`

`HullDamageSuspectibility` должна быть обёрткой:

```cpp
registry.add("HullDamageSuspectibility", [&state](BuiltinArgumentList& av) {
  require_min_argc(argument_count(av), 2, "HullDamageSuspectibility");
  record_call(state, "HullDamageSuspectibility");
  av[0] = Value::from_int(0);

  const std::uint32_t handle = arg_dword(av[1]);
  ScriptItemObject* hull = nullptr;
  if (const ShipInfo* ship = state.ShipFor(handle)) {
    hull = state.ItemObjectFor(ship->equipped_hull);
  } else if (ScriptItemObject* item = resolve_item(state, av[1]);
             item != nullptr &&
             static_cast<std::int32_t>(item->item_type) == k_item_type_hull) {
    hull = item;
  }
  if (hull == nullptr || hull->freed ||
      !state.hull_fragility_tables.has_value()) {
    return;
  }

  const int kind = arg_int(av[2]);
  if (kind < 0 || kind > 31) {
    return;
  }
  const std::uint32_t flags = 1u << kind;
  const auto fields = make_hull_fragility_fields(*hull); // адаптер
  const double factor = game::item::hull_fragility(
      fields, flags, *state.hull_fragility_tables);
  av[0] = Value::from_int(delphi_round(factor * 100.0));
});
```

Адаптер `make_hull_fragility_fields` — единственное место, где
`ScriptItemObject::extra_specials` (`module_index_plus_one`, `count`) переводится
в `ExtraSpecialCount`. Если `extra_specials` пуст, указатель `nullptr`, счётчик
`0`. `kind` — это `TDamageKind`, поэтому `1u << kind` для `kind = 0` даёт
energy, а не пустое множество. Верхняя граница `31` защищает сдвиг; оригинал
для `kind > 19` не определён.

`SF_ItemFragility` (`aScriptFun.pas:13332-13347`) можно привязать тем же
модулем позже:

```cpp
if (item->item_type == k_item_type_hull) {
  // THull.GetFragilityFactor([]) — среднее
  av[0] = Value::from_float(game::item::hull_fragility(fields, 0, tables));
} else {
  // TEquipment.GetFragilityFactor([])
  av[0] = Value::from_float(game::item::equipment_fragility(fields, modules));
}
```

Это отдельная привязка; в первый срез её можно не включать.

## Первый срез

Рекомендуемый первый срез — **standalone, без правок `script_fun.cpp/.hpp`**:

1. `include/srhd/game/item/fragility.hpp` + `src/game/item/fragility.cpp`:
   `DamageClass`, `ExtraSpecialCount`, `ModuleFragility`,
   `HullFragilityFields`, `HullFragilityTables`,
   `classify_weapon_damage_flags`, `hull_fragility_for_class`,
   `hull_fragility`, `equipment_fragility`.
2. `include/srhd/game/config/hull_fragility.hpp` +
   `src/game/config/hull_fragility.cpp`: `load_hull_fragility`,
   `load_hull_series_fragility`.
3. Расширение `MicroModuleTemplate` двумя полями и их загрузка.
4. Тесты на синтетическом `ConfigTree` и на чистую математику.
5. CMake: `srhd_game_item` (или header-only в составе `srhd_game_config`,
   если команда не хочет новую библиотеку), `hull_fragility` в
   `srhd_game_config`, тестовый бинарь по образцу `micro_module_tests`
   (`CMakeLists.txt:295-298`).

Первый срез разблокирует:

- `SF_HullDamageSuspectibility` (4 «живых» вызова по
  `docs/combat-stats-design.md`);
- `THull.GetFragilityFactor([])` для сканеров/карт/инфо-панелей — после
  подключения таблиц к не-script потребителям;
- `SF_ItemFragility` и отображение хрупкости оборудования — при наличии
  `equipment_fragility`;
- будущие боевые расчёты, где `GetFragilityFactor` уже используется
  (`aShip.pas:3537`, `aShip.pas:2499`), но только после того, как появятся
  сами боевые пути.

Привязка `HullDamageSuspectibility` — **второй, последовательный** срез: одно
изменение `script_fun.cpp/.hpp`, добавление `state.hull_fragility_tables` и
загрузка таблиц в slice-хосте рядом с `micro_module_templates`
(`tools/srhd_vita_slice.cpp:519-524`).

## План тестов (детерминированные)

### Чистая математика

`tests/game/item/fragility_tests.cpp` (новый):

- **Базовый расчёт.** Синтетические таблицы:
  `by_hull_type[2] = 1.2`, `by_level[energy][3] = 0.8` (уровень 4),
  `by_owner[energy][2] = 0.9`, `by_series[0][energy] = 1.1`,
  `modules[0].by_class[energy] = 0.95`.
  Поля: `hull_type=2`, `tech_level=4`, `owner=2`, `hull_series=0`,
  `micro_module_index=1`, без pirate/special/extra.
  Ожидание:
  `1.2 * 0.8 * 0.9 * 0.95 * 1.1 = 0.90288`,
  `hull_fragility(...) ≈ 0.90288f`; `Round(*100) = 90`.
- **Пустые флаги.** Те же таблицы, но `by_level[energy]=0.5`,
  `by_level[splinter]=0.6`, `by_level[missile]=0.7` и все прочие множители
  `1`; `hull_fragility(fields, 0, tables) ≈ 0.6` — среднее **итоговых**
  значений, включая модули/серию, если они есть. Отдельно проверить, что
  среднее считается после множителей, а не до.
- **Классификатор.** `flags=0` → `kEnergy`; `1<<0` → `kEnergy`;
  `1<<1` → `kSplinter`; `1<<2` → `kMissile`;
  `(1<<1)|(1<<2)` → `kMissile`; `1<<3` → `kEnergy`; `1<<4` → `kEnergy`.
- **PirateBuilt.** `owner=2`, `pirate_built=true`:
  результат дополнительно умножен на `by_owner[d][7]`; при `owner=7` строка
  `7` применяется дважды.
- **ExtraSpecials.** Модуль с `count=2` даёт `f*f`; `count=1` — `f`;
  модуль с `f=1` не меняет результат (проверить и `1.0000001`, и `1.0`).
- **Series.** `hull_series=-1` — множителя нет; `hull_series=0` — множитель
  применяется.
- **Границы.** `tech_level=0/9`, `hull_type=11`, `owner=8`,
  `hull_series=by_series.size()`, `micro_module_index > modules.size()`,
  `extra.module_index_plus_one > modules.size()` — `0` и отсутствие падения
  (зафиксировать как осознанное отличие от OOB оригинала).
- **`equipment_fragility`.** `owner=0` → `1/0.7`; `owner=3` → `1/1.15`;
  `micro_module_index=1` с `factor=0.8` → `(1/0.7)*0.8`; `extra` с `count=2`
  — `factor^2`; фактор `1` пропускается.

### Загрузчик

`tests/game/config/hull_fragility_tests.cpp` (или расширение
`micro_module_tests.cpp`), на текстовом фикстуре:

```
Items {
  Hull {
    mFragilityByLevelEnergy   = 1.0, 1.0, 1.0, 0.8, 1.0, 1.0, 1.0, 1.0
    mFragilityByLevelSplinter = 1,1,1,1,1,1,1,1
    mFragilityByLevelMissile  = 1,1,1,1,1,1,1,1
    mFragilityByOwnerEnergy   = 1, 1, 0.9, 1, 1, 1, 1, 1
    mFragilityByOwnerSplinter = 1,1,1,1,1,1,1,1
    mFragilityByOwnerMissile  = 1,1,1,1,1,1,1,1
    mFragilityByShipType      = 1, 1, 1.2, 1, 1, 1, 1, 1, 1, 1, 1
  }
}
HullType {
  10~ { Fragility = 100  FragilityEnergy = 110 }
  2~  { Fragility = 100 }
  HullOldfag~ { Fragility = 500 }
}
MicroModuls {
  10~ { Fragility = 95 }
}
```

Проверить:

- `by_hull_type[2] == 1.2f`, `[10] == 1.0f`;
- `by_level[0][3] == 0.8f` (уровень 4 — четвёртый элемент, индекс 3);
- `by_owner[0][2] == 0.9f`; `by_owner[0][7] == 1.0f`;
- `by_series` содержит ровно два элемента (без `HullOldfag`) в порядке
  числовых суффиксов `2`, `10`, а не в порядке блоков; `series[?][0]`
  соответствует `FragilityEnergy`/`Fragility` нужного блока;
- `modules.size() == 1`, `modules[0].by_class[0] == 0.95f`;
- отсутствие `Items.Hull` → `nullopt`; отсутствие `HullType` → пустой
  `by_series`; отсутствие `MicroModuls` → пустой `modules`;
- отсутствие отдельного `mFragilityByLevelEnergy` при наличии блока → `0`
  (как `ExtractDecimalToSingleW('')` в оригинале), а не `1`.

### Привязка `script_fun` (второй срез)

`tests/game/script_fun/script_fun_tests.cpp`:

- корабль с `equipped_hull` и таблицами в `state`:
  `HullDamageSuspectibility(ship, 0/1/2)` равно
  `Round(hull_fragility(..., 1<<kind, tables) * 100)`;
- голый hull-item и script-item вокруг hull дают то же значение;
- неподдерживаемый объект → `0`;
- отсутствие таблиц → `0`;
- `kind=3` (не primary) → energy;
- `kind=-1`/`32` → `0` (зафиксированное поведение порта);
- сравнение с `delphi_round`, а не `std::lround`, на значении с дробной
  частью ровно `.5` (проверить банковское округление).

Запуск: `ctest` в Release и ASan (как принято в D37/D38), плюс
`micro_module_tests` после расширения шаблона.

## Чек-лист интеграции

- [ ] Добавить `srhd_game_item` (или header-only) и чистый
      `fragility.hpp/.cpp`; не трогать `script_fun` на этом шаге.
- [ ] Добавить `hull_fragility.hpp/.cpp` в `game/config`; подключить к
      `srhd_game_config`.
- [ ] Расширить `MicroModuleTemplate` полями `fragility_factor` и
      `fragility_by_damage_class`; загрузчик — с фолбэком и дефолтом `1`.
- [ ] Прогнать существующие `micro_module_tests`; убедиться, что новые поля
      не изменили прежние ответы.
- [ ] Написать тесты чистой математики и загрузчика.
- [ ] Добавить `ScriptFunState::hull_fragility_tables` (optional) и загрузку
      в slice-хосте рядом с микро-модулями.
- [ ] Одним последовательным изменением добавить адаптер
      `ScriptItemObject` → `HullFragilityFields` и привязку
      `HullDamageSuspectibility`.
- [ ] Добавить тесты привязки; проверить `ship`/`hull`/`TScriptItem`.
- [ ] Зафиксировать расхождения: невалидные индексы → `0`, отсутствие
      конфигурации → `0`, моды `Lang.dat` в порте не накладываются.
- [ ] Прогнать сборку, `ctest` Release и ASan.

## Известные пробелы

- **Нет реальных чисел.** В исходниках только загрузчики; `Lang.dat` в
  репозитории отсутствует. Синтетические тесты проверяют формулу и
  раскладку индексов, но не совпадение с оригинальной игрой. Для приёмки нужен
  либо легальный `Lang.dat` в тестовом окружении, либо снятый с оригинала
  `Lang.txt`/golden-дамп нескольких параметров.
- **Нет полного `HullSeriesDefinitions`.** Порте нужен не только
  `FragilityByDamageClass`, но и `SizePercent`/`CostPercent`/`Year` для
  `ApplySeriesSizeAndCost`, `CalculateGeneratedArmor`, `CalculateGeneratedCost`.
  Загрузчик хрупкости не должен становиться вторым, независимым парсером
  `HullType`: лучше сразу вынести общий helper сортировки/обхода блоков.
- **Сортировка и индексы.** `HullSeries` — индекс в отсортированном списке без
  `HullOldfag`; `MicroModuleIndex` — 1-based индекс в `MicroModuleTemplates`,
  отсортированном по `ConfigNumber`; `ExtraSpecials.ModuleIndexPlusOne` —
  тоже 1-based. Ошибка здесь даёт правдоподобные, но неверные числа.
- **`TechLevel` не зажимается.** В `GetFragilityFactor` валидны `1..8`;
  `0` — это OOB в оригинале. Порт должен вернуть `0`/ошибку, но не молча
  подставлять уровень 1.
- **Сейв-поля.** `ScriptItemObject` хранит `micro_module_index`,
  `special_module_index`, `extra_specials`, но `models::Item`/`models::Hull`
  их не сериализуют. Пока привязка работает только с предметами, созданными
  в script-fun; для полноценной загрузки сохранений понадобится мост
  «сейв → ScriptItemObject».
- **`PirateBuilt`.** Это дополнительный множитель по строке владельца `7`,
  а не замена владельца. У пиратского корабля с `OwnerId = 7` множитель
  применяется дважды — так и должно быть.
- **Два разных парсера.** `Items.Hull` использует десятичные дроби
  (`ExtractDecimalToSingleW`), а `HullType`/`MicroModuls` — целые проценты
  (`StrToInt * 0.01`). Нельзя переиспользовать один парсер для обоих.
- **Разные формулы.** `THull` использует покалассные таблицы и
  `HullFragilityByOwner`; `TEquipment` игнорирует флаги, использует
  `OwnerInfo[].EquipmentDurabilityFactor` и скалярный `FragilityFactor`.
  Нельзя вызывать формулу корпуса для обычного оборудования.
- **Пустые флаги.** `SF_HullDamageSuspectibility` всегда передаёт одно
  значение `TDamageKind`; ветка `[]` (среднее) нужна другим вызывающим
  (`GetFragilityFactor([])` в сканерах, `SF_ItemFragility`, боевых расчётах).
- **`freed`/nil.** Если `equipped_hull` равен `0` или `freed`, привязка
  возвращает `0`, как оригинал для неподдерживаемого объекта.

## Открытые вопросы

1. Где взять эталонные числа для интеграционных тестов? В репозитории нет
   `Lang.dat`. Нужен легальный файл в тестовом окружении или golden-дамп
   `Items.Hull`/`HullType`/`MicroModuls` из оригинала.
2. Возвращать `0` или бросать `ScriptError` при отсутствии таблиц/невалидных
   индексах? Предложение — `0` (совпадает с начальным `av[0]` и не роняет
   миссию), но это надо утвердить.
3. Делать полноценный `HullSeriesDefinitions` сразу или ограничиться
   `FragilityByDamageClass`? Полный загрузчик снимет риск двух разных
   сортировок, но расширит срез.
4. Хранить таблицы в `ScriptFunState` или в отдельном общеигровом
   `GameConfig`? Пока в порте принят стиль `ScriptFunState`
   (`micro_module_templates`, `weapon_templates`), но чистая математика не
   должна от него зависеть.
5. Включать ли `equipment_fragility` (`SF_ItemFragility`) в первый срез?
   Формула простая и делит `ModuleFragility`, но добавляет захардкоженную
   таблицу `OwnerInfo`.
6. Нужна ли побитовая совместимость `Single`-округлений? Если да, тесты
   должны быть дифференциальными против Pascal-эталона, а не только
   «примерно равно».
7. Поддерживать ли моды `Lang.dat` (как `MergeFrom` в `GR_Main.pas:2597-2602`)
   в порте? Сейчас slice-хост грузит только `CFG/Eng/Lang.dat`; таблицы
   хрупкости унаследуют это ограничение.
