# Аудит функций script-fun для корпуса миссий

> **Статус: закрыт.** Все 52 функции разобраны и реализованы; `srhd_script_symbols`
> по реальному `scripts.pkg` даёт **missing functions 0** и **missing variables 0**
> (см. [`docs/d57-mission-corpus-closure-status.md`](d57-mission-corpus-closure-status.md)
> и [`docs/d58-mission-corpus-variables-status.md`](d58-mission-corpus-variables-status.md)).
> D59 закрыл и сам **scope оригинала**: `srhd_script_coverage` даёт
> **missing functions 0** и **missing constants 0** по всем 647 host-функциям и
> 125 константам `source/script/aScriptFun.pas` (см.
> [`docs/d59-scope-closure-status.md`](d59-scope-closure-status.md)).
> Таблица ниже сохранена как исторический разбор: в графе «вердикт» стоит метка
> задачи, в которой функция закрыта.

## Как получены данные

Источник — вывод инструмента по реальному корпусу `scripts.pkg`:

```
/tmp/srhd-d-build/srhd_script_symbols /tmp/pkgx/DATA/scripts.pkg
containers 40
missing functions 52
missing variables 107
```

Счётчик рядом с функцией — число **живых вызовов** в этом корпусе (не
статических упоминаний). Ниже разобраны все 52 функции. Вердикты:

- **(a) дешёвая/верная сейчас** — логика тривиальна, нужны только уже
  существующие поля или небольшое поле в `ScriptFunState`/`ShipInfo`
  (`script_fun.hpp:276-889`);
- **(b) нужна смоделированная подсистема, дизайн уже есть** — назван doc;
- **(c) нужна симуляция/генерация/бой, которых ещё нет** и дизайна под них нет;
- **(d) вне области** — UI, экраны, рендер, мини-игры.

## Итоговые цифры

| Категория | Функций | Живых вызовов |
|---|---:|---:|
| (a) дешёвая сейчас | 25 | 145 |
| (b) блокирована дизайном | 14 | 170 |
| (c) блокирована неготовой симуляцией | 5 | 54 |
| (d) вне области (UI/экраны/мини-игры) | 8 | 48 |
| **Всего** | **52** | **417** |

Итого «дешёвых сейчас» — **25 функций / 145 вызовов**; заблокированных
(b + c + d) — **27 функций / 272 вызова**. Все 52 закрыты: (a) — в срезах
D47–D57, (b) — в B2–B4 и T3/T4/D53, (d) — инертными записями с сохранением
очередей и флагов.

## Полная таблица (по убыванию живых вызовов)

| Функция | Живых вызовов | Вердикт |
|---|---:|---|
| `GameDateTxtByTurn` | 35 | ~~выполнено (D47)~~ |
| `MakeShipEnterStar` | 27 | ~~выполнено (T3)~~ |
| `OrderTakeOff` | 27 | ~~выполнено (T3)~~ |
| `BuildListOfQuestPossibleLocations` | 26 | ~~выполнено (D49)~~ |
| `ShipFreeFlight` | 23 | ~~выполнено (T4)~~ |
| `ShipRefit` | 20 | ~~выполнено (B2)~~ |
| `BuyTransport` | 18 | ~~выполнено (B3)~~ |
| `BuyPirate` | 16 | ~~выполнено (B3)~~ |
| `GetTalkType` | 16 | ~~выполнено (D52)~~ |
| `StateIs` | 16 | ~~выполнено (D48)~~ |
| `GalaxyMoney` | 15 | ~~выполнено (D57)~~ |
| `ShipCanJump` | 14 | ~~выполнено (T4)~~ |
| `GetTalkShip` | 11 | ~~выполнено (D52)~~ |
| `StartVideo` | 10 | ~~выполнено (D57)~~ |
| `PlayerQuestInProgress` | 9 | ~~выполнено (D57)~~ |
| `ShipFace` | 9 | ~~выполнено (D57)~~ |
| `StartTextQuest` | 9 | ~~выполнено (D48)~~ |
| `DAddText` | 8 | ~~выполнено (D57)~~ |
| `RangerBaseNodes` | 8 | ~~выполнено (D56)~~ |
| `BuyWarrior` | 7 | ~~выполнено (B3)~~ |
| `CreateABShip` | 7 | ~~выполнено (D57)~~ |
| `ExtremalTakeOff` | 7 | ~~выполнено (D55)~~ |
| `ShipKillFactionInCurSystem` | 7 | ~~выполнено (D55)~~ |
| `BuyDomikExtremal` | 6 | ~~выполнено (D57)~~ |
| `IsFilm` | 6 | ~~выполнено (D57)~~ |
| `ShipWealth` | 6 | ~~выполнено (D52)~~ |
| `ScriptRun` | 5 | ~~выполнено (D57)~~ |
| `StartRobots` | 5 | ~~выполнено (D57)~~ |
| `OrderForsage` | 4 | ~~выполнено (D57)~~ |
| `ShipPartners` | 4 | ~~выполнено (D52)~~ |
| `TalkByAI` | 4 | ~~выполнено ранее (`TalkScripted`, D52)~~ |
| `CapitalShipStats` | 3 | ~~выполнено (D54)~~ |
| `GetAchievementHULL` | 3 | ~~выполнено (D52)~~ |
| `GalaxyDiffLevels` | 2 | ~~выполнено (D54)~~ |
| `GetAchievementCOALLITION` | 2 | ~~выполнено (D52)~~ |
| `GetAchievementPIRATEWIN` | 2 | ~~выполнено (D52)~~ |
| `GetRelationPlanet` | 2 | ~~выполнено (D57)~~ |
| `OrderJumpHole` | 2 | ~~выполнено (D53)~~ |
| `StartAB` | 2 | ~~выполнено (D57)~~ |
| `Terron` | 2 | ~~выполнено (D55)~~ |
| `BuyRanger` | 1 | ~~выполнено (B4)~~ |
| `ConvertToABShip` | 1 | ~~выполнено (D57)~~ |
| `GetAchievementGIRLSHIRE` | 1 | ~~выполнено (D52)~~ |
| `GetAchievementGIRLSQUEST` | 1 | ~~выполнено (D52)~~ |
| `GetAchievementSHU` | 1 | ~~выполнено (D52)~~ |
| `GetShipHomePlanet` | 1 | ~~выполнено (D52)~~ |
| `Keller` | 1 | ~~выполнено (D55)~~ |
| `RuinsAllowModernization` | 1 | ~~выполнено (D55)~~ |
| `ShipChangeStar` | 1 | ~~выполнено (D57)~~ |
| `ShipCalcParam` | 1 | ~~выполнено (D57)~~ |
| `ShipInCurScript` | 1 | ~~выполнено (D52)~~ |
| `ShipGroup` | 1 | ~~выполнено (D52)~~ |

