# Playable vertical slice SRHDW: new game → star map → star scene → turn → arcade → save/load

## Цель

Дать реальный, играбельный маршрут на Vita вместо диагностического среза:
`New Game` → сгенерированная галактика → карта звёзд → сцена звезды с кораблём →
приказ Move/Jump → конец хода → бой по явной кнопке → награда → сохранение/загрузка
с тем же `state_hash`.

Ключевая проверка приёмки: после `save` → `load` состояние и ход продолжаются
идентично, а `player_star_day_prepared` и `RemainingTurnState` переживают round-trip.

## Зафиксированные продуктовые решения

Подтверждено пользователем; менять без нового решения нельзя.

| Область | Решение |
|---|---|
| Front-end | Минимальная сцена звезды: карта звёзд → сцена звезды с кораблём и базовыми действиями → назад на карту. Без планет, астероидов и верфей. |
| Действия сцены | Полный минимальный набор: выбор точки и приказ `Move`, приказ `Jump` к выбранной на карте звезде, явная кнопка боя, возврат на карту, `End Turn`. После хода показывается новая позиция/прибытие. |
| Запуск боя | Только явная кнопка. Кнопка активна, если в очереди есть `StartAB`; в bootstrap один детерминированный бой в домашней системе. |
| New Game | Отдельный экран: имя игрока и seed. Остальные параметры фиксированы (73 звезды, 20 секторов, human, default equipment). Пустой seed → фиксированный `123456`; другой seed → другая детерминированная галактика. |
| Клавиатура | Встроенная ASCII-клавиатура (ASCII + цифры), без кириллицы, emoji, split, тем и системной IME. Реализация по геометрии/модели из проекта Vitagram. |
| Сохранение | Отдельный slice-формат, один слот, атомарная запись, загрузка только своего формата, никаких заявлений о совместимости с оригинальными `.sav`. Сохранение запрещено во время боя и перехода хода. |
| Часовой пояс/слои | Runtime остаётся единственным владельцем authoritative clock (`GalaxyState.current_turn`). |

## Архитектурные границы

- Новый слой `srhd_game_session` (статическая библиотека) — единственное место,
  где собирается игровой цикл: bootstrap, приказы, ход, бой, save/load.
- Новый тонкий бинарь `srhd_vita_game` — только ввод/вывод: экран, BGRA-кадр,
  вызовы сессии. Никакой игровой логики.
- `srhd_vita_slice` и `verify_vita_run.py` не трогаем — остаются регрессионным
  harness. Новый бинарь собирается отдельным target и отдельным VPK.
- Pascal `source/` не меняем. Release-эталон поведения — `origin/build-2025-10-13`
  (`730bdf6`), worktree `/home/ing156/projects/SRHDW-release-2025-10-13`.

## Подтверждённые в коде факты (источник для реализации)

- `GalaxyRuntime::run_turn()` (`port/cpp/src/game/runtime/galaxy_runtime.cpp:171`)
  сейчас вызывает `advance_galaxy_turn()` **до** `scripts.run_turn_codes()`, т.е.
  инкремент хода опережает скрипты. Оригинал (`release source/game/aGalaxy.pas`,
  `TGalaxy.NextDay`) выполняет скрипты на текущем номере хода и только потом
  инкрементирует. Это расхождение надо устранить.
- `ScriptFunState::advance_turn()` (`script_fun.cpp`) сам инкрементирует `turn`
  и дублирует мировую обработку — источник двойного счёта. Функцию надо
  разбить на фазовые операции без собственного инкремента.
- `CurTurn` builtin (`script_fun.cpp:3963`) читает/пишет `state.turn` — это
  локальное поле скрипт-состояния, а не canonical clock. Нужен один источник
  правды: `GalaxyState.current_turn`.
- `ScriptHost::make_host_builtins` (`script_host.cpp:87`) уже умеет `GetTurn`/
  `SetTurn` по `runtime.galaxy.current_turn` и синхронизирует `turn_state`.
  Канонизация часов должна опираться на этот же путь.
- `GalaxyRuntime::save()/load()` (`galaxy_runtime.cpp:219,238`) не включают
  `remaining` (`RemainingTurnState`) и не восстанавливают `UiState`.
  `state_hash()` (`galaxy_runtime.cpp:297`) тоже не покрывает `remaining`.
  `load()` делает commit только после успешного парсинга — этот шаблон
  сохраняем.
- `apply_generated_galaxy()` (`bridge.cpp:22`) переносит звёзды/планеты/
  созвездия в `ScriptFunState`, но не создаёт корабль игрока и не настраивает
  `galaxy.player_star_id`.
