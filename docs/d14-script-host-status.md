# Пакет D, шаг 11: мост скриптов к игровому рантайму

Дата: 2026-12-09. Продолжение `docs/d13-script-functions-status.md`.

## D14 — `ScriptHost` над `GalaxyRuntime`

Файлы: `port/cpp/{include/srhd/game/script_host,src/game/script_host,tests/game/script_host}`.

- `ScriptHost(GalaxyRuntime&)`, `run(source)`, `run(source, registry_extra)`,
  `builtins()`, `runtime()`.
- `make_host_builtins(GalaxyRuntime&)` — host-функции для скриптов:
  `GetTurn()`, `SetTurn(v)`, `GetStarCount()`, `GetWarDelta(i)`,
  `SetWarDelta(i,v)`, `GetRandomState()`, `SetRandomState(v)`,
  `GetGenerationSeed()`.
- Сеттеры синхронно меняют `galaxy.*` и `turn_state.*`; неверная арность/тип/
  индекс `0..2` → `ScriptError`.
- Тесты `script_host_tests`: скрипт `SetTurn(GetTurn()+5); SetWarDelta(2,7);`
  меняет runtime; чтение seed/star count; цикл/функция внутри скрипта вызывает
  host builtins; ошибки аргументов; значения переживают `runtime.save()/load()`
  и `state_hash()` совпадает.

Не портировано: `SetGenerationSeed` (по брифу только Get), возврат переменных
скрипта наружу, полный набор `SF_*` из `aScriptFun.pas`, классы, host/extern
library-вызовы.

## Интеграция и проверки

- CMake: `srhd_game_script_host` и `script_host_tests`.
- Host `ctest` — **35/35**; Vita-компиляция проходит; VPK пересобран
  (`d660fb76…a12c79`) и обновлён в `.local/vita-test/`.
- `git diff --check` чистый; коммит не создавался.

## Дальше

Полный `aScriptFun.pas` (galaxy/player/UI/quests), классы скриптов, рендер
сцен и `matrixgame.dll` остаются вне порта; для приёмки нужны PC-reference
сценарии и физическая Vita.
