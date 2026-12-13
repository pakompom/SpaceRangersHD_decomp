# План выполнения C++/GXM-порта агентами

Дата фиксации плана: 2026-12-08.

Этот документ разбивает перенос на задачи с отдельными владельцами файлов,
которые можно выполнять параллельно. Общая архитектура и критерии проекта
описаны в [плане C++/GXM](native-cpp-gxm-plan.md). Готовые брифы для передачи
задач агентам-исполнителям — в [`docs/agent-briefs/`](agent-briefs/), реестр
стороннего кода — в [`docs/third-party.md`](third-party.md), текущая приёмка —
в [`docs/acceptance-status.md`](acceptance-status.md).

## Цель

Переписать runtime и игровую логику Space Rangers HD на нативный C++ для ARM32
PS Vita, использовать GXM напрямую и сохранить совместимость с ресурсами и
поведением релиза `build-2025-10-13`.

Первый продуктовый рубеж — не пустой графический demo, а реальный путь:

```text
GOG .pkg → C++ чтение → декодирование ресурса Space Rangers
          → GXM upload/draw → present на Vita
```

## Состояние перед началом работ

- Текущий `source/` checkout находится на `main` (`e5317d0`), это prerelease
  2026 года. Его нельзя считать исходником установленного GOG exe.
- В репозитории есть remote ref `origin/build-2025-10-13` (`730bdf6`); именно
  эту версию нужно использовать для сверки игрового поведения и форматов.
  `reference/*.json` связывают с prerelease-хешем `e43a4b15…`, поэтому их
  пригодность для release-сверки отдельно проверяет A1.
- GOG-установка доступна через `SRHD_GOG_ROOT` (в этой среде
  `/mnt/c/Program Files (x86)/GOG Galaxy/Games/Space Rangers HD A War Apart`).
  `Rangers.exe` имеет размер 4 995 584 байт и SHA-256
  `83300344af802bc51e64389c58f047e5afdf195c133048098be3881fae29ed98` —
  совпадает с release. `okgf.dll` имеет SHA-256
  `0ca91f482e1490bcf71da0672d1a72604a591f1b415dbc4c4f329f176eea5d55`,
  тот же хеш, что указан в README `pakompom/okgf` как целевой для HD.
- В `port/cpp/` реализован начальный read-only `.pkg` reader. Host tests
  проходят; извлечение и распаковка реальных `MicroText.gi` и многоблочного
  `2bg.gi` проверены. Формат `.gi` и GXM вывод ещё не реализованы.
- Каталог Max Payne 2 (`/home/ing156/projects/maxPayne2VitaPC`) имеет HEAD
  `98ef8a6` на ветке `t017-main-core-cpu` и dirty worktree. Использовать только
  на чтение; не менять, не сбрасывать и не считать его игровые ресурсы/форматы
  совместимыми. Владелец кода разрешил передачу адаптированных `platform/vita`
  файлов в SRHDW под MIT с атрибуцией (см. A7).
- `psp2cgc` доступен через wine (`local/sony-sdk/bin/psp2cgc` в проекте Max
  Payne 2); блокер shader toolchain снят. Соответствующие разделы
  `native-cpp-gxm-plan.md` обновлены.
- Лицензионные игровые данные остаются локально. Не помещать их в Git,
  fixtures, отчёты, артефакты сборки или VPK.

## Правила параллельной работы

1. На каждую задачу назначается один агент-владелец и указанные ниже файлы.
   Остальные агенты эти файлы только читают; исключение —
   `docs/third-party.md`: его ведёт интегратор, а A6 и A7 передают ему свои
   записи, не редактируя файл параллельно.
2. Агент не переключает ветку в основном checkout и не перезаписывает
   незнакомые локальные изменения. Для release source использовать отдельный
   worktree или чтение `origin/build-2025-10-13`.
3. До общего API-контракта не писать параллельные реализации одного интерфейса.
   Сначала публикуется краткая схема входов/выходов, владения памятью и ошибок.
4. Не менять Pascal `source/` ради удобства порта. C++-код находится только
   внутри `port/cpp/`.
5. `port/cpp/CMakeLists.txt` зарезервирован за интегратором до пакета C:
   отдельные агенты не добавляют туда targets и не правят общие build options.
6. Не переносить код из Max Payne 2 без точной фиксации исходного commit и
   проверки лицензии. Соседний проект всегда read-only.
7. Не подменять неизвестное поведение догадками. Фиксировать открытые вопросы
   и сравнивать результаты с GOG/PC reference.
8. Каждая реализация должна иметь узкие host tests; Vita-specific код также
   должен компилироваться VitaSDK. Результат тестов и ограничения указать в
   handoff агента.
9. Путь к GOG-установке передаётся через `SRHD_GOG_ROOT` и не фиксируется в
   репозитории как константа. Игровые файлы доступны только на чтение; их нельзя
   коммитить, извлекать в fixtures, добавлять в отчёты или упаковывать в VPK.
10. Готовые брифы задач A1–A7: `docs/agent-briefs/`. При расхождении брифа и этого
    плана приоритет у брифа как у более точной спецификации.

## Пакет A — можно запускать одновременно

Все задачи ниже имеют отдельные выходные файлы. Задачи с анализом читают точную
release ref напрямую; им не нужно ждать создания отдельного worktree.

### A1. Закрепить release source и версионное соответствие

- **Тип работы:** read-only анализ плюс отдельная рабочая копия.
- **Владелец:** source/baseline агент.
- **Выход:** `docs/source-baseline.md`; отдельный sibling worktree на
  `build-2025-10-13`, если целевой путь ещё не существует.
