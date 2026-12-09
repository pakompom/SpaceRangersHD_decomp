# Пакет D, шаг 10: функции и исключения в скриптах

Дата: 2026-12-09. Продолжение `docs/d12-script-arrays-status.md`.

## D13 — пользовательские функции и try/catch/throw

Файлы: `port/cpp/{include/srhd/script,src/script,tests/script}`.

Источник — `origin/build-2025-10-13:source/script/EC_Expression.pas`:
`function` `:5713-5811` (`result`, `ref`-параметры), `eoCall` `:4486-4590`,
`try/catch/finally/throw` `:5875-6046`, process handlers `:4856-4942`,
`coPushHandler/coPopHandler/coThrow` `:6161-6260`.

- Пользовательские функции: `function Name(type name, ...) { ... }` с `result`,
  позиционные аргументы, value/`ref`-параметры, локальные переменные/массивы,
  рекурсия, вложенные вызовы; неверное число аргументов/неизвестная функция →
  `ScriptError`.
- `try { } catch [(var)] { }`, `finally { }`, `throw [expr];`; необработанный
  throw → `ScriptError`; `finally` выполняется и при throw.
- Тесты `script_function_tests`: параметры/`result`, factorial/fibonacci,
  `ref` (включая элемент массива), изоляция локальных переменных, try/catch,
  finally при нормальном ходе и throw, необработанный throw, вложенные вызовы.

Не портировано: `ref`-возврат/`result` как настоящая ссылка (возвращается
значение), значения по умолчанию у параметров, классы, `#include`,
host/extern-биндинги. `finally` при runtime `ScriptError` выполняется — это
расширение сверх эталонной семантики; bare `throw;` даёт Empty, а не переброс
последнего catch-значения.

## Интеграция и проверки

- CMake: `script_function_tests`; host `ctest` — **34/34**; Vita-компиляция
  проходит; VPK пересобран (`d7998cbf…da4ad49`) и обновлён в `.local/vita-test/`.
- `git diff --check` чистый; коммит не создавался.

## Дальше

Классы, host-биндинги `aScriptFun.pas`, рендер сцен и `matrixgame.dll`
остаются вне порта; для приёмки нужны PC-reference сценарии и физическая Vita.
