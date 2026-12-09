# Пакет D, шаг 4: квесты и вычисление условий

Дата: 2026-12-08. Продолжение `docs/d4-combat-simulation-status.md`.

Основа — release ref `origin/build-2025-10-13`: `TextQuest.pas`, `ParameterClass.pas`,
`ParameterDeltaClass.pas`, `LocationClass.pas`, `PathClass.pas`,
`TextFieldClass.pas`, `ValueListClass.pas`, `CPDiapClass.pas`, `CPVarClass.pas`,
`CalcParseClass.pas`, `fLoadQuest.pas`, `aScript.pas`, `fTalk.pas`.

## D5a — парсер квеста и кодек завершённых квестов

Файлы: `port/cpp/{include/srhd/game/quests,src/game/quests,tests/game/quests}`
(`quest_parser.*`, `completion.*`).

- `QuestParser::parse(bytes/size | vector | ByteBuffer, header_only) → Quest`,
  `QuestParseError`. Поддерживается **текущий** формат `FormatVersion >= 1111111126`:
  точный порядок полей `TextQuest.pas:262-453`, текстовые поля
  (`Int32 line count`, `Int32 char count`, UTF-16LE), параметры, локации и пути
  (локации перед путями). `HeaderOnly` останавливается после `QuestDescriptionText`.
- Структуры: `TextLines`, `ValuesList`, `ViewString`, `QuestEvent`, `Parameter`,
  `ParameterDelta`, `Location`, `Path`, `Quest`.
- `load_completion_data(bytes) → optional<vector<int32_t>>` и
  `save_completion_data`, `record_completion(data, id, value, status)`:
  CRC32 над `[4, size)`, LE u32 в offset 0, `Int32 count`, пары
  `Value`/`Status` (`fLoadQuest.pas:724-785`).
- Тесты: полный буфер `1111111127` (1 параметр/1 локация/1 путь), вариант
  `1111111126`, `header_only`, усечения/отрицательные счётчики/неизвестная версия,
  completion round-trip + CRC, corruption → `nullopt`, равный статус → минимум,
  младший статус игнорируется.

Не портировано: legacy-ветви `≤1111111124` (V0–V4 параметров, V0–V9 путей,
V0–V8 локаций), legacy-маски/фиксированные `ParameterCount`, временные text-поля,
`BuildLegacySequences`/`InferLegacyVisitLimits`, `PruneParameterChanges`, парсинг
диапазонов из текста, логирование NaN. Нет реальных PC reference-байтов квестов.

## D5b — evaluates выражений квестов

Файлы: `calc_parse.*` в тех же каталогах.

- `normalize_tokens`, `get_operator_rank`, `CalcParse::prepare/evaluate/
  evaluate_checked`, `CalcParseFlags`, `RangeRandom`/`SeededRangeRandom` с
  инъекцией RNG через `srhd::core`.
- Token rewriting (`div→f`, `mod→g`, `in→#`, `to→$`, `or→|`, `and→&`, `<>→e`,
  `>=→c`, `<=→b`, `..→h`, `.→,`), таблица приоритетов из `GetOperatorRank`,
  рекурсивный разбор с вычислением **правого операнта перед левым** и без
  short-circuit, подстановка `[pN]` (1-based), насыщение ±2 000 000 000.
- Тесты: `2+3*4`→14, `1 f 2`→0, `7 g 3`→1, `10 pct 50`→15,
  `(1 to 5) # 3`→1, `3 e 4`→1, `1 and 0`→0, default-parameter, отрицательный
  параметр, `(1+2` и `[p0]` → флаги/исключение, приоритеты и повторяемость RNG.

Зафиксированные quirks: проверки пустого/`[pN]` выражения в оригинале
недостижимы из-за обёртки `NormalizeTokens` в скобки; float zero-divisor даёт 0;
нижний clamp `0.0001` с точкой отклоняется загрузчиком литералов; `System.Random`
заменён seeded-интерфейсом (побайтовая сверка с PC требуется отдельно).

Не портировано: `ExpandText`, state machine `Start/EnterLocation/FollowPath`,
UI-интерфейс `TTextQuestInterface`, диалоги `TCodeEC.Compile/Run` и
`aScriptFun.pas` (выполнение против `GetPlayer`/`Galaxy`/`TalkShip`), рендер
`fTalk.pas`. Диалоговая **структура данных** `(name, code)` / `(name, code)` /
`(name, answerText, actionText)` и правила выбора приоритетов описаны в источнике,
но без VM неисполнимы.

## Интеграция и проверки

- CMake: `srhd_game_quests` + три теста (`quest_parser`, `completion`, `calc_parse`).
- Host `ctest` — **15/15**; Vita-компиляция новой библиотеки проходит, VPK
  пересобран; `git diff --check` чистый; коммит не создавался.

## Дальше

Полный save/load state → UI/управление → robot battle; для каждого нужны
PC-reference сценарии без игровых ассетов и список известных расхождений.