- **Сделать:** проверить commit/ref и доступность исходников; подтвердить
  SHA-256 GOG `Rangers.exe` относительно опубликованного релизного хеша;
  зафиксировать, какие ресурсы и executable относятся к этому build.
- **Не делать:** не переключать основной checkout с `main`, не копировать
  GOG-данные в worktree и не переписывать исходники.
- **Готово, когда:** документ содержит commit id, проверяемые хеши, точные
  команды воспроизведения и правило выбора source/data для последующих задач.

### A2. Исследовать формат `.gi`

- **Тип работы:** read-only reverse engineering; затем handoff для decoder.
- **Владелец:** asset-format агент.
- **Выход:** `docs/gi-format-analysis.md`.
- **Сделать:** найти reader/decoder `.gi` в release source; описать заголовок,
  размеры, палитры/каналы, layout, сжатие, варианты и ошибки; сверить минимум
  два файла разных размеров из локального GOG `.pkg`.
- **Не делать:** не сохранять распакованные ресурсы в репозитории и не
  реализовывать собственный формат до фиксации проверяемой спецификации.
- **Готово, когда:** есть layout по смещениям/типам, ссылки на точные source
  units/functions, список неподдержанных вариантов и набор безопасных тестовых
  свойств без копирования игровых данных.

### A3. Проверить переносимое GXM ядро и shader toolchain

- **Тип работы:** read-only технический аудит.
- **Владелец:** Vita/GXM агент.
- **Выход:** `docs/gxm-integration-audit.md`.
- **Сделать:** изучить точные версии Vita/GXM файлов соседнего проекта,
  отделить game-agnostic lifecycle от Max Payne кода; проверить воспроизводимый
  способ компиляции собственных `.gxp`, линковки Vita zlib и VPK.
- **Не делать:** не редактировать соседний проект, не копировать его `.gxp` и
  не считать build-cache доказательством воспроизводимой сборки.
- **Готово, когда:** есть перечень переносимых примитивов, требуемые API,
  зависимости/версии, ограничения лицензий и команда воспроизводимой проверки
  либо чётко описанный блокер shader toolchain.

### A4. Построить карту игровой логики

- **Тип работы:** read-only анализ точной release source.
- **Владелец:** gameplay architecture агент.
- **Выход:** `docs/game-logic-port-map.md`.
- **Сделать:** сгруппировать Pascal units по ответственности; построить
  зависимости и определить точки входа, сериализованные контракты и критичные
  игровые сценарии. Разбить перенос на независимые домены после общего core.
- **Не делать:** не менять Pascal units и не начинать массовый механический
  перевод файлов в C++.
- **Готово, когда:** карта показывает порядок зависимостей и отдельные
  проверяемые этапы для ресурсов/скриптов, galaxy simulation, combat,
  quests/events, save/load, UI и robot battle.

### A5. Укрепить существующий `.pkg` reader

- **Тип работы:** реализация и тестирование.
- **Владелец:** C++ assets агент.
- **Файлы владельца:** `port/cpp/include/srhd/package_reader.hpp`,
  `port/cpp/src/package_reader.cpp`,
  `port/cpp/tests/package_reader_tests.cpp`.
- **Сделать:** проверить границы/переполнения/невалидные offsets, flagged
  entries, пустые файлы, неизвестные kinds, path separators и реальные
  многоблочные записи; исправлять только ошибки этой подсистемы.
- **Не делать:** не менять CMake, `.gi` decoder или GXM код, чтобы не пересечься
  с другими владельцами.
- **Готово, когда:** host tests покрывают валидные и повреждённые записи;
  reader проходит реальные GOG-пакеты без сохранения игровых данных в проекте;
  `arm-vita-eabi-g++` компилирует его исходник.

### A6. Вендорить `okgf` в `port/cpp/third_party`

- **Тип работы:** интеграция MIT-зависимости и техническая проверка.
- **Владелец:** third-party/assets агент.
- **Выход:** `port/cpp/third_party/okgf/`; запись об okgf передаётся
  интегратору для `docs/third-party.md`.
- **Сделать:** зафиксировать commit `pakompom/okgf`, сохранить `LICENSE` и
  `vendor/softfloat/COPYING.txt`, проверить host-сборку и smoke на синтетическом
  буфере; собрать карту «формат `.gi` → функция okgf» для форматов 1/2/3/5/6;
  проверить сборку под Vita или зафиксировать блокер и минимальный сабсет
  буферных декодеров без libpng/libjpeg.
- **Не делать:** не коммитить `okgf.dll`, `.gxp`, проприетарный `psp2cgc` и не
  менять `port/cpp/CMakeLists.txt`.
- **Готово, когда:** commit и лицензии зафиксированы, карта функций передана
  в A2/B1, есть host-сборка и либо Vita-сборка, либо явный блокер.

### A7. Зафиксировать атрибуцию MP2-кода

- **Тип работы:** документальная фиксация и проверка соответствия лицензии.
- **Владелец:** integration/licensing агент.
- **Выход:** запись о Max Payne 2 для `docs/third-party.md` (файл ведёт
  интегратор), запись в `NOTICE.md`, при необходимости правка `LICENSE`.
- **Сделать:** на основе A3 перечислить реально переносимые файлы, для каждого
  записать исходный путь, commit `98ef8a6`, blob прочитанной версии (worktree
  MP2 dirty), объём правок и заменённые MP2-специфичные допущения; добавить
  явное MIT-разрешение владельца от 2026-12-08.
- **Не делать:** не менять worktree MP2, не переносить его игровые данные,
  сцены и `.gxp`.
- **Готово, когда:** реестр стороннего кода полон, `NOTICE.md` покрывает
  адаптированные файлы, формулировка лицензии согласована, нет случайных
  изменений в MP2 или `source/`.

