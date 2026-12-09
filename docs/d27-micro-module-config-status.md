# D27 — конфигурация микро-модулей и группа `Bonus*`

## Что сделано

### Конфигурация: `CFG/<Lang>/Lang.dat` и таблица `MicroModuleTemplates`

D26 закончилась тем, что шесть функций группы упёрлись в таблицу
`MicroModuleTemplates`, которой у порта не было. Нашлось её происхождение:

- `LoadMicroModuleConfiguration` (`source/game/aConst.pas:2582`, `@addr $7E39B0`)
  читает `LanguageDataConfig.GetBlock('MicroModuls')` и раскладывает каждый
  подблок в `TMicroModuleInfo`.
- `LanguageDataConfig` заполняется в `GR_Main.pas:2590` —
  `LoadBlockDatConfig(LanguageDataConfig, 'CFG\<Lang>\Lang.dat')` внутри
  `LoadDatConfigAndModOverrides` (`@addr $4BF3D0`, вложенный
  `LoadBlockDatConfig` `@addr $4BF214`), который зовёт
  `TBlockParEC.LoadFromEncryptedDatFile` (`source/resources/EC_BlockPar.pas:1414`).

Порт **уже умел** читать этот файл: `srhd::resources::ConfigTree`
(`load_from_encrypted_dat_file`, ключи `kDatSeedKey`/`kDatCrcKey1`/`kDatCrcKey2`)
покрыт тестами в `tests/resources/resources_tests.cpp`, но игровым кодом не
использовался. D27 — его первый потребитель на стороне игры.

Новая библиотека **`srhd_game_config`** (`src/game/config/micro_module.cpp`,
PUBLIC-линковка на `srhd_resources`; `srhd_game_script_fun` теперь
PUBLIC-линкуется на неё). В ней:

- `EquipmentBonusKind` — 43 значения в порядке объявления
  `TEquipmentBonusKind` (`aConst.pas:14`) и `kEquipmentBonusNames` — копия
  `EquipmentBonusNames` (`aConst.pas:1270`), включая искривлённое написание
  оригинала `bonSlotScaner`.
- `MicroModuleTemplate` — script-visible подмножество `TMicroModuleInfo`
  (размер 0x124, `aConst.pas:1219`): `config_number`, `config_name`,
  `priority`, `special_only`, `name`, `custom_tag` и
  `stat_bonus[kEquipmentBonusKindCount]`.
- `load_micro_module_templates(language)` — сам загрузчик.

Порт поведению оригинала:

- **Порядок.** Ключ сортировки — `ExtractDigitsToIntW` имени подблока
  (`source/core/EC_Str.pas:539`). Пузырьковая сортировка `aConst.pas:2643`
  сравнивает знаком `>`, поэтому равные ключи никогда не меняются местами и
  порядок блоков в файле переживает сортировку; `std::stable_sort` сохраняет
  именно это свойство.
- **`ConfigName`** — имя подблока **до** сортировки
  (`Block.GetBlockNameByIndex(BlockIndices[Index])`), а `ConfigNumber` —
  извлечённое из него число.
- **`ReadMicroModuleParam`** (`aConst.pas:2594`) склеивает **все** вхождения
  параметра через `#13#10`. Порт идёт по `find_entry_by_path(name, occurrence)`
  до `nullptr` — это тот же набор, что `Block.CountParams`.
- Разворачивание `<br>`/`<ll>` в `ReadMicroModuleParam` срабатывает только при
  наличии `<` в склеенном тексте. В поставочном `Lang.dat` `<` встречается
  лишь в параметре `Text` (951 из 1033 вхождений), поэтому ни один параметр,
  который читает D27, разворачивания не требует.
- `SpecialOnly` — `ExtractDigitsToIntW(ReadMicroModuleParam('Special')) <> 0`;
  `Name`/`CustomTag` — дословно; `Priority` — по умолчанию **100**, иначе
  `StrToInt` (в поставочном файле без `Priority` три блока: 350, 351, 352).
- **Акрин.** `bonExtraAkrinEff` и `bonExtraAkrinPenalty` — единственные два
  дробных бонуса: оригинал берёт их через `ExtractDecimalToSingleW` и умножает
  на 100 (`aConst.pas:2679`, `Round`). Порт делает то же через
  `std::nearbyint`. Остальные 734 значения `bon*` в файле — целые, и идут через
  `StrToInt`, который в порту бросает, а не отвечает ноль.
