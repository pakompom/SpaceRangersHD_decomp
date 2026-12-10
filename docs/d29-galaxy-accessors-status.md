# D29 — аксессоры галактики, планеты, звезды и корабля

## Что сделано

D28 закрывал текстовую половину микро-модульной группы и оставил шесть функций,
которые упираются в `TEquipment`. D29 собирался сделать их же, но расклад показал
другое: шесть функций требуют рантайм-модель предмета, а в корпусе оставалось
128 неизвестных функций на **2352 живых вызова**, причём больше половины этих
вызовов не относилось к `TEquipment` вовсе. Поэтому D29 перескоуплен — он
закрывает аксессоры, которые не требуют ничего кроме полей состояния, а шесть
функций группы `Bonus*` уходят в **D30**.

### Перескоуп

Из D29 в D30 переехали:

| Функция | Живых вызовов | Чего не хватает |
|---|---:|---|
| `ShipSpecialBonuses` | 62 | `TShip.StatBonuses`, `GetTotalStatBonus`/`GetOwnStatBonus`/`SetStatBonus` |
| `CreateEquipmentWithSpecial` | 23 | `CreateGeneratedEquipment`, `ApplySpecialMicroModule`, `PickRandomItemTypeFromSeed` |
| `SpecialToEquipment` | 14 | `Item.SpecialModuleIndex`, `MicroModuleCandidateIndices`, `TItem.SpecialOnly` |
| `ShipImproveItems` | 16 | `Ship.ImproveRandomEquipment`, `RefreshDerivedStats`, `GetDesiredCargoFreeSpace`, `GetHull` |
| `ModuleToEquipment` | 1 | `Galaxy.SelectMicroModuleForEquipment`, `CanInstallMicroModule`, `ApplyMicroModule` |
| `ItemImprovement` | 1 | `Equipment.HasStandardStats`, `DetailImprovement` |

Все шесть читают и пишут `TEquipment`, которого у порта нет: `models::Item`
(`port/cpp/include/srhd/game/models/item.hpp`) — это save-record, а рантайм-
предмет живёт как `ScriptItemObject`/`ScriptItemClass` в
`script_fun.hpp:116-160`. D30 начинает именно с этой модели.

Взамен D29 взял четырнадцать биндингов, которым достаточно полей на `ScriptFunState`.

### Поля состояния (`script_fun.hpp`)

У порта нет объекта `TGalaxy`, поэтому поля галактики живут на `ScriptFunState`
так же, как миссионные флаги D21 (`script_fun.hpp:576-590`):

- `galaxy_tech_level` — `TGalaxy.TechLevel` (0..8);
- `pending_dock_dialogue` — `TPlayer.PendingDockDialogue`;
- `pirate_clan_count` / `pirate_count` — `TGalaxy.PirateClanCount` / `TGalaxy.PirateCount`.

Поля сущностей (`script_fun.hpp:346-355`, `:398-405`, `:440-451`):

- `ShipInfo`: `enemy_ship` (`Ship.EnemyShip`, 0 = nil), `owner`
  (`Ship.OwnerId`, по умолчанию `oiMaloc` — именно чем `TShip.Create`
  (`aShip.pas:747`) его оставляет, пока subclass-создатель или `LoadFromBuffer`
  его не перезапишет) и `speed` (`Ship.Speed`, производная от движка);
- `PlanetInfo`: `race` (`TPlanet.RaceId`) и `coalition_owned`
  (`TPlanet.IsCoalitionOwned`);
- `StarInfo`: `control_faction` (`TStar.ControlFaction`, `TStarFaction`:
  sfCoalition 0 / sfDominators 1 / sfPirates 2) и `no_come_kling`
  (`TStar.NoComeKling`).

`TStar.Planets` **не** стало полем: порт хранит связь с другой стороны, на
`PlanetInfo::star`, поэтому `StarPlanets` идёт по `ScriptFunState::planets` и
собирает планеты звезды в порядке их создания. Это тот же порядок, в котором
их добавляет галактика оригинала, и он не оставляет устаревшую запись, когда
планета переезжает к другой звезде.

### Четырнадцать биндингов (итого 164 → 178)