## Пакет B — реализация после анализа

Пакет A (включая A6 и A7) можно выполнять параллельно; A7 использует список
файлов из A3. Перед пакетом B техлид фиксирует краткий
контракт вертикального среза: тип пикселей/строки, владение буферами, ошибки
декодирования, GXM upload interface и способ передачи локального пути к данным.
Изменения C++ API должны быть отражены в одном заголовке до параллельной
реализации.

### B1. Реализовать `.gi` decoder

- **Зависит от:** A1, A2, A5, A6 и контракта вертикального среза.
- **Владелец/каталог:** `port/cpp/include/srhd/assets/`,
  `port/cpp/src/assets/`, отдельные host tests.
- **Ограничение:** не менять `port/cpp/CMakeLists.txt`; регистрацию target
  выполняет интегратор.
- **Результат:** декодированные размеры/пиксели из реальных `.gi` записей,
  проверки переполнений и некорректных заголовков; без GXM-зависимостей.

### B2. Выделить и реализовать минимальный GXM backend

- **Зависит от:** A3, A7 и контракта вертикального среза.
- **Владелец/каталог:** `port/cpp/include/srhd/render/`,
  `port/cpp/src/render/`.
- **Ограничение:** не менять общий CMake; передать интегратору точный список
  Vita libraries, shader outputs и linker options.
- **Результат:** GXM lifecycle, upload текстуры из согласованного формата,
  draw/present и диагностические ошибки; без MP2 scene/game modules.

### B3. Перенести детерминированное C++ core

- **Зависит от:** A1 и A4.
- **Владелец/каталог:** `port/cpp/include/srhd/core/`,
  `port/cpp/src/core/`, `port/cpp/tests/core/`.
- **Результат:** только выбранные общие примитивы исходника (fixed-width
  arithmetic, RNG, строки/кодировки, время и binary readers) с тестами
  семантики Delphi/Win32. Не добавлять API «на будущее» без call site.

### Параллельность B1/B2/B3

B1 и B2 идут независимо только после фиксации общего pixel-buffer контракта;
B1 дополнительно ждёт вендоренный okgf (A6), B2 — лицензионную атрибуцию (A7).
B3 не должен менять asset/render заголовки. Каждый владелец пишет в свою
поддиректорию. Интеграцию и CMake-конфликты разбирает отдельный интегратор.

## Пакет C — сборка первого продуктового среза

### C1. Интегрировать resource → GXM → present

- **Зависит от:** B1 и B2.
- **Владелец:** интегратор.
- **Файлы владельца:** `port/cpp/CMakeLists.txt` и точки входа приложения.
- **Результат:** приложение читает ресурс из пользовательской GOG-установки,
  декодирует и выводит его на реальной Vita; никаких игровых данных в VPK.
- **Приёмка:** одинаковый ресурс сверяется с PC reference; загрузка, draw,
  present, ошибки файлов и выход по кнопке проверяются на устройстве.

### C2. Зафиксировать baseline производительности

- **Зависит от:** C1.
- **Результат:** frame-time p50/p95, CPU/GPU время, пиковая память и время
  загрузки на выбранном устройстве; профили без предположений о частотах.
  Промежуточный emulator-only замер — [`docs/c2-performance-baseline.md`](c2-performance-baseline.md);
  физическая Vita и audio underruns остаются открытыми; GPU-тайминг через
  notification region реализован и измерен в Vita3K.

## Пакет D — перенос игровой логики

