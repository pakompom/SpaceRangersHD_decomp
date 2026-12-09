# D21 — прогон всех миссий `MS_*.scr` и добивка `SF_*`

## Что сделано

### Слайс

- `port/cpp/tools/srhd_vita_slice.cpp`: блоки `MS_Begin`/`MS_PB` заменены
  общим прогоном. `struct MissionRunStats` + `run_container_scripts(scripts,
  name, turn, stats)` для каждого контейнера `MS_*.scr` делают то же, что
  раньше делала ручная сборка: инициализация переменных, перенос
  `playerStar`/`playerPlanet`/`Star2` на корабли, `turn`, все states
  (entry + body), все dialog/message/answer/action коды. Ошибка `ScriptError`
  /`ScrError` ловится на контейнер: строка `mission script failed: <имя> <текст>`
  и продолжение со следующим файлом.
- Звёзды контейнера кладутся в `ScriptFunState::stars` через `AddStar`, а
  `ship.star` зажимается в диапазон `1..stars.size()` — устаревшее значение из
  переменной больше не может указать за конец списка.
- Пресет квест-флагов (`dFlyQuestBegin`, `dJumpQuestBegin`, `dKillQuestBegin`,
  `dAsteroidQuestBegin`, `dFakeAsteroidQuestBegin`, `dGoodsQuestBegin`,
  `dKillQuestTalkOk`, `dKillQuestPartnerOk`) вынесен в общий код прогона.
- `declare_missing_variables` дедуплицируется по имени (`std::set`): раньше
  одно и то же имя печаталось по разу на каждый контейнер.
- Итоговая строка `mission scripts: files N ok N failed N stars N states …`
  суммирует счётчики по всем контейнерам.

### Слой `script fun`

- `ScriptFunState`: `stars`/`next_ship_id`/`next_planet_id`,
  `main_pirate_planet`, `coalition_defeated_turn`, `random_state`,
  `robot_support`, `scan_locked`, `talk_locked` и миссионные флаги D21
  (`blazer_landing_planet`, `blazer_self_destruct_turn`,
  `keller_finish_requested`, `keller_leave_turn`, `keller_research_star`,
  четыре `terron_*_lock_turn`, `terron_to_star_turn`).
- `StarInfo`, расширенные `PlanetInfo` (`star`, `owner`, `galaxy_id`,
  `ranger_relations`) и `ShipInfo` (`program_counts`, `in_hyperspace`,
  `in_script`, `absolute_script_order`, `partner`, `partnership_days`,
  `pirate_rank`, `ranger_relations`, `no_drop`/`no_scan`/`no_talk`, `x`/`y`,
  `galaxy_id`, `destroy_queued`, `graph_name`, `script_chameleon`).
  `AddShip`/`AddPlanet` теперь проставляют `galaxy_id`; добавлены `AddStar`,
  `FindStar`.
- 41 новый биндинг поверх прежних 52 (итого 93):
  - программы и координаты: `HaveProgramm`, `SetProgramm`, `ShipInHyperSpace`,
    `EtherIdAdd`, `CoordX`, `CoordY`, `ShipSetCoords`;
  - партнёрство и отношения: `ShipIsPartner`, `ShipSetPartner`,
    `RelationToRanger`, `GetShipPirateRank`, `PlanetPirateClan`,
    `CoalitionDefeated`, `ShipInScript`;
  - приказы и замки: `OrderLock`, `OrderJump`, `NoDropToShip`, `NoScanToShip`,
    `NoTalkToShip`, `RobotSupport`, `Rnd`;
  - галактика: `GalaxyStar`, `GalaxyShipId`, `StarShips`, `PlanetToStar`,
    `NearCivilPlanet`, `IdToShip`, `IdToPlanet`, `ShipTypeN`, `ShipDestroyType`;
  - миссии: `BlazerLanding`, `BlazerSelfDestruction`, `KellerKill`,
    `KellerLeave`, `KellerNewResearch`, `TerronWeaponLock`, `TerronGrowLock`,
    `TerronLandingLock`, `TerronToStar`, `BuyTranclucator`, `Chameleon`.