| Биндинг | Оригинал | Arity-проверка | Nil-поведение |
|---|---|---|---|
| `GroupShip` | `aScriptFun.pas:5073` | `High(av) < 2` | результат 0 |
| `GroupSetBad` | `:3736` | `High(av) <> 2` — нет | — |
| `ShipGetBad` | `:10148` | `High(av) < 1` | результат не трогает |
| `ShipSetBad` | `:3728` | `High(av) <> 2` | проверяет только `av[1]` |
| `ShipSpeed` | `:4013` | `High(av) <> 1` | AV-ится (порт бросает `nil ship`) |
| `ShipOwner` | `:7493` | `High(av) < 1` | отвечает `-1` |
| `GetOwner` | `:900` | `High(av) <> 1` | AV-ится (порт бросает `nil ship`) |
| `PlanetOwner` | `:8567` | `High(av) < 1` | результат не трогает |
| `PlanetRace` | `:8586` | `High(av) < 1` | результат не трогает |
| `StarOwner` | `:8358` | `High(av) < 1` | сбрасывает результат в 0 |
| `NoComeKlingToStar` | `:11156` | `High(av) < 1` | результат не трогает |
| `StarPlanets` | `:5010` | `High(av) < 1` | результат не трогает |
| `GalaxyTechLevel` | `:8810` | не проверяет ничего | — |
| `GotoGov` | `:7166` | не проверяет ничего | читает поле, пишет только при `High(av) >= 1` |

Arity-проверки перенесены один в один, включая расхождения между собой:
`ShipSpeed`/`GetOwner` требуют ровно один аргумент, `ShipSetBad`/`GroupSetBad`
ровно два, а `GroupShip`/`ShipGetBad`/`ShipOwner`/`PlanetOwner`/`PlanetRace`/
`StarOwner`/`NoComeKlingToStar`/`StarPlanets` — «не меньше». `GalaxyTechLevel`
и `GotoGov` не проверяют ничего, поэтому лишний аргумент у них просто игнорируется.

`ShipOwner` — единственный биндинг с побочным эффектом за пределами самого
корабля: `WasPirateClan`/`IsPirateClan` могут различаться только у корабля типа
`stPirate` (`aGalaxyStruct.pas:11`, таблица `ShipTypeNames` в `aConst.pas:396`),
поэтому счётчики `pirate_clan_count`/`pirate_count` двигаются, когда такой
корабль переходит между `oiPirate` и другим владельцем, и в противоположные
стороны. Корабль любого другого типа их не трогает.

### Фикс `TOwnerMask`: членство в множестве, а не побитовое И

Первая реализация `update_planet_owner_flags` (`script_fun.cpp:253-261`) брала
`(planet.owner & k_planet_owner_mask_coalition) != 0`, то есть читала `$1F` как
битовую маску. Оригинал же (`aPlanet.pas:2832-2836`):

```pascal
procedure TPlanet.UpdateOwnerFlags;
begin
  IsCoalitionOwned := OwnerId in TOwnerMask(aConst.PlanetOwnerMasks.Coalition);
end;
```

`TOwnerMask = set of 0..7` (`aGalaxyStruct.pas:334`) — это Delphi-множество, а
`PlanetOwnerMasks.Coalition = $1F` (`aConst.pas:867`) — набор битов 0..4, то есть
`oiMaloc..oiGaal`. Проверка — членство, а не `and`. Разница видна на трёх
владельцах из восьми: `oiMaloc` (0) должен быть членом, а `oiDominator` (5) и
`oiUninhabited` (6) — нет; побитовое `and` давало ровно наоборот на всех трёх.

Исправлено на `((k_planet_owner_mask_coalition >> planet.owner) & 1U) != 0` —
сдвиг маски на `owner` и проверка младшего бита, что и есть `x in set`.

### `AddPlanet` теперь зовёт `UpdateOwnerFlags`

`ScriptFunState::AddPlanet` (`script_fun.cpp:775-789`) создавал планету и не
считал флаг. Оригинал вызывает `UpdateOwnerFlags` из генератора
(`aPlanet.pas:980`, `:1339`, `:1970`), так что планета носит флаг своего
владельца с рождения. Для `oiUninhabited` (6) флаг равен false — тем же
исправленным тестом членства.

### Слот результата: вопрос движка закрыт, изменений не требует

D28 завёл запись аргумента билтинга обратно в `av[0]`, и оставался вопрос:
оригинал пишет в `Arguments[0]`, который является **перезиспользуемым** слотом
`Dest.Value`. Не остаётся ли там значение от предыдущего вызова?

`EC_Expression.pas:4531-4535`:

```pascal
SetLength(Arguments, Instruction.OperandCount - 1);
Arguments[0] := Dest.Value;
Dest.Value.ResetKind(vkEmpty);
```

`ResetKind` (`:1077-1102`) обнуляет всё — `Kind := vkEmpty`, `IntValue := 0`,
`DwordValue := 0`, `FloatValue := 0`, `StringValue := ''` и все ссылки. А
`GetInt`/`GetDword` на `vkEmpty` отвечают 0 (`:1166-1176`, `:1188-1198`). То есть
«залипшего» результата нет, и порт со своим `arguments.push_back(Value::empty())`
(`src/script/expression.cpp:721`) ведёт себя так же. Изменений в движке не
требуется — это записано здесь, чтобы вопрос не открывался заново.

