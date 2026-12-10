# D28 — текстовая половина микро-модульной группы: `BonusText` и `BuildListOfMMByPriority`

## Что сделано

D27 перенёс таблицу `MicroModuleTemplates` и десять бинтингов только чтения.
Осталось два члена семейства, которые таблицу **читают по-другому**:
`BuildListOfMMByPriority` отбирает по `Priority` номер шаблонов в список наград,
а `BonusText` превращает номер обратно в локализованное описание. Остальные шесть
(`ShipSpecialBonuses` 62, `CreateEquipmentWithSpecial` 23, `ShipImproveItems` 16,
`SpecialToEquipment` 14, `ModuleToEquipment` 1, `ItemImprovement` 1) упираются в
`TEquipment`, которого у порта нет, — это D29.

> **Уточнение (D29).** D29 перескоуплен: шесть функций группы
> (`ShipSpecialBonuses`, `CreateEquipmentWithSpecial`, `ShipImproveItems`,
> `SpecialToEquipment`, `ModuleToEquipment`, `ItemImprovement`) уехали в **D30** —
> им всё равно нужна рантайм-модель `TItem`/`TEquipment`, а D29 закрывался без
> неё. D29 стал пакетом аксессоров галактики/планеты/звезды/корабля
> (`docs/d29-galaxy-accessors-status.md`), который разблокировал 913 живых вызовов
> и оставил D30 следующим.

### Хелперы текста: `srhd::core::text`

`ReplaceTextToken`, `WrapTextInColor` и `ReplaceAllWideString`
(`source/core/aMyFunction.pas:766`, `:815`, `:745`) в порту лежали анонимными
копиями внутри `script_fun.cpp`. D28 поднял их в `srhd/core/text.hpp` —
`replace_all`, `wrap_text_in_color`, `replace_text_token` — и заменил копии на
`using srhd::core::replace_all; using srhd::core::wrap_text_in_color;`
(`src/game/script_fun/script_fun.cpp:28`), потому что следующий потребитель
живёт не в `script_fun`, а в `srhd_game_config`.

Порт поведению оригинала:

- `ReplaceTextToken` — процедура с `var Text`, то есть мутирует на месте; порт
  отдаёт новую строку. При непустом `ColorTag` замена оборачивается в
  `ColorTag +Replacement+</color>` — тем же `wrap_text_in_color`.
- `WrapTextInColor` отвечает `Text` **без изменений**, если пуст хоть тег, хоть
  текст (`aMyFunction.pas:815`). На поставочном `Lang.dat` это значит, что
  `BonusText(i, n)` при отсутствующем `ExText` отвечает пустую строку.
- В `replace_text_token` replacement сначала копируется в локальный
  `std::string`, и только потом оборачивается: первая версия присваивала
  временную строку в параметр `std::string_view` и отдавала висячую ссылку.

### Поля таблицы и разворачивание текста

`MicroModuleTemplate` (`include/srhd/game/config/micro_module.hpp:79`) получил
пять полей: `text`, `ex_text`, `separated_numbers`, `racial_restriction`,
`color`. Размер записи — **288 → 392 байта**.

Загрузчик пишет в них **склеенные вхождения** параметра, ровно то, что
возвращает `ReadMicroModuleParam` (`aConst.pas:2594`), и **не** разворачивает
`<br>`/`<ll>`/`<clr>`/`<clrEnd>`/`<Player>`. Разворачивание делает
`localized_color_text` на этапе вызова — так запись остаётся «как в файле», а
`ReadMicroModuleParam` в оригинале и так только склеивает, а разворачивает
`LocalizedColorText` (`aConst.pas:2031`) уже по готовому пути.

Четыре новые функции в `srhd_game_config`:

- `localized_color_text(text, player_name)` — половина `LocalizedColorText`,
  работающая по уже склеенной строке: `<br>` → `\r\n`, `<ll>` → `\r\n \r\n`,
  `<Player>` → имя в `<color=255,240,100>`, `<clr>`/`<clrEnd>` → цветовой тег.
  Всё это пропускается, если в тексте нет `<` — ровно условие
  `FindTextPosW('<', Result) > 0`.
- `micro_module_info_text(template, color_tag, player_name)` —
  `GetMicroModuleInfoText` (`aItem.pas:5247`): разворачивает все 43
  `<bonXxx>`-токена. Ноль → `--`; положительное → `+N`; отрицательное → `-N`.
  **Акрин** (`bonExtraAkrinEff`, `bonExtraAkrinPenalty`) хранится в таблице,
  умноженным на 100, и печатается как дробь: `mod`/`div` по 100, то есть 20000 →
  `+200`, 10550 → `+105.50` (**двухзначная** дробь), а нулевая дробь
  опускается.
