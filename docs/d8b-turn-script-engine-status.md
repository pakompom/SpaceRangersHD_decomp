# D8b — пошаговый цикл скриптов (`RunTurnCode`)

## Что сделано

- Добавлен `script_engine::ScriptEngine` — список активных скриптов галактики
  (`TGalaxy.Scripts`), каждый хранит декодированный контейнер, имя, локальный
  scope, связанные корабли и Ether IDs.
- `start_script()` загружает локальные и shared-переменные, создаёт корабли,
  звёзды и места из контейнера, привязывает группы (`GroupToShip`) и исполняет
  `init_code` один раз. Для стартового ship-контекста выставляются `CurShip` и
  `ScriptFunState::current_ship`.
- `run_turn_code(index)` запускает turn-code в сохранённом scope скрипта;
  локальные значения переживают вызовы. `Player()` возвращает текущий корабль
  выполняемого скрипта (TScript.CurrentShip), а `state.player_ship` остаётся
  глобальным fallback.
- `run_turn_codes()` выполняет код скриптов в порядке списка и после прохода
  удаляет скрипты без связанных кораблей (`aGalaxy.pas:2316-2328`). Ошибки
  пропускаются вверх, но current ship обязательно сбрасывается.
- `GalaxyRuntime::run_turn()` вызывает скриптовый проход один раз за день,
  после подготовки звёзд и перед остальными завершающими шагами хода; текущий
  номер хода передаётся в `ScriptFunState::turn`.
- Срез Vita загружает и запускает turn-code реальных `MS_PB.scr` и
  `MS_Begin.scr`: `script engine: started 2 ran 2 left 2 shared 3`.

## Проверки

- `script_engine_tests`: init-code выполняется один раз, turn-code выполняется
  каждый ход, локальный scope сохраняется, shared scope общий между скриптами,
  скрипты без кораблей удаляются, `MS_Begin.scr` реально запускается без
  ошибки.
- Host Release и ASan — **82/82**.
- VitaSDK сборка и Vita3K-прогон — **PASS**, `verify_vita_run.py` без ошибок.
- D59 scope coverage остаётся: missing functions 0, missing constants 0;
  корпус миссий: missing functions 0, missing variables 0.

## Известные расхождения

- Скриптовый scope пока принадлежит `ScriptEngine`, а не сериализуемому
  `GalaxyRuntime`; сохранение/загрузка активных скриптов и их локальных
  переменных — следующий срез.
- `run_turn_codes()` встроен в крупный `GalaxyRuntime::run_turn()` без всех
  промежуточных стадий оригинального `TGalaxy.NextDay`; точная фазировка
  (`aGalaxy.pas:2316` внутри этапов 2–7) требует дальнейшего разделения хода.
- `ScriptFunState` — подмножество состояния оригинала; нейтральные заглушки
  остаются для несмоделированных subsystem builtins.
