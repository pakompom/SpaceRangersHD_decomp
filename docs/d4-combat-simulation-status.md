# Пакет D, шаг 3: бой и численное ядро хода

Дата: 2026-12-08. Продолжение `docs/d3-models-galaxy-status.md`.

Основа — разбор release ref `origin/build-2025-10-13`: `aShip.pas`, `aGalaxy.pas`,
`aGroup.pas`, `aPirate.pas`, `aWarrior.pas`, `aConst.pas`, `aMyFunction.pas`.
Переносились только вычисления, полностью восстанавливаемые из Pascal;
UI/фильмы/локализация/скрипты/дропы намеренно не портировались.

## D4a — детерминированное ядро обычного боя

Файлы: `port/cpp/{include/srhd/game/combat,src/game/combat,tests/game/combat}`.

- `CombatStatusEffects`: `find`/`get_strength`/`get_source_id`, `add_status`
  (знаменатель с `HullWeight/(HullBaseSize*EquipmentSizeFactors[1])`,
  `CombatStatusHullFactors`, `CombatStatusAccumulationFactors`), `reduce_status`
  (удаление только при `<0`), `decay_status` (семь формул из `aShip.pas:13913-14003`),
  `clear`, `status_decay_amount`, `apply_statuses_from_damage` (`aShip:3793-3803`).
- `compute_weapon_damage(Input, seed&) → {damage, rolled_damage, flags,
  impulse_shield_dodge}` — skill diff, `DamageStep`, `Spread`, roll
  (`aShip:3847-3855`), defence/armor/impulse/artefacts/fragility/BWBuff
  (`aShip:3874-3905`, `3423-3557`).
- `compute_shock_damage` — `Round(status strength)` с `dkEnergy|dkNonLethal`
  и удержанием hull≥1 (`aShip:4655-4659`, `3714-3719`).
- Константы из `aConst.pas:1268-1269,1299,1372,1380,1399-1400`; config-зависимые
  значения передаются параметрами. RNG/CRC — из `srhd::core`.

Тесты: `combat_status_tests`, `weapon_damage_tests` — 0.869565 для weaponBlock,
0.090909 для magnetic accumulation, decay shock S=2 → удаление, zero-strength
остаётся, точный roll и shock clamp=1.

Не портировано: UI, фильмы, дропы, `ScriptItemsAct`, scanner-бонусы, artefact
defence, Keller/godmode/teleport, хаотичный глобальный `Random`, реальные
значения конфигов (передаются параметрами).

## D4b — численное ядро хода и AI-приказы

Файлы: `port/cpp/{include/srhd/game/simulation,src/game/simulation,tests/game/simulation}`.

- `turn_core`: `count_faction_stars`, `coalition_to_pirate_ratio`,
  `apply_war_balance` (включая quirk `~PirateWinType = 3`), `refresh_tech_level`,
  `prune_expired_events`, `apply_wingman_leadership_penalty`.
- `ai_orders`: `choose_random_free_flight_move`, `choose_pirate_planet_orbit`,
  `warrior_random_patrol`, `is_home_patrol_turn`, `get_follow_mode`/
  `get_effective_follow_mode`/`calculate_follow_radius`, `estimate_travel_turns`,
  `select_star_for_liberation_attack`.
- `liberation_group`: `are_ships_assembled`, `find_central_member_star`,
  `build_route_wait_turn`.

Тесты: `turn_core_tests`, `ai_orders_tests`, `liberation_group_tests` —
ratio `6/(3-1)=3`, tech level 7, event 1826 удаляется/1825 остаётся, границы
war-роллов 3/10/30, patrol в `[-2000,2000]`, follow radius 100→85,
assembled 300/301.

Не портировано: `TGalaxy.NextDay`/`TStar.NextDay` целиком, полный граф
Galaxy/Star/Ship/Planet, новости/локализация/фильмы/скрипты, chaotic RNG,
`EstimateTravelTurnsToObject/Planet`, takeoff/teleport order, реальные `.sav`.

**Байтовая оговорка:** `NextRandomIntRange` из `aMyFunction.pas` отличается от
`srhd::core::random_int_range` членом `Seed div 7981`; в D4 это воспроизведено
через core-хелперы. Для побайтовой сверки с PC нужны отдельные reference-прогоны.

## Интеграция и проверки

- CMake: `srhd_game_combat`, `srhd_game_simulation` и пять новых тестов.
- Host `ctest` — **12/12**; Vita-компиляция новых библиотек проходит, VPK
  пересобран; `git diff --check` чистый; коммит не создавался.

## Дальше

Quests/events/dialogs → полный save/load state → UI/управление → robot battle.
Для каждого — PC-reference сценарии без игровых ассетов и явный список расхождений.
