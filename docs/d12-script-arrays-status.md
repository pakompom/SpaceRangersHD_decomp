# Пакет D, шаг 9: массивы, индексация и `for`

Дата: 2026-12-09. Продолжение `docs/d11-script-status.md`.

## D12 — расширение скриптового движка

Файлы: `port/cpp/{include/srhd/script,src/script,tests/script}`.

Источник — `origin/build-2025-10-13:source/script/EC_Expression.pas`:
`TVarArrayEC` `:150-184`, `GetVarNE/GetItemNE` `:2545-2603,2755-2790`,
`eoIndex` `:4450-4485`, lvalue `cuCloseBracket` `:4295-4313`, `array`-locals
`:5179-5187`, builtins `:6373-6944`, `for` `:5408-5587`.

- `ValueKind::Array` + `ArrayData` (integer `items` и string-keyed `named`),
  `Value::from_array/as_array/is_array`.
- Индексация `a[i]`, `a[i,j]`, `a["key"]`; чтение и запись в индекс;
  не-массив/неверный индекс/выход за границы/отсутствующий ключ → `ScriptError`.
- `array name;`, builtins `newarray`, `count`, `free`, `copy`
  (`a = newarray(n)` тоже работает).
- `for (init; cond; step) stmt` с пустыми `cond`/`step`, `break`/`continue`.
- Новые тесты `script_array_tests`: integer/string keys, out-of-range, `for` с
  `break`/`continue`, вложенный массив; `script_tests` D11 не сломан.

Не портировано: полная семантика `TVarArrayEC` (`NameOrder`, бинарный поиск,
сериализация), `arraychange`-resize, `ref`, нюансы копирования массивов при
assign, глубокая диагностика вложенности.

## Интеграция и проверки

- CMake: `script_array_tests`; `srhd_script` уже собирается.
- Host `ctest` — **33/33**; Vita-компиляция проходит; VPK пересобран
  (`73ee965c…9780cc1`) и обновлён в `.local/vita-test/`.
- `git diff --check` чистый; коммит не создавался.

## Дальше

Пользовательские функции/классы, `try/catch/finally/throw`, host-биндинги
`aScriptFun.pas`, рендер сцен и `matrixgame.dll` остаются вне порта.