- `micro_module_text_color_tag(template)` — `GetMicroModuleTextColorTag`
  (`aItem.pas:5316`): `Color` блока, иначе `<color=255,167,84>`.
- `micro_module_bonus_text(template, count, player_name)` — тело второй половины
  `SF_BonusText`: `ExText` с `<ExCount>`, а при `SeparatedNumbers` все
  `Count * StatBonuses[kind]`.

### Два бинтинга (итого 164)

- `BuildListOfMMByPriority(list, low, high[, exclude_racial])` —
  `SF_BuildListOfMMByPriority` (`aScriptFun.pas:10526`). Минимум три аргумента.
  `low`/`high` **меняются местами**, а не отвергаются, если `low > high`.
  `ExcludeRacial` по умолчанию **true** (оригинал: `if High(av) > 3 then …
  else ExcludeRacial := True`) и выбрасывает шаблоны с `RacialRestriction`.
  Отбор идёт по всей таблице в её отсортированном порядке, `SpecialOnly` — мимо.
  Пустой результат получает **один пустой элемент**, чтобы скрипт читал
  `rewards[0]` безусловно; при этом `av[0]` — это `Count`, прочитанный **до**
  добавления пустого элемента, то есть на пустой список биндинг отвечает **0**.
- `BonusText(index[, count])` — `SF_BonusText` (`aScriptFun.pas:12488`).
  Минимум один аргумент. Индекс вне таблицы или отрицательный → **пустая строка
  без исключения** (в отличие от `micro_module_at`, который бросает). Без
  `count` — `GetMicroModuleInfoText(index, '<color=255,240,100>')`; с `count` —
  `WrapTextInColor(micro_module_bonus_text(...),
  micro_module_text_color_tag(...))`.

`<Player>` некому заменять: у порта нет `TPlayer`, а `GetPlayer.Name` в
оригинале — имя игрока. Обе новые функции получают `player_name` из
`state.ShipFor(state.player_ship)->name` — та же аппроксимация, что уже стоит в
`run_format` (`src/game/script_fun/script_fun.cpp:644`). На поставочном файле
токен `<Player>` не встречается ни в одном из 274 блоков, так что замена сейчас
не выполняется вовсе.

### Запись аргумента билтинга обратно в переменную

Это единственная правка вне микро-модульной группы, и она же самая важная
находка слайса.

`TVarEC` (`source/script/EC_Expression.pas:71`) — **класс**, поэтому
`av: array of TVarEC` в оригинале массив ссылок, и `av[1].ConvertToKind(vkArray)`
в `SF_BuildListOfMMByPriority` меняет переменную вызывающего. Порт хранил
аргументы в `std::vector<Value>` (`include/srhd/script/builtins.hpp:13`) и
передавал **копии**, так что перестроенный список оставался внутри биндинга.

Корпус это подтверждает буквально. Все 22 текстовых совпадения `BuildListOfMMByPriority`
лежат в шести `PC_*.scr`, и во всех семи целевых переменных (`rewards`,
`rewards1..3`, `gov_rewards1..2`, `bonus_mm`) .scr-метаданные объявляют
`kind=Empty`, а вызов записан как **оператор-выражение**, то есть возвращаемое значение сбрасывается:

```pascal
BuildListOfMMByPriority(bonus_mm, 100-5*GalaxyTechLevel(), 80-10*GalaxyTechLevel());
counter = 0;
AddItemToShip(CurShip, CreateMM(bonus_mm[((CurTurn()+Id(CurShip))/31) % ArrayDim(bonus_mm)]));
```

(`PC_fem_rangers.scr`; тот же shape в `PC_part1/2/3/4/5.scr`.) Без записи
обратно `ArrayDim(bonus_mm)` и `bonus_mm[i]` падали с `Error.Script … - not
array`.

Правка в `ExprKind::Call` (`src/script/expression.cpp:717`): аргумент формы
`Variable` или `Index` передаётся через `lvalue`, а после вызова
`assign_from` возвращает изменённое значение в эту же ячейку. Остальные формы
по-прежнему передаются значением. Записывать нужно именно обратно, а не
передавать ссылку: `BuiltinArgumentList` — вектор значений, и первая версия
(только `lvalue` на входе) всё равно копировала.

Побочный эффект проверен: `ArrayRandomize` и `ArrayAdd` мутируют массив
**на месте** через `shared_ptr<ArrayData>`, так что они и до правки работали, и
после продолжают; запись обратно нужна только для перестроения (`Empty → Array`)
и замены массива целиком.

