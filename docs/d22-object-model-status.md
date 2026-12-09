# D22 — модель объектов: `Name`/`ShortName`/`SetName`/`Dialog`/`UselessItemCreate`

## Что сделано

### Пространство хендлов

- `ScriptObjectKind` (`kNone`/`kStar`/`kPlanet`/`kShip`/`kItem`) и
  `ScriptObject` (`kind`, `id`, `name`, `short_name`);
  `ScriptFunState::objects` — по одной записи на объект в порядке создания.
  **Хендл = индекс записи + 1**, `id` внутри вида остаётся локальным
  (`ShipInfo::id`, `PlanetInfo::id`, `StarInfo::id`).
- `AddShip`/`AddPlanet`/`AddStar`/`AddItem`/`AddPlace`/`RegisterObject`
  возвращают хендлы; кросс-ссылки (`player_ship`, `group_ships`, `ship.star`,
  `ship.planet`, `ship.partner`, `ship.docked_to`, `ruins_proxy`,
  `ruins_saved_docked_to`, `blazer_landing_planet`) теперь хранят хендлы.
- `ObjectAt`, `ShipFor`/`PlanetFor`/`StarFor`/`ItemFor` — разрешение хендла в
  запись нужного вида (`nullptr` при несовпадении вида).
- `resolve_ship`/`resolve_planet`/`resolve_star` читают хендл через запись
  объекта; если хендл попадает на объект другого вида, значение читается как
  локальный `id` этого вида — так остаются рабочими литеральные аргументы
  (`PlanetSetGoods(1, …)`, `StarRuins(1, …)`) и фикстуры, собранные руками.
- Биндинги, которые возвращают объект, переведены на хендлы: `GalaxyStar`,
  `StarShips`, `IdToShip`, `IdToPlanet`, `NearCivilPlanet`, `PlanetToStar`,
  `GetShipPlanet`, `GetShipRuins`, `BuildRuins`, `StarRuins`,
  `BuyTranclucator`, `ShipJoin`, `Chameleon`.
- `star_tag` — общий разбор аргумента `SF_BuildRuins`/`SF_StarRuins`:
  хендл звезды, если он зарегистрирован, иначе голое число как тег звезды.

### Пять биндингов D22 (итого 98)

- `Name(obj)` — `TStar`/`TPlanet`/`TItem` отвечают своим именем, `TShip` —
  `GetFullName(' ')` = имя вида + пробел + имя корабля, неизвестный хендл —
  `NameError` (как fall-through в оригинале).
- `ShortName(obj)` — `TShip.GetName` (голое имя), у предмета `GetShortName`
  в этой сборке пуст, поэтому оба случая откатываются к имени объекта.
- `SetName(obj, name)` — пишет имя в запись объекта и в запись вида
  (`ShipInfo::name`/`PlanetInfo::name`/`StarInfo::name`/`ScriptItemInfo::name`)
  и сбрасывает короткое имя; неизвестный хендл бросает ошибку.
- `Dialog(id, objects…)` — частичная форма: оригинал гоняет диалог через
  экран звёздной карты, а порт только записывает `current_dialog` и считает
  вызов. Ответ 1 при хотя бы одном разрешимом объекте, 0 для `Dialog(0)` и
  для `Dialog(id)` без объектов (`Count := Length(av) - 2` в оригинале).
- `UselessItemCreate(name, script_item, place)` — `TUselessItem.Create`:
  регистрирует предмет в том же пространстве хендлов и пишет хендл
  привязки и индекс места; неизвестное место бросает
  `Error.Script UselessItemCreate place`.

### Сопутствующие правки

- `Id(obj)` стал разбирать вид объекта (`object->id`), как `SF_Id` в
  оригинале; для nil-аргумента отвечает 0 вместо ошибки — у порта
  `NearCivilPlanet`/`ShipStar` отвечают nil там, где настоящая галактика
  дала бы планету, а `MS_Blazer` передаёт результат прямо в `Id`.
- `ShipSetPartner(ship, partner, days)` — три аргумента, как
  `High(av) <> 3` в оригинале; теперь пишется и
  `partnership_days`. Книжка `TPirate.PiratePartners` не воспроизводится
  (списка партнёров игрока в порте нет).
- `PlanetSetGoods`/`DecayGoods`/`UpsurgeGoods` перешли с
  `FindPlanet(id)` на `resolve_planet`, иначе хендл планеты не находил планету.