- **`ConfigNameHash` намеренно не перенесён.** Это CRC32 по UTF-16-имени блока;
  его не читает ни один биндинг D27, а тащить UTF-16-копию имени в каждую
  запись ради него означало бы удвоить память таблицы.

### Десять биндингов (итого 162)

Все — только чтение, все адресуются номером шаблона:

- `BonusCount()` — `MicroModuleTemplateCount`. Единственный член семейства,
  у которого оригинал (`SF_BonusCount`, `$647CF4`) вообще не проверяет аргументы.
- `BonusPriority(i)` — `$647D6C`, `Priority` шаблона.
- `BonusIsSpecial(i)` — `$647E74`, `Ord(SpecialOnly)`.
- `BonusName(i)` — `$647F78`, `Name`.
- `BonusNumInCfg(i)` — `$648074`, `ConfigName`; `-1` отвечает пустой строкой,
  так скрипты спрашивают «модуля нет».
- `BonusValue(i, kind)` — `$6482BC`, `StatBonuses[kind]`.
- `FindBonusByName(name)` — `$6483CC`, индекс первого совпадения по `Name` или -1.
- `FindBonusByNameInCfg(name)` — `$64870C`, то же по `ConfigName`.
- `FindBonusByCustomTag(tag[, occurrence])` — `$6485E0`. `Occurrence` здесь
  **счётчик пропущенных совпадений**, а не индекс: orig-цикл только уменьшает
  его, поэтому вхождение за последним тегом отвечает -1 так же, как отсутствующий
  тег. Необязательный третий элемент оригинал обнаруживает по `High(av) > 1`,
  то есть `argument_count(av) > 1`.
- `BonusCustomTag(i)` — `$648818`, `CustomTag` блока.

Проверки индекса вынесены в один хелпер `micro_module_at`
(`src/game/script_fun/script_fun.cpp:278`), который бросает
`Error.Script <имя> - number out of range` — ровно текст оригинала. При пустой
таблице `BonusCount` отвечает 0, все `FindBonus*` — -1, а любой `Bonus*(i)`
бросает: `i >= 0 = MicroModuleTemplateCount`, так что у оригинала с нулевой
таблицей поведение то же.

### Тесты

`tests/game/config/micro_module_tests.cpp` (новый тест `micro_module_tests`):

- `test_empty` — пустое дерево и дерево без блока `MicroModuls`;
- `test_sorts_by_config_number` — блоки записаны в порядке 100, 10, 2 и
  выходят 2, 10, 100;
- `test_defaults` — `Priority` 100 без параметра, `special_only` false без
  `Special`, пустые `name`/`custom_tag`, нули в `stat_bonus`;
- `test_repeated_parameters_join` — два вхождения `Name` склеиваются через
  `\r\n`, как `ReadMicroModuleParam`;
- `test_akrin_bonus_scaling` — `200`/`-100` выходят 20000/-10000;
- `test_bonus_names` — 43 имени и порядок `kEquipmentBonusNames`;
- `test_real_language_dat` — opt-in под `SRHD_GOG_ROOT` (правило «никаких
  закоммиченных фикстур»): настоящий `CFG/Eng/Lang.dat` даёт **274** шаблона,
  **195** специальных и **11** с тегом.

`test_micro_module_builtins` в `script_fun_tests.cpp` — фикстура
`make_micro_language()` с тремя блоками (100/10/2, записанные в обратном
порядке, так что тест заодно проверяет сортировку загрузчика):

- порядок после загрузки, `BonusCount` 3, `BonusPriority(0)` = 100 (дефолт),
  `BonusIsSpecial(0)` = 0;
- `BonusName(0)` = `First`, `BonusNumInCfg(0)` = `2`, `BonusNumInCfg(-1)` = "";
- `BonusValue` по неустановленному бонусу 0, по акрин-эффективности 20000, по
  акрин-штрафу -10000 и по `bonSpeed` 20;
- `FindBonusByName`/`FindBonusByCustomTag`/`FindBonusByNameInCfg`: первое
  совпадение, пропущенное вхождение, вхождение за концом, отсутствующее имя;
