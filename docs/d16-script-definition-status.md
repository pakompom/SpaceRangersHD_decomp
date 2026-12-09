# Пакет D, шаг 16: контейнер `.scr` и его чтение в слайсе

Дата: 2026-12-09. Продолжение `docs/d15-slice-script-status.md`.

## D16 — читатель `.scr`

Файлы: `port/cpp/include/srhd/game/script/scr.hpp`,
`port/cpp/src/game/script/scr.cpp`,
`port/cpp/tests/game/script/scr/scr_tests.cpp`,
фикстуры `…/scr/fixtures/{MS_PB,MS_Begin}.scr`.

- `LoadScriptDefinition(std::vector<uint8_t>)` → `ScriptDefinition`:
  version, локальные переменные (`TVarEC`-записи), констеляции, звёзды
  (constraints/planets/ship requirements), места (все kind-ветки), предметы,
  группы, отношения групп, коды `init/turn/auxiliary`, состояния
  (`auxiliary_text/on_action_text/entry_code/state_code`), диалоги, сообщения
  и ответы диалогов.
- `BufferReader` повторяет `TBufEC`: NUL-terminated UTF-16LE-строки
  (`GetWideStringLengthAt`), `GetBoolean`, `GetSingle`/`GetDouble`, маски
  (`DecodeScriptRaceMask`/`OwnerMask`/`EconomyMask`/`ShipTypeMask`/
  `DominatorMask`/`ItemOwner`), ветки `version < 7` и `version > 5`.
- Преамбула между заголовком и `SetPosition(GetWord)` (редакторские записи
  `{ws name; i32; ws code}`) пропускается — как в оригинальном
  `TScript.LoadFromBuffer` (`source/script/aScript.pas:2746`).
- Ошибки (`ScrError`): version вне 5..8, обрыв буфера, неизвестный place kind.
- Тесты: `MS_PB.scr` (version 6; 5 переменных `info_cost/playerStar/
  playerPlanet/GroupNew/dPB`; 1 звезда; 1 группа; 1 состояние `StateNew`;
  диалог `dPB`; 7 сообщений; 7 ответов; `turn_code` непустой) и `MS_Begin.scr`
  (48 переменных, 2 звезды, 10 мест, 1 предмет, 7 групп, 15 состояний, 7
  диалогов, 29 сообщений, 29 ответов; init/turn-коды непустые) — оба файла
  декодируются ровно до EOF. Плюс случаи обрезки и version 4/9.
- CMake: библиотека `srhd_game_script_scr` + тест `scr_tests`; host `ctest` —
  36/36.

## Интеграция в слайс

- `srhd_vita_slice` линкует `srhd_game_script_scr`; после скриптового блока
  читает `ux0:data/srhd/DATA/scripts.pkg` → entry `DATA/Script/MS_PB.scr`
  и печатает сводку контейнера.
- `package-vita-test.sh` теперь кладёт в ZIP и `DATA/scripts.pkg`;
  исправлен расчёт `root` (`../../..`) — раньше документированный запуск
  `./port/cpp/tools/package-vita-test.sh` резолвился в `port/`.
- `verify_vita_run.py` ожидает новую последовательность логов.

## Проверка Vita3K

Лог приложения (`ux0:data/srhd/srhd-slice.log`):

```
script: turn 33 war 5 -2 7 seed 123456 stars 2 hash 0_3452828733 roundtrip 1
loading script definition
script definition: version 6 vars 5 stars 1 places 0 items 0 groups 1 relations 0 states 1 dialogs 1 messages 7 answers 7 init_code 0 turn_code 1
```

- `verify_vita_run.py --data-root .local/vita-test` → `PASS`
  (60 кадров, frame p50/p95 16 664/16 742 мкс, heap peak 143 960 B).
- VPK: `94de78ee5504ebfcd713405d4db831e6a391e33c53fb093ae7f8d0c07c7d73eb`;
  ZIP: `c85aa36ac58c107e53e258528ddb435194bc830631062873626843ae7da5ec63`;
  `sha256sum -c` чистый.

## Ограничения

- Коды из `.scr` пока только декодируются: в движок не передаются
  (нужны биндинги `aScriptFun.pas` и классы — см. план).
- Привязка звёзд/планет/групп к игровым объектам и маски — вне декодера.
- В слайсе захардкожен один `.scr` (`MS_PB.scr`).