- `GeneratedStar.id` — 1-based (`generation.hpp:13`), а `galaxy.player_star_id`
  используется как индекс в `runtime.stars` — нужен явный 0-based индекс
  (например `home_star`), иначе сравнение `index == galaxy.player_star_id`
  в `run_turn()` неверно для первых звёзд.
- `ScriptFunState::stage_arcade_ship()` / `take_staged_arcade_ships()`
  (`script_fun.cpp:2707,2712`) уже дают очередь `StartAB`;
  `QueuedArcadeBattle` несёт `map_name` и список staged-кораблей.
- `arcade::World` (`world.hpp`) умеет `spawn_demo`, `step()`, `objective()`,
  `take_rewards()`, `kill_ship()`, `fire()`; `ArcadeSession` (`session.hpp`) —
  battle → zoom → map travel → zoom. `SimpleRewardFactory` и
  `deliver_reward()` (`reward_delivery.hpp`) дают награду в деньгах/инвентаре.
- `parse_arcade_map()` и `rasterize_map()` готовы; для боя нужен реальный
  `.map` из `ABMap` — читается через существующий package reader.

## Порядок работ

### Этап 1. Канонические часы и фазовый API хода

Файлы: `port/cpp/include/srhd/game/turn/galaxy_turn.hpp`,
`.../src/game/turn/galaxy_turn.cpp`, `.../script_fun/script_fun.hpp`,
`.../script_fun/script_fun.cpp`, `.../script_engine/script_engine.{hpp,cpp}`,
`.../runtime/galaxy_runtime.{hpp,cpp}`.

1. Разделить `turn::advance_galaxy_turn()` на явные фазы, без побочных
   инкрементов: `prepare_galaxy_turn()` (счётчики, кулдауны, группы),
   `run_script_phase()` (вызов скриптов на текущем номере хода),
   `advance_galaxy_turn()` (инкремент `current_turn` + пост-фазы).
2. Убрать инкремент и дублирующий world-step из `ScriptFunState::advance_turn()`;
   разложить на вызовы существующих примитивов (движение приказов, орбиты
   планет) без изменения `state.turn`.
3. Связать `CurTurn`/скриптовые часы с `GalaxyState.current_turn`: перед
   `run_turn_codes()` и после него синхронизировать `scripts.state().turn`
   с `galaxy.current_turn`, а любую запись из скрипта перенаправлять в
   `galaxy.current_turn` (через существующий `ScriptHost`-подход, без
   параллельного второго источника истины).
4. `GalaxyRuntime::run_turn()` перестроить в порядок оригинала:
   подготовка → скрипты на текущем ходу → инкремент → remaining-фаза.
   Сохранить наблюдаемые поля `TurnAdvanceResult.journal`.

Проверка: `galaxy_turn_tests`, `script_fun_tests`, `script_engine_tests`,
`galaxy_runtime_tests`; новый тест «скрипт, читающий `CurTurn`, видит номер
хода до инкремента».

### Этап 2. Bootstrap новой игры

Новые файлы: `port/cpp/include/srhd/game/session/game_session.hpp`,
`port/cpp/src/game/session/game_session.cpp` (+ `session_state.hpp` при
необходимости).

1. `GameSession::new_game(player_name, seed)`:
   - `galaxy::generate_galaxy(seed, GenerationConfig{73, 145, 100, 20, human})`;
   - `apply_generated_galaxy(runtime.scripts.state(), generated)`;
   - `runtime.galaxy.generation_seed = seed`, `random_state =
     generated.galaxy_random_state`, `star_count = stars.size()`,
     `planet_count = planets.size()`, `constellation_count = 20`;
   - `runtime.galaxy.player_star_id` = **0-based** индекс `generated.home_star`
     (не `GeneratedStar.id`), и тот же индекс используется для выбора
     `runtime.stars[player_star_id]`;
   - создать корабль игрока: `state.AddShip(player_name)`, `state.player_ship =
     handle`, звезда = handle домашней звезды, стартовое оборудование
     (hull/fuel/engine) из существующих конфигов оборудования, детерминированно;
   - поставить в очередь один бой: `stage_arcade_ship(...)` +
     `QueuedArcadeBattle{map_name, ships}` в `state.queued_arcade_battles`,
     привязанный к домашней звезде.
2. `GameSession` владеет: `GalaxyRuntime`, выбранной звездой, текущим экраном,
   флагом `player_star_day_prepared`, состоянием боя и выбранным слотом
   сохранения.
3. Переиспользовать существующие `ScriptFunState` API (`AddShip`,
   `AddItemObject`, `rebuild_equipment_cache`, `OrderMove`, `OrderJump`) вместо
   новых параллельных моделей корабля.

