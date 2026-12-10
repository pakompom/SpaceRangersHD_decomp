# Текст-квесты: `StartTextQuest`, очередь `QueuedTextQuests` и `GQuestStatus`

Проектировочный документ (read-only исследование; код порта не менялся). Цель —
описать точную семантику `SF_StartTextQuest`, показать, что из этого уже есть в
`port/cpp`, и предложить минимальный честный срез без изобретения поведения.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source` (далее `source/...`),
ссылки на порт — по `port/cpp/...`. Корпус `.scr` в репозитории отсутствует
(`docs/d20-script-corpus-status.md`), поэтому числа живых вызовов взяты из
`docs/remaining-functions-audit.md`: `StartTextQuest` — 9, `GQuestStatus` — 27.

## 1. Короткий вывод

- `StartTextQuest` в порте **не реализован и не зарегистрирован** (grep по
  `port/cpp/{src,include,tests}` пуст). `GQuestStatus`, `CurrentScript`,
  `QueuedTextQuests` и диспетчера очереди в порте тоже нет.
- Сама функция **дешёвая и полностью наблюдаемая**: это добавление записи в
  FIFO-очередь, запись `GQuestStatus := 1` в текущий скрипт и возврат `1`
  (пустой вызов возвращает длину очереди).
- Для неё нужны только очередь записей и поле статуса. Это состояние
  **script-engine**, а не определений квестов: его место — `ScriptFunState`
  (рядом с `dialog_overrides`/`galaxy_events`), а не библиотека
  `srhd_game_quests`.
- Библиотека квестов порта умеет только **парсить определение** (`QuestParser`),
  кодировать `CompletionData` и вычислять выражения. Готовой модели
  `TPlayer.Quests`/`PlayerOldQuests`/`TTextQuest` runtime в порте нет.
- `StartTextQuest` **не создаёт** запись в `TPlayer.Quests` и не трогает
  `PlayerOldQuests`. Он лишь ставит скриптовый текст-квест в отдельную
  глобальную очередь. `PlayerQuestInProgress`/`PlayerQuestsCompleted`/
  `QuestsStatusByNom` — другие функции и другой источник данных.
- Первый срез: `queued_text_quests` + `gquest_status` в `ScriptFunState`,
  регистрация биндинга и детерминированные тесты. Это даёт точный контракт
  самой функции, но **не** даёт конца-в-конца: загрузку определения, экран
  `screenPlanetQuest`, completion и видимость `GQuestStatus` в коде скрипта
  нужно делать отдельными срезами.
- `StartTextQuest` **не требует** галактического turn-loop или UI. UI и
  turn-loop нужны только следующей половине — показу и завершению квеста
  (`TryShowQueuedTextQuest` → `screenPlanetQuest` → `CompleteQueuedTextQuest` →
  `RunTurnCode`).

## 2. Что есть в порте и чего нет

| Что | Где | Состояние |
|---|---|---|
| `QuestParser::parse(bytes,size,header_only)` — чтение `TTextQuest` | `port/cpp/include/srhd/game/quests/quest_parser.hpp:110-153`; `src/game/quests/quest_parser.cpp:317-336` | есть (D5a) |
| `Quest`/`Location`/`Path`/`Parameter` — структура определения | `quest_parser.hpp:22-143` | есть |
| `load_completion_data`/`save_completion_data`/`record_completion` | `include/srhd/game/quests/completion.hpp`; `src/game/quests/completion.cpp` | есть (D5a) |
| `CalcParse` — вычисление выражений квеста | `include/srhd/game/quests/calc_parse.hpp` | есть (D5b) |
| `ScriptFunState` — состояние миссионного скрипта | `include/srhd/game/script_fun/script_fun.hpp:674-894` | есть |
| Очереди-образцы простых записей (`dialog_overrides`, `galaxy_events`, `planet_news`) | `script_fun.hpp:649-707`; `src/game/script_fun/script_fun.cpp:2969-2982` | есть |
| `ShipInfo` (в т.ч. `is_ruins`, `docked_to`, `star`, `planet`) | `script_fun.hpp:367-518` | есть |
| `StartTextQuest` binding | — | **нет** |
| `queued_text_quests` / `gquest_status` | — | **нет** |
| `CurrentScript`/`ResumingScript`/`TScript` identity | — | **нет** (порт не хранит указатель на текущий `Program` в биндингах) |
| `TScriptTQRequest` (name, captions, borrowed script) | — | **нет** |
| `TPlayer.Quests` / `PlayerOldQuests` (`TQuest`, `TPlayerOldQuest`) | — | **нет** |
| `TTextQuest` runtime (`Start`/`EnterLocation`/`FollowPath`/`TTextQuestInterface`) | `source/quests/TextQuest.pas` | **нет** (D5b прямо перечисляет как не портированное) |
| Загрузка `PlanetQuest.<name|id>` через `GlobalCache` | — | **нет** (нет аналога `GlobalCache`) |
| `screenPlanetQuest` / `fPlanetQuest` | `source/quests/fPlanetQuest.pas` | **нет** |
| `DispatchPendingScriptRequests`/`HasPendingScriptRequests` | `source/script/aScript.pas:641-911` | **нет** (нет общего script-request loop) |

Связанные с квестами биндинги в порте:

| Функция | Живых вызовов | В порте |
|---|---:|---|
| `CreateQuestItem` | — | есть: `script_fun.cpp:5881-5892` |
| `BuildListOfQuestPossibleLocations` | 26 | нет (см. `docs/quest-locations-design.md`) |
| `StartTextQuest` | 9 | **нет** |
| `PlayerQuestInProgress` | 9 | нет (`GetPlayer.Quests` не смоделирован) |
| `PlayerQuestsCompleted` | — | нет (`PlayerOldQuests` не смоделирован) |
| `QuestsStatusByNom` | — | нет (нужны обе модели квестов) |

## 3. Точная семантика `SF_StartTextQuest`

### 3.1 Аргументы и результат

Сигнатура (`source/script/aScriptFun.pas:7279`):

```pascal
procedure SF_StartTextQuest(av: array of TVarEC; code: TCodeEC);
```

Раскладка — как у всех `SF_*`: `av[0]` — ячейка результата, `av[1..High(av)]`
— прикладные аргументы. `High(av)` равен числу прикладных аргументов.

```pascal
// source/script/aScriptFun.pas:7282-7286
if High(av) = 0 then
begin
  av[0].SetInt(QueuedTextQuests.Count);
  Exit;
