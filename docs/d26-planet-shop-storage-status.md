# D26 — планета, магазин, хранилище и состояние предмета

## Что сделано

### Модель: три контейнера и флаги предмета

В D25 у порта были списки корабельного трюма. Скрипты двигают предметы ещё и
через несколько мест, которых у `ScriptFunState` не было:

- `PlanetInfo::surface_items` — `TPlanet.SurfaceLootEntries`. Оригинал хранит
  там запись вместе с тайлом, на котором лёг предмет: `AddSurfaceLootEntry`
  (`source/game/aPlanet.pas:3564`) рисует его из случайного состояния планеты, а
  `NormalizeSurfaceLootEntries` (:3467) пересортировывает записи и разводит
  совпавшие по сетке 14×7. Порт ни тайла, ни сетки не моделирует, поэтому
  список держит хендлы в порядке вставки, и читает его только
  `GetItemFromPlanet`.
- `PlanetInfo::equipment_shop` и `ShipInfo::equipment_shop` —
  `TPlanet.EquipmentShop` и `TRuins.EquipmentShop`. Один хелпер
  `shop_items(state, value)` отдаёт список магазина планеты или станции и
  `nullptr` для всего остального. Он читает запись объекта первым и только
  потом откатывается к конвенции «число = id внутри вида», которая жила в
  `resolve_*` до D22: `resolve_planet`/`resolve_ship` читают
  зарегистрированный хендл чужого вида как id вида, если число достаточно
  мало, и для проверки класса это неверно.
- `ScriptFunState::storage` — `TPlayer.StorageEntries`, каждая запись
  `StorageEntry{item, location}`: предмет и хендл места, где его оставили.
  Третий аргумент `AddItemToPlayerStorage` (слот хранилища) не моделируется —
  его не читает ни один перенесённый биндинг — и `RefreshStorageBubbles`,
  которая перерисовывает пузыри хранилища, портированной пары не имеет.
- `StarInfo::moving_items` + `MovingDropItem` — `TStar.MovingDropItems`:
  предмет, идущий из корабля в точку системы. Единственный его читатель —
  `StopMovingItem`, который ни один скрипт корпуса не вызывает и который порт
  не переносит, поэтому запись остаётся в списке навсегда.
- `ScriptItemObject` получил три поля состояния предмета: `no_drop_flag`
  (`TItem.NoDropFlag`), `equipped_flag` (`TEquipment.EquippedFlag`) и
  `assigned_slot` (`AssignedSlotData`). Таблицы слотов корабля у порта нет,
  поэтому `AddItemToShip` поднимает флаг экипировки для установленного корпуса,
  а `GetItemFromShip` снимает — больше флаг никто не двигает.

### Слияние: `CanMerge`/`Merge` по найденным телам

До D25 правило `countable_can_merge` было выведено из мест вызова, потому что
тел `CanMerge` в референсе не было. Тела нашлись, и хелперы приведены к ним:

- `TCountableItem.CanMerge` (`source/game/aItem.pas` `$745E2C`): обе записи
  счётные, это **разные** записи (`Self <> Other`), равный `TItemType`, равный
  `DominatorSeries` когда обе — `TProtoplasm`, и равное конфигурационное имя.
  Отсутствовавшие две последние проверки — разные записи и серия у протоплазмы —
  теперь есть; именно из-за них `CreateNodes(5, 1)` и `CreateNodes(5, 2)`
  (второй аргумент — `TDominatorSeries`, `SF_CreateNodes` `$639AC4` присваивает
  его **после** `Init`) больше не сливаются в одну стопку.
- `TCountableItem.Merge` (`$745EA8`): другая стопка не трогается,
  `Inc(StackCount, Other.StackCount)`, `Weight := GetUnitSize * StackCount`,
  `Inc(Cost, Other.Cost)`.
- `TCountableItem.GetUnitSize` (`$745A70`) читает
  `Items.CustomCountables.<Name>.UnitSize` из языковой конфигурации и отвечает
  **1**, если конфигурации нет. Порт конфигурацию не читает, поэтому единица
  размера — единственное значение, и `Weight = Quantity` верен (это же правило
  уже записано в D25).
- `TCountableItem.Init` (`$745564`) ставит `Cost := Count`, а `TProtoplasm.Init`
  — `Cost := Count * 10`. Отсюда `destination.cost += source.cost` в
  `countable_merge` эквивалентно прежнему `cost = quantity * 10` для
  протоплазмы и корректно для остальных счётных предметов: у двух стопок Rock
  по 4 и 2 единицы сумма стоимости равна 6.
