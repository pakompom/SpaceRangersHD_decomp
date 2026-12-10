# D40 — навыки, статус, статистика и концовка

## Что сделано

Готовый дизайн (`docs/combat-stats-design.md`) выделил чистый набор полей.
D40 переносит шесть функций. Неизвестных функций `67 → 61`, биндингов
`235 → 241`.

| Функция | Живых вызовов |
|---|---:|
| `ShipSkill` | 41 |
| `ShipStatus` | 9 |
| `ShipStatistic` | 8 |
| `EndGame` | 19 |
| `StarBattle` | 4 |
| `AutoBattle` | 6 |

## Модель

- `ShipInfo`: `base_skills[6]` (`TShip.BaseSkills`), `career_status[3]`
  (`TRanger.CareerStatus`), счётчики `total_ship_kill_count` … `ranger_kill_count`,
  `trade_loss_balance`, `contraband_profit`, `creation_turn`, `home_planet`.
- `StarInfo::battle` (`TStar.Status.Battle`).
- `ScriptFunState`: `game_end_reason`, `requested_screen`, `about_return_to_scores`,
  `pending_player_follow_target`, `black_hole_kill_count`, `hyperspace_kill_count`.
  Константы `k_screen_game_end = 27`, `k_screen_about = 31`.

## Семантика

- `ShipSkill(ship, skill[, value])` — базовый навык (ключи
  `Accuracy/Mobility/Technical/Trader/Charm/Leadership` или индекс 0..5, запись
  клампится 0..6). `*Cur` — редуцированный `GetEffectiveSkillLevel`:
  `clamp(base + total_stat_bonus(bonSkillN), 0, 6)` без эффектов здоровья и
  магнитного статуса.
- `ShipStatus(ship, index[, value])` — `career_status[index]`; индекс вне 0..2
  порт отвечает `0` (оригинал читает OOB).
- `ShipStatistic(ship, kind[, value])` — kinds 0..6/9/13 — счётчики, 7/8 —
  чёрные дыры/гиперпрыжки игрока, 10 — `HomePlanet` (handle), 11 —
  `CreationTurn`; 12 (`CalculateMass`) не моделируется. Гейт `TNormalShip`
  оригинала не воспроизводится (порт не различает классы кораблей).
- `StarBattle(star)` — `battle`, read-only.
- `AutoBattle(ship)` — пишет `pending_player_follow_target` (эффекта наведения
  нет).
- `EndGame([reason])` — пишет `game_end_reason`/`requested_screen`
  (`27`/`31`) и `about_return_to_scores`; экраны/очки — no-op.

## Фикс сборки VELF

D40 пересёк границу сегмента: `vita-elf-create` не смог положить ~2040 байт SCE
данных в конец text-сегмента (`segment 1 overlaps`). В слайс добавлен
нестраничный read-only паддинг `kSceModuleDataGap[0x400]`, а таргет линкуется с
`-Wl,-z,max-page-size=0x10000` — data-сегмент уходит на следующий 64 КБ рубеж,
и VELF/SELF/VPK собираются.

## Что показал прогон

- host `ctest` — 39/39 (Release и ASan).
- Корпус: `67 → 61`.
- Vita3K, блок `running skills and stats`:
  ```
  skills: acc 6 career 2 kills 5 battle 2 end 4 screen 27
  ```

## Проверка

- `script_fun_tests`: `test_skills_status_stats` — кламп `ShipSkill`,
  `ShipStatus`, `ShipStatistic` (0/9/11/13, 7 для игрока), `StarBattle`,
  `AutoBattle`, `EndGame`.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- Эффектов навыков, карьеры и статистики нет — только значения; `12`
  (`CalculateMass`) и `Warriors` (в kind 10) не моделируются.
- `TruceBetweenShips` (D39-B) и `HullDamageSuspectibility` (нужны таблицы
  хрупкости) отложены; `ShipSkill/*Cur` редуцирован.
- `ShipStatistic` не гейтит `TNormalShip` (в порту нет классов кораблей);
  `StarBattle` только читает.
- `heap_peak` 6.94 МБ — пик разбора `Lang.dat`; кадровый `heap_used` 426 336.
