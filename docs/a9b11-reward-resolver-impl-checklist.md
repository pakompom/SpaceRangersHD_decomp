# A9b11 — аркада: RewardResolver (чек-лист реализации)

Планировочный документ (read-only). `port/cpp` и существующие документы не
менялись; создан только этот файл. Основание — `docs/a9b5-transitions-rewards-impl.md`
(§4.1–4.7, §5.3) и `docs/a9b10-assets-rewards-impl-checklist.md` (§3), сверено
с текущим портом и `source/arcade/ab_ShipAI.pas`.

Текущее состояние: наград нет, есть только `World::reward_tier(seed)`
(`world.cpp:348-353`) и единая точка `World::kill_ship(index)`
(`world.cpp:337-346`), вызываемая из урона зон (`world.cpp:109`) и снарядов
(`world.cpp:690`). Формулы награды ещё не перенесены.

## 1. Структуры данных и изоляция RNG

- [ ] Добавить `include/srhd/game/arcade/reward.hpp` и `src/game/arcade/reward.cpp`:
  `RewardKind {kWeapon,kEquipment,kArtefact}`, `RewardItem`
  `{kind,id,item_type,level,weight,condition_percent,cost,preview}`
  (`docs/a9b5-transitions-rewards-impl.md:719-731`).
- [ ] `RewardProfile` со всеми входами формулы: `tech_level`, `wealth`,
  `luck_scale`, `drop_value_modifier`, `difficulty_reward_scale`,
  `base_cargo_hook_power`, `black_hole_kills`, `hyperspace_kills`,
  `keller_present`, `keller_defeats`, `repeat_penalty`,
  `random_rewards_disabled`, `size_factors[5]`
  (`docs/a9b5-transitions-rewards-impl.md:732-747`;
  `docs/a9b10-assets-rewards-impl-checklist.md:118-131`).
- [ ] `RewardInput {living_enemies,danger,approach_danger,jump_hole,preview,profile}`
  и `RewardRoll {should_roll,artefact_path,scale,min/max_size,min/max_level}`
  (`docs/a9b5-transitions-rewards-impl.md:748-766`).
- [ ] `compute_reward_roll(in, chance_roll, jump_hole_roll)` — чистая функция,
  без RNG и без побочных эффектов; броски передаются уже снятыми
  (`docs/a9b5-transitions-rewards-impl.md:780-799`).
- [ ] `RewardResolver` (`make_weapon/make_equipment/make_artefact/discard`) и
  `StubRewardResolver` для host-тестов
  (`docs/a9b5-transitions-rewards-impl.md:768-818`).
- [ ] В `WorldConfig` (`world.hpp:10-16`) добавить `rewards_enabled`,
  `reward_seed`, `RewardProfile`; `World` получает `set_reward_resolver()`
  (nullable) и встроенную заглушку по умолчанию.
- [ ] Отдельный `reward_rng_state_`: не трогать боевой `rng_state_`
  (`world.hpp:139`, инициализация `world.cpp:237`). Тот же xorshift
  (`world.cpp:239-242`), сид — `reward_seed`/детерминированный микс.
- [ ] RNG награды расходуется только при реальной выдаче: не в `preview`, не
  при `random_rewards_disabled`, не на проверке artefact
  (`docs/a9b5-transitions-rewards-impl.md:820-856`).
- [ ] `ConditionPercent` считать от `id`/attempt (`SeededRandomFloatRange`),
  а не из `reward_rng` (`ab_ShipAI.pas:334`).
- [ ] `discard(item)` = откат `Galaxy.NextItemId` как в
  `ab_ShipAI.pas:349,363`; при `preview` id не расходуется (`:193-200`).
- [ ] `reward_tier` (`world.hpp:111`, `world.cpp:348`) оставить совместимым
  helper'ом либо выразить через resolver, не ломая вызов слайса
  (`srhd_vita_slice.cpp:2672`) и тест (`transition_tests.cpp:51-53`).

## 2. Формулы шанса/масштаба/размера и gating (file:line)

- [ ] Шанс (`ab_ShipAI.pas:298-300`):
  `living==0` ИЛИ `(living==1 && roll*luck_scale>50)` ИЛИ
  `(living>=2 && roll*luck_scale>60)`; при `RandomRewardsDisabled` — `false`.
  `roll = RandomRange(0,100)`.