- `TCountableItem.Split` (`$745B68`) **не** портирован:
  `Result.Cost := Max(1, Round(Cost / StackCount * SplitCount))`,
  `Cost := Max(1, Cost - Result.Cost)`, затем копия `OwnerId`,
  `DominatorSeries`, `CustomFaction` и разбор `TScriptItem`. Порт дробит
  стопку только в `GetNodesFromShip`, где цена пересчитывается прямо
  (`10 * quantity` для протоплазмы).

Отдельный хелпер `goods_merge` — это слияние из `SF_AddItemToStorage`, а не
`CanMerge`: там совпадения `TItemType` достаточно, конфигурационное имя роли не
играет, а вес и стоимость просто складываются.

### Пятнадцать биндингов (итого 152)

Контейнеры:

- `AddItemToPlanet(planet, item)` — `AddSurfaceLootEntry`, всегда 1; 0 для
  nil-планеты или nil-предмета.
- `GetItemFromPlanet(planet, index)` — отдаёт запись и **удаляет** её
  (`Dispose(Entry)`); 0 за концом списка и для nil-планеты.
- `AddItemToShop(shop, item)` — `EquipmentShop.Add`, 1 после вставки.
- `GetItemFromShop(shop, index|item)` — запись по индексу или по предмету,
  удалённая из списка; дискриминатор тот же, что у `GetItemFromShip`.
- `ShopItems(shop[, index])` — количество в магазине либо хендл по индексу и 0
  за концом. Nil-магазин и объект «не магазин/не станция» бросают, как два
  `Exception.Create` оригинала.
- `AddItemToStorage(location, item)` — слияние: стопка goods одного `ItemType`
  вливается в запись того же места (`goods_merge`), счётная — в запись, которая
  проходит `countable_can_merge` (`countable_merge`), остальное становится
  новой записью. Последняя ветка оригинала дополнительно проверяет
  `Location <> nil`, поэтому nil-место не хранит ничего.
- `GetItemFromStorage(index)` — отдаёт запись и закрывает образующуюся дыру
  (`TList.Delete`).
- `FindItemInStorage(item)` — позиция в хранилище, иначе -1.

Груз и товары:

- `ShipGoods(ship, kind, quantity[, cost])` — корректировка ячейки груза;
  количество упирается в пустую ячейку (`Inc(Count, -Count)`), стоимость по
  умолчанию — рыночная средняя цена покупки и средняя цена **текущей** ячейки
  при продаже. Результат оригинал не пишет, поэтому порт оставляет `av[0]`
  пустым, как и любая встроенная функция, которая только ставит состояние.
- `GoodsAdd(obj, kind, delta)` — `Inc(Count, delta)` в `TPlanet.Goods`,
  `TRuins.ShopGoods` (у порта `ShipInfo::is_ruins`) или `TShip.CargoGoods`, и
  новый счёт — результат. Любой другой объект результат не трогает.

Состояние предмета:

- `HullHP(hull|ship[, value])` — очки корпуса предмета или установленного
  корпуса корабля, и сеттер второй формы. Текстовые ключи — `UpTo`, `DownTo`,
  `To`, `Plus`, `Minus`, каждый с процентом **от веса корпуса**; неизвестный
  ключ бросает. Реакция «корпус уничтожен» ported-пары не имеет, поэтому
  двигаются только очки.
- `NoDropItem(item[, flag])` — запрос `TItem.NoDropFlag`, затем его запись.
- `ItemIsInUse(item[, ship[, flag[, slot]]])` — `AssignedSlotData + 1` при
  поднятом флаге экипировки. Форма из трёх аргументов экипирует без указания
  слота: оригинал проверяет `High(av) > 2`, то есть трёхаргументная форма уже
  попадает в сеттер. В порту сеттер поднимает/опускает флаг и запоминает слот;
  `Ship.EquipItem`, `UnequipSlot` и два `Refresh` не двигают ничего.
- `GetNodesFromShip(ship[, remaining[, series]])` — считает стопки протоплазмы
  в трюме и, когда запрошен остаток, вынимает из них узлы, дробя переполненную
  стопку. Обход трюма идёт **с конца**, как в оригинале, — именно это делает
  удаление записи во время подсчёта безопасным. Аргумент серии ограничивает и
  подсчёт, и выемку одной серией доминатора. Результат — оставшиеся узлы при
  положительном запрошенном количестве и всего найденного иначе.