### Тесты

`tests/game/config/micro_module_tests.cpp`:

- фикстура переписана — блок `10~` Middle несёт `RacialRestriction`,
  `SeparatedNumbers`, `Color`, `Text` и `ExText`, блок `2~` First — акрин,
  блок `100~` Last — несколько вхождений `Text`;
- `test_d28_fields` — загрузчик кладёт все пять полей;
- `test_localized_color_text` — `<br>`, `<ll>`, `<clr>`/`<clrEnd>`, `<Player>`
  и путь «нет `<` — нет замен»;
- `test_micro_module_info_text` — `+N`/`-N`/`--` и акрин-дроби, включая
  двухзначную дробь (`105.50`) и опущенный нулевой остаток;
- `test_micro_module_text_color_tag` — `Color` блока и дефолт;
- `test_micro_module_bonus_text` — `<ExCount>`, ветка `SeparatedNumbers` и
  пустой `ExText`;
- `test_real_language_dat` расширен: **274** шаблона с `Text`, **0** с `ExText`,
  `SeparatedNumbers`, `RacialRestriction` и `Color`; блок 498 (Acrynator) даёт
  486-байтовый `Text`, и в нём **нет ни одного `<bonXxx>`-токена** — только
  проза и `<clr>`, так что акрин-ветка на поставочных данными не достигается и
  покрыта только фикстурой.

`tests/game/script_fun/script_fun_tests.cpp`:

- фикстура `make_micro_language()` получила четвёртый блок `200~` Far с
  `RacialRestriction = 1` и `Priority = 10`, а Middle/First — `Color`,
  `SeparatedNumbers`, `ExText` и `Text`;
- `test_micro_module_builtins` (D27) переведён на четыре шаблона: `BonusCount`
  4 и проверка выхода за конец теперь `BonusName(4)`;
- новый `test_micro_module_text_builtins`: отбор по полосе, перестановка
  `low`/`high`, `ExcludeRacial = 0`, пустая полоса (счёт **0** и один пустой
  элемент), `BonusText` по `Text` и по `ExText` с обёрткой в цвет блока,
  индекс за концом и отрицательный индекс → пустая строка, исключения по
  аргументам и счётчики в `state.calls`;
- то же на пустой таблице: счёт 0 и пустая строка.

### Слайс и комплект

`tools/srhd_vita_slice.cpp` после загрузки `Lang.dat` исполняет ровно ту форму,
что в корпусе, и печатает результат:

```
building reward list
reward list: count 79 text Level three micromodule. Builds up engine and
radar power via enhancements to energy conversion.\r\n
```

`tools/verify_vita_run.py` получил две строки в ожидаемой голове лога
(`REWARD_MARKER`, `REWARD_SUMMARY`).

## Что показал прогон

- Биндингов `script fun`: 162 → **164**.
- Неизвестных функций по всему корпусу: 130 → **128**. Закрытые здесь функции
  несли **58** живых вызовов: `BonusText` 45 и `BuildListOfMMByPriority` 13.
- По префиксам: `MS_*` — 0 функция и 24 неизвестные переменные; `PC_*` — 128
  функции и 86 переменных; `TEST.SCR` — 0 и 1. Переменные не изменились: D28 не
  добавляет ни одной.
- Обе новые функции живут **только в `PC_*.scr`**: 6 контейнеров, 22
  текстовых совпадения `BuildListOfMMByPriority` (13 живых и 9 закомментированных
  — та же разница счётчиков, что описана в D27) и 45 живых `BonusText`.
  Миссионные `MS_*.scr` не вызывают ни одну, поэтому строка прогона миссий не
  сдвинулась: `mission scripts: files 7 ok 7 failed 0 stars 11 states 15/22
  codes 424/461 tips 6 sounds 2 dialog 536 calls 119`.
- Остаток группы — шесть функций, все упирающиеся в `TEquipment`:
  `ShipSpecialBonuses` 62, `CreateEquipmentWithSpecial` 23, `ShipImproveItems`
  16, `SpecialToEquipment` 14, `ModuleToEquipment` 1, `ItemImprovement` 1.
  Всего неизвестных функций 128 на 2352 вызова; ближайшие — `ShipGetBad` 157,
  `GalaxyTechLevel` 135, `PlanetRace` 85, `Dist` 83, `GotoGov`/`NoComeKlingToStar`/
  `PlanetOwner` по 80.
