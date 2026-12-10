# D48 — текстовый квест и состояние скрипта

## Что сделано

По `docs/text-quest-design.md` (очередь `StartTextQuest`) и аудиту (`StateIs`)
перенесены две дешёвые функции. Неизвестных функций `47 → 45`, биндингов
`256 → 258`.

| Функция | Живых вызовов |
|---|---:|
| `StateIs` | 16 |
| `StartTextQuest` | 9 |

## Модель

- `QueuedTextQuest{name, success_caption, failure_caption}` и
  `ScriptFunState::queued_text_quests` (FIFO) + `gquest_status`. Движка
  текстовых квестов у порта нет, очередь копится и не исполняется.
- `ShipInfo::script_state_name` — имя активного состояния скрипта.

## Семантика

- `StartTextQuest([name, success, failure])` — без аргументов возвращает размер
  очереди; иначе добавляет запись `{name, success|"", failure|""}`, ставит
  `GQuestStatus = 1` и возвращает `1` (лишние аргументы игнорируются,
  `GetString` мягко приводит значения).
- `StateIs(ship, name...)` — `1`, если имя состояния корабля совпадает с любым
  аргументом, иначе `0`; пустое имя или nil-корабль — `0`.

## Что показал прогон

- host `ctest` — 40/40 (Release и ASan).
- Корпус: `47 → 45`.
- Vita3K, блок `running text quest and state`:
  ```
  text quest: count 1 state 1
  ```

## Проверка

- `script_fun_tests`: `test_text_quest_and_state` — пустая очередь, push и
  возврат `1`, размер 2, содержимое записи, `GQuestStatus`, `StateIs` (совпадение
  и промах).
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- Очередь и `GQuestStatus` — по-состоянию, а не глобальные; скрипт не видит
  `GQuestStatus` без моста в `Program`. Полное исполнение (screenPlanetQuest,
  `TTextQuest`, `PlanetQuest.*`) не моделируется.
- `StateIs` в оригинале берёт состояние из пер-скриптовой привязки
  (`GetScriptShipBindingForContext`); порт хранит имя состояния на корабле
  напрямую (его ставит хост/тест), без карты привязок.