- `DropItemInSystem(star, item, x, y[, dx, dy])` — форма из пяти аргументов
  кладёт предмет в `Star.Items`, где его никто не двигает; форма из шести —
  заводит запись движения к точке и отвечает её индексом. Фильм-объекты и
  позиция, которую оригинал штампует на предмете, портированной пары не имеют.

Помимо новых биндингов `ItemIn` получил ветки планеты
(`PlanetInfo::equipment_shop`) и звезды (`StarInfo::items`) — D25 отвечала 0 для
обоих, потому что класть туда предметы было некому.

### Тесты

`test_planet_shop_storage` в `script_fun_tests.cpp`:

- `AddItemToPlanet` на планету, на nil-планету и на nil-предмет;
  `GetItemFromPlanet` по порядку, 0 после опустошения поверхности;
- `ShopItems`/`AddItemToShop`/`GetItemFromShop`: пустой магазин, два предмета,
  чтение по индексу, 0 за концом, удаление по индексу и по хендлу;
  `ItemIn(relic, planet)` против `ItemIn(rock, planet)`;
- `GoodsAdd` на две планеты (независимые слоты), на станцию (`ShopGoods`) и на
  корабль (`CargoGoods`), nil-объект, и то, что `GoodsAdd` не трогает магазин;
- `ShipGoods`: покупка по рыночной цене, продажа трёх единиц, зажим снятия на
  пустом трюме и итоговый `total_cost`;
- хранилище: слияние двух стопок еды (8 единиц, стоимость 240), слияние двух
  стопок Rock (6), отдельная запись для `Ore`, отдельная запись для `Med`;
  `FindItemInStorage`, `GetItemFromStorage` с закрытием дыры и 0 за концом;
  протоплазма **другой** серии остаётся живой — это и есть новая проверка
  `DominatorSeries` в `CanMerge`;
- nil-место во второй ветке `AddItemToStorage` ничего не хранит;
- исключение на nil-магазин, на «не магазин», на неверную арность, на
  индекс товара вне диапазона, и счётчики в `state.calls`.

`test_item_state_builtins`:

- `HullHP`: чтение очков предмета, запись числом, ответ **до** записи;
  `UpTo`/`UpTo` с меньшим значением, `DownTo`, `To40` (40% от веса 250 = 100
  очков), `Plus` с отсечкой по весу, `Minus`, повторный `UpTo`; nil-объект,
  объект не корпус, и `HullHP(ship)` до/после `AddItemToShip` — вместе с
  поднятым `equipped_flag`;
- `NoDropItem`: опрос, запись, стирание, nil;
- `ItemIsInUse`: не-оборудование, nil, экипированный и необорудованный
  предмет, ответ сеттера **до** экипировки и `assigned_slot + 1` после
  трёхаргументной формы;
- `GetNodesFromShip`: подсчёт всех узлов, запрос, опустошающий стопку,
  частичный запрос, счёт и цена оставшейся стопки, аргумент серии, запрос,
  который нечем обслужить (ответ — весь запрос), и итоговый остаток;
- `DropItemInSystem`: короткая форма оставляет результат пустым и кладёт
  предмет в `Star.Items`, nil-звезда, две длинные формы с индексами 0 и 1 и
  сохранённой точкой назначения, `ItemIn` для лежашего и для движущегося;
- исключение на арность `HullHP`, неизвестный ключ, nil-корабль у `ShipGoods`
  и `GetNodesFromShip`, арность `DropItemInSystem`.

## Что показал прогон

- Биндингов `script fun`: 137 → **152**.
- Неизвестных функций по всему корпусу: 145 → **134**. Пятнадцать закрытых
  здесь функций несли 76 вызовов: `AddItemToStorage` 18, `GoodsAdd` 13,
  `NoDropItem` 12, `HullHP` 11, `AddItemToPlanet` 8, `GetNodesFromShip` 4,
  `ItemIsInUse` 3, `ShipGoods` 3, `DropItemInSystem` 2, `AddItemToShop` 1,
  `ShopItems` 1.
- Три функции группы в корпусе не вызываются вовсе — `GetItemFromShop`,
  `GetItemFromStorage` и `FindItemInStorage` — они перенесены как companions,
  чтобы набор биндингов совпадал с оригиналом. `StopMovingItem` не перенесён:
  он единственный читатель `moving_items`, а шага движения у порта нет.