Проверка: `session_tests` — детерминированность по seed (два прогона с одним
seed дают одинаковый `state_hash`), разные seed → разные галактики,
`player_star_id` указывает на реальную домашнюю звезду, в очереди ровно один
бой.

### Этап 3. Минимальный front-end

Новые файлы: `port/cpp/src/game/session/star_map_view.cpp`,
`.../star_scene_view.cpp`, `.../new_game_view.cpp`,
`.../ascii_keyboard.cpp` + заголовки в `port/cpp/include/srhd/game/session/`.
Опционально — `port/cpp/src/game/session/game_view.cpp` как общий слой
отрисовки BGRA-кадра.

1. **New Game view**: поле имени (ASCII, ограничение длины) и поле seed
   (только цифры); кнопки Start / Back. Пустое имя → дефолтное имя,
   пустой seed → `123456`.
2. **ASCII-клавиатура**: перенести из Vitagram (`/home/ing156/projects/vitagram`,
   MIT, `src/keyboard*.hpp/cpp`, `src/custom_keyboard.*`) модель ввода, геометрию
   раскладки и логику клавиш; **переписать** рендеринг под текущий CPU BGRA
   (`slice::Image`) и текущий 5×7 шрифт. Не тянуть `vita2d`, emoji, i18n,
   split-жесты, темы и системную IME. В Vitagram код read-only; при переносе
   сохранить MIT-атрибуцию в `docs/third-party.md`/`NOTICE.md`.
3. **Star map view**: сгенерированные звёзды как точки (координаты
   `GeneratedStar.x/y`), выделение, переход в сцену звезды, индикатор
   `Turn N` и «Jump target».
4. **Star scene view**: звезда, корабль игрока, выбор точки, приказ `Move`,
   приказ `Jump` к звезде, выбранной на карте, кнопка боя (активна только при
   непустой очереди `StartAB`), `End Turn`, `Back to map`. После хода —
   новая позиция/прибытие в текстовом HUD.
5. Отрисовка — CPU BGRA кадр 960×544 с последующей загрузкой через
   существующий `GxmRenderer` (без нового sprite-batching).

Проверка: `session_tests` на логику view-моделей (выбор точки, валидация
прыжка по `jump_range`/`fuel`, активность кнопки боя, парсинг seed из
ASCII-клавиатуры); скриншот/кадровые маркеры на Vita3K.

### Этап 4. Сцена звезды, приказы и конец хода

Файлы: `port/cpp/src/game/session/game_session.cpp`,
`.../star_scene_view.cpp`, `port/cpp/src/game/script_fun/script_fun.cpp`
(уточнение `OrderMove`/`OrderJump`), `port/cpp/src/game/travel/travel.cpp`.

1. `Move`: приказ ставится через существующий `OrderMove` (в системе звезды
   игрока), скорость корабля берётся из `ShipInfo::speed`.
2. `Jump`: использовать существующий travel-мост
   (`travel::ShipTravelState`, `fuel_limited_jump_range`,
   `estimate_order_travel_turns`), а не упрощённый `OrderJump`, который
   сейчас мгновенно меняет звезду (`script_fun.cpp:9353`): прыжок должен
   занимать ходы, проверять дальность и топливо, и по завершении обновлять
   позицию игрока. Если полный jump-конвейер не влезает в срез — сделать
   прыжок явным многоходовым приказом с обратным откатом при нехватке топлива.
3. `End Turn` — синхронно, без потоков:
   1. `GetPlayer.NextDay` → `PlayerStar.NextDay` → `Galaxy.CompleteDay` →
      `TransferShipsInTransit` (порядок оригинала), после чего
      `player_star_day_prepared = false`;
   2. галактическая фаза: остальные звёзды → скрипты на текущем номере хода →
      инкремент → remaining-шаги (`apply_remaining_turn_steps`) → перенос
      кораблей в транзите;
   3. заново подготовить домашнюю звезду (`prepare_player_star_day()`) и
      выставить `player_star_day_prepared = true`.
4. В stasis подготовка пропускается, но флаг выставляется; `CompleteDay` и
   инкремент также пропускаются.
5. Кнопка Save блокируется на время перехода хода и боя.

Проверка: `session_tests` — детерминированная последовательность ходов;
после `End Turn` `current_turn` ровно +1, скрипты видели старый номер;
`player_star_day_prepared` корректен до/после хода; `Move`/`Jump` меняют
позицию по правилам.

### Этап 5. Аркадный бой по кнопке

