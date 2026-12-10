# D37 — ранги, пиратский статус и тюрьма

## Что сделано

Агентский дизайн (`docs/pirate-clan-design.md`) разделил пиратский кластер на
дешёвые (поле-чтение/запись) и дорогие (`Buy*`, экономика). D37 берёт дешёвую
часть: ранги и pirate-rank очки, тип пирата, флаг клана, срок в тюрьме и
`Galaxy.PirateWinType`. Неизвестных функций `90 → 83`, биндингов `206 → 216`.
Попутно исправлена модель D34.

| Функция | Живых вызовов |
|---|---:|
| `PirateWin` | 17 |
| `ShipPirateRankPoints` | 14 |
| `ShipNextPirateRankPoints` | 14 |
| `ShipInPrison` | 11 |
| `ShipRank` | 9 |
| `PirateType` | 4 |
| `ShipJoinsClan` | 2 |
| `ShipRankPoints` | 0 (парная) |
| `ShipNextRankPoints` | 0 (парная) |
| `ShipOnSidePirateClan` | 0 (парная) |

## Модель

- `ShipInfo`: `rank`, `rank_points`, `pirate_rank_points` (Cardinal),
  `pirate_type`, `prison_term_remaining`.
- `ScriptFunState`: `in_prison` (`TPlayer.InPrison`), `pirate_win_type`,
  `pirate_win_turn` (`TGalaxy.PirateWinType/PirateWinTurn`).
- `k_coalition_rank_thresholds` / `k_pirate_rank_thresholds` — `Word[0..7]` из
  `aConst.pas:1076/1079`; `ShipNextRankPoints`/`ShipNextPirateRankPoints` берут
  порог по рангу (индекс клампится 0..7, оригинал не проверяет).
- **Исправление D34:** `TPlayer.PirateClanReal` — `Boolean` (`aPlayer.pas:111`),
  а не номер клана; поле переведено в `bool`, `ShipInPirateClan` для игрока
  отвечает `0/1`, `ShipJoinsClan` его выставляет.

## Биндинги

- `PirateWin([type])` — `PirateWinType`; запись `1..5` ставит ещё и
  `PirateWinTurn = CurrentTurn`.
- `PirateType(ship)` — `TPirate.PirateType` для `TypeId = stPirate`, иначе `0`.
- `ShipRank` (ровно 1 аргумент), `ShipRankPoints`, `ShipNextRankPoints`,
  `ShipPirateRankPoints`, `ShipNextPirateRankPoints`,
  `ShipOnSidePirateClan` (`OwnerId = oiPirate`).
- `ShipJoinsClan(ship)` — пират, ещё не в клане, переезжает из
  `PirateCount` в `PirateClanCount`, становится `OwnerId = oiPirate`; игрок ещё
  и `PirateClanReal := True`.
- `ShipInPrison(ship[, term])` — флаг `InPrison` игрока, либо
  `PrisonTermRemaining` рейнджера/пирата, пока корабль на планете.

## Что показал прогон

- host `ctest` — 39/39 (Release и ASan).
- Корпус: `90 → 83`.
- Vita3K, блок `running rank and pirate status`:
  ```
  rank pirate: rank 0 next 100 ptype 2 onside 1 clan 1 prison 0 win 3
  ```

## Проверка

- `script_fun_tests`: `test_rank_and_pirate_status` — `ShipRank`/`ShipRankPoints`
  (round-trip), `ShipNextRankPoints` = 100 при ранге 0, `ShipPirateRankPoints`
  (round-trip), `ShipNextPirateRankPoints` = 100, `PirateType`,
  `ShipOnSidePirateClan`, `ShipJoinsClan` (игрок → `PirateClanReal`),
  `ShipInPrison` (чтение/запись срока), `PirateWin` (`0 → 3`).
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- `BuyPirate`/`BuyTransport`/`BuyWarrior`/`BuyRanger` не перенесены: они зовут
  `TPlanet.Buy*`/`SpawnTransport` и строят корабли с бюджетом из
  `MaxRangerWealth`/`AverageRangerCapital`/`WarDeltaWin` — нужна экономика и
  генерация, которых у порта нет.
- `ShipStatistic`/`ShipStatus`/`Wealth`/`ShipKillFactionInCurSystem` не вошли:
  требуют карьерной/статистической модели (или выходят за дешёвый набор).
- Индексы `Rank`/`PirateRank` в оригинале не проверяются (OOB на ранге >7);
  порт клампит к 7.
- `ShipJoinsClan` может увести `PirateCount` в минус, как и оригинал.
- `heap_peak` в перф-отчёте этой строки (6.94 МБ) — пик живого дерева `Lang.dat`
  при разборе, а не кадровый heap; после загрузки он падает до ~417 КБ, кадровый
  `heap_used` — 426 336 байт.