- `BonusCustomTag` у тега и без тега;
- исключения на `BonusName(3)` и `BonusValue(0, 43)` и счётчики в `state.calls`
  (`BonusName` 2, `FindBonusByCustomTag` 4, `BonusCount` 1);
- то же на пустой таблице: `BonusCount` 0 и `FindBonusByName` -1.

### Слайс и комплект

- `tools/package-vita-test.sh` кладёт `CFG/Eng/Lang.dat` в ZIP наравне с
  `DATA/mainmenu.pkg` и `DATA/scripts.pkg`, с тем же фиксированным
  `ZipInfo` date_time, что и остальные записи (детерминированность с D20).
- `tools/srhd_vita_slice.cpp` читает `<root>/CFG/Eng/Lang.dat` через
  `ConfigTree::load_from_encrypted_dat_file`, грузит таблицу и печатает
  `language configuration: checksum 1 blocks 74 micro modules 274` и своё
  время. Таблица раздаётся в `ScriptFunState` каждого контейнера — миссионные
  `MS_*.scr` ни одного `Bonus*` не вызывают, так что для них это состояние,
  которое слайс **поставляет**, а не читает.
- Язык в слайсе — константа `Eng`: у порта нет настройки языка, а комплект
  несёт один файл.
- `tools/verify_vita_run.py` получил три строки в ожидаемой голове лога;
  время конфигурации сверяется по шаблону `language configuration us <число>`,
  потому что плавает от запуска к запуску, а суммарная цена видна в `load_us`.

## Что показал прогон

- Биндингов `script fun`: 152 → **162**.
- Неизвестных функций по всему корпусу: 134 → **130**. Четыре закрытые здесь
  функции несли **179** вызовов: `BonusName` 109, `FindBonusByName` 55,
  `FindBonusByNameInCfg` 12, `FindBonusByCustomTag` 3.
- Остальные шесть (`BonusCount`, `BonusPriority`, `BonusIsSpecial`,
  `BonusNumInCfg`, `BonusValue`, `BonusCustomTag`) в корпусе не вызываются вовсе
  и перенесены как companions, чтобы набор биндингов совпадал с оригиналом.
- По префиксам: `MS_*` — **0** неизвестных функций и 24 неизвестные переменные;
  `PC_*` — 130 функции и 86 переменных; `TEST.SCR` — 0 функция и 1 переменная;
  всего 107 уникальных неизвестных переменных, из них `CurShip` 965.
- **Расхождение счётчиков, которое стоит держать в голове.** `count_calls`
  ищет подстроку `имя(` и потому считает закомментированные строки, а
  `srhd_script_symbols` токенизирует лексером и комментарии пропускает.
  Для `BonusText` это 66 против **45** и для `BuildListOfMMByPriority` 22
  против **13**; разница — ровно 21 и 9 закомментированных вхождений.
  Живые цифры — у `srhd_script_symbols`.
- Прогон миссий на Vita3K не изменился, как и в D23…D26: слайс исполняет
  только `MS_*`, а вся группа `Bonus*` живёт в `PC_*`. Строка та же:
  `mission scripts: files 7 ok 7 failed 0 stars 11 states 15/22 codes 424/461
  tips 6 sounds 2 dialog 536 calls 119`.
- `verify_vita_run.py --data-root .local/vita-test` → `PASS`, `errors: []`.

## Проверка

- Host Release: `ctest` **38/38**, сборка без предупреждений.
- ASan/Debug: `ctest` **38/38**, утечек и переполнений нет.
- Сборка Vita (`vita.toolchain.cmake` + `psp2cgc`): без ошибок.
- Vita3K `v0.2.1 4377-685b80a6`, установленный
  `.local/vita-test/srhd_vita_slice.vpk`: 60 кадров, `exited cleanly`, `PASS`,
  ноль `Error.Script` в логе; лог содержит
  `language configuration: checksum 1 blocks 74 micro modules 274`.
- perf этого прогона: load **1 053 126** мкс, из них конфигурация **476 212**
  мкс, decode 4 486 мкс, frame p50/p95 **16 669/16 711** мкс, cpu p50/p95
  1 142/3 653 мкс, gpu p50/p95 1 121/3 626 мкс, heap peak **220 184** байт.
  Против D25/D26 (16 661/16 796 мкс, heap peak 145 360 байт) кадры не
  сдвинулись: цена — только загрузка. `load_us` вырос с 559 895 до 1 053 126
  мкс, то есть чтение и разбор 867 КБ `Lang.dat` плюс 274 записи таблицы
  стоят почти как весь предыдущий путь загрузки; на хосте тот же файл
  разбирается за ~43 мс, так что 476 мкс — это цена эмуляции Vita3K, а не
  ARM32.
  Пик heap +74 824 байт — таблица живёт до конца процесса.