end;
```

То есть **вызов без аргументов** возвращает текущую длину очереди и больше
ничего не делает.

```pascal
// source/script/aScriptFun.pas:7288-7295
New(Request);
Request.Name := av[1].GetString;
if High(av) > 1 then Request.SuccessCaption := av[2].GetString else Request.SuccessCaption := '';
if High(av) > 2 then Request.FailureCaption := av[3].GetString else Request.FailureCaption := '';
Request.Script := CurrentScript;
QueuedTextQuests.Add(Request);
if CurrentScript <> nil then CurrentScript.InitCode.LocalVar.GetVar('GQuestStatus').SetInt(1);
av[0].SetInt(1);
```

Итоговая семантика:

- `StartTextQuest(name)` / `StartTextQuest(name, successCaption)` /
  `StartTextQuest(name, successCaption, failureCaption)`.
- `name` обязателен только неявно: при `High(av) = 0` ветка возврата длины
  очереди срабатывает раньше, поэтому `av[1]` не читается. Явной проверки
  арности и `raise`, в отличие от `StartRobots`/`BuildList...`, **нет**.
- Лишние аргументы (`av[4..]`) игнорируются.
- Возврат — всегда `1` при непустом вызове, даже если `CurrentScript = nil`.
- `GetString` — это мягкое приведение `TVarEC`, а не проверка типа
  (`source/script/EC_Expression.pas:1232-1251`): `vkEmpty` → `''`,
  `vkInt`/`vkDword` → десятичная строка, `vkFloat` → `ScriptFloatToString`,
  `vkString` → значение, `vkArray`/`vkClass`/`vkFunction`/`vkExternFun` → `''`,
  nil-`vkRef` → `''`. В порте `Value::as_string()`
  (`port/cpp/src/script/value.cpp:131-147`) повторяет это для доступных видов;
  массивы дают `""`.
- Определение квеста здесь **не загружается**, имя не проверяется, completion
  data не пишется. Всё это происходит позже, при показе/завершении.

### 3.2 Побочные эффекты

- `New(Request)` + заполнение четырёх полей: `Name`, `SuccessCaption`,
  `FailureCaption`, `Script` (`source/script/aScript.pas:454-460`).
- Запись добавляется в **глобальный** `QueuedTextQuests` (FIFO, `TList`;
  `source/script/aScript.pas:498`), владение записью переходит списку.
- `Request.Script := CurrentScript` — **заимствованный** указатель, не
  копия; при завершении очередь использует его, чтобы возобновить скрипт.
- Если `CurrentScript <> nil`, его локальная переменная `GQuestStatus`
  становится `1` (`sqsQueued`). `GQuestStatus` добавляется в *каждый* скрипт
  при инициализации (`source/script/aScript.pas:3188-3194`), поэтому
  `GetVar('GQuestStatus')` в нормальном сценарии не падает.
- Никаких изменений `GetPlayer`, `Galaxy`, `TPlayer.Quests`,
  `PlayerOldQuests`, `Planet.TextQuestId` нет.

### 3.3 `GQuestStatus` — это переменная скрипта, а не поле игрока/галактики

`GQuestStatus` — локальная переменная `TScript.InitCode.LocalVar`, создаётся
вместе с остальными служебными переменными:

```pascal
// source/script/aScript.pas:3188-3193
InitCode.LocalVar.Add('EndState', vkInt).SetInt(0);
InitCode.LocalVar.Add('CurShip', vkDword).SetInt(0);
InitCode.LocalVar.Add('GABStatus', vkInt).SetInt(0);
InitCode.LocalVar.Add('GQuestStatus', vkInt).SetInt(0);
InitCode.LocalVar.Add('GRobotStatus', vkInt).SetInt(0);
InitCode.LocalVar.Add('GVideoStatus', vkInt).SetInt(0);
```

Значения статуса — `TScriptQuestStatus`:

```pascal
// source/script/aScript.pas:417
TScriptQuestStatus = (sqsNone = 0, sqsQueued = 1, sqsSuccess = 2, sqsFailure = 3);
```

`StartTextQuest` ставит `1`. Завершение ставит `2`/`3`, вызывает turn-код
скрипта и сбрасывает статус в `0`, если скрипт его не изменил
(см. §4.4). Это единственный способ, которым скрипт узнаёт исход квеста.

### 3.4 `PlayerOldQuests`/`TPlayer.Quests` к `StartTextQuest` не относятся

- `TPlayer.Quests` — это `TRanger.Quests: TList` активных
  рейнджерских/правительственных квестов (`source/game/aRanger.pas:20-32,54`).
  Запись `TQuest` содержит `QuestType`, `QuestNumber`, `Planet`,
  `ObjectiveTarget`, `Successful` и т.п.
- `PlayerOldQuests` — глобальный `TList` архива `TPlayerOldQuest`
  (`source/game/aRanger.pas:34-42,182`), пополняется `TRanger.ArchiveQuest`
  (`source/game/aRanger.pas:3557-3577`).
- `StartTextQuest` не создаёт `TQuest` и не вызывает `ArchiveQuest`. Текстовый
  квест из очереди — отдельная сущность script-engine.
- Функции `PlayerQuestInProgress`, `PlayerQuestsCompleted`,
  `QuestsStatusByNom` (`source/script/aScriptFun.pas:12564-12636`) читают именно
  `GetPlayer.Quests`/`PlayerOldQuests` и к `QueuedTextQuests` не обращаются.

## 4. Жизненный цикл запущенного текст-квеста

### 4.1 Очередь и запись

```pascal
// source/script/aScript.pas:454-460
TScriptTQRequest = packed record // @size 0x10
  Name: WideString;           // @offset 0x00
  SuccessCaption: WideString; // @offset 0x04
  FailureCaption: WideString; // @offset 0x08
  Script: TScript;            // @offset 0x0C // Borrowed.
