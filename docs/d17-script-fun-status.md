# Пакет D, шаг 17: слой `script fun` и прогон кода `.scr` в слайсе

Дата: 2026-12-09. Продолжение `docs/d16-script-definition-status.md`.

## D17 — биндинги `aScriptFun.pas`

Файлы: `port/cpp/include/srhd/game/script_fun/script_fun.hpp`,
`port/cpp/src/game/script_fun/script_fun.cpp`,
`port/cpp/tests/game/script_fun/script_fun_tests.cpp`.

- `ScriptFunState` — состояние миссионного скрипта: корабли
  (`ShipInfo`, id 1-based, 0 = nil как `TShip(nil)`), привязки групп,
  подсказки (`Tips`/`TipsState`), журнал звуков, журнал диалога, ether-записи,
  `GalaxyEvents`, новости планет, dialog overrides, счётчик вызовов
  заглушек, `domiks_defeated`/`dialog_index`/`current_state`/`skip_greeting`.
- `make_script_fun_builtins(state)` — 52 биндинга поверх
  `BuiltinRegistry`: `Player`, `GroupToShip`, `GroupCount`, `ShipName`,
  `ShipMoney` (get/set), `ShipStar`, `GetShipPlanet`, `ShipType`, `ShipOut`,
  `ShipDestroy`, `ShipInStar`, `ShipInNormalSpace`, `Id`, `EtherIdDelete`,
  `Tips`, `TipsState`, `CurTurn`, `Sound`, `CT`, `Format`, `DText`, `DAdd`,
  `DChange`, `DAnswer`, `ChangeState`, `SkipGreeting`, `ItemExist`,
  `GoodsCount`, `PlanetSetGoods`, `AddPlanetNews`, `BuildRuins`, `StarRuins`,
  `GetShipRuins`, `GoodsRuinsForBuy`, `DecayGoods`, `UpsurgeGoods`, `CountIn`,
  `Ether`, `EtherState`, `GalaxyEvents`, `GalaxyEventType`, `GalaxyEventDate`,
  `GalaxyEventData`, `NoTargetToShip`, `OrderLanding`, `OrderNone`,
  `ShipFuelLow`, `HullDamage`, `TransferShip`, `ShipJoin`,
  `AddDialogOverride`, `DomiksDefeated`.
- `Format` повторяет арифметику Pascal (`count = (argc - 1) / 2`,
  хвостовой цвет при `count * 2 + 1 < argc`); `CT` — тождественный поиск
  (таблицы локализации нет).
- Посчитано по-настоящему — 37 биндингов, заглушек — 15 (пишутся в
  `state.calls`): `ShipType`, `ItemExist`, `GoodsCount`, `PlanetSetGoods`,
  `BuildRuins`, `StarRuins`, `GetShipRuins`, `GoodsRuinsForBuy`, `DecayGoods`,
  `UpsurgeGoods`, `ShipFuelLow`, `HullDamage`, `NoTargetToShip`,
  `OrderLanding`, `OrderNone`.
- `ToUtf8`/`ToUtf16` — мост UTF-16 (`.scr`) ↔ UTF-8 (движок).
- Ошибки: nil-корабль (id 0), неверное число аргументов, неизвестная группа.
- Тесты: 18 функций; `MS_Begin` init+turn, коды диалога `MS_PB`, ошибки.
- CMake: библиотека `srhd_game_script_fun` + тест `script_fun_tests`;
  host `ctest` — 37/37.

## Интеграция в слайс

- `srhd_vita_slice` линкует `srhd_game_script_fun` и после сводки контейнера:
  - **миссионный скрипт**: `MS_Begin.scr` → `init_code` + `turn_code`;
    группы контейнера привязываются к кораблям по порядку объявлений
    (порядок совпадает с константами `grRC/grSB/grMC/grDron/grPlayer/
    grPartner/FakeAsteroid`), звёзды/планеты корабля берутся из переменных
    скрипта (`playerStar`/`playerPlanet`/`Star2`), квестовые флаги
    (`dFlyQuestBegin` и др.) выставляются вручную — это состояние кампании,
    которого в слайсе нет;
  - **диалоговый скрипт**: `MS_PB.scr` → код диалога, все 7 сообщений и
    коды 7 ответов/действий.
- `declare_missing_variables()` — токенизирует код и объявляет неизвестные
  идентификаторы (не вызовы) как пустые переменные: в оригинале они приходят
  из других `.scr` (`MS_Begin_GoSB`, `t_Medicine`, `MS_PB_DialogOk`).
  Каждый случай логируется строкой `script variable declared: …`.

## Проверка Vita3K

Лог приложения (`ux0:data/srhd/srhd-slice.log`):

```
running mission script
script variable declared: MS_Begin_GoSB
script variable declared: t_Medicine
mission script: turn 33 ships 7 groups 7 tips 6 sounds 0 dialog 0 calls 3
running dialog script
script variable declared: MS_PB_DialogOk
script variable declared: MS_PB_DialogOk
script variable declared: MS_PB_DialogOk
dialog script: dialogs 1 messages 7 answers 7 executed 21 dialog 28 sounds 2
```

- 298 вызовов в init/turn `MS_Begin` и 185 в кодах `MS_PB` исполнены движком;
  `Tips` отработали 6 раз, диалог wrote 28 записей и 2 звука.
- `verify_vita_run.py --data-root .local/vita-test` → `PASS`
  (60 кадров, frame p50/p95 16 663/16 726 мкс, heap peak 143 960 B).
- VPK: `339eb2e96f0cf91014bf0a49a67c8590d368676e7e803047006c10ac3f676102`;
  ZIP: `a9c5fab9c8cb75aa5586439cc39c137cc4e5718fafc718cf0cd038dd6f65ec3c`;
  `sha256sum -c` чистый.

## Ограничения

- 15 биндингов — заглушки (руины/товары/топливо/приказы): нет таблицы
  товаров, ruin-состояний и приказов корабля.
- `Name`/`ShortName`/`IdToShip` не реализованы, поэтому коды сообщений
  `MS_Begin` MSG[0..8] в тесте не исполняются (в слайсе исполняются
  сообщения `MS_PB`, где их нет).
- `TransferShip(ship, dest)` принимает непрозрачный int: нет таблиц
  `TStar`/`TPlanet`.
- `CountIn` теряет флаг `ExcludeHyperspace`; `EtherIdDelete` удаляет из того
  же списка (оригинал — из отдельного `EtherIds`).
- Классы (`TVarEC`-объекты, `#include`-библиотеки) и привязка `.scr`-звёзд/
  планет к галактике — вне D17.