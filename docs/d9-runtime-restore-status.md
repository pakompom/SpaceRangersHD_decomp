# Пакет D, шаг 6: восстановление состояния между запусками

Дата: 2026-12-09. Продолжение `docs/d8-next-day-status.md`.

## D9 — GalaxyRuntime: ход + сохранение + восстановление

Файлы: `port/cpp/{include/srhd/game/runtime,src/game/runtime,tests/game/runtime}`.

- `GalaxyRuntime` объединяет `galaxy::GalaxyState`, `turn::GalaxyTurnState` и
  `std::vector<turn::StarTurnState>`:
  - `sync_from_galaxy`/`sync_to_galaxy` — согласование current_turn, seed,
    random_state, war_delta_win, pirate_win_type, флагов и star_count;
  - `run_turn()` — `advance_galaxy_turn` + `prepare_star_next_day` для каждой
    звезды (player star по `galaxy.player_star_id`);
  - `save()` — `write_galaxy` → `save_state::write_game_state` → zlib →
    `serialize_save` с корректным RSG/EZ и envelope;
  - `load()` — `parse_save` → `decode_save_payload` → `read_game_state` →
    `read_galaxy`, затем восстановление turn/star состояния;
  - `state_hash()` — CRC32 по сериализованной галактике и скалярам хода/звёзд.
- Тест: 6 ходов без остановки против 3 ходов → save → load → 3 ходов;
  хеши совпадают, current_turn=6, 2 звезды; повреждённый save отклоняется
  `SaveFormatError`.

### Оговорка о метаданных

`GalaxyState` из D3b покрывает не все поля `GalaxyTurnState` (группы, состояние
звёзд, tech level, события). Для синтетического теста эти данные кладутся в
`film_block` как одна запись с `turn = -1` и непрозрачным payload — это
**внутренняя договорённость тестового рантайма**, а не формат реальной игры.
Реальные `.sav` используют film block для истории фильмов; совместимость с ними
не проверялась (реальных файлов в среде нет).

Не портировано: реальный film history, UI/фильмы/скрипты, полный граф сущностей,
ai/combat к D8, chaotic RNG.

## Интеграция и проверки

- CMake: `srhd_game_runtime` и тест `galaxy_runtime_tests`.
- Host `ctest` — **30/30**; Vita-компиляция проходит; VPK пересобран
  (`1f5385fb…134d774`) и обновлён в `.local/vita-test/`.
- `git diff --check` чистый; коммит не создавался.

## Дальше

Полный граф `NextDay`, рендер сцен, скрипты и `matrixgame.dll` по-прежнему
не портированы; для приёмки нужны PC-reference сценарии и физическая Vita.