end;
PQueuedTextQuest = ^TScriptTQRequest;
```

```pascal
// source/script/aScript.pas:495-500
CurrentScript: TScript; // @addr 0x889C48
QueuedArcadeBattles: TList;
QueuedPlanetaryBattles: TList;
QueuedTextQuests: TList; // @addr 0x889C54 // Owns PQueuedTextQuest records.
QueuedVideos: TList;
ResumingScript: TScript = nil;
```

Очередь создаётся в `InitializeScriptEngine` (`source/script/aScriptFun.pas:16382`)
и очищается `ClearPendingScriptRequests`
(`source/script/aScript.pas:609-637`), которая просто `Dispose`-ит записи, не
запуская скрипты.

### 4.2 Как очередь становится экраном

`TryShowQueuedTextQuest` (`source/script/aScript.pas:673-691`) при непустой
очереди выставляет `StandaloneQuestMode := False`, выбирает
`QuestReturnScreenId`, ставит `RequestedScreenId := screenPlanetQuest` и
закрывает текущий экран.

`DispatchPendingScriptRequests` (`source/script/aScript.pas:898-911`) разбирает
запросы по очереди; `TryShowQueuedTextQuest` стоит в этом разборе после
arcade-ветки и до planetary/video. Наличие очереди учитывает
`HasPendingScriptRequests` (`source/script/aScript.pas:641-648`), поэтому
script-request loop (`ScriptRequestThread`, `fPanelMain.pas`) не даёт
продолжить игру, пока запрос не разобран.

`TfPlanetQuest.OnOpen` (`source/quests/fPlanetQuest.pas:1046-1052`) берёт
**первую** запись очереди:

```pascal
// source/quests/fPlanetQuest.pas:1049-1052
ActiveQueuedTextQuest := QueuedTextQuests[0];
Quest := TTextQuest.Create;
if IsIntegerTextW(ActiveQueuedTextQuest.Name) then LoadQuestById(StrToInt(ActiveQueuedTextQuest.Name))
else LoadQuestByName(ActiveQueuedTextQuest.Name);
```

### 4.3 Определение текст-квеста

- `LoadQuestById` читает `GlobalCache` по ключу `'PlanetQuest.' + id` и
  вызывает `Quest.LoadFromReader(Data.Buffer, False)`
  (`source/quests/fPlanetQuest.pas:205-233`). Для `id >= 10000` дополнительно
  проверяется лицензионный хеш (`PlanetQuestLic`).
- `LoadQuestByName` читает по ключу `'PlanetQuest.' + name`, `QuestId := -1`
  (`source/quests/fPlanetQuest.pas:236-254`).
- Имя из очереди поэтому может быть либо числовым id, либо именем ресурса;
  выбор делается при показе, а не в `StartTextQuest`.
- Порт умеет читать тот же формат: `QuestParser::parse`
  (`port/cpp/src/game/quests/quest_parser.cpp:317-336`) соответствует
  `TTextQuest.LoadFromReader` для текущего формата (D5a). Не хватает только
  источника байтов/кэша `PlanetQuest.*`.

### 4.4 Завершение

Успех/провал текстового квеста ведёт себя по-разному для правительственного
квеста и для записи из очереди. Если `ActiveQueuedTextQuest <> nil`, ветки
`GetPlayer.Quests` не выполняются (они под `ActiveQueuedTextQuest = nil`):

```pascal
// source/quests/fPlanetQuest.pas:1602-1616 (успех)
if QuestId >= 0 then
  if (ActiveQueuedTextQuest = nil) or (GetPlayer = nil) or not (GetPlayer.PirateRank in [4, 6]) then
  begin
    if GetPlayer <> nil then TryAddAchievementProgress('QUEST', 1);
    LoadQuestScreen.LoadCompletionData;
    LoadQuestScreen.RecordCompletion(QuestId, 0, 1);
    LoadQuestScreen.SaveCompletionData;
  end;
