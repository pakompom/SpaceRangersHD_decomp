# A9b15 — экономика наград: рабочий чеклист

Сжатая выжимка из `docs/a9b13-rewards-economy-impl.md`, сверенная с деревом порта
(read-only; этот файл — единственное изменение). Отметки `[ ]` — что реализовать,
`file:line` — текущая точка опоры.

## 1. `RewardItem` и интерфейс фабрики

- [ ] `RewardItem` вместо `Reward{kNone,amount}`: `kind`, `amount`, `cls`
      (`kNone/kEquipment/kWeapon/kArtefact/kHull`), `item_type`, `weight`, `level`,
      `cost`, `condition_percent`, `item_id`, `custom`, `config_name`.
      База: `world.hpp:38`, `world.hpp:40-43`; `using Reward = RewardItem`
      сохраняет `take_rewards` (`world.hpp:123`) и агрегаты в `world.cpp:343,352`.
- [ ] `RewardProfile`: `tech_level`, `wealth`, `base_cargo_hook_power`,
      `black_hole_kills`, `hyperspace_kills`, `keller_defeats`, `keller_present`,
      `repeat_penalty`, `random_rewards_disabled`, `luck_scale`,
      `drop_value_modifier`, `difficulty_reward_scale`, `size_factors[5]`,
      `allow_hull_drop`.
- [ ] `RewardInput` (`living_enemies`, `danger`, `approach_danger`, `jump_hole`,
      `preview`, `profile`) и `RewardRoll` (`should_roll`, `artefact_path`, `scale`,
      `min_size/max_size`, `min_level/max_level`).
- [ ] `compute_reward_roll(in, chance_roll, jump_hole_roll)` — чистая, RNG не трогает.
- [ ] `RewardFactory` (ядро): `make_weapon`, `make_equipment`, `make_artefact`,
      `discard`; конкретика — в отдельном мосте (`EconomyRewardFactory`).
- [ ] `WorldConfig`: `rewards_enabled`, `reward_seed`, `RewardProfile reward`
      (`world.hpp:11-18`); `World::set_reward_factory`; `kill_ship(index, source=-1)`.
- [ ] `roll_reward` (`world.cpp:337-353`) оставить только legacy-шимом при
      `reward_factory_ == nullptr`; `reward_tier` (`world.cpp:390-396`) — как есть.

## 2. Выбор предмета, масштаб, gating (формулы)

- [ ] Шанс (native `ab_ShipAI.pas:298-302`):
      `0`, или `1 && roll*luck>50`, или `>=2 && roll*luck>60`;
      `random_rewards_disabled → should_roll=false`. Бросок — из
      `world.hpp:152` (`reward_rng_state_`).
- [ ] `scale` (`ab_ShipAI.pas:303-310`):
      `drop_value_modifier * RemapClamped(living,0,5,1.56,0.26) *
      difficulty_reward_scale`; jump-hole `*3` при `living==0`, иначе `*1.2`;
      иначе `* RemapClamped(danger+approach,50,250,0.3,2.0)`.
      `remap_clamped` — `sph.hpp:13`, `sph.cpp:45`.
- [ ] Размеры/уровни (`ab_ShipAI.pas:311-314`), порт 0-based
      (`equipment_config.hpp:16`): `min_size/max_size` из
      `RemapClamped(tech,3,8,...)`; `min_level=Round(RemapClamped(tech,3,8,0,.75)*7+1)`,
      `max_level=Round(RemapClamped(tech,1,7,.5,1)*7+1)`. Не путать индексы
      `fs[2]/[4]/[5]` → `[1]=1.5/[3]=0.7/[4]=0.5`.
- [ ] Ветка выбора (`ab_ShipAI.pas:315-333`): `RandomRange(1,110)>70` → оружие
      (~36%), иначе оборудование; оружие — `SelectWeaponInfo` (нет — см. ниже),
      `Weight=RandomRange(Round(avg*min),Round(avg*max))`, `Level=RandomRange(min,max)`.
- [ ] Оборудование 43..49: `pick_random_item_type_from_seed`
      (`script_fun.cpp:2081-2095`), base size из `EquipmentConfig`
      (`equipment_config.hpp:24-31`), cost — `*_generated_cost`
      (`economy.cpp:108-150`).
- [ ] Оружие 50..67: добавить `WeaponInfoTemplate::tech_level`
      (`weapon_info.hpp:52-64` пока без `TechLevel`; загрузка рядом
      `weapon_info.cpp:166-178`), реализовать `SelectWeaponInfo`
      (`aGalaxy.pas:8382`), cost — `weapon_generated_cost` (`economy.cpp:152-163`).
- [ ] Артефакт (jump-hole, `ab_ShipAI.pas:167-192`): item_type 10..41,
      `average_item_size` (`script_fun.cpp:624-664`), cost можно отложить.
- [ ] Hull (опция `allow_hull_drop`): `select_hull_series`
      (`hull_series.cpp:150-189`) + `hull_generated_cost` (`economy.cpp:67-88`).