- По префиксам: `MS_*` — **0** неизвестных функций, 24 неизвестные переменные;
  `PC_*` — 134 функции, 86 переменных; `TEST.SCR` — 0 функции, 1 переменная.
- Прогон миссий на Vita3K не изменился, и это ожидаемо по той же причине, что
  в D23, D24 и D25: слайс исполняет только `MS_*`, а контейнерная и
  предметно-состоянийная группы живут в `PC_*`. Строка та же:
  `mission scripts: files 7 ok 7 failed 0 stars 11 states 15/22 codes 424/461
  tips 6 sounds 2 dialog 536 calls 119`.
- `verify_vita_run.py --data-root .local/vita-test` → `PASS`, `errors: []`.

## Проверка

- Host Release: `ctest` 37/37, сборка без предупреждений.
- ASan/Debug: `ctest` 37/37, утечек и переполнений нет.
- Сборка Vita (`vita.toolchain.cmake` + `psp2cgc`): без ошибок.
- Vita3K `v0.2.1 4377-685b80a6`, установленный
  `.local/vita-test/srhd_vita_slice.vpk`: 60 кадров, `exited cleanly`, `PASS`,
  ноль `Error.Script` в логе.
- perf этого прогона: load 559 895 мкс, decode 5 086 мкс, frame p50/p95
  **16 661/16 796** мкс, cpu p50/p95 1 244/4 012 мкс, gpu p50/p95 1 213/3 991
  мкс, heap peak 145 360 байт. Против D25 (16 670/16 824 мкс) регрессии нет —
  пятнадцать биндингов в миссиях не вызываются, а модель стала только
  шире.
- Комплект: VPK 885 424 B,
  `fc6c17885e6e2a89abcde2421c705ede20ea85a7458e735c464d3944065c7f13`; ZIP
  207 222 330 B,
  `ec4e589918ecf1c12ec26116fa1d36fcc5ed24eb0f06c6c0081994ed0b353764`
  (данные не менялись, хеш тот же, что в D20…D25).

## Известные расхождения и что дальше

- `TemporaryShopSlots` у порта нет, поэтому `ShopItems` и `ItemIn(item,
  planet)` отвечают по **постоянному** списку `EquipmentShop`, тогда как
  оригинал при `GetPlayer.CurrentPlanet = Shop` или `DockedTo = Shop` считает
  временные слоты магазина.
- Сетка 14×7 поверхности и тайл loot-записи не моделируются: `AddItemToPlanet`
  кладёт в конец списка, а `GetItemFromPlanet` берёт по порядку вставки, а не по
  тайлам.
- Таблица слотов оборудования не моделируется: `ItemIsInUse` хранит только флаг
  и номер слота, `AddItemToShip`/`GetItemFromShip` поднимают и опускают флаг.
- Реакция на уничтожение корпуса в `HullHP` не портирована.
- `ShipGoods` и `DropItemInSystem` в короткой форме оставляют результат пустым —
  так же, как у оригинала, — и тест читает их как 0.
- `GetNodesFromShip` дробит стопку пересчётом `10 * quantity`, а не через
  `TCountableItem.Split`: `Max(1, Round(...))` и разбор `TScriptItem` не
  смоделированы, а `DropFlag` третьего аргумента `CreateNodes` не хранится.
- `StarInfo::moving_items` никто не двигает: `StopMovingItem` не перенесён,
  потому что шага anim-движения предмета к точке у порта нет.
- Дальше по плану — **D27**, микро-модульная группа, которую D26 отложил:
  `CreateEquipmentWithSpecial` 23, `SpecialToEquipment` 14,
  `BuildListOfMMByPriority` 13, `ShipImproveItems` 16, `ModuleToEquipment` 1,
  `ItemImprovement` 1. Она упирается в таблицу `MicroModuleTemplates`
  (`TMicroModuleInfo`, `source/game/aConst.pas:1221`, размер 0x124, объявление
  :1509), которой в `.pkg` нет, — как и `HullSeriesDefinitions` и
  `ItemTypeNames[0..75]`. Параллельно по убыванию вызовов остаются
  `CurShip` 965, `ShipGetBad` 157, `GalaxyTechLevel` 135, `BonusName` 109,
  `PlanetRace` 85, `Dist` 83, `PlanetOwner` 80 и `FindBonusByName` 55.