RequestedScreenId := QuestReturnScreenId;
RequestClose(1);
if ActiveQueuedTextQuest <> nil then
begin
  ActiveQueuedTextQuest := nil;
  CompleteQueuedTextQuest(sqsSuccess);
end;
```

Провал аналогичен (`source/quests/fPlanetQuest.pas:1670-1674`). Смерть не
завершает квест, а очищает все запросы:
`ClearPendingScriptRequests` (`source/quests/fPlanetQuest.pas:1698`).

```pascal
// source/script/aScript.pas:976-994
procedure CompleteQueuedTextQuest(Status: TScriptQuestStatus);
var Request: PQueuedTextQuest;
begin
  Request := PQueuedTextQuest(QueuedTextQuests[0]);
  QueuedTextQuests.Delete(0);
  ResumingScript := Request.Script;
  if Request.Script <> nil then
  begin
    Request.Script.InitCode.LocalVar.GetVar('GQuestStatus').SetInt(Integer(Status));
    Request.Script.RunTurnCode;
    if Request.Script.InitCode.LocalVar.GetVar('GQuestStatus').GetInt = Integer(Status) then
      Request.Script.InitCode.LocalVar.GetVar('GQuestStatus').SetInt(0);
  end;
  Dispose(Request);
  if not HasPendingScriptRequests then ResumingScript := nil;
