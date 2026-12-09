# D24 — слой предметов: `TItem`, создатели и читатели `SF_Item*`

## Что сделано

### Модель: физический `TItem` и его привязка `TScriptItem`

В оригинале два разных объекта, и их путали бы в одну структуру:

- `TItem` (`source/game/aItem.pas`) — физический предмет, который возвращают
  `CreateGoods`/`CreateHull`/`CreateEquipment`/…;
- `TScriptItem` (`source/script/aScript.pas`) — привязка миссионного предмета
  (`Name`, `LocationVarName`, `DefinitionKind`, `ConfigName`, `Item`), которую
  создают `UselessItemCreate` и объявленные переменные контейнера.

Порт развёл их явно:

- `ScriptObjectKind::kPhysicalItem` — новый вид в общем пространстве хендлов,
  так что `Name`/`ShortName`/`Id`/`ObjectAt` работают с предметом так же, как
  с кораблём или планетой, без отдельного разбора хендла;
- `ScriptItemObject` (`script_fun.hpp`) — запись физического предмета: класс,
  `TItemType`, конфигурационное имя, `script_item`, владелец, под расой,
  вес, стоимость, уровень, количество, `natural` (`TGoods.NaturalFlag`),
  параметры корпуса (`hull_points`, `hull_type`, `hull_series`),
  `micro_module_index`, `satellite_type`, три скорости разведки спутника,
  `destroy_flag`, `pirate_built`, `broken`, `freed`;
- `ScriptItemInfo::item` — обратная ссылка `TScriptItem.Item`, которая появится
  у привязки только с `LinkItemToScript` (D25);
- `ScriptFunState::item_objects` + `AddItemObject(...)` + `ItemObjectFor(...)`
  (не-константная и константная): `id` — 1-based индекс, хендл — индекс в
  `objects`, а `freed`-запись продолжает разрешаться, как висячий указатель
  оригинала.

Иерархия классов воспроизведена предикатами, а не виртуальной таблицей:
`ScriptItemClass` хранит самый производный класс, а `item_is_goods` /
`item_is_countable` / `item_is_equipment` / `item_is_artefact` /
`item_is_weapon` отвечают на вопросы Delphi-`is`. Ключевой факт из
`aItem.pas`: **`TGoods` — единственный** потомок `TItem`, который не идёт
через `TEquipment`, поэтому `Item is TEquipment` истинно для всех создаваемых
классов, кроме товаров. Отсюда `ItemSubrace` и `ItemIsBroken` отвечают и для
счётных (`TCountableItem`/`TProtoplasm`), и для миссионных (`TUselessItem`)
предметов — ровно как в оригинале.

Дополнены константы `TItemType` (`source/game/aConst.pas`): границы товаров
0..7, артефакты 8..41, `t_Hull` 42, оборудование 43..49, оружие 50..67,
`t_CustomWeapon` 68, `t_Protoplasm` 69, `t_UselessItem` 70, `t_MicroModule` 71,
`t_Cistern` 72, `t_Satellite` 73, **`t_TreasureMap` 74**,
`t_UselessCountableItem` 75; владельцы `oiDominator` 5 и `oiUninhabited` 6.

### Двадцать биндингов (итого 127)

Создатели — каждый добавляет ровно одну запись и отдаёт её хендл:

- `CreateGoods(kind, quantity[, natural])` — `TGoods.Init`: `Quantity` и
  `Weight` равны количеству, цена через `GoodsMarket[Kind].AveragePrice`
  (таблица из D19 лежит в `ScriptFunState::goods_market`), третий аргумент —
  `NaturalFlag`.
- `CreateHull(hull_type, capacity, level, owner[, series, pirate_built])` —
  `THull.Init`: `Weight = Capacity`, `HullPoints = Weight`. Броня и стоимость
  приходят из таблиц корпуса/оборудования, которых у порта нет, поэтому
  остаются нулём; `series` сохраняется, но пересчёта не делает.
- `CreateEquipment(kind, weight, level, owner)` — `t_Cistern` идёт своей веткой
  (`TCistern.Init`), остальные через `CreateGeneratedEquipment`: уровень
  зажимается в 1..8, строятся только типы 42..68. Для `t_CustomWeapon`
  оригинал попадает в `CreateItemByType`, но никогда не доходит до `Init`
  (ветка case заканчивается `Exception.Create`, который не бросает), поэтому
  порт отдаёт запись с дефолтными весом/уровнем/владельцем — как утекающий
  экземпляр оригинала.