- Четыре новых теста (`test_program_and_hyperspace_builtins`,
  `test_partner_relation_and_lock_builtins`, `test_galaxy_lookup_builtins`,
  `test_galaxy_builtins_errors`, `test_mission_flag_builtins`) —
  `script_fun_tests: OK`, `ctest` 37/37.

### Инструмент символов

- `port/cpp/tools/srhd_script_symbols.cpp` + CMake-таргет
  `srhd_script_symbols` (host): по пакету печатает число контейнеров и списки
  неизвестных функций/переменных со счётчиками контейнеров; опциональный
  префикс имени ограничивает выборку. Ключевые слова (`if`, `while`, …)
  в ветку «вызовы» не попадают.

## Что показал прогон

- Корпус: 40 контейнеров, 40 ok, 0 ошибок.
- Миссии (`MS_*.scr`, 7 файлов): **4 исполняются до конца, 3 обрываются** на
  биндингах объектной модели:
  - `MS_PB.scr` — 22/23 кода, 28 диалоговых строк, 2 звука;
  - `MS_SB1.scr` — 0 кодов (пустой контейнер миссии);
  - `MS_SB2.scr` — 10/11 кодов, 12 диалоговых строк;
  - `MS_Terron.scr` — 66/74 кода, 95 диалоговых строк, 8 вызовов;
  - `MS_Begin.scr` — `Not fun:ShortName`, `MS_Blazer.scr`/`MS_Keller.scr` —
    `Not fun:Name`.
- Итог: `mission scripts: files 7 ok 4 failed 3 stars 5 states 1/4
  codes 98/108 tips 0 sounds 2 dialog 135 calls 8`.
- Неизвестные символы по `MS_*`: было 46 «функций», стало **5** — `Name` (38
  контейнеров), `ShortName` (12), `SetName` (2), `Dialog` (2),
  `UselessItemCreate` (2). По всему корпусу: 229 → 185 неизвестных функций.
- Неизвестных переменных у миссий 24 — это в основном переменные-цели
  (`MS_*_DialogOk`, `CurShip`, `EndState`, `prog*`), которые декларируются
  скриптами и просто отсутствуют в стартовом наборе слайса.

## Проверка

- Vita3K, установленный `.local/vita-test/srhd_vita_slice.vpk`: 60 кадров,
  `exited cleanly`, `verify_vita_run.py --data-root .local/vita-test` → `PASS`.
  Проверка лога теперь проверяет и миссионный блок: регексп на строку
  результата, на строку провала, на объявленные переменные и на итоговую строку
  (`files 7 ok 4 failed 3`).
- perf этого прогона: load 434 756 мкс, decode 4 318 мкс, frame p50/p95
  16 666/16 729 мкс, cpu p50/p95 930/1 793 мкс, gpu p50/p95 910/1 773 мкс,
  heap peak 145 328 байт. Процентили кадров не изменились: 108 выполненных
  кодов и 135 диалоговых строк не видны в кадре.
- `ctest --test-dir /tmp/srhd-d-build` — 37/37; `sha256sum -c SHA256SUMS` — OK.
- Комплект: VPK 841 982 B,
  `caa30e430770d0efc517a4792433cd6dbc273bb938826221c0073c934f726d6d`; ZIP
  207 222 330 B,
  `ec4e589918ecf1c12ec26116fa1d36fcc5ed24eb0f06c6c0081994ed0b353764`
  (данные не менялись, хеш тот же, что и в D20).

## Известные расхождения и что дальше

- `Name`/`ShortName`/`SetName` требуют полиморфной модели объектов: в
  оригинале это `TObject.Name`, а звёзды, планеты, корабли и предметы лежат в
  разных векторах. Пока их нет, три миссии обрываются на первом обращении.
- `Dialog` и `UselessItemCreate` — следующий шаг после модели объектов.
- `BuyTranclucator` создаёт корабль без оборудования (в порте нет таблицы
  экипировки), `BlazerLanding` не сбрасывает цели оружия (оружия нет).
- `NearCivilPlanet` считает «обитаемой» планету с `owner != oiUninhabited`;
  в слайсе планет из контейнера нет, поэтому биндинг покрыт только тестом.
- Коммит по-прежнему не создавался.