Файлы: `port/cpp/src/game/session/arcade_bridge.cpp` (+ заголовок),
`port/cpp/src/game/session/game_session.cpp`,
`port/cpp/src/game/arcade/world.cpp` (только если нужен адаптер спавна).

1. По кнопке «Бой» взять первую запись `state.queued_arcade_battles`,
   построить `arcade::World` из staged-кораблей и реальной карты `.map`
   (`parse_arcade_map` + `rasterize_map`), задать игрока кораблём игрока.
   Если `map_name` недоступен — использовать детерминированный
   `World::spawn_demo`, но не молча: показать в HUD, что используется
   демо-арена.
2. По кадру: ввод → `World::step()` → отрисовка BGRA (карта, корабли,
   снаряды, HUD) через существующий `GxmRenderer`.
3. Исход боя:
   - `ArcadePhase::kVictory` → `SimpleRewardFactory` + `deliver_reward()` в
     `ScriptFunState` игрока, затем запись в очередь снимается;
   - `kDefeat` — корабль игрока повреждён/уничтожен, награды нет, бой
     закрывается, состояние галактики не ломается;
   - `kReachedExit` — выход без награды.
4. После боя — вернуться в сцену звезды; `gab_status`/очередь приводить к
   исходной семантике `StartAB` (очередь пуста после завершения боя).

Проверка: `arcade_session_tests`/`session_tests` — бой запускается только при
непустой очереди, награда попадает в `money`/инвентарь корабля игрока,
состояние галактики не меняется при поражении.

### Этап 6. Формат сохранения среза

Новые файлы: `port/cpp/include/srhd/game/session/slice_save.hpp`,
`port/cpp/src/game/session/slice_save.cpp`.

1. Отдельный формат (не оригинальный `.sav`): собственный магический хедер,
   версия, CRC и полезная нагрузка. Внутри — существующий runtime-save
   (`GalaxyRuntime::save()`), **плюс** отдельные блоки, которых сейчас нет:
   - `UiState` (`save_state.hpp`) с `player_star_day_prepared`;
   - сериализация `RemainingTurnState`;
   - положение front-end (выбранная звезда, экран, цель прыжка);
   - имя игрока, seed и метаданные новой игры.
2. `RemainingTurnState` сериализовать в его же модуле
   (`turn_extra/turn_extra.hpp` — источник структуры) либо отдельной
   сериализацией рядом с ним; формат версионировать.
3. Загрузка: разобрать во временный объект, проверить CRC и версии, и только
   потом закоммитить в живой runtime — тем же шаблоном, что уже используется
   в `GalaxyRuntime::load()` (`galaxy_runtime.cpp:244,286`).
4. Запись: писать во временный файл рядом со слотом и переименовывать
   (атомарно); при ошибке — старый файл остаётся валидным.
5. Один слот, путь через существующий `save_manager` (`save_manager.hpp`);
   загрузка принимает только наш формат и отвергает чужое с явной ошибкой.
6. Расширить `state_hash()` покрытием `remaining` и UI-флага, иначе
   round-trip невозможно доказать.

Проверка: `slice_save_tests` — save→load даёт тот же `state_hash`; `remaining`,
`player_star_day_prepared`, выбранная звезда и экран восстановлены; повреждённый
файл отвергается без изменения живого состояния; прерванная запись не портит
старый слот.

### Этап 7. Тонкий Vita-бинарь и сборка

Файлы: `port/cpp/tools/srhd_vita_game.cpp`,
`port/cpp/CMakeLists.txt` (новые targets: `srhd_game_session`,
`srhd_vita_game`; новый VPK `srhd_vita_game.vpk`).

1. `srhd_vita_game`: цикл кадра → ввод (`SceCtrl` + touch) → `GameSession` →
   BGRA-кадр → `GxmRenderer::upload()/update()` → present; логирование
   маркеров в существующем формате.
2. Не трогать target `srhd_vita_slice` и его VPK.
3. `verify_vita_run.py` не менять: для нового бинаря — отдельный
   `verify_vita_game_run.py` либо расширение с новым префиксом маркеров
   (отдельный файл, чтобы не сломать существующий harness).

### Этап 8. Тесты, приёмка, документация

1. Новые host-тесты: `session_tests`, `slice_save_tests`, расширение
   `galaxy_runtime_tests`/`script_engine_tests` под часы и `remaining`.
2. Команды (host):
   - `cmake -S port/cpp -B /tmp/srhd-slice-build && cmake --build /tmp/srhd-slice-build`
   - `ctest --test-dir /tmp/srhd-slice-build --output-on-failure`
   - ASan/UBSan-сборка и тот же `ctest`.