end;
```

Точный порядок завершения:

1. удалить **первую** запись очереди;
2. `ResumingScript := Request.Script`;
3. записать `GQuestStatus := 2` (успех) или `3` (провал);
4. выполнить `RunTurnCode` этого скрипта; `RunTurnCode` выставляет
   `CurrentScript := Self` и исполняет turn-код (`source/script/aScript.pas:2246-2262`);
5. если после turn-кода `GQuestStatus` всё ещё равен `2`/`3`, сбросить в `0`;
   если скрипт записал другое значение (например, `1` для следующего квеста),
   оно сохраняется;
6. освободить запись;
7. `ResumingScript := nil`, если других запросов не осталось.

Captions из записи используются только интерфейсом как подписи кнопок:
`AddSuccessAction`/`AddFailureAction` подставляют
`ActiveQueuedTextQuest.SuccessCaption`/`FailureCaption`
(`source/quests/fPlanetQuest.pas:1929-1952`).

## 5. Модель порта и вердикт

### 5.1 Можно ли переиспользовать существующую модель квестов

Нет, для самой `StartTextQuest` — нечего переиспользовать:

- `srhd_game_quests` — это **определение** квеста (`QuestParser::parse`),
  кодек completion-данных и вычислитель выражений. В ней нет ни очереди, ни
  игрока, ни runtime-состояния `TTextQuest`.
- `Quest` из `quest_parser.hpp` — это аналог `TTextQuest`, а не
  `TScriptTQRequest`; хранить в нём запись очереди неправильно.
- Единственное возможное переиспользование — **позже**: загрузка байтов
  `PlanetQuest.*` через `QuestParser` и запись completion через
  `record_completion`. К `StartTextQuest` это не относится.

### 5.2 Где должно жить состояние

Очередь и `GQuestStatus` — состояние script-engine, поэтому их место в
`ScriptFunState` (как `dialog_overrides`, `planet_news`, `galaxy_events`):

```cpp
// port/cpp/include/srhd/game/script_fun/script_fun.hpp, рядом с DialogOverride
struct QueuedTextQuest {
  std::u16string name;
  std::u16string success_caption;
  std::u16string failure_caption;
  std::uint32_t script_token = 0; // 0 = nil; аналога TScript пока нет
};