- Комплект: VPK 934 352 B,
  `ecf0bf6706b2f74071d432aef0058264f24a5bfe0288f5a16dabde1b5db70bd3`; ZIP
  208 089 467 B,
  `34c3fa65f3dda3a3e7692ef21ba299913d1d0471ca2c43f7526f42973a1a36dc`
  (в ZIP добавился `CFG/Eng/Lang.dat`, 867 016 B, SHA-256
  `bf870591e96e0f57451b4bac829c43d866972ba093fddd9045ad131b1a99c435`).

## Известные расхождения и что дальше

- Из `TMicroModuleInfo` (0x124 байта) перенесены шесть полей. Не смоделированы
  `Cost`/`Size`/`Fragility`(+по классам урона), маски владельцев и серий
  доминатора, `Equipments`/`AllowedItemTypes`, `Ruins`/`OfferStationTypes`,
  `OnPlanets`, `WeaponMods`, `KindGraph`/`MissileGraph`/`ShotVisual`,
  `BlocksMicroModuleSlot`/`BlocksSpecialSlot`, `RacialRestriction`,
  `SeparatedNumbers`, `NamePrefix`/`Color`/`TextReplace` и `ConfigNameHash`.
  Их читают создатели предметов, которых у порта нет.
- `SF_BonusValue` в оригинале индексирует `StatBonuses[43]` **без** проверки
  диапазона (range checks выключены: в `Rangers.dpr` нет `{$RANGECHECKS}`), то
  есть при `kind = 43` прочитал бы соседнее поле `CostPercent`. Порт бросает.
  То же у `SF_BonusCustomTag` — он индексировал бы `MicroModuleTemplates` без
  проверки. Ни один вызов корпуса за пределы не выходит, а у `BonusValue` и
  `BonusCustomTag` в корпусе нет вызовов вовсе.
- `SF_BonusCustomTag` в оригинале перечитывает `LanguageDataConfig` и берёт
  **первое** вхождение `CustomTag` (`GetParamByPath`), а не склеенное. Для всех
  11 тега-блоков вхождений по одному, так что ответы совпадают.
- `HullSeriesDefinitions`/`HullSeriesCount` (блок `HullType` того же `Lang.dat`,
  `THullTypeInfo` размером $64) не портированы: вместе с ними ждут
  `SeriesCount`, `SeriesNumInCfg` и `FindSeriesByName`, которых в корпусе нет.
- Слайс грузит таблицу **жадно**, хотя ни один `MS_*` её не читает: 476 мкс
  загрузки и 74 КБ пика heap — это честный старт и замеренная цена, которую
  будет с чем сравнить, когда корпус обзаведётся `BonusText`. Ленивая
  загрузка вернула бы эти 476 мкс, но тогда путь не проверял бы ничего.
- Дальше по плану — **D28**, остальная часть микро-модульной группы:
  `ShipSpecialBonuses` 62, `CreateEquipmentWithSpecial` 23,
  `ShipImproveItems` 16, `SpecialToEquipment` 14,
  `BuildListOfMMByPriority` 13, `BonusText` 45, `ModuleToEquipment` 1,
  `ItemImprovement` 1. Она упирается не в таблицу, а в `TEquipment`
  (`CreateGeneratedEquipment`, `ApplySpecialMicroModule`,
  `CreateDefaultItemByType`) и в локализованное описание: `BonusText`
  разворачивает `<bonXxx>`-токены через `GetMicroModuleInfoText`,
  `LocalizedColorText`, `WrapTextInColor` и `ReplaceTextToken`, а 265 из 274
  блоков несут по несколько параметров `Text`, которые надо склеить и
  подставить в них. Параллельно по убыванию вызовов остаются `CurShip` 965,
  `ShipGetBad` 157, `GalaxyTechLevel` 135, `PlanetRace` 85, `Dist` 83 и
  `PlanetOwner` 80.