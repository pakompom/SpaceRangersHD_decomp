# D58 — закрытие неизвестных переменных корпуса миссий

## Что сделано

Продолжение D57: корпус миссий закрыт и по переменным.
`srhd_script_symbols` по реальному `DATA/scripts.pkg` даёт
**missing functions 0** и **missing variables 0** (было 106).

### Константы scope (aScriptFun.pas:15934-16015, 16460-16490)

Оригинал регистрирует в общем Scope не только host-функции, но и целый набор
целочисленных констант. Порт теперь делает то же: новый реестр
`BuiltinRegistry::add_constant` и `register_scope_constants` дают:

- владельцы (`Maloc`…`PirateClan`), отношения (`ReWar`…`ReBest`), карьеры
  (`Trader`/`Pirate`/`Warrior`), программы (`progKellerCall`…`progIntercom`),
  награды (`ForLiberationSystem`…`ForPlanetBattle`), `UselessItem`;
- типы предметов (`t_Food`…`t_UselessItem`, включая `t_Weapon1`…`t_Weapon18`
  и артефакты `t_Artefact*`/`t_Art*`), типы кораблей и станций
  (`t_Kling`…`t_UB`);
- события разговора (`TalkMoney`…`TalkPartnerRiot`), имена бонусов
  (`bonHull`…`bonNull`) и типов действий (`t_OnStep`…`t_OnDeath`).

Константы лежат в `srhd/game/script_fun/scope_constants.hpp`, резолвер
выражений отдаёт их как обычные переменные.

### Хостовые переменные скрипта (aScript.pas:3175-3181)

Оригинал добавляет в scope каждого скрипта `EndState`, `CurShip`,
`GABStatus`, `GQuestStatus`, `GRobotStatus`, `GVideoStatus` и `GAnswerData`.
Порт добавляет их при загрузке контейнера — 40 контейнеров дают 280 новых
переменных (1375 → 1655 в сумме по корпусу).

### Shared-блок и общий scope

Формат .scr оказался двухблочным: сначала идёт блок общих переменных
(`GlobalScriptVariables`, aScript.pas:1207 — `MS_Blazer_DialogOk`,
`MS_Blazer_Promise`, `MS_Blazer_Landing`), и только потом по смещению из
заголовка — локальные (`InitCode.LocalVar`, aScript.pas:2825). Порт читает
оба блока.

Кроме того, скрипты одной серии делят scope (`SharedScriptVariables`,
aScript.pas:2807): переменная, созданная первым скриптом, видна следующему
(`reward_eq_size` из PC_part0 читает PC_part1…PC_part7, `array_chosen_planets`
из PC_part6 читает PC_pla01). Порт заводит `ScriptFunState::shared_variables`,
`Program::set_shared_variables` и правило оригинала: первая запись в
неизвестное имя создаёт ячейку (`NamedItems`, EC_Expression.pas:197).

### Анализатор

`srhd_script_symbols` учитывает: обе блока переменных, неявно объявленные
присваиванием имена, константы scope и **общий scope серии** — объявления
всех контейнеров собираются до проверки.

## Проверка

- `srhd_script_symbols`: **missing functions 0, missing variables 0**.
- `scr_tests`: обновлены ожидания (5+7 локальных и 1 shared у MS_PB,
  48+7 и 2 у MS_Begin); добавлена защита от испорченного счётчика переменных.
- `script_fun_tests`: `test_scope_constants` (18 констант) и
  `test_host_and_shared_variables` (хостовые переменные, чтение и запись
  общего scope, создание неименованной ячейки).
- Release и ASan — **81/81**; Vita3K-прогон — **PASS** (VPK 1 266 470 B).

## Отложено

- Исполнители мини-игр (аркадный бой, роботы), видеоплеер и портреты: они
  хранят данные в общем scope и ждут своих runtime-модулей.