class ScriptFunState {
  // ...
  std::vector<QueuedTextQuest> queued_text_quests; // QueuedTextQuests
  std::int32_t gquest_status = 0;                  // TScript 'GQuestStatus'
};
```

Оговорки:

- В оригинале `QueuedTextQuests` — **глобальный** `TList`, общий для всех
  скриптов; в порте один `ScriptFunState` соответствует одному миссионному
  скрипту, поэтому `std::vector` в состоянии — прагматичный per-script аналог.
  Если понадобится несколько скриптов с общей очередью, очередь нужно поднять
  в host/`ScriptHost`, а не размножать по состояниям.
- `Request.Script` в оригинале — заимствованный `TScript*`, нужный для
  `ResumingScript`/`RunTurnCode`. В порте нет ни `CurrentScript`, ни
  `RunTurnCode`; поле можно либо не заводить, либо хранить непрозрачный
  `script_token`/id, который заполнит host. Для первого среза `script_token`
  не влияет на наблюдаемый контракт `StartTextQuest`.
- `GQuestStatus` в оригинале читается **кодом скрипта**. `ScriptFunState`
  биндинги не имеют доступа к `Program::variables()`: `BuiltinFunction` —
  это `std::function<void(BuiltinArgumentList&)>`
  (`port/cpp/include/srhd/script/builtins.hpp:13-14`). Поэтому поле
  `gquest_status` само по себе видно только хосту/тестам. Чтобы скрипт увидел
  статус, нужен узкий мост (см. §5.3).

### 5.3 Вердикт: «дешёвый срез» или блокер

- **Как контракт самой функции** — да, честный дешёвый срез: очередь, captions,
  возврат длины/`1`, запись `gquest_status = 1` полностью воспроизводимы без
  RNG, UI, галактики и turn-loop.
- **Как end-to-end текст-квест** — нет: отсутствуют показ
  (`screenPlanetQuest`), runtime `TTextQuest`, загрузка `PlanetQuest.*`,
  диспетчер запросов/возобновление скрипта и видимость `GQuestStatus` в
  `Program`. Это отдельные срезы; их нельзя «доделать» внутри
  `StartTextQuest`.
- **`Player.Quests`/`PlayerOldQuests` не нужны** ни для первого среза, ни для
  самого `StartTextQuest`; они понадобятся для трёх `PlayerQuest*`-функций.

## 6. Рекомендуемый первый срез

### Срез A — очередь и статус (делать сейчас)

Правки только в `script_fun.hpp`/`script_fun.cpp` и тестах (или в новой
чистой паре файлов библиотеки квестов, если хочется отдельного unit-теста):

1. `QueuedTextQuest` (поля выше, `script_token` опционален).
2. `ScriptFunState::queued_text_quests`, `ScriptFunState::gquest_status`.
3. Биндинг `StartTextQuest` (`registry.add`, рядом с `AddDialogOverride` /
   `AddPlanetNews`, `script_fun.cpp:2969-2982`):

```cpp
registry.add("StartTextQuest", [&state](BuiltinArgumentList& av) {
  const std::size_t argc = argument_count(av);
  if (argc == 0) {
    av[0] = Value::from_int(
        static_cast<int>(state.queued_text_quests.size()));
    return;
  }
  QueuedTextQuest quest;
  quest.name = ToUtf16(arg_text(av[1]));
  if (argc > 1) quest.success_caption = ToUtf16(arg_text(av[2]));
  if (argc > 2) quest.failure_caption = ToUtf16(arg_text(av[3]));
  // quest.script_token = state.current_script_token; // отложено, 0 = nil
  state.queued_text_quests.push_back(std::move(quest));
  state.gquest_status = 1; // sqsQueued
  av[0] = Value::from_int(1);
});
```

Важно: **не** добавлять `require_min_argc` и **не** бросать исключение —
в оригинале его нет; ветка `argc == 0` — это возврат длины, а не ошибка.

4. (Опционально, если нужна чистая логика) вынести `QueuedTextQuest` и
   операции `push`/`size`/`clear` в `srhd_game_quests`
   (`text_quest_queue.hpp/.cpp`) и подключить в CMake
   (`port/cpp/CMakeLists.txt:92-100`), а `ScriptFunState` держит этот тип.
   Это удобно для отдельных тестов, но не обязательно для первого среза.

### Срез A+ — видимость `GQuestStatus` в скрипте (следом, если нужен реальный `.scr`)

Добавить в `ScriptFunState` узкий callback, который host привязывает к
`Program`:

```cpp
// например:
std::function<void(std::string_view, std::int32_t)> set_script_int;
```

и в биндинге писать `state.set_script_int("GQuestStatus", 1)`. Хост/тест
реализует его как `program.variables()["GQuestStatus"] = Value::from_int(v)`.
Без этого шага поле `gquest_status` остаётся наблюдаемым только из C++.

### Что отложить

- Диспетчер очереди и `screenPlanetQuest` (`TryShowQueuedTextQuest`,
  `DispatchPendingScriptRequests`, `HasPendingScriptRequests`,
  `ScriptRequestThread`).
- Загрузку `PlanetQuest.<name|id>` из ресурсов (`GlobalCache`-аналог) через
  `QuestParser`.
- Runtime `TTextQuest` (`Start`/`EnterLocation`/`FollowPath`,
  `TTextQuestInterface`), captions в UI.
- `CompleteQueuedTextQuest`/`RunTurnCode`/`ResumingScript`, completion data,
  смерть → `ClearPendingScriptRequests`.
- `TPlayer.Quests`, `PlayerOldQuests`, `PlayerQuestInProgress`,
  `PlayerQuestsCompleted`, `QuestsStatusByNom`.
- Save/load очереди, лицензионные проверки id `>= 10000`, `StandaloneQuestMode`,
  пиратские ранги `[4, 6]`, prison-ветки.

## 7. План тестов (детерминированный, host-seeded)

Стиль — `port/cpp/tests/game/script_fun/script_fun_tests.cpp`
(`Program` + `declare` + `make_program`). RNG не участвует.

1. Пустая очередь: `StartTextQuest()` → `0`, `gquest_status` не меняется,
   очередь пуста.
2. `StartTextQuest('PirateClanPrison')` → `1`; очередь из одной записи;
   `name == "PirateClanPrison"`, оба caption пустые; `gquest_status == 1`.
3. `StartTextQuest('X', 'Победа', 'Провал')` → `1`; captions сохранены
   (UTF-16), `script_token == 0`.
4. `StartTextQuest('X', 'Победа')` → `FailureCaption == ""`.
5. Числовое имя: `StartTextQuest('12345')` сохраняется строкой `"12345"`, не
   превращается в число на этом шаге.
6. Приведение типов: `StartTextQuest(7)` → `name == "7"`; `StartTextQuest('')`
   → пустое имя; массив/пустое значение → `""` (как `GetString`).
7. Лишние аргументы (`av[4]`, `av[5]`) игнорируются, исключения нет.
8. FIFO: три вызова → длины `1,2,3`; затем `StartTextQuest()` → `3`; порядок
   записей совпадает с порядком вызовов.
9. Нет `raise` при нуле аргументов: `Program("n = StartTextQuest();")` с
   объявленной `n` выполняется, `n == 0`.
10. Если добавлен completion-хелпер (не в срезе A): установка `2`/`3`,
    вызов turn-кода и сброс в `0`, если статус не изменён; изменение статуса
    скриптом сохраняется.
11. Если `QueuedTextQuest` вынесен в библиотеку квестов: отдельный
    `text_quest_queue_tests` (push/size/clear/порядок), без зависимости от
    script VM.
12. Детерминизм: повторный запуск того же сценария даёт те же значения и
    порядок (никаких `random_state`/времени).

## 8. Чек-лист интеграции

- [ ] Один последовательный срез; правятся только
      `port/cpp/include/srhd/game/script_fun/script_fun.hpp`,
      `port/cpp/src/game/script_fun/script_fun.cpp` и
      `port/cpp/tests/game/script_fun/script_fun_tests.cpp` (плюс новые файлы
      библиотеки квестов и CMake, если выбран вариант с чистым queue-типом).
- [ ] Поля `queued_text_quests`/`gquest_status` аддитивны; существующие
      биндинги не меняют поведение.
- [ ] `StartTextQuest` — настоящий биндинг, **не** `record_call`-заглушка.
- [ ] Нет `require_min_argc`; `argc == 0` возвращает `size()`, иначе `1`.
- [ ] `arg_text`/`ToUtf16` для трёх строк; `Value::from_int` для результата.
- [ ] Captions по умолчанию пустые; лишние аргументы игнорируются.
- [ ] `gquest_status` — `int32`, значение `1` (`sqsQueued`) на старте.
- [ ] Если делается A+: callback вызывается и для реального `Program`;
      иначе явно записать в doc/тестах, что статус виден только C++.
- [ ] `script_token` не притворяется `TScript*`; 0 = nil, заполнение — дело
      будущего host-среза.
- [ ] Не трогать `QuestParser`/`completion`/`calc_parse` без необходимости.
- [ ] Добавить/обновить только эту D-доку; не менять
      `acceptance-status.md`, `agent-execution-plan.md`, `vita-test-kit.md` и
      прочие общие документы.
- [ ] `ctest` (host, ASan/Debug) зелёный; при подключении к `srhd_vita_slice`
      — сборка `psp2cgc` и `verify_vita_run.py`.
- [ ] `git diff --check` чистый; коммит не создаётся без запроса.

## 9. Риски и открытые вопросы

Риски:

1. **Нет моста `GQuestStatus`.** Без среза A+ скрипт не увидит статус: поле
   `ScriptFunState` не связано с `Program::variables()`. Это главное
   расхождение, если запускать реальные `.scr`, которые ветвятся по
   `GQuestStatus` (27 живых обращений).
2. **Нет consumer'а очереди.** После среза A записи накапливаются, а `size()`
   растёт; квесты никогда не показываются и не завершаются. Это ожидаемо, но
   нельзя выдавать за полную поддержку текст-квестов.
3. **Глобальность очереди.** Оригинал хранит `QueuedTextQuests` глобально;
   порт с `std::vector` в `ScriptFunState` делает её per-script. При
   многoскриптовом host это расхождение; нужно поднять очередь в host.
4. **`CurrentScript`-условие.** Оригинал пишет `GQuestStatus` только при
   `CurrentScript <> nil`. В порте биндинг всегда вызывается из скрипта, но
   если host вызывает биндинги напрямую, семантика «нет текущего скрипта»
   теряется; можно добавить флаг `has_current_script`.
5. **`TScript*` в записи.** Попытка хранить сырой указатель на `Program`
   опасна (время жизни); лучше непрозрачный токен или ничего до среза
   dispatch/resume.
6. **Имя `PlanetQuest.*`.** Числовое имя грузится как id, нет — как имя
   ресурса; тампера/лицензии для id `>= 10000` пока некуда деть. Нельзя
   трактовать имя как id в `StartTextQuest` — только при загрузке.
7. **Completion data.** `RecordCompletion` вызывается при показе/завершении,
   не при старте; `record_completion` из библиотеки квестов сюда пока не
   подключается.
8. **Смерть/выход.** `ClearPendingScriptRequests` очищает очередь без
   `GQuestStatus`/`RunTurnCode`; при появлении runtime это надо повторить.
9. **Captions.** В порте без UI они только сохраняются; проверить, что
   порядок/пустые значения совпадают, можно лишь тестами состояния.

Открытые вопросы:

- Будет ли в порте единый `ScriptHost`-global контекст для очереди, или каждый
  `ScriptFunState` останется автономным?
- Планируется ли расширение `BuiltinFunction`/`ScriptFunState` мостом к
  `Program::variables()` (общий для `EndState`/`CurShip`/`GQuestStatus`), или
  достаточно точечного callback'а?
- Откуда брать байты `PlanetQuest.<name|id>`: из `scripts.pkg`, отдельного
  пакета квестов или host-фикстур? `QuestParser` готов, кэша нет.
- Поддерживает ли корпус `StartTextQuest` с нечисловыми именами (кроме
  `Prison`/`PirateClanPrison`), и нужно ли проверять лицензионные id
  `>= 10000` в порте?
- Нужен ли в первом срезе completion-хелпер (`sqsSuccess`/`sqsFailure` +
  сброс), или его лучше сделать вместе с `screenPlanetQuest`?
- Должен ли `ScriptFunState::gquest_status` стартовать с `0` и сбрасываться
  хостом между прогонами, как `Program::run` сбрасывает объявленные
  переменные?