3. Vita: сборка VitaSDK, VPK, прогон Vita3K, проверка маркеров
   (`new game`, `star map`, `move`, `jump`, `turn +1`, `battle`, `reward`,
   `save`, `load`, `hash match`).
4. Документация: обновить `docs/acceptance-status.md`,
   `docs/agent-execution-plan.md` (новый пакет), `docs/vita-test-kit.md`
   (новый VPK/комплект), `docs/third-party.md` и `NOTICE.md` (Vitagram,
   MIT) — если перенос состоялся.

## Порядок / зависимости

```
1 (часы, фазы) ──► 2 (bootstrap) ──► 3 (front-end) ──► 4 (сцена, ход)
                                                    └──► 5 (бой)
                              6 (save) зависит от 1,2,4
                              7 (бинарь) зависит от 2–6
                              8 (приёмка) зависит от 7
```

Этапы 3 (клавиатура) и 5 (бой) независимы по коду и могут идти параллельно
после этапа 2, если CMake регистрируется интегратором.

## Границы (out of scope)

- Полный `SE_Space`, спрайты кораблей из ресурсов, GXM sprite-batching —
  только CPU BGRA-примитивы.
- Оригинальный формат `.sav` и чтение реальных `.sav`/`.qmm`/PC-reference.
- Видео/film, аудио, `matrixgame.dll`, robot battle.
- Модели планет, астероидов, верфей, торговли, квестов, диалогов в срезе.
- Полный jump-конвейер с path-overlay (в пределах среза — многоходовый прыжок
  с проверкой топлива и дальности).
- Потоки/корутины: порядок хода выполняется синхронно.
- Реальные игровые данные GOG не попадают в Git, fixtures, отчёты и VPK.

## Риски и контрмеры

| Риск | Контрмера |
|---|---|
| Расхождение фаз хода с оригиналом (инкремент до скриптов) | Этап 1 первым; тест «скрипт видит номер хода до инкремента» + сверка с release `TGalaxy.NextDay`. |
| `player_star_id` 1-based/0-based путаница | Явно 0-based в `GalaxyState`; тест на домашней звезде и на первой звезде. |
| `RemainingTurnState` не сериализуется | Отдельная версионированная сериализация в этапе 6; тест round-trip. |
| Часы расползлись между `galaxy`, `turn_state`, `scripts.state().turn` | Один canonical `GalaxyState.current_turn`; синхронизация до/после каждой фазы; проверка равенства в тестах. |
| Прыжок телепортирует мгновенно (текущий `OrderJump`) | Перевести на travel-мост; при нехватке топлива — отказ без смены звезды. |
| Vitagram-клавиатура тянет vita2d/i18n/emoji | Переносить только модель/геометрию/логику, рендер писать заново под CPU BGRA. |
| Порча единственного слота при ошибке записи | Temp-файл + атомарное переименование; тест на прерванную запись. |
| Срез тормозит на Vita | CPU BGRA без batching; замер frame-time в приёмке, при превышении — упрощение отрисовки. |
| Нет `.map`/шрифтов/ресурсов в репозитории | Ресурсы читаются из GOG-установки только на чтение (`SRHD_GOG_ROOT`); в репозиторий не попадают. |

## Открытые вопросы (требуют решения при реализации, не блокируют старт)

1. Точный порог «звезда входит в прыжок» для `Jump`: берём `jump_range` из
   экипировки корабля или фиксированное значение для среза. Рекомендация:
   `jump_range` из состояния корабля, fallback — константа среза.
2. Карта аркады для детерминированного боя: имя `map_name` из `StartAB` или
   первая доступная карта из `ABMap`. Рекомендация: использовать `map_name`
   очереди, при отсутствии — `2Stars.map`, при отсутствии — `spawn_demo` с
   явной пометкой в HUD.
3. Побочные эффекты победы в аркаде: меняется ли `hull_points` корабля игрока
   в `ScriptFunState`. Рекомендация: писать оставшееся здоровье в состояние
   корабля, чтобы поражение влияло на следующий бой.

## Что означает «готово»

- Новый бинарь `srhd_vita_game` запускается на Vita и проходит маршрут:
  New Game (имя + seed) → карта галактики → сцена звезды → Move → Jump →
  End Turn (ход +1) → бой по кнопке → награда → Save → Load → тот же
  `state_hash`.
- Все host-тесты зелёные в Release и ASan/UBSan; старые 83/83 не сломаны.
- Существующий `srhd_vita_slice` и `verify_vita_run.py` не изменены и проходят.
- Документация (`acceptance-status.md`, `agent-execution-plan.md`,
  `vita-test-kit.md`, `third-party.md`/`NOTICE.md`) отражает фактическое
  состояние.