## Порядок работ (исполнен)

Срез выполнялся по живому весу, от дешёвых к дорогим; фактический порядок:

1. **`GameDateTxtByTurn` (35)** — D47: `FormatGameTurnDate` с календарём и
   стартовой датой.
2. **`StateIs` (16)**, **`GetTalkType`/`GetTalkShip` (16/11)**,
   **`ShipWealth`/`ShipPartners` (6/4)**, достижения — D48/D52: поля на
   `ShipInfo`/`ScriptFunState` плюс инертные записи.
3. **`BuildListOfQuestPossibleLocations` (26)** — D49: кэш дистанций звёзд,
   `KellerTargetStar`, dominator-заказы.
4. **`ShipRefit` (20)**, **`BuyTransport`/`BuyPirate`/`BuyWarrior` (18/16/7)**,
   **`BuyRanger` (1)** — B2–B4: экономика и генерация кораблей.
5. **`OrderTakeOff`/`MakeShipEnterStar` (27/27)**, **`ShipCanJump`/`ShipFreeFlight`
   (14/23)** — T3/T4: приказы и перелёты.
6. **`OrderJumpHole` (2)** — D53: мост перелётов.
7. **`CapitalShipStats`/`GalaxyDiffLevels` (3/2)** — D54.
8. **Спец-корабли, `ExtremalTakeOff`, `ShipKillFactionInCurSystem`,
   `RuinsAllowModernization`** — D55.
9. **`RangerBaseNodes`/`PlayerPirates`/`CanSellItem`** — D56.
10. **`GalaxyMoney`, `StartVideo`, `PlayerQuestInProgress`, `ShipFace`,
    `DAddText`, `CreateABShip`, `BuyDomikExtremal`, `IsFilm`, `ScriptRun`,
    `StartRobots`, `OrderForsage`, `GetRelationPlanet`, `StartAB`,
    `ConvertToABShip`, `ShipChangeStar`, `ShipCalcParam`** — D57: последние
    шестнадцать, корпус закрыт.

## Что выглядит подозрительно

- **Нулевых счётчиков в списке нет.** Инструмент печатает только живые вызовы,
  поэтому отсутствие функции в списке **не значит**, что она реализована — она
  могла просто не встречаться в этом корпусе (или вызываться из немиссионных
  скриптов). Проверять «реализовано/нет» нужно по реестру биндингов
  (`script_fun.cpp`), а не по отсутствию в отчёте.
- **`CurShip` — 965 живых обращений** как missing *variable* (не функция).
  Корпус почти везде адресует корабль через `CurShip`; это самый частый символ
  вообще, важнее любой отдельной функции.
- **`GQuestStatus` (27), `GABStatus` (7), `GRobotStatus` (19)** — переменные-
  спутники `StartTextQuest`/`StartAB`/`StartRobots`. Без них эти функции
  бессмысленны, хотя сами функции почти дешёвые (кроме мини-игр AB/PB).
- **`GameDateTxtByTurn` замыкает топ при 35 вызовах**, будучи чистым
  форматированием даты — очевидный дешёвый приоритет.
- **Крупнейшие «дорогие» кластеры:** ходовая симуляция
  (`ShipFreeFlight` 23 + `OrderTakeOff` 27 + `MakeShipEnterStar` 27 = 77) и
  генерация/экономика (`BuyTransport` 18 + `BuyPirate` 16 + `BuyWarrior` 7 +
  `BuyDomikExtremal` 6 + `BuyRanger` 1 + `ShipRefit` 20 = 68).
- **Кластер вне области** заметен по весу: AB (2+7+1) + PB (5) + `StartVideo`
  (10) + `ShipFace` (9) = 34 вызова, из них 8 функций категории (d). Их
  реализация не приближает прохождение корпуса миссий.
- **Achievements — 6 функций / 11 вызовов**, все инертные (нет игрового
  состояния); разумно закрыть их общим no-op/логом вместе с (a).