- Слайс: `definition.places` и `definition.items` регистрируются через
  `AddPlace`/`AddItem`, а переменные контейнера с теми же именами
  (`PlaceEA`, `ItemEA`, …) получают свои хендлы — так игра и связывает
  места/предметы со скриптом. `clamp_star` возвращает хендл звезды.

### Тесты

- `test_object_model_builtins`: хендлы и локальные `id`, отказ
  `ShipFor`/`PlanetFor` при несовпадении вида, `Name`/`ShortName` для
  корабля/планеты/звезды/nil (`NameError`), `Id` для трёх видов и для nil,
  `SetName` + синхронизация записи вида, ошибка на неизвестный хендл,
  четыре формы `Dialog` + `current_dialog` + счётчик вызовов,
  `UselessItemCreate` (хендл предмета, `place`, `script_item`, ошибка на
  неизвестное место).
- Существующие тесты переведены на `ShipFor`/`PlanetFor`/`StarFor` вместо
  прямой индексации векторов; `ShipSetPartner` вызывается с тремя аргументами.
- `script_fun_tests: OK`, `ctest` 37/37.

## Что показал прогон

- **Все семь миссий исполняются до конца**:
  `mission scripts: files 7 ok 7 failed 0 stars 11 states 15/22 codes 424/461
  tips 6 sounds 2 dialog 536 calls 119`.
- По контейнерам: `MS_Begin` 13/15 states, 99/108 кодов, 6 tips, 105
  диалоговых строк, 67 вызовов; `MS_Blazer` 0/1, 73/79, 94 строки, 23 вызова;
  `MS_Keller` 1/2, 154/166, 202 строки, 21 вызов; `MS_PB` 22/23 кода, 28
  строк, 2 звука; `MS_SB1` пустой; `MS_SB2` 10/11 кодов, 12 строк;
  `MS_Terron` 66/74 кода, 95 строк, 8 вызовов.
- Неизвестных символов по `MS_*`: **0 функций** (было 46 → 5 → 0), 24
  неизвестные переменные (цели и `prog*`-флаги, которые декларирует сам
  скрипт). По всему корпусу: 185 → **180** неизвестных функций
  (`AddItemToShip` 111, `AddItemToPlanet` 8, `AddItemToShop`, …).
- `verify_vita_run.py`: `EXPECTED_MISSION_OK` 4 → 7.

## Проверка

- Vita3K, установленный `.local/vita-test/srhd_vita_slice.vpk`: 60 кадров,
  `exited cleanly`, `verify_vita_run.py --data-root .local/vita-test` → `PASS`.
- perf этого прогона: load 495 674 мкс, decode 3 976 мкс, frame p50/p95
  16 668/16 769 мкс, gpu p50/p95 1 195/3 071 мкс, heap peak 145 312 байт.
  Кадровая стоимость не выросла: 424 выполненных кода и 536 диалоговых строк
  укладываются в тот же профиль процентилей, что и в D21.
- `sha256sum -c SHA256SUMS` — OK; `git diff --check` чистый; CJK-скан пустой.
- Комплект: VPK 848 187 B,
  `83e022c008642ed861d0927877d84c442b1d18fe09d71e4daaf8c9920a5f89e3`; ZIP
  207 222 330 B,
  `ec4e589918ecf1c12ec26116fa1d36fcc5ed24eb0f06c6c0081994ed0b353764`
  (данные не менялись, хеш тот же, что в D20/D21).

## Известные расхождения и что дальше

- `Dialog` не запускает диалог: нет экрана звёздной карты и раннера
  разговорных диалогов, поэтому фиксируются только id и факт вызова.
  `TalkDialogs`, `OpenPlayerConversation` и снимок контекста
  (`ScriptSnap`/`ScriptUnSnap`) — за рамками порта.
- `UselessItemCreate` не считает позицию: у `TScriptPlace` есть
  `OriginStar`/`GetPoint`/`Radius`, а порт хранит только имя, звезду и радиус.
- Планеты из `ScriptStar.planets` в слайс не кладутся (нужно выводить владельца
  из `owner_mask`), поэтому `NearCivilPlanet` остаётся покрытым только тестом.
- `TConstellation`/`THole`/`TMissile`/`TAsteroid` в `SF_Id`/`SF_Name` не
  заведены: в порте нет этих видов объектов.
- Дальше по плану: `AddItemToShip`/`AddItemToPlanet`/`AddItemToStorage`
  (129 вызовов на корпус) и загрузка `DATA/*.cfg`-таблелей предметов.
- Коммит по-прежнему не создавался.