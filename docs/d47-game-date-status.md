# D47 — игровая дата (`GameDateTxtByTurn`)

## Что сделано

Аудит (`docs/remaining-functions-audit.md`) назвал `GameDateTxtByTurn` (35)
крупнейшей «cheap-now» функцией — чистым форматтером даты. D47 переносит её.
Неизвестных функций `48 → 47`, биндингов `255 → 256`.

## Модель

- `ScriptFunState::month_names[12]` — названия месяцев из локали `Month.NN`
  (`Lang.dat`), по умолчанию английские (это и есть поставляемые `CFG/Eng`).
  Хост может перезаписать их из блока `Month`.

## Семантика

`GameDateTxtByTurn(turn)` = `FormatGameTurnDate(turn)` (`aGalaxy.pas:5873`):
- `GameTurnToDateTime(turn-300) = (turn-300) + 511341.5`, то есть серийный номер
  TDateTime; целые сутки `= turn + 511041`;
- день — `FormatDateTime('d')`, месяц — `LocalizedText('Month.'+mm)`, год —
  `FormatDateTime('yyyy')`; результат `"<день> <Месяц> <год>"`.

Перевод серийного номера в календарь — `civil_from_days` (Hinnant), эпоха
TDateTime `1899-12-30` (серийный 25569 = 1970-01-01).

## Что показал прогон

- host `ctest` — 40/40 (Release и ASan).
- Корпус: `48 → 47`.
- Vita3K, блок `running game date`:
  ```
  game date: 1 December 3301
  ```

## Проверка

- `script_fun_tests`: `test_game_date` — `0 → 6 March 3299`, `1000 →
  1 December 3301`, `1500 → 15 April 3303`, `4000 → 17 February 3310`.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- Названия месяцев по умолчанию английские; загрузчик `Month` из `Lang.dat` в
  слайсе не подключён (для Eng значения совпадают).
- `FormatDateTime` не учитывает локаль/календарные настройки ОС — порт всегда
  даёт григорианскую дату, как и ожидается.