- `CreateCustomWeapon(name, weight, level, owner)` — `InitCustom` уровень
  **не** зажимает, в отличие от `CreateGeneratedEquipment`; строка
  `WeaponInfos` по имени отсутствует, имя сохраняется как конфигурационное.
- `CreateCustomArt(name, weight, cost, owner)` — `TArtefactCustom` со
  значениями как переданы.
- `CreateArt(kind, owner)` — `CreateConfiguredArtefactByItemType`: только типы
  10..41, вес = `GetAverageItemSize`. Надбавка веса/стоимости из
  `TArtefact.Init` (по типовым масштабам и потоку случайных чисел галактики)
  не воспроизводится, стоимость остаётся нулевой.
- `CreateMM(index)` — `TMicroModule.Init`: индекс сохраняется 1-based,
  `Weight = 1`, владелец `oiUninhabited`; стоимость из `MicroModuleTemplates`
  отсутствует, поэтому ноль.
- `CreateNodes(count[, series, drop])` — `TProtoplasm.Init`: счётная стопка с
  единицей размера, цена 10 за узел, владельцы-Dominators, `broken` с рождения.
- `CreateCustomCountableItem(name[, count, drop])` — `TCountableItem.Init` с
  единицей размера, поэтому `Weight` и `Cost` равны количеству.
- `CreateZond(kind, owner[, water, land, hill])` — `TSatellite.InitGenerated`;
  тип спутника хранится в `satellite_type` (это `SatelliteTypeId`, а не
  `DominatorSeries`), скорости разведки пишутся как переданы — все вызовы
  корпуса именно такие (`CreateZond(4, 4, 3, 3, 3)`).
- `CreateQuestItem(name[, owner])` — `TUselessItem.Init`; вес и стоимость из
  конфигурационного блока, которого нет, владелец по умолчанию
  `oiUninhabited`, отрицательный второй аргумент его не меняет.
- `FreeItem(item)` — `TItem.Free`: снимает привязку `TScriptItem` и помечает
  запись, хендл продолжает разрешаться, но все читатели считают предмет nil.

Читатели и сеттеры (все принимают и физический хендл, и хендл `TScriptItem` —
`resolve_item` разворачивает `ScriptItemInfo::item`):

- `ItemType(item)` — `Ord(Item.ItemType)`, 0 для nil;
- `ItemOwner(item[, owner])` — `OwnerId`, отвечает текущим и пишет новый;
- `ItemSubrace(item[, series])` — `TEquipment.DominatorSeries`; оригинал делает
  raw-каст в `TEquipment`, поэтому для товара читает за конец объекта, а порт
  для товара отвечает 0;
- `ItemCost(item[, cost])` — `Cost`, отвечает и пишет;
- `ItemSize(item[, size|'Count'])` — `Weight`, либо количество стопки для
  товара/счётного предмета по строке `'Count'`; сеттер пересчитывает `Cost` в
  той же пропорции, а для товара применяет **удвоенный** рескейл оригинала
  (`SF_ItemSize` считает его дважды: по `StackCount` и ещё раз по `Weight`);
- `ItemFullName(item)` — `TItem.GetDisplayName`: все переопределения читают
  локализованный текстовый ключ, поэтому единственный доступный имя —
  конфигурационное (`ConfigBlockName`), иначе пустая строка;
- `ItemDestroy(item[, flag])` — `TItem.DestroyFlag`, отвечает и пишет;
- `ItemIsBroken(item)` — `TEquipment.BrokenFlag` (покрывает и `TArtefact`).

### Тесты

`test_item_builtins` в `script_fun_tests.cpp`:

- шестнадцать создателей подряд — по одной записи на каждый и хендлы в порядке
  вызова;
- поля записи: цена товаров по строкам рынка (500 для `t_Arms`×5, 120 для
  `t_Medicine`×3, 0 для kinds без строки), `Weight = Quantity`, параметры
  корпуса, ветка `t_Cistern`, nil-ветки (`CreateEquipment(0)`,
  `CreateEquipment(69)`, `CreateArt(0)`) и `t_CustomWeapon` без `Init`;
- читатели: `ItemType`/`ItemOwner`/`ItemCost`/`ItemSize` (вес и `'Count'` для
  товара и для счётного предмета), `ItemSubrace` (счётный против товара),
  `ItemIsBroken`, `ItemFullName` (конфигурационное имя и пустая строка),
  `ItemDestroy`;
- сеттеры отвечают прежним значением и пишут новое;
- двойной рескейл `ItemSize(2, 10)` доводит стоимость до 2 800;
- разворот `TScriptItem` через `state.ItemFor(binding)->item = food`;
- `FreeItem`: предмет читается как nil, запись привязки очищается, хендл
  остаётся валидным;