## Что показал прогон

- Биндингов `script fun`: 164 → **178**.
- Неизвестных функций по всему корпусу: 128 → **115**. Закрытые четырнадцать
  несли **913 живых вызовов** (сумма по неизвестным 2352 → 1439):
  `ShipGetBad` 157, `GalaxyTechLevel` 135, `PlanetRace` 85, `PlanetOwner` 80,
  `NoComeKlingToStar` 80, `GotoGov` 80, `StarPlanets` 68, `GroupShip` 66,
  `StarOwner` 66, `ShipOwner` 71, `ShipSetBad` 15, `ShipSpeed` 9, `GetOwner` 1
  и **`GroupSetBad` 0**.
- `GroupSetBad` не вызывается ни одним контейнером корпуса — ни живым, ни в
  комментарии. Он перенесён парой к `ShipGetBad` (157 вызовов) и покрыт только
  тестом; на поставочных данных это мёртвый код.
- **Все 913 вызовов живут в `PC_*.scr`** — ни один из семи миссионных
  `MS_*.scr` не вызывает ни одного из четырнадцати. Поэтому строка прогона
  миссий не сдвинулась: `mission scripts: files 7 ok 7 failed 0 stars 11
  states 15/22 codes 424/461 tips 6 sounds 2 dialog 536 calls 119`.
- По префиксам после D29: `MS_*` — 7 контейнеров, 0 функция и 24 неизвестные
  переменные; `PC_*` — 32 контейнера, 115 функция и 86 переменных; `TEST.SCR` —
  1 контейнер, 0 функция и 1 переменная. Переменные не изменились: D29 не
  добавляет ни одной.
- Остаток неизвестных по убыванию живых вызовов: `Dist` 83,
  `ShipSpecialBonuses` 62, `StarNearbyStars` 51, `RaisePirateRank` 45,
  `GalaxyStars` 44, `ShipSkill` 41, `GameDateTxtByTurn` 35, `TruceBetweenShips`
  32, `OrderMove` 31, `FindPlanetByAdvancement` 30, `DeleteTags`/`FindPlanet`/
  `ShipIsTakeoff` по 28, `OrderTakeOff`/`MakeShipEnterStar` по 27,
  `BuildListOfQuestPossibleLocations` 26, `StarHoles` 24,
  `ShipFreeFlight`/`CreateEquipmentWithSpecial` по 23, `ShipFreeSpace` 22. Из
  них шесть — это D30.
- `verify_vita_run.py --data-root` → `PASS`, `errors: []`.

## Проверка

- Host Release: `ctest` **38/38**, сборка без предупреждений.
- ASan/Debug: `ctest` **38/38**.
- Сборка Vita (`vita.toolchain.cmake` + `psp2cgc`): без ошибок и предупреждений.
- Vita3K `v0.2.1 4377-685b80a6`, установленный
  `.local/vita-test/srhd_vita_slice.vpk`: 60 кадров, `exited cleanly`, `PASS`.
- perf этого прогона: load **999 343** мкс, из них конфигурация **456 016** мкс,
  decode 3 205 мкс, frame p50/p95 **16 666/16 749** мкс, cpu p50/p95
  1 059/3 270 мкс, gpu p50/p95 1 044/3 247 мкс, heap used/peak
  **383 544 / 387 216** байт.
- **Пик heap идентичен D28 (387 216 байт)** — блок слайса не оставил ни байта:
  четырнадцать биндингов читают и пишут поля, которые в состоянии уже лежат.
  `load_us` не вырос (999 343 против 1 202 341 мкс на D28 — разброс прогонов
  больше прироста).
- Комплект: VPK 952 215 B,
  `4e534e00de09c23b9bb3fe2b725d21b6a4da9108f0e9b64881478106df35dd58`; ZIP не
  изменился — 208 089 467 B,
  `34c3fa65f3dda3a3e7692ef21ba299913d1d0471ca2c43f7526f42973a1a36dc`.

### Слайс

`tools/srhd_vita_slice.cpp` после блока `building reward list` исполняет форму,
что в корпусе: два корабля в одной группе, одна планета на одной звезде, и печатает
результат всех читательских биндингов:

```
reading galaxy accessors
galaxy accessors: group 1 2 bad 1 speed 42 owner 0 planet 1 race 0 faction 0 nokling 0 planets 1 tech 7
```

