# Пакет D, шаг 8: скриптовый движок (подмножество)

Дата: 2026-12-09. Продолжение `docs/d10-next-day-remaining-status.md`.

## D11 — lexer/parser/VM скриптов

Файлы: `port/cpp/{include/srhd/script,src/script,tests/script}`.

Источник — `origin/build-2025-10-13:source/script/EC_Expression.pas`
(`:30-67` типы, `:3049-3490` токенайзер/комментарии/escapes, `:675-875`
литералы, `:4651-4738` приоритеты, `:5149-6104` statements, `:6161-6260` VM,
`:4372-4592` evaluator, `:1820-2260` операторы, `:6373-6944` builtins).

- `Value` (`Empty/Int/Dword/Float/String`), `truthy`, конверсии; bool = int nonzero.
- `Lexer::tokenize` — все операторы из брифа, вложенные `/* */`, `//`, строки с
  `\\ \" \' \n \xNNNN`, int/float/`h`/`b` литералы; имена case-sensitive.
- `Expression::parse/evaluate` — точная таблица приоритетов (unary → `* / %` →
  `+ -` → shifts → сравнения → `&` → `^` → `|` → `&&` → `||` → `=`), без
  short-circuit; `+ - * /` наследуют kind левого операнда, остальные бинарные
  дают Int; строковые `+ - * /` конкатенируют.
- `Program` — объявления `int/dword/float/str`, expression statements,
  `if/else`, `while`, `{}`, `break`, `continue`, `exit`, вызовы builtins.
- `BuiltinRegistry` инъектируемый (`args[0]` — result); `make_default_builtins()`
  содержит `min,max,abs,round,trim,substr,lowercase,uppercase,sin,cos,sqrt,
  frac,int,ord` и др.
- `ScriptError` с позицией; деление на 0, неизвестная переменная/функция,
  неверная цель присваивания — явные ошибки.

Тесты: сценарий `a=7,b=8,f=3.5,s="ok"` с инъекцией `twice`, деление на 0,
`"x"+"y"`/`"x"-"y"` → `"xy"`, float-сравнение → int 0/1, приоритеты, комментарии,
escapes, `break/continue/exit`; ASan/UBSan чистые.

Не портировано: массивы/индексация, `for`, пользовательские функции/классы,
`try/catch/finally/throw`, `#include/#insert`, extern/library-вызовы,
`ref/array/class` kinds, сериализация, не-ASCII case conversion.

Ограничения: присваивание right-associative (в эталоне редукция left-to-right),
поэтому цепочки `a=b=c` семантически отличаются; `\n` даёт CRLF как в эталоне;
`->` лексится, но даёт явную ошибку; всё непортированное — явная ошибка, не догадка.

## Интеграция и проверки

- CMake: `srhd_script` и `script_tests`.
- Host `ctest` — **32/32**; Vita-компиляция проходит; VPK пересобран
  (`d978d7a2…e1f742`) и обновлён в `.local/vita-test/`.
- `git diff --check` чистый; коммит не создавался.

## Дальше

Хост-биндинги `aScriptFun.pas` (galaxy/player/UI), массивы/функции/классы,
рендер сцен и `matrixgame.dll` остаются вне порта; для приёмки нужны
PC-reference сценарии и физическая Vita.