После A4 и B3 вести миграцию группами по зависимости, не назначая двум агентам
одни и те же units/файлы. Прогресс доменов: ресурсы/конфиги и save-контракт —
[`docs/d1-resource-port-status.md`](d1-resource-port-status.md), базовые модели и
состояние галактики — [`docs/d3-models-galaxy-status.md`](d3-models-galaxy-status.md),
бой и численное ядро хода — [`docs/d4-combat-simulation-status.md`](d4-combat-simulation-status.md),
квесты и вычисление выражений — [`docs/d5-quests-status.md`](d5-quests-status.md),
полное состояние сохранения — [`docs/d6-save-state-status.md`](d6-save-state-status.md),
UI/управление и robot battle — [`docs/d7-ui-robot-status.md`](d7-ui-robot-status.md),
ход галактики и планирование боя — [`docs/d8-next-day-status.md`](d8-next-day-status.md),
восстановление состояния — [`docs/d9-runtime-restore-status.md`](d9-runtime-restore-status.md),
оставшиеся шаги хода — [`docs/d10-next-day-remaining-status.md`](d10-next-day-remaining-status.md),
скриптовый движок — [`docs/d11-script-status.md`](d11-script-status.md),
массивы/`for` — [`docs/d12-script-arrays-status.md`](d12-script-arrays-status.md),
функции/исключения — [`docs/d13-script-functions-status.md`](d13-script-functions-status.md),
мост скриптов к рантайму — [`docs/d14-script-host-status.md`](d14-script-host-status.md),
скриптовый прогон в слайсе — [`docs/d15-slice-script-status.md`](d15-slice-script-status.md),
контейнер `.scr` и его чтение в слайсе —
[`docs/d16-script-definition-status.md`](d16-script-definition-status.md),
слой `script fun` и прогон кода `.scr` в слайсе —
[`docs/d17-script-fun-status.md`](d17-script-fun-status.md),
коды состояний и биндинги состояния корабля —
[`docs/d18-script-states-status.md`](d18-script-states-status.md),
товары/руины/цель корабля —
[`docs/d19-goods-ruins-status.md`](d19-goods-ruins-status.md),
обход корпуса `.scr` контейнеров —
[`docs/d20-script-corpus-status.md`](d20-script-corpus-status.md),
общий прогон миссий `MS_*.scr` и добивка `SF_*` —
[`docs/d21-mission-run-status.md`](d21-mission-run-status.md),
модель объектов и `Name`/`ShortName`/`SetName`/`Dialog`/`UselessItemCreate` —
[`docs/d22-object-model-status.md`](d22-object-model-status.md),
семейство `Array*` и расклад ячеек корпуса —
[`docs/d23-array-status.md`](d23-array-status.md),
модель `TItem` и создатели/читатели предмета —
[`docs/d24-item-status.md`](d24-item-status.md),
контейнеры корабля и привязка предмета к скрипту —
[`docs/d25-ship-container-status.md`](d25-ship-container-status.md),
планета, магазин, хранилище и состояние предмета —
[`docs/d26-planet-shop-storage-status.md`](d26-planet-shop-storage-status.md),
конфигурация микро-модулей `CFG/<Lang>/Lang.dat` и группа `Bonus*` —
[`docs/d27-micro-module-config-status.md`](d27-micro-module-config-status.md),
текст микро-модулей (`BonusText`, `BuildListOfMMByPriority`) и запись
аргумента билтинга обратно в переменную —
[`docs/d28-micro-module-text-status.md`](d28-micro-module-text-status.md),
аксессоры галактики/планеты/звезды/корабля (`GroupShip`, `GroupSetBad`,
`ShipGetBad`, `ShipSetBad`, `ShipSpeed`, `ShipOwner`, `GetOwner`, `PlanetOwner`,
`PlanetRace`, `StarOwner`, `NoComeKlingToStar`, `StarPlanets`, `GalaxyTechLevel`,
`GotoGov`) —
[`docs/d29-galaxy-accessors-status.md`](d29-galaxy-accessors-status.md),
модель `TEquipment` и биндинги специальных модулей (`ShipSpecialBonuses`,
`CreateEquipmentWithSpecial`, `SpecialToEquipment`, `ModuleToEquipment`,
`ItemImprovement`) —
[`docs/d30-equipment-status.md`](d30-equipment-status.md),
прокачка корабля (`ShipImproveItems`) —
[`docs/d31-ship-improve-status.md`](d31-ship-improve-status.md),
звёздное соседство (`GalaxyStars`, `StarNearbyStars`, `StarNearbyStarsDist`,
`DistToNearestEnemySystem`, `StarCustomFaction`) —
[`docs/d32-star-neighbourhood-status.md`](d32-star-neighbourhood-status.md),
обслуживание корабля (`ShipFreeSpace`, `ShipFuel`, `ShipRefuel`,
`ShipRepairEq`) —
[`docs/d33-ship-service-status.md`](d33-ship-service-status.md),
пиратский статус и текстовые теги (`RaisePirateRank`, `ShipInPirateClan`,
`ShipInFear`, `DeleteTags`) —
[`docs/d34-pirate-and-tags-status.md`](d34-pirate-and-tags-status.md),
запросы по галактике и флаги (`FindPlanet`, `ControlledSystems`, `NoLanding`,
`NoJump`, `HullType`, `ShipPilotRace`) —
[`docs/d35-galaxy-queries-status.md`](d35-galaxy-queries-status.md),
космическая геометрия (`Dist`, `Angle`, `Dist2Star`) —
[`docs/d36-space-geometry-status.md`](d36-space-geometry-status.md),
ранги, пиратский статус и тюрьма (`ShipRank`, `ShipPirateRankPoints`,
`PirateType`, `ShipJoinsClan`, `ShipInPrison`, `PirateWin`, …) —
[`docs/d37-pirate-ranks-status.md`](d37-pirate-ranks-status.md),
дыры (`GalaxyHoles`, `StarHoles`, `HoleStar1/2`, `HoleX1..Y2`,
`HoleTurnCreate`, `HoleMap`, `HoleCreate2`) —
[`docs/d38-holes-status.md`](d38-holes-status.md),
приказы корабля (`ShipIsTakeoff`, `OrderFollowShip`, `ShipOrder`,
`ShipOrderData1/2`, `ShipOrderObj`, `OrderMove`, `ShipTurnBeforeEndOrder`) —
[`docs/d39-orders-status.md`](d39-orders-status.md),
навыки/статус/статистика/концовка (`ShipSkill`, `ShipStatus`, `ShipStatistic`,
`StarBattle`, `AutoBattle`, `EndGame`) —
[`docs/d40-skills-stats-status.md`](d40-skills-stats-status.md),
автономный модуль перелётов (`srhd_game_travel`, `advance_ship_order`) —
[`docs/d41-travel-module-status.md`](d41-travel-module-status.md),
планетная наука (`FindPlanetByAdvancement`, `PlanetEco`) —
[`docs/d42-planet-science-status.md`](d42-planet-science-status.md),
список перелёта (`StarListToTransitPlanetList`) —
[`docs/d43-star-transit-status.md`](d43-star-transit-status.md),
созвездия и сектора (`GalaxySectors`, `StarToCon`, `ConStars`, `ConStar`,
`SectorVisible`, `ConNear`) —
[`docs/d44-constellations-status.md`](d44-constellations-status.md),
перемирие (`TruceBetweenShips`) —
[`docs/d45-truce-status.md`](d45-truce-status.md),
диалог/богатство/партнёры (`GetTalkShip`, `GetTalkType`, `ShipWealth`,
`ShipPartners`) —
[`docs/d46-talk-status.md`](d46-talk-status.md),
игровая дата (`GameDateTxtByTurn`) —
[`docs/d47-game-date-status.md`](d47-game-date-status.md),
текстовый квест и состояние (`StartTextQuest`, `StateIs`) —
[`docs/d48-text-quest-state-status.md`](d48-text-quest-state-status.md),
список целей квеста (`BuildListOfQuestPossibleLocations`) —
[`docs/d49-quest-locations-status.md`](d49-quest-locations-status.md),
модуль хрупкости корпуса (`srhd_game_item`, `hull_fragility`) —
[`docs/d50-hull-fragility-module-status.md`](d50-hull-fragility-module-status.md),
подключение хрупкости (`HullDamageSuspectibility`, загрузчик таблиц) —
[`docs/d51-hull-fragility-wiring-status.md`](d51-hull-fragility-wiring-status.md),
достижения-заглушки и аксессоры (`GetAchievement*`, `TalkByAI`,
`GetShipHomePlanet`, `ShipGroup`, `ShipInCurScript`) —
[`docs/d52-achievements-misc-status.md`](d52-achievements-misc-status.md),
мост перелётов и `OrderJumpHole` (`advance_ship_orders`) —
[`docs/d53-travel-bridge-status.md`](d53-travel-bridge-status.md),
`CapitalShipStats` и `GalaxyDiffLevels` —
[`docs/d54-capital-ship-stats-status.md`](d54-capital-ship-stats-status.md),
спец-корабли, `ExtremalTakeOff`, киллы и спонсор руин —
[`docs/d55-special-ships-status.md`](d55-special-ships-status.md),
`RangerBaseNodes`, `PlayerPirates`, `CanSellItem` —
[`docs/d56-base-nodes-status.md`](d56-base-nodes-status.md),
закрытие неизвестных функций корпуса миссий (0 missing functions) —
[`docs/d57-mission-corpus-closure-status.md`](d57-mission-corpus-closure-status.md),
закрытие неизвестных переменных корпуса (0 missing variables) —
[`docs/d58-mission-corpus-variables-status.md`](d58-mission-corpus-variables-status.md),
закрытие полного scope оригинала (0 missing functions, 0 missing constants) —
[`docs/d59-scope-closure-status.md`](d59-scope-closure-status.md),
генерация галактики, срез G1 (раскладка звёзд, `srhd_game_generation`) —
[`docs/g1-galaxy-layout-status.md`](g1-galaxy-layout-status.md),
генерация галактики, срез G2 (созвездия) —
[`docs/g2-constellations-status.md`](g2-constellations-status.md),
генерация галактики, срез G3 (планеты) —
[`docs/g3-planets-status.md`](g3-planets-status.md),
генерация галактики, срез G4 (мост в ScriptFunState) —
[`docs/g4-galaxy-bridge-status.md`](g4-galaxy-bridge-status.md),
экономика, срез B1 (поля и бюджеты) —
[`docs/b1-economy-status.md`](b1-economy-status.md),
экономика, срез B2 (ShipRefit) —
[`docs/b2-ship-refit-status.md`](b2-ship-refit-status.md),
экономика, срез B3 (BuyPirate/BuyTransport/BuyWarrior) —
[`docs/b3-buy-ships-status.md`](b3-buy-ships-status.md),
экономика, срез B4 (BuyRanger) —
[`docs/b4-buy-ranger-status.md`](b4-buy-ranger-status.md),
ходовой цикл, срез T1 —
[`docs/t1-turn-cycle-status.md`](t1-turn-cycle-status.md),
ходовой цикл, срез T2 (поля) —
[`docs/t2-turn-fields-status.md`](t2-turn-fields-status.md),
ходовой цикл, срез T3 (takeoff/enter star) —
[`docs/t3-takeoff-enter-star-status.md`](t3-takeoff-enter-star-status.md),
ходовой цикл, срез T4 (jump/free flight) —
[`docs/t4-can-jump-free-flight-status.md`](t4-can-jump-free-flight-status.md),
D8b скриптовый ход (`RunTurnCode`) —
[`docs/d8b-turn-script-engine-status.md`](d8b-turn-script-engine-status.md),
D8c сохранение активных скриптов —
[`docs/d8c-script-save-status.md`](d8c-script-save-status.md),
D8d сериализация скриптового состояния —
[`docs/d8d-script-state-save-status.md`](d8d-script-state-save-status.md),
D10c домен планетарных боёв (RobotsMap, robotcomplate.dat) —
[`docs/d10c-planet-battles-status.md`](d10c-planet-battles-status.md),
конфиг оборудования C1 (`Items.*`) —
[`docs/c1-equipment-config-status.md`](c1-equipment-config-status.md),
конфиг C2 (экипировка по размерам) —
[`docs/c2-equipment-spawn-status.md`](c2-equipment-spawn-status.md),
конфиг C3 (серии корпусов) —
[`docs/c3-hull-series-status.md`](c3-hull-series-status.md),
конфиг C4 (масштаб серии) —
[`docs/c4-hull-scaling-status.md`](c4-hull-scaling-status.md),
конфиг C5 (слоты корпуса) —
[`docs/c5-hull-slots-status.md`](c5-hull-slots-status.md),
конфиг C6 (цена корпуса) —
[`docs/c6-hull-cost-status.md`](c6-hull-cost-status.md),
конфиг C7 (цены оборудования) —
[`docs/c7-equipment-costs-status.md`](c7-equipment-costs-status.md),
C8a (сток магазина планеты) —
[`docs/c8a-planet-shop-status.md`](c8a-planet-shop-status.md),
C8b (покупка оборудования) —
[`docs/c8b-buy-equipment-status.md`](c8b-buy-equipment-status.md),
C8c (ремонт-робот/крюк/деф) —
[`docs/c8c-shop-extra-status.md`](c8c-shop-extra-status.md),
C8d (оружие) —
[`docs/c8d-weapons-status.md`](c8d-weapons-status.md),
C8e (замена/перепродажа) —
[`docs/c8e-buy-value-status.md`](c8e-buy-value-status.md),
C8f (оценка по статам) —
[`docs/c8f-effectiveness-status.md`](c8f-effectiveness-status.md),
UI U1 (HUD-оверлей) —
[`docs/u1-hud-overlay-status.md`](u1-hud-overlay-status.md),
UI U2/U3 (текст, CPU-кадр) —
[`docs/u2u3-text-frame-status.md`](u2u3-text-frame-status.md),
UI U4 (экраны) —
[`docs/u4-screens-status.md`](u4-screens-status.md),
UI U5 (выделение и управление) —
[`docs/u5-selection-input-status.md`](u5-selection-input-status.md),
UI U6 (Return/скролл/ввод) —
[`docs/u6-actions-scroll-status.md`](u6-actions-scroll-status.md),
UI U7 (раскладка из UI-конфига) —
[`docs/u7-layout-status.md`](u7-layout-status.md),
UI U8 (мост ввода) —
[`docs/u8-input-menu-status.md`](u8-input-menu-status.md),
UI U9 (screen loop, события) —
[`docs/u9-screen-loop-status.md`](u9-screen-loop-status.md),
UI U10 (реальная UI-раскладка) —
[`docs/u10-real-layout-status.md`](u10-real-layout-status.md),
UI U11 (hit-test и курсор) —
[`docs/u11-hit-test-cursor-status.md`](u11-hit-test-cursor-status.md),
UI U12 (индекс ресурсов) —
[`docs/u12-cache-index-status.md`](u12-cache-index-status.md),
UI U13 (клики по кнопкам) —
[`docs/u13-click-actions-status.md`](u13-click-actions-status.md),
UI U14 (GI-арт из пакета) —
[`docs/u14-gi-art-status.md`](u14-gi-art-status.md),
UI U15 (арт HUD-кнопок) —
[`docs/u15-button-art-status.md`](u15-button-art-status.md),
UI U16 (арт оставшихся кнопок) —
[`docs/u16-remaining-buttons-status.md`](u16-remaining-buttons-status.md),
UI U17 (все 11 кнопок) —
[`docs/u17-all-buttons-status.md`](u17-all-buttons-status.md),
UI U18 (действие на карте) —
[`docs/u18-map-action-status.md`](u18-map-action-status.md),
аркада A1 (парсер .map) —
[`docs/a1-arcade-map-status.md`](a1-arcade-map-status.md),
аркада A2 (зоны/полигоны) —
[`docs/a2-arcade-zones-polygons-status.md`](a2-arcade-zones-polygons-status.md),
аркада A3 (рендер карты) —
[`docs/a3-arcade-render-status.md`](a3-arcade-render-status.md),
аркада A4 (перспектива/полигоны) —
[`docs/a4-arcade-perspective-status.md`](a4-arcade-perspective-status.md),
аркада A5 (физика/World::step) —
[`docs/a5-arcade-world-status.md`](a5-arcade-world-status.md),
аркада A6 (гравитация/урон зон) —
[`docs/a6-arcade-zones-status.md`](a6-arcade-zones-status.md),
аркада A7 (коллизии/отражение) —
[`docs/a7-arcade-collision-status.md`](a7-arcade-collision-status.md),
аркада A8 (оружие/снаряды) —
[`docs/a8-arcade-weapons-status.md`](a8-arcade-weapons-status.md),
аркада A9a (цикл) —
[`docs/a9a-arcade-loop-status.md`](a9a-arcade-loop-status.md),
аркада A9b1 (камера/маркеры) —
[`docs/a9b1-camera-markers-status.md`](a9b1-camera-markers-status.md),
аркада A9b2 (перепроекция/бары) —
[`docs/a9b2-reprojection-status.md`](a9b2-reprojection-status.md),
аркада A9b3 (homing-оружие) —
[`docs/a9b3-homing-status.md`](a9b3-homing-status.md),
аркада A9b4 (навигация/repel) —
[`docs/a9b4-navigation-status.md`](a9b4-navigation-status.md),
аркада A9b5 (переходы/награды) —
[`docs/a9b5-transitions-rewards-status.md`](a9b5-transitions-rewards-status.md),
аркада A9b6 (offscreen) —
[`docs/a9b6-offscreen-status.md`](a9b6-offscreen-status.md),
аркада A9b7 (phase/exit) —
[`docs/a9b7-phase-status.md`](a9b7-phase-status.md),
аркада A9b8 (W02/W05) —
[`docs/a9b8-w02-w05-status.md`](a9b8-w02-w05-status.md),
аркада A9b9 (манёвры) —
[`docs/a9b9-maneuvers-status.md`](a9b9-maneuvers-status.md),
аркада A9b10 (сенсоры/обход) —
[`docs/a9b10-sensors-status.md`](a9b10-sensors-status.md),
аркада A9b11 (8 сенсоров/камера) —
[`docs/a9b11-sensors-camera-status.md`](a9b11-sensors-camera-status.md),
аркада A9b12 (награды) —
[`docs/a9b12-rewards-status.md`](a9b12-rewards-status.md),
аркада A9b13 (journey) —
[`docs/a9b13-journey-status.md`](a9b13-journey-status.md),
аркада A9b14 (GAI-парсер) —
[`docs/a9b14-gai-status.md`](a9b14-gai-status.md),
аркада A9b15 (GAI decode) —
[`docs/a9b15-gai-decode-status.md`](a9b15-gai-decode-status.md),
аркада A9b16 (blit) —
[`docs/a9b16-blit-status.md`](a9b16-blit-status.md),
аркада A9b17 (GAI origin) —
[`docs/a9b17-gai-origin-status.md`](a9b17-gai-origin-status.md),
аркада A9b18 (session) —
[`docs/a9b18-session-status.md`](a9b18-session-status.md),
аркада A9b19 (награды) —
[`docs/a9b19-reward-status.md`](a9b19-reward-status.md),
аркада A9b20 (GAI LRU) —
[`docs/a9b20-gai-cache-status.md`](a9b20-gai-cache-status.md),
аркада A9b21 (respawn) —
[`docs/a9b21-respawn-status.md`](a9b21-respawn-status.md),
аркада A9b22 (GAI-анимация) —
[`docs/a9b22-gai-anim-status.md`](a9b22-gai-anim-status.md),
аркада A9b23 (выдача наград) —
[`docs/a9b23-reward-delivery-status.md`](a9b23-reward-delivery-status.md),
аркада A9b24 (анимация на корабль) —
[`docs/a9b24-ship-anim-status.md`](a9b24-ship-anim-status.md),
аркада A9b25 (map cache) —
[`docs/a9b25-map-cache-status.md`](a9b25-map-cache-status.md),
аркада A9b26 (GXM update) —
[`docs/a9b26-gxm-update-status.md`](a9b26-gxm-update-status.md),
аркада A9b27 (растеризация) —
[`docs/a9b27-map-raster-status.md`](a9b27-map-raster-status.md),
аркада A9b28 (compose) —
[`docs/a9b28-compose-status.md`](a9b28-compose-status.md),
аркада A9b29 (полигоны) —
[`docs/a9b29-polygon-status.md`](a9b29-polygon-status.md),
аркада A9b30 (ship-ассеты) —
[`docs/a9b30-ship-assets-status.md`](a9b30-ship-assets-status.md),
аркада A9b31 (обводка) —
[`docs/a9b31-polygon-outline-status.md`](a9b31-polygon-outline-status.md),
аркада A9b32 (compose base) —
[`docs/a9b32-compose-base-status.md`](a9b32-compose-base-status.md),
аркада A9b33 (HSAI) —
[`docs/a9b33-hsai-status.md`](a9b33-hsai-status.md),
аркада A9b34 (painter) —
[`docs/a9b34-painter-sort-status.md`](a9b34-painter-sort-status.md),
аркада A9b35 (HSAI-анимация) —
[`docs/a9b35-hsai-anim-status.md`](a9b35-hsai-anim-status.md),
аркада A9b36 (ship-состояния) —
[`docs/a9b36-ship-states-status.md`](a9b36-ship-states-status.md),
аркада A9b37 (opt-in compose) —
[`docs/a9b37-compose-optin-status.md`](a9b37-compose-optin-status.md),
аркада A9b38 (z-buffer) —
[`docs/a9b38-zbuffer-status.md`](a9b38-zbuffer-status.md),
аркада A9b39 (ship visual) —
[`docs/a9b39-ship-visual-status.md`](a9b39-ship-visual-status.md),
аркада A9b40 (depth линий) —
[`docs/a9b40-line-depth-status.md`](a9b40-line-depth-status.md),
аркада A9b41 (ship-клипы) —
[`docs/a9b41-ship-sprites-status.md`](a9b41-ship-sprites-status.md),
аркада A9b42 (кэш base) —
[`docs/a9b42-base-cache-status.md`](a9b42-base-cache-status.md),
аркада A9b43 (pivot) —
[`docs/a9b43-sprite-pivot-status.md`](a9b43-sprite-pivot-status.md),
аркада A9b44 (поворот) —
[`docs/a9b44-sprite-rotation-status.md`](a9b44-sprite-rotation-status.md),
аркада A9b45 (масштаб) —
[`docs/a9b45-sprite-scale-status.md`](a9b45-sprite-scale-status.md),
аркада A9b46 (velocity facing) —
[`docs/a9b46-velocity-facing-status.md`](a9b46-velocity-facing-status.md),
аркада A9b47 (camera facing) —
[`docs/a9b47-camera-facing-status.md`](a9b47-camera-facing-status.md),
аркада A9b48 (demo-спрайты) —
[`docs/a9b48-demo-sprites-status.md`](a9b48-demo-sprites-status.md),
аркада A9b49 (общий HSAI-кэш) —
[`docs/a9b49-shared-hsai-status.md`](a9b49-shared-hsai-status.md),
аркада A9b50 (порядок спрайтов) —
[`docs/a9b50-sprite-order-status.md`](a9b50-sprite-order-status.md),
аркада A9b51 (второй HSAI) —
[`docs/a9b51-multi-hsai-status.md`](a9b51-multi-hsai-status.md),
аркада A9b52 (третий HSAI) —
[`docs/a9b52-third-hsai-status.md`](a9b52-third-hsai-status.md),
аркада A9b53 (depth спрайтов) —
[`docs/a9b53-sprite-depth-status.md`](a9b53-sprite-depth-status.md),
аркада A9b54 (depth карты) —
[`docs/a9b54-map-depth-sprites-status.md`](a9b54-map-depth-sprites-status.md),
аркада A9b55 (hull bars) —
[`docs/a9b55-hull-bars-status.md`](a9b55-hull-bars-status.md),
аркада A9b56 (масштаб hull bars) —
[`docs/a9b56-hull-bar-scale-status.md`](a9b56-hull-bar-scale-status.md),
аркада A9b57 (единый depth) —
[`docs/a9b57-shared-depth-status.md`](a9b57-shared-depth-status.md),
аркада A9b58 (щиты) —
[`docs/a9b58-shield-bars-status.md`](a9b58-shield-bars-status.md),
аркада A9b59 (симуляция щитов) —
[`docs/a9b59-shield-sim-status.md`](a9b59-shield-sim-status.md),
аркада A9b60 (задержка щита) —
[`docs/a9b60-shield-regen-delay-status.md`](a9b60-shield-regen-delay-status.md),
аркада A9b61 (щит вне боя) —
[`docs/a9b61-shield-out-of-combat-status.md`](a9b61-shield-out-of-combat-status.md),
аркада A9b62 (зоны и щит) —
[`docs/a9b62-zone-damage-shield-status.md`](a9b62-zone-damage-shield-status.md),
аркада A9b63 (заряд оружия) —
[`docs/a9b63-weapon-charge-status.md`](a9b63-weapon-charge-status.md),
аркада A9b64 (реген патронов) —
[`docs/a9b64-ammo-recharge-status.md`](a9b64-ammo-recharge-status.md),
аркада A9b65 (патроны вне боя) —
[`docs/a9b65-ammo-out-of-combat-status.md`](a9b65-ammo-out-of-combat-status.md),
аркада A9b66 (HUD оружия) —
[`docs/a9b66-weapon-hud-status.md`](a9b66-weapon-hud-status.md),
аркада A9b67 (живой HUD-текст) —
[`docs/a9b67-hud-text-status.md`](a9b67-hud-text-status.md),
аркада A9b68 (HUD по §3.2) —
[`docs/a9b68-hud-design-status.md`](a9b68-hud-design-status.md):