- `verify_vita_run.py --data-root` → `PASS`, `errors: []`, три `|E|` в журнале
  Vita3K — все «Missing file» на удалённые перед прогоном лог и perf-файлы.

## Проверка

- Host Release: `ctest` **38/38**, сборка без предупреждений.
- ASan/Debug: `ctest` **38/38**.
- Сборка Vita (`vita.toolchain.cmake` + `psp2cgc`): без ошибок и предупреждений.
- Vita3K `v0.2.1 4377-685b80a6`, установленный
  `.local/vita-test/srhd_vita_slice.vpk`: 60 кадров, `exited cleanly`, `PASS`.
- perf этого прогона: load **1 202 341** мкс, из них конфигурация **550 647**
  мкс, decode 5 047 мкс, frame p50/p95 **16 659/16 821** мкс, cpu p50/p95
  1 359/4 002 мкс, gpu p50/p95 1 332/3 955 мкс, heap peak **387 216** байт.
  Кадры не сдвинулись (D27: 16 669/16 711).
- **Пик heap 220 184 → 387 216 (+167 032) байт, и это не новый блок слайса.**
  Прогон с временно выключенным блоком `building reward list` (таблица грузится,
  программа не исполняется) даёт те же **387 216** байт пика и **383 544**
  байт использования. Весь прирост — сама таблица: запись выросла с 288 до
  392 байт (+28 496 на копию) и в памяти впервые лежит **97 165 байт** текста
  `Text`, которых D27 не хранил вовсе. Слайс держит таблицу в `micro_modules`
  и копирует её в `ScriptFunState` каждого контейнера, так что цена удваивается.
- Комплект: VPK 946 431 B,
  `999f7372e46a3862e0240b46c298ed1b42edfdac963af53c97145283cb1e25c1`; ZIP не
  изменился — 208 089 467 B,
  `34c3fa65f3dda3a3e7692ef21ba299913d1d0471ca2c43f7526f42973a1a36dc`.

## Известные расхождения и что дальше

- Из `TMicroModuleInfo` перенесены 11 полей из ~30. Не смоделированы `Cost`/
  `Size`/`Fragility`(+по классам урона), маски владельцев и серий доминатора,
  `Equipments`/`AllowedItemTypes`, `Ruins`/`OfferStationTypes`, `OnPlanets`,
  `WeaponMods`, `KindGraph`/`MissileGraph`/`ShotVisual`,
  `BlocksMicroModuleSlot`/`BlocksSpecialSlot`, `SizePercent`/`CostPercent`,
  `NamePrefix`/`TextReplace` и `ConfigNameHash`.
- `GetMicroModuleNameColorTag` (`aItem.pas:5300`) и
  `GetMicroModulePriorityColorTier` (`aItem.pas:5293`) не перенесены: первый
  зависит от tiers по `Priority`, а ни один биндинг D28 их не читает.
- `SF_BonusText` в оригинале читает `ExText`/`Text` через путь
  `'MicroModuls.' + ConfigName + '.Text'`, то есть заново из
  `LanguageDataConfig`. Порт берёт уже склеенное значение из таблицы — тот же
  набор вхождений в том же порядке, но без повторного доступа к дереву.
- Ветка `SeparatedNumbers` и ветка `Color`/`RacialRestriction` **недостижимы на
  поставочных данных**: в `CFG/Eng/Lang.dat` нет ни одного `ExText`, `Color`,
  `SeparatedNumbers` или `RacialRestriction`. Они перенесены по коду оригинала и
  покрыты только фикстурой; на других языках файла они могут живые.
- `<Player>` заменяется именем корабельного игрока, а не `TPlayer.Name`: у
  порта нет `TPlayer`. На поставочном файле токен не встречается.
- `BuildListOfMMByPriority` в оригинале не проверяет тип `av[1]` до
  `ConvertToKind` — он бросает только, если переменная уже не-Empty и не-Array.
  Порт повторяет это через `as_array()` + создание при `nullptr`.
- Дальше по плану — **D29** (аксессоры галактики/планеты/звезды/корабля, см.
  `docs/d29-galaxy-accessors-status.md`), а за ним **D30**: шесть оставшихся
  функций группы и рантайм-модель `TItem`/`TEquipment`
  (`CreateGeneratedEquipment`, `ApplySpecialMicroModule`, `CreateDefaultItemByType`,
  `AllowedItemTypes`, `PickRandomItemTypeFromSeed`,
  `SizePercent`/`CostPercent`). Параллельно по убыванию вызовов после D29
  остаются `CurShip` 965, `Dist` 83, `StarNearbyStars` 51, `RaisePirateRank` 45
  и `GalaxyStars` 44.