`tools/verify_vita_run.py` получил `GALAXY_MARKER`/`GALAXY_SUMMARY` между
`REWARD_SUMMARY` и `running game script`.

### Тесты

`port/cpp/tests/game/script_fun/script_fun_tests.cpp`:

- `test_galaxy_accessor_builtins()` (:1539) — все четырнадцать биндингов:
  порядок и граница группы, очистка врага нулевым дескриптором, nil-пути
  (`ShipGetBad`/`StarPlanets`/`NoComeKlingToStar` не трогают результат,
  `ShipOwner` отвечает -1, `StarOwner` отвечает 0), запись и чтение обратно,
  флаг коалиции через три планеты `maloc`/`dominator`/`uninhabited` и счётчики
  пиратского клана отдельным `ScriptFunState` с возвратом обоих счётчиков на
  место.
- `test_galaxy_accessor_errors()` (:1730) — восемь arity-ошибок плюс толерантность
  `GotoGov` (пустой вызов ничего не пишет, лишний аргумент игнорируется, чтение
  раньше записи) и `GalaxyTechLevel`.

Регистрируются в `main()` (:3619-3620) сразу после
`test_galaxy_lookup_builtins()`.

## Известные расхождения и что дальше

- `ShipSpeed` и `GetOwner` в оригинале разыменовывают аргумент без проверки на
  nil, то есть на пустом корабле падают по AV. Порт бросает `nil ship` —
  наблюдаемо то же (ошибка скрипта), но не тот же сигнал.
- `GroupShip`/`GroupSetBad` в оригинале идут по `CurrentScript.Ships` и
  считают привязки с совпадающим `GroupIndex`. Порт хранит одну группу на корабль
  (`ShipInfo::group`, пишет `AddShip` и `SetGroupShip`) — так же, как их уже
  читают `GroupCount` и `CountIn`. Порядок обхода совпадает (порядок создания),
  но «группа» здесь не привязка к скрипту: корабль, добавленный в группу
  контейнера, попадёт в ответ и кораблю из другого контейнера с тем же номером
  группы.
- `StarPlanets` возвращает дескрипторы планет, а не индексы: порт собирает их
  сам из `PlanetInfo::star`.
- `PlanetInfo::coalition_owned` пока **никем не читается** — только
  поддерживается. Тесты проверяют поле напрямую; биндинг-потребитель появится,
  когда будет перенесён `SF_PlanetOwnerMasks`-семейство.
- `ShipOwner` двигает `pirate_clan_count`/`pirate_count`, но ни один перенесённый
  биндинг их пока не читает — observable-часть этой книги, счётчики, оставлены
  под биндинги клана.
- `GalaxyTechLevel` только читает: оригинал пересчитывает его в
  `RefreshTechLevel` (`aGalaxy.pas:8273`) по ходу хода, а у порта нет
  симуляции хода, поэтому скрипт читает то, что оставило состояние сохранения.
- `PlanetRace` и `ShipInfo::speed` тоже только чтение-запись: в порту ничего их
  не пересчитывает (`RefreshDerivedStats` не портирован).
- Дальше по плану — **D30**: шесть оставшихся функций группы `Bonus*` и
  рантайм-модель `TItem`/`TEquipment` (`StatBonuses` +
  `GetTotalStatBonus`/`GetOwnStatBonus`/`SetStatBonus`,
  `CreateGeneratedEquipment`, `ApplySpecialMicroModule`,
  `CreateDefaultItemByType`, `AllowedItemTypes`,
  `PickRandomItemTypeFromSeed`, `SpecialModuleIndex`,
  `MicroModuleCandidateIndices`, `DetailImprovement`, `HasStandardStats`,
  `Improve`, `GetHull`, `Inventory`, `Artefacts`, `SizePercent`/`CostPercent`).
  Параллельно по убыванию живых вызовов остаются функции `Dist` 83,
  `StarNearbyStars` 51, `RaisePirateRank` 45, `GalaxyStars` 44, `ShipSkill` 41,
  `GameDateTxtByTurn` 35 и `TruceBetweenShips` 32, а среди неизвестных
  переменных — `CurShip` 965, `array_quest_statuses` 124, `khan_counter` 120 и
  `reward_eq_size` 100.
> **Пометка после D30.** D30 закрыл пять из этих шести функций
> (`ShipSpecialBonuses`, `CreateEquipmentWithSpecial`, `SpecialToEquipment`,
> `ModuleToEquipment`, `ItemImprovement`); `ShipImproveItems` переехал в D31
> вместе с `GenerateAndApplyMicroModule`/`EvaluateItem`/
> `SelectMicroModuleForEquipment`. См. `docs/d30-equipment-status.md`.