1. Ресурсный поиск, конфигурации и скрипты.
2. Базовые модели кораблей, предметов, фракций и мира.
3. Galaxy simulation, AI и обычный бой.
4. Quests, events и диалоги.
5. Save/load и восстановление состояния между запусками.
6. UI/управление, затем robot battle и optional systems.

Каждую группу можно дробить на отдельные домены после стабилизации общих типов.
Для каждой нужны: описание поведения оригинала, тестовые сценарии без game
assets, сравнение с GOG/PC reference и явный список известных расхождений.

## Пакет V — играбельный вертикальный срез (2026-12-13)

Пакет собран в одном проходе по плану
`.kilo/plans/1797081283179-playable-vertical-slice.md`; состояние и маркеры
Vita3K — в [`docs/acceptance-status.md`](acceptance-status.md).

| Этап | Файлы | Проверка |
|---|---|---|
| V1. Канонические часы и фазы хода | `game/turn/galaxy_turn.{hpp,cpp}`, `game/runtime/galaxy_runtime.{hpp,cpp}`, `game/script_fun/script_fun.{hpp,cpp}`, `game/turn_extra/turn_extra.{hpp,cpp}` | `galaxy_turn_tests`, `galaxy_runtime_tests`, `script_engine_tests` |
| V2. Bootstrap новой игры | `game/session/game_session.{hpp,cpp}` | `session_tests` |
| V3. Front-end и ASCII-клавиатура | `game/session/ascii_keyboard.{hpp,cpp}`, `game/session/views.{hpp,cpp}` | `session_view_tests` |
| V4. Сцена звезды, приказы, конец хода | `game/session/game_session.{hpp,cpp}` | `session_tests` |
| V5. Аркадный бой по кнопке | `game/session/arcade_bridge.{hpp,cpp}` | `session_tests` |
| V6. Формат сохранения среза | `game/session/slice_save.{hpp,cpp}` | `slice_save_tests` |
| V7. Тонкий Vita-бинарь | `tools/srhd_vita_game.cpp`, `tools/verify_vita_game_run.py`, `CMakeLists.txt` | Vita3K, verifier `PASS` |

