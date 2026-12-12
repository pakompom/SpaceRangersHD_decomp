# D10c — домен планетарных боёв (данные)

## Что сделано

- Новый модуль `srhd_game_planet_battles`
  (`port/cpp/{include,src}/game/planet_battles`):
  - `TRobotMap` (Globals.pas:312) и `InitializeRobotMapDefinitions`
    (Globals.pas:2224): `load_robot_maps` читает блоки `RobotsMap` из
    Lang.dat в порядке следования, дубликаты id дают ошибку. Поля: id из цифр
    имени блока, Name/Map/GovText*/Robots* (повторы объединяются CRLF, как в
    ReadMapText), Group (-1 при отсутствии), Access, Side (Red/Green/Blue
    биты), Length, PlanetRace/PlayerRace (маски владельцев, `Any`/пусто =
    пустая маска), PlayerStatus (Trader/Pirate/Warrior биты), MinWins/MaxWins/
    Reiteration, булевы Terron/Demo/AfterLiberation/ReinforcementsDisabled
    через ParseEnabledNameGI (GI_Main.pas:157).
  - `robotcomplate.dat` (fLoadRobot.pas:820-865): `load_completion_data`
    проверяет crc32 первого слова над остальным грузом, читает список
    int32; любая ошибка — пустой список (как Abort в оригинале).
    `save_completion_data` пишет crc + count + значения.
  - `RecordCompletion` (fLoadRobot.pas:869): пара (score, level) на map id;
    уровень только растёт, счёт только уменьшается, список растёт до
    `2*(map_id+1)`.
- `ScriptFunState`: `planet_battle_history` (TPlanetBattleHistoryEntry,
  aPlayer.pas:8), `last_planet_battle_turn` и `robot_maps`.
- **`MarkRobotsMapAsUsed`** (aScriptFun.pas:7444) — теперь настоящая
  реализация вместо заглушки: каждый матч по полю `map` добавляет свежую
  запись истории (result_code 1, дата = текущий ход); ненулевой второй
  аргумент ставит `LastPlanetBattleTurn`; неизвестная карта бросает
  `Error.Script MarkRobotsMapAsUsed map not found ...`. Минимум аргументов —
  1, как `High(av) < 1` в оригинале.

## Проверка

`planet_battles_tests`: загрузка RobotsMap (id из имени, CRLF-склейка
повторов, Group=-1, маски рас, Terron), round-trip robotcomplate.dat с ростом
уровня и уменьшением счёта, отказ на битом crc, история и LastPlanetBattleTurn
через скриптовый вызов, исключение на неизвестной карте.

Host Release и ASan — **83/83**; coverage и корпус — 0 missing по всем
счётчикам; Vita3K-прогон — **PASS**.

## Отладочные заметки

- В ConfigTree `X = value` хранится как `kString`, не `kText` — фильтр по
  виду записи должен пропускать оба.
- `High(av)` в Delphi считает вместе с ячейкой результата: `High(av) < 1`
  означает один реальный аргумент; `argument_count` порта его уже исключает.