- ошибки на недостающий аргумент и порядок вызовов в `state.calls`.

## Что показал прогон

- Биндингов `script fun`: 107 → **127**.
- Неизвестных функций по всему корпусу: 171 → **155**. Остаток — в основном
  `AddItemToShip` 111, `GetItemFromShip` 68, `ShipItems` 41, `ItemIn` 24,
  `CreateEquipmentWithSpecial` 23, `LinkItemToScript` 16, `HullHP` 11, …
- По `MS_*` неизвестных функций по-прежнему **0**, 24 неизвестные переменные.
- Раскладка корпуса по предметной группе (счётчик вызовов по всем 40
  контейнерам): 490 вызовов на закрытые здесь 20 функций, и **все они в
  `PC_*`** — в `MS_*` предметная группа не встречается ни разу. Четыре
  создателя (`CreateCustomWeapon`, `CreateCustomArt`, `CreateNodes`,
  `CreateCustomCountableItem`) корпусом не вызываются вовсе, но портированы
  для полноты `aScriptFun.pas`.
- Прогон миссий на Vita3K не изменился, и это ожидаемо по той же причине, что
  и в D23: слайс исполняет только `MS_*`. Строка та же:
  `mission scripts: files 7 ok 7 failed 0 stars 11 states 15/22 codes 424/461
  tips 6 sounds 2 dialog 536 calls 119`.
- `verify_vita_run.py --data-root .local/vita-test` → `PASS`, `errors: []`.

## Проверка

- Host Release: `ctest` 37/37, сборка без предупреждений.
- ASan/Debug: `ctest` 37/37, утечек и переполнений нет.
- Сборка Vita (`vita.toolchain.cmake` + `psp2cgc`): без ошибок и
  предупреждений.
- Vita3K `v0.2.1 4377-685b80a6`, установленный
  `.local/vita-test/srhd_vita_slice.vpk`: 60 кадров, `exited cleanly`, `PASS`.
- perf этого прогона: load 527 941 мкс, decode 3 348 мкс, frame p50/p95
  16 663/16 737 мкс, cpu p50/p95 880/3 300 мкс, gpu p50/p95 856/3 286 мкс,
  heap peak 145 320 байт. Профиль тот же, что в D23: двадцать новых биндингов
  в миссиях не вызываются.
- Комплект: VPK 867 643 B,
  `1b04c872668d454a32492dd624fb454da2865d98c9c4cda918d1148a87687dde`; ZIP
  207 222 330 B,
  `ec4e589918ecf1c12ec26116fa1d36fcc5ed24eb0f06c6c0081994ed0b353764`
  (данные не менялись, хеш тот же, что в D20…D23).

## Известные расхождения и что дальше

- Таблиц, которых у порта нет, и потому нулевые значения: броня и стоимость
  корпуса (`HullSeriesDefinitions`), стоимость микромодулей
  (`MicroModuleTemplates`), надбавка веса/стоимости `TArtefact.Init`, вес и
  стоимость `TUselessItem` и единица размера счётного предмета
  (конфигурационные блоки). Всё это перечислено в комментариях у биндингов.
- `ItemTypeNames[0..75]` намеренно не копируется: `ItemFullName` отвечает
  конфигурационное имя или пустую строку. `GetDisplayName` — та же дыра, и
  `SF_Name`/`SF_ShortName` для `TScriptItem` отвечают `Item.GetDisplayName`
  либо `'NameError'`, тогда как порт отвечает именем самой привязки; честная
  развязка появится с `LinkItemToScript` в D25.
- `SF_ItemSubrace` для товара в оригинале читает за конец объекта; порт
  отвечает 0.
- `CreateGoods`/`CreateEquipment`/прочие создатели не проверяют аргументы на
  границы, как и оригинал: невидимый `t_CustomWeapon` — не баг порта, а его
  копия.
- Дальше по плану — D25, контейнеры и раскладка предметов: `AddItemToShip` 112,
  `GetItemFromShip` 68, `ShipItems` 41, `ItemIn` 24,
  `CreateEquipmentWithSpecial` 23, `BuildListOfMMByPriority` 22,
  `ReleaseItemFromScript` 22, `FindItemInShip` 20, `AddItemToStorage` 18,
  `ShipImproveItems` 16, `LinkItemToScript` 16, `SpecialToEquipment` 14,
  `GoodsAdd` 13, `NoDropItem` 12, `HullHP` 11.