Правила, которые пакет V добавляет к общим критериям:

- `GalaxyState::current_turn` — единственные часы. `ScriptFunState::turn` и
  `current_turn` — зеркало; запись из скрипта (`CurTurn(x)`) идёт через
  `turn_writer` в канонический счётчик. Зеркало обновляется в `run_turn()`,
  а не в `SetTurn`/`load()`: `current_turn` сериализуется, поэтому зеркалирование
  в этих путях меняет `state_hash()`.
- `GalaxyRuntime::state_hash()` — значение, зафиксированное принятым прогоном
  `srhd_vita_slice` (`hash 0_1078777306`). Расширять его нельзя; для полного
  покрытия есть `full_state_hash()`, который использует срез. `script_host_tests`
  держит это значение под контролем.
- Любое поле-обратная ссылка (`id`/`handle`) в `ScriptFunState` либо
  сериализуется, либо восстанавливается при загрузке. Молчаливая потеря
  хэндла меняет поведение игры после save/load.
- `srhd_vita_slice` и `verify_vita_run.py` не меняются: у нового бинаря свои
  target, VPK, маркеры и verifier.
- `vita_create_vpk` накапливает флаги в `VITA_PACK_VPK_FLAGS` и
  `VITA_MKSFOEX_FLAGS` и в вызывающей области, и в кэше, поэтому второй пакет
  в том же `CMakeLists.txt` должен чистить обе области до и после вызова.

## Общие критерии приёмки

- Тесты не используют реальные GOG-файлы как committed fixtures.
- Декодеры проверяют длины, offsets, размеры аллокаций и возвращают явную
  ошибку на повреждённом вводе.
- Host tests проходят; Vita код компилируется VitaSDK; smoke test выполняется
  на устройстве, когда доступно.
- Любой повторно используемый код Max Payne документирует точный источник,
  лицензию, изменения и заменённые MP2-specific assumptions.
- Нет случайных изменений в `source/`, соседнем `maxPayne2VitaPC` или
  пользовательских `.vscode/`/прочих несвязанных файлах.
- Результаты всех агентов интегрируются в одном review; никто не объявляет
  порт завершённым после одного экрана или успешной компиляции.
