# D46 — диалог, богатство и партнёры

## Что сделано

Аудит (`docs/remaining-functions-audit.md`) выделил дешёвый набор из полей:
`GetTalkShip` (11), `GetTalkType` (16), `ShipWealth` (6), `ShipPartners` (4).
D46 переносит их. Неизвестных функций `52 → 48`, биндингов `251 → 255`.

## Модель

- `ScriptFunState::talk_ship` (handle, 0 = nil; `TalkShip`) и `talk_type`
  (`TalkType`). Движка разговоров у порта нет, поэтому значения выставляет
  только хост/тест.
- `ShipInfo::wealth` (`TShip.Wealth`).

## Семантика

- `GetTalkShip()` / `GetTalkType()` — читают глобалы, без проверки аргументов.
- `ShipWealth(ship)` — `TShip.Wealth`, `0` для nil (ровно 1 аргумент).
- `ShipPartners(ship[, index])` — корабли, чей `PartnerShip = ship`: один
  аргумент — число, два — handle партнёра по 0-based индексу. Оригинал обходит
  только `Galaxy.Rangers`; порт обходит все корабли (у которых `partner`
  выставлен), что наблюдаемо то же для реальных партнёров.

## Что показал прогон

- host `ctest` — 40/40 (Release и ASan).
- Корпус: `52 → 48`.
- Vita3K, блок `running talk and partners`:
  ```
  talk partners: type 3 wealth 100 partners 1 talk 1
  ```

## Проверка

- `script_fun_tests`: `test_talk_wealth_partners` — глобалы, `ShipWealth`,
  `ShipPartners` (число и индекс).
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- `talk_ship`/`talk_type`/`wealth` — поля без вычислителя: в реальном прогоне 0,
  пока их не выставит будущий движок разговоров/экономики.
- `ShipPartners` обходит все корабли, а не только рейнджеров.