- [ ] Gating artefact/jump-hole (`ab_ShipAI.pas:167-169`):
  `keller_defeats==0 && !keller_present && black_hole &&
  (living==0 || preview) &&
  (living+black_hole_kills<20 || roll > repeat_penalty+30)`.
  Для artefact `scale=0`, size/level=0; обычная ветка шанса не выполняется,
  т.к. `GetRewardItem` уже вернул loot (`ab_ShipAI.pas:271-300`).
- [ ] `repeat_penalty` из subportal-событий ограничен
  `SubportalRewardPenaltyTurns` (`ab_ShipAI.pas:126-146`); событие
  `PlayerJumpsThroughSubportal` — только при реальной выдаче (`:199`).
- [ ] Масштаб (`ab_ShipAI.pas:303-310`):
  `scale = drop_value_modifier * RemapClamped(living,0,5,1.56,0.26) *
  difficulty_reward_scale`; jump-hole: `living==0 ? *3.0 : *1.2` (множителя
  Danger нет); иначе `* RemapClamped(danger+approach_danger,50,250,0.3,2.0)`.
- [ ] Размеры/уровни (`ab_ShipAI.pas:311-314`):
  `MinSize=Remap(tech,3,8,fs[4],fs[5])`,
  `MaxSize=Remap(tech,3,8,fs[2],fs[4])`,
  `MinLevel=Round(Remap(tech,3,8,0,0.75)*7+1)`,
  `MaxLevel=Round(Remap(tech,1,7,0.5,1)*7+1)`.
  Нативные `EquipmentSizeFactors` 1-based (`aConst.pas:1316`);
  порт 0-based (`equipment_config.hpp:16`): `fs[2]→k_size_factors[1]=1.5`,
  `fs[4]→[3]=0.7`, `fs[5]→[4]=0.5`.
- [ ] Генерация (`ab_ShipAI.pas:315-331`): `RandomRange(1,110)>70` — оружие
  (≈36%), иначе оборудование; `Weight=RandomRange(avg_size*MinSize,
  avg_size*MaxSize)`, `Level=RandomRange(MinLevel,MaxLevel)`.
- [ ] Фильтры (`ab_ShipAI.pas:336-363`): принудительная выдача после
  `Attempts>10000`; cargo-hook отказ при `0<hook<weight &&
  kills<17`; цена/богатство — `cost < Max(800, wealth*Remap(attempts,0,500,
  0.01*scale,0.03*scale))` и `(cost > wealth*0.008*scale || attempts>500)`;
  при отказе — `discard`. `Keller` defeat — `ab_ShipAI.pas:366`.
- [ ] Убедиться, что `RemapClamped` — тот же clamped-remap
  (`sph.hpp:13`, `sph.cpp:45`), без деления на ноль на границах.

## 3. Интеграция с kill_ship/objective и take_rewards

- [ ] `kill_ship(int index, int source=-1)` (`world.hpp:109`,
  `world.cpp:337-346`): идемпотентно; после `health=0 && alive=false`
  посчитать живых врагов (`ab_ShipAI.pas:251-253`), при живом игроке вызвать
  `award_reward`, затем latch победы. Повторный вызов награду не дублирует.
- [ ] Оба летальных пути идут через `kill_ship`: урон зон
  (`world.cpp:109`) и снаряды (`world.cpp:690`); порядок `step` сохранить
  (`world.cpp:703-716`).
- [ ] Кампанийная дельта в `kill_ship` (`ab_ShipAI.pas:254-264`):
  `order_black_hole → black_hole_kills+1`, иначе `hyperspace_kills+1`;
  `rank_points+2` только при `in_hyperspace && owner!=pirate`; хранить
  `CampaignDelta` и отдавать `take_campaign_delta()` с очисткой
  (`docs/a9b5-transitions-rewards-impl.md:857-876`).
- [ ] `award_reward`: вход из `RewardProfile` + `living`; `danger/approach`
  из journey/пространства, иначе нули/`WorldConfig` (journey ещё нет).
  Снять два броска из `reward_rng_state_`, вызвать `compute_reward_roll`,
  затем artefact или цикл 0..9999 (`docs/a9b5-transitions-rewards-impl.md:833-856`).