- [ ] Фильтры (`ab_ShipAI.pas:334-364`): `condition=SeededRandomFloatRange(
      id*(attempt+11)*123,10,100)` (детерминизм от `id`, не `reward_rng`);
      cargo-hook отказ `0<hook<weight && kills<17`; цена/богатство
      `cost < Max(800, wealth*RemapClamped(attempt,0,500,.01*scale,.03*scale))`
      `&& (cost > wealth*.008*scale || attempt>500)`;
      `attempt>10000` — принять принудительно; отказ → `discard` + откат id.
- [ ] Изоляция RNG: бой — `world.hpp:151`, награды — `world.hpp:152`; preview/
      disabled/artefact-check RNG не двигают.

## 3. Мост в `script_fun` (предметы и деньги)

- [ ] Слой `srhd_game_arcade_reward` (или внутрь `srhd_game_script_fun`):
      `EconomyRewardFactory` линкует `config`+`economy`, ядро аркады — нет
      (`CMakeLists.txt:252-263`, `:279-286`).
- [ ] `kill_ship` заполняет `pending_rewards_` DTO; оба летальных пути уже идут
      через него — зоны `world.cpp:109`, снаряды `world.cpp:744`.
- [ ] Слайс: деньги `player.money += amount`, `player.wealth += amount`
      (`script_fun.hpp:388-389`); предмет — DTO → `ScriptItemObject`.
- [ ] `AddItemObject(cls,item_type,config_name)` (`script_fun.hpp:916-917`,
      `script_fun.cpp:3092-3102`); заполнить `weight/level/cost/
      condition_percent/owner`, для hull — `hull_points=weight`
      (как `create_generated_equipment`, `script_fun.cpp:2030-2051`).
- [ ] Разложить по контейнерам по правилам `AddItemToShip`
      (`script_fun.cpp:7278-7331`): goods → cargo, hull → `inventory[0]` +
      `equipped_hull`, artefact → `artefacts`, equipment/weapon → `inventory`
      (`script_fun.hpp:525-539`). Лучше вынести helper и звать из обоих мест.
- [ ] `ScriptItemClass` по `RewardItemClass` (`script_fun.hpp:124-140`,
      `item_class_of_type` `script_fun.cpp:575-619`); конфиг уже доступен в
      `ScriptFunState` (`script_fun.hpp:816,851,854,855`).
- [ ] Логи слайса: `arcade reward: scale ... kind ... id/type/w/lvl/cost`,
      `...: disabled|preview`, `...: rejected attempt ...`
      (рядом с `tools/srhd_vita_slice.cpp:2675,2701-2703`).

## 4. Тесты и приёмка

- [ ] `tests/game/arcade/reward_tests.cpp` (+ CMake как
      `CMakeLists.txt:441-444`): R1 шанс 0/1/2/5; R2–R4 `scale`
      (living/ jump-hole/ danger); R5 size/level tech 3/8 и 1/7.
- [ ] R6 `random_rewards_disabled`; R7 `preview` не двигает RNG и не зовёт
      `make_*`; R8 `artefact_path` (jump-hole + living==0/preview + лимит kill);
      R9–R12 mapping `kWeapon/kItem/artefact/kMoney`.
- [ ] R13 идемпотентность (зона+пуля в один тик → одна награда); R14 детерминизм
      `RewardItem` по seed; R15 reward-хук не меняет бой;
      R16–R17 фильтры cargo-hook и цены/богатства.
- [ ] R18 регрессия: `reward_tier` 1..3 и `roll_reward` детерминизм
      (`tests/game/arcade/transition_tests.cpp:51-62`); старые тесты
      `kill_ship/take_rewards` (`:69-86`) продолжают проходить.
- [ ] Приёмка:
      `cmake -S port/cpp -B /tmp/srhd-a9b15-build && cmake --build /tmp/srhd-a9b15-build`
      `&& ctest --test-dir /tmp/srhd-a9b15-build -R arcade --output-on-failure`.
- [ ] `-Wall -Wextra -Wpedantic` + ASan/UBSan чисто; A9b5–A9b14 не сломаны;
      в Vita-логе видны новые `arcade reward:` строки.

## Открытые вопросы

1. `roll_reward` — только legacy при `reward_factory_ == nullptr`?
2. `kItem` покрывает только оборудование или ещё артефакты (и hull опцией)?
3. Hull-дропы: строго без них или `allow_hull_drop`?
4. Место `EconomyRewardFactory`: отдельный target или `srhd_game_script_fun`?
5. Reseed `reward_rng_state_`: на пространство или один поток на мир?
6. `danger/approach_danger` до порта journey — нули, поля `WorldConfig` или setter?
7. `condition_percent`/`cost` — считать износ сразу или `condition=100`,
   `cost=generated` (deferred)?
8. Константы `TItemType` — локальные в мосте или `config/item_types.hpp`?