- [ ] Хранить `std::vector<RewardItem> rewards_`; `take_rewards()` отдаёт и
  очищает. Не отдавать награду в `preview`/`random_rewards_disabled`.
- [ ] Latch/приоритет objective: `kReachedExit` выше победы; при
  `!player_alive && enemies_defeated_` — победа; иначе поражение. Учесть
  порядок `kill_ship(enemy)→kill_ship(player)` vs обратный
  (`docs/a9b5-transitions-rewards-impl.md:491-526`; текущие
  `objective()` `world.cpp:356-373`, `update_phase()` `world.cpp:508-531`).
- [ ] `enemies_defeated_` ставить только из `kill_ship`; внешние
  `alive/health=false` тесты (как `transition_tests.cpp:75-88`) не должны
  ломать `objective()`.
- [ ] Награда не должна менять боевой `rng_state_`/траекторию; награды
  только накапливать в `rewards_`, применение к `Galaxy` — слайс.

## 4. Тесты и приёмка

- [ ] Добавить `tests/game/arcade/reward_tests.cpp` (или
  `transition_reward_tests.cpp`) и CMake-таргет по образцу
  `CMakeLists.txt:434-437`; новые `.cpp` — в `srhd_game_arcade`
  (`CMakeLists.txt:252-258`), флаги `-Wall -Wextra -Wpedantic`.
- [ ] Формулы: living `0→1.56·base`, `5→0.26·base`; jump `0→×3`,
  `>0→×1.2`; danger+approach `50→0.3`, `250→2.0`; tech-размеры/уровни
  (`docs/a9b5-transitions-rewards-impl.md:939`, T14).
- [ ] Gating: `disabled → should_roll=false` (T15); `preview` не вызывает
  `make_*` и не двигает `reward_rng_state_`/`NextItemId` (T16); artefact
  только при jump-hole/`living==0||preview`/лимите убийств.
- [ ] Один смертельный удар/два снаряда в тик/смерть от зоны → ровно одна
  награда (T17–T18); повторный `kill_ship` не дублирует.
- [ ] Детерминизм resolver: один seed → одинаковый `RewardItem`, другой seed
  → другой (T19); reward hook не меняет хеш состояния (T20); 10 000 тиков
  без NaN/Inf (T22).
- [ ] `CampaignDelta`: обычное убийство `hyperspace+1`, jump-hole
  `black_hole+1`; `rank+2` при `in_hyperspace && !pirate`;
  `take_campaign_delta()` очищает (T21).
- [ ] Совместимость: `reward_tier` прежний диапазон 1..3 и
  детерминизм; `transition_tests`, `ai_tests`, `weapons_tests`,
  `world_tests` не меняются.
- [ ] Приёмка:
  `cmake -S port/cpp -B /tmp/srhd-a9b11-build && cmake --build /tmp/srhd-a9b11-build && ctest --test-dir /tmp/srhd-a9b11-build -R arcade --output-on-failure`.
- [ ] Логи слайса: `arcade reward: scale <x> living <n> kind <k> id <n>`,
  `arcade reward: disabled|preview`, `arcade delta: hyper <n> blackhole <n>
  rank <n>`. ASan/UBSan чисто.

## Открытые вопросы

1. `reward_tier` оставляем как совместимый API или заменяем на
   `compute_reward_roll` (влияет на golden-логи/тесты)?
2. В A9b11 реальный resolver экономики или `StubRewardResolver`; какие поля
   `RewardProfile` уже брать из `Galaxy`?
3. `reward_rng_state_` reseed на каждое пространство или один поток на мир
   (эталонные id в тестах)?
4. `RewardObject` и per-ship `RandomRewardsDisabled` добавлять в `Ship` уже
   сейчас или только глобальный `WorldConfig.rewards_enabled`?
5. Откуда брать `danger/approach_danger`, пока journey не портирован — нули,
   поля `WorldConfig` или временный setter?
6. `CreateRandomLootItem`/`CreateGeneratedWeapon/Equipment` и
   `GetConditionAdjustedCost` не портированы: заглушка или расширение
   `economy` в A9b11?
7. `award_reward` вызывать для любого убитого врага или только если
   `source` — игрок/зона? Натив награждает независимо от источника, пока
   игрок — враг цели.
