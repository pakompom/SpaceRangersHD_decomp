# A9b13 — аркада: экономика наград (план реализации)

Планировочный документ (read-only). `port/cpp`, тесты и существующие документы
не меняются; создан только этот файл. Основание — `docs/a9b12-rewards-status.md`,
`docs/a9b5-transitions-rewards-impl.md` (§4), `docs/a9b11-reward-resolver-impl-checklist.md`,
`docs/a9b10-assets-rewards-impl-checklist.md` (§3), сверено с текущим деревом.

Обозначения: `ab_ShipAI.pas:298` — строка Pascal из `source/arcade`;
`world.cpp:361` — строка порта. Формулы — 1:1 с `ab_ShipAI.pas:248-364`;
отклонения помечены явно.

## 0. Сверка с текущим деревом

### 0.1 Аркада (ядро)

| Что | Факт | Где |
|---|---|---|
| `RewardKind {kNone,kMoney,kItem,kWeapon}` | есть | `world.hpp:38` |
| `Reward {kind, amount}` | есть, без предмета | `world.hpp:40-43` |
| `WorldConfig` | только физика боя | `world.hpp:11-18` |
| `kill_ship(int)` | без `source`, награда внутри | `world.hpp:119`, `world.cpp:361-388` |
| `reward_tier(seed)` | детерминированный 1..3 | `world.hpp:121`, `world.cpp:390-396` |
| `roll_reward(seed, living)` | шанс 60%, kind 1..3, amount 1..3 | `world.hpp:122`, `world.cpp:337-353` |
| `take_rewards()` | отдаёт/чистит очередь | `world.hpp:123`, `world.cpp:355-359` |
| `reward_rng_state_`, `pending_rewards_` | отдельный RNG и очередь | `world.hpp:152-153` |
| урон зон → `kill_ship` | вызывается | `world.cpp:109` |
| снаряды → `kill_ship` | вызывается на чётных тиках | `world.cpp:744`, `world.cpp:767-770` |
| `step()` | без reward-хука | `world.cpp:757-772` |

`reward_tier` и `roll_reward` — упрощённая абстракция A9b12, **не** нативная
ветка `GetRewardItem`/`ApplyDamage`. Их нельзя молча заменить: на них завязаны
`transition_tests.cpp:51-62` и лог слайса `srhd_vita_slice.cpp:2671-2673`.

### 0.2 Экономика и конфиг (уже есть)

| Что | Где |
|---|---|
| `EquipmentConfig::k_size_factors{2.0,1.5,1.0,0.7,0.5}` (0-based) | `equipment_config.hpp:16` |
| base sizes `Items.*.AverageSize` | `equipment_config.hpp:24-31` |
| загрузка sizing-таблицы | `equipment_config.cpp:39-57` |
| `WeaponInfoTemplate` (нет `TechLevel`!) | `weapon_info.hpp:52-64` |
| `k_weapon_info_first_item_type = 50`, `k_weapon_info_count = 18` | `weapon_info.hpp:68-72` |
| загрузка `Items.Weapon.Stats.N` | `weapon_info.cpp:98-191` |
| `HullSeriesDefinition` / `select_hull_series` | `hull_series.hpp:23-51`, `hull_series.cpp:150-189` |
| `hull_generated_cost` | `economy.cpp:67-88` |
| `fuel/engine/radar/scanner/repair/cargo/def_generated_cost` | `economy.cpp:108-150` |
| `weapon_generated_cost` | `economy.cpp:152-163` |
| `remap_clamped` | `sph.hpp:13`, `sph.cpp:45` |
| `seeded_random_int_range` | `core/rng.hpp:9`, `rng.cpp:14-21` |

### 0.3 Модель предмета (уже есть)

| Что | Где |
|---|---|
| `ScriptItemObject {cls,item_type,weight,level,cost,condition_percent,...}` | `script_fun.hpp:292-324` |
| `ScriptItemClass {kHull,kArtefact,kWeapon,kEquipment,...}` | `script_fun.hpp:124-140` |
| `AddItemObject(cls, item_type, name)` | `script_fun.hpp:916-917`, `script_fun.cpp:3092-3102` |
| `create_generated_equipment` (weight/level/owner, clamp 1..8) | `script_fun.cpp:2030-2051` |
| `item_class_of_type` | `script_fun.cpp:575-619` |
| `average_item_size` (для equipment возвращает 0!) | `script_fun.cpp:624-664` |
| `pick_random_item_type_from_seed` | `script_fun.cpp:2079-2095` |
| `ShipInfo.inventory/artefacts/equipped_hull` | `script_fun.hpp:525-539` |
| `ShipInfo.money/wealth` | `script_fun.hpp:388-389` |
| `AddItemToShip` (goods/стек/hull/artefact/equipment) | `script_fun.cpp:7278-7331` |
| конфиг в `ScriptFunState`: `weapon_templates`, `equipment`, `hull_series`, `galaxy_tech_level` | `script_fun.hpp:816,851,854,855` |

### 0.4 Слайс и тесты

| Что | Где |
|---|---|
| загрузка `weapon_infos` | `srhd_vita_slice.cpp:578` |
| загрузка `equipment_config`/`hull_series_table` | `srhd_vita_slice.cpp:590-591` |
| `WorldConfig`/`loop_world` | `srhd_vita_slice.cpp:2516-2545,2563` |
| текущие логи награды | `srhd_vita_slice.cpp:2671-2673,2699-2705` |
| тесты аркады | `port/cpp/tests/game/arcade/transition_tests.cpp:51-88` |
| CMake: `srhd_game_arcade` | `CMakeLists.txt:252-263` |
| CMake: тесты аркады | `CMakeLists.txt:435-479` |

Граница слоёв сохраняется: `srhd_game_arcade` **не** линкует `config`,
`economy` и `script_fun` (`CMakeLists.txt:252-263`). Поэтому конкретная
экономика выносится в отдельный мост (см. §3.1), а ядро получает только
интерфейс и DTO.

## 1. Отображение `RewardKind` → реальные предметы

### 1.1 DTO вместо «голого» `Reward`

Расширить существующий `Reward` (не ломая `kind`/`amount` и существующие
агрегатные инициализации `Reward{RewardKind::kNone, 0}` в `world.cpp:343,352`):

```cpp
// world.hpp:38-43
enum class RewardKind { kNone, kMoney, kItem, kWeapon };

enum class RewardItemClass : std::uint8_t {
  kNone = 0, kEquipment, kWeapon, kArtefact, kHull,
};

struct RewardItem {
  RewardKind kind = RewardKind::kNone;   // первые два поля — как сейчас
  int amount = 0;                        // kMoney или legacy-размер
  RewardItemClass cls = RewardItemClass::kNone;
  std::uint32_t item_type = 0;           // TItemType (0..75)
  int weight = 0;
  int level = 0;
  int cost = 0;                          // condition-adjusted
  int condition_percent = 100;
  std::uint32_t item_id = 0;             // детерминированный id
  bool custom = false;                   // ConfigBlockName для кастомных
  std::u16string config_name;            // пусто для стандартных
};
using Reward = RewardItem;               // take_rewards/roll_reward не меняют тип
```

`take_rewards()` (`world.hpp:123`) остаётся `std::vector<Reward>`, слайс
`srhd_vita_slice.cpp:2700` и тесты `transition_tests.cpp:72-81` продолжают
компилироваться (`kind`/`amount`). `roll_reward` (`world.cpp:337-353`)
возвращает `RewardItem` с заполненными только `kind`/`amount`.

### 1.2 Интерфейс фабрики (в ядре)

`include/srhd/game/arcade/reward.hpp` (новый):

```cpp
struct RewardProfile {
  int tech_level = 3;
  int wealth = 0;
  int base_cargo_hook_power = 0;
  int black_hole_kills = 0;
  int hyperspace_kills = 0;
  int keller_defeats = 0;
  bool keller_present = false;
  int repeat_penalty = 0;
  bool random_rewards_disabled = false;
  double luck_scale = 1.0;
  double drop_value_modifier = 1.0;
  double difficulty_reward_scale = 1.0;
  std::array<double, 5> size_factors{2.0, 1.5, 1.0, 0.7, 0.5};
  bool allow_hull_drop = false;   // ненативная опция, см. §1.5
};

struct RewardInput {
  int living_enemies = 0;
  double danger = 0.0;
  double approach_danger = 0.0;
  bool jump_hole = false;
  bool preview = false;
  RewardProfile profile;
};

struct RewardRoll {
  bool should_roll = false;
  bool artefact_path = false;
  double scale = 0.0;
  double min_size = 0.0, max_size = 0.0;
  int min_level = 0, max_level = 0;
};

RewardRoll compute_reward_roll(const RewardInput& in, int chance_roll,
                               int jump_hole_roll);

class RewardFactory {
 public:
  virtual ~RewardFactory() = default;
  virtual bool make_weapon(const RewardInput&, const RewardRoll&,
                           std::uint32_t& rng, RewardItem& out) = 0;
  virtual bool make_equipment(const RewardInput&, const RewardRoll&,
                              std::uint32_t& rng, RewardItem& out) = 0;
  virtual bool make_artefact(const RewardInput&, std::uint32_t& rng,
                             RewardItem& out) = 0;
  virtual void discard(const RewardItem&) {}
};
```

`compute_reward_roll` — чистая функция (без RNG); броски снимает `World`.

### 1.3 Таблица отображения

| `RewardKind` | Условие выбора | Реальный предмет | item_type | Фабрика/конфиг |
|---|---|---|---|---|
| `kNone` | — | ничего | — | — |
| `kMoney` | — | деньги игрока | — | `ShipInfo.money/wealth` (`script_fun.hpp:388-389`) |
| `kWeapon` | `should_roll && draw(1..110)>70` (~36%, `ab_ShipAI.pas:318`) | сгенерированное оружие | 50..67 | `SelectWeaponInfo` (`aGalaxy.pas:8382`) + `CreateGeneratedWeapon` (`aItem.pas:6574`) → `RewardItem` |
| `kItem` | `should_roll && !artefact_path && draw<=70` | оборудование | 43..49 | `PickRandomItemType(UtilityEquipmentTypes)` (`aConst.pas:614`) + `CreateGeneratedEquipment` (`aItem.pas:6546`) → `RewardItem` |
| `kItem` | `artefact_path` (jump-hole, `ab_ShipAI.pas:167-192`) | артефакт | 10..41 | `CreateRandomLootItem(loot_arcade_battle)` (`aItem.pas:5647`) → `RewardItem` |
| `kItem` | `allow_hull_drop` (ненативно) | корпус | 42 | `select_hull_series` (`hull_series.cpp:150`) + `THull.Init` (`aItem.pas:6546`) + `hull_generated_cost` (`economy.cpp:67`) |

Важно: нативная ветка выбирает оружие/оборудование **внутри** `should_roll`
(`ab_ShipAI.pas:317-333`), а не через `roll_reward`. Поэтому рекомендуемая
схема: `compute_reward_roll` решает `should_roll/artefact_path`, а фабрика —
weapon-vs-equipment; `RewardKind` становится тегом уже созданного предмета.
`roll_reward`/`reward_tier` остаются legacy-совместимостью (см. §1.6).

### 1.4 Конкретные фабрики

**Weapon.** Нужен нативный `SelectWeaponInfo` (в порте его нет):
- `WeaponTech = RandomRange(Max(1,tech-1), Min(8,tech+1))`
  (`ab_ShipAI.pas:319`);
- `SelectWeaponInfo(seed, availability_unrestricted, Min(WeaponTech+1,8),
  Max(1,WeaponTech-1))` (`aGalaxy.pas:8382-8428`): кандидаты — item_type
  50..67 (`StandardWeaponItemTypes`, `aConst.pas:613`), фильтр `Availability`,
  при отсутствии — ближайший по `TechLevel`;
- `Weight = RandomRange(Round(info.average_size*min_size),
  Round(info.average_size*max_size))`, `Level = RandomRange(min_level,max_level)`
  (`ab_ShipAI.pas:320-322`);
- `cost = weapon_generated_cost(weight, level, info.average_size,
  info.cost_factor, owner_uninhabited)` (`economy.cpp:152-163`).

**Пробел:** `WeaponInfoTemplate` (`weapon_info.hpp:52-64`) не содержит
`TechLevel`, без него `SelectWeaponInfo` невозможен. Добавить поле
`std::int32_t tech_level = 0;` и загрузку
`block->get_param_or("TechLevel","0")` (`weapon_info.cpp:166-178` рядом).
Параметр натива — `TechLevel` (`aConst.pas:2538`).

**Equipment.** item_type 43..49:
- `ItemType = PickRandomItemType(UtilityEquipmentTypes)`
  (`aConst.pas:614`, порт-аналог `pick_random_item_type_from_seed`
  `script_fun.cpp:2079-2095`);
- base size — из `EquipmentConfig` (`equipment_config.hpp:24-31`): 43 →
  `fuel_tanks_base_size`, 44 → `engine_base_size`, 45 → `radar_base_size`,
  46 → `scanner_base_size`, 47 → `repair_robot_base_size`,
  48 → `cargo_hook_base_size`, 49 → `def_generator_base_size`;
- `Weight = RandomRange(Round(base_size*min_size),
  Round(base_size*max_size))`, `Level = RandomRange(min_level,max_level)`
  (`ab_ShipAI.pas:325-329`);
- `cost` — соответствующая `*_generated_cost(weight, level, base_size,
  owner_uninhabited)` (`economy.cpp:108-150`).

**Пробел:** `average_item_size` в порте для equipment возвращает 0
(`script_fun.cpp:659-663`), потому что не знает `EquipmentConfig`. В мосте
использовать base size напрямую из `EquipmentConfig` (или добавить
`EquipmentConfig::base_size_for(item_type)`).

**Artefact (jump-hole).** `CreateRandomLootItem(loot_arcade_battle)` выбирает из
`ArtefactLootPools[loot_arcade_battle]` (`aItem.pas:5647-5688`), который
строится из CFG по `CanBeABDrop` (`aConst.pas:2240-2300`). Минимальный перенос:
- список item_type 10..41, отфильтрованный по `CanBeABDrop` (нужен доступ к
  `ConfigTree`; в слайсе он уже есть — `srhd_vita_slice.cpp:578-591`);
- `weight = average_item_size(item_type)` (`aConst.pas:1890-1940`, порт
  `script_fun.cpp:624-664`);
- `cost`/доп. weight — из `TArtefact.Init` (`aItem.pas:5700+`), пока можно
  оставить `cost=0` и пометить как deferred.

**Hull (опция, не нативно).** `select_hull_series` (`hull_series.cpp:150-189`)
+ `THull.Init` (`aItem.pas:6546`) + `hull_generated_cost` (`economy.cpp:67-88`).
Включать только при `RewardProfile.allow_hull_drop`; иначе — не производить.

### 1.5 `reward_tier` / `roll_reward`

- `reward_tier(seed)` (`world.cpp:390-396`) — оставить как есть: 1..3,
  детерминизм, лог `srhd_vita_slice.cpp:2673`, тест `transition_tests.cpp:51-53`.
- Использовать тир как **немодифицирующий** quality-bias (ненативно):
  `level = clamp(draw(min,max) + (tier-2), 1, 8)`, а для `kMoney`
  `amount = base_amount * tier`. Натив тира не знает — вынести в опцию профиля.
- `roll_reward(seed, living)` (`world.cpp:337-353`) — оставить как legacy-шим:
  если хочется сохранить прежнее поведение, `World` может вызывать его только
  когда фабрика не задана (`reward_factory_ == nullptr`). С заданной фабрикой
  работает нативная ветка §1.3. Это фиксирует расхождение явно.

## 2. Шкала стоимости/ценности и gating (file:line)

### 2.1 Шанс (`ab_ShipAI.pas:298-302`)

```text
chance = living_enemies == 0
      || (living_enemies == 1 && roll * luck_scale > 50)
      || (living_enemies >= 2 && roll * luck_scale > 60)
```

`roll` — `RandomRange(0,100)`; `random_rewards_disabled` → `should_roll=false`
(`ab_ShipAI.pas:300`). `compute_reward_roll` получает `chance_roll` уже снятым
из `reward_rng_state_`.

### 2.2 Масштаб (`ab_ShipAI.pas:303-310`)

```text
scale = drop_value_modifier
      * RemapClamped(living_enemies, 0, 5, 1.56, 0.26)
      * difficulty_reward_scale
if jump_hole:
  scale *= (living_enemies == 0) ? 3.0 : 1.2
else:
  scale *= RemapClamped(danger + approach_danger, 50, 250, 0.3, 2.0)
```

`RemapClamped` — `remap_clamped` (`sph.hpp:13`, `sph.cpp:45`).

### 2.3 Размеры/уровни (`ab_ShipAI.pas:311-314`)

```text
min_size  = RemapClamped(tech, 3, 8, fs[4], fs[5])   // натив 1-based
max_size  = RemapClamped(tech, 3, 8, fs[2], fs[4])
min_level = Round(RemapClamped(tech, 3, 8, 0, 0.75) * 7 + 1)
max_level = Round(RemapClamped(tech, 1, 7, 0.5, 1) * 7 + 1)
```

Порт 0-based (`equipment_config.hpp:16`), поэтому:
`fs[2] → k_size_factors[1]=1.5`, `fs[4] → [3]=0.7`, `fs[5] → [4]=0.5`
(см. `docs/a9b5-transitions-rewards-impl.md:681-688`). Ошибка на единицу
сразу меняет диапазон веса/уровня.

### 2.4 Цикл генерации и фильтры (`ab_ShipAI.pas:315-364`)

1. `attempts = 0`; `saved_next_item_id`.
2. До `attempts > 10000`:
   - `RandomRange(1,110) > 70` → оружие (~36%), иначе оборудование
     (`:318-333`);
   - `condition_percent = SeededRandomFloatRange(item.id*(attempts+11)*123,
     10, 100)` (`:334`) — от `id`, **не** из `reward_rng`;
   - `++attempts`; при `>10000` — принудительно принять (`:336-344`);
   - cargo-hook отказ: `0 < base_cargo_hook_power < weight` и
     `black_hole_kills + hyperspace_kills < 17` (`:345-351`);
   - цена/богатство (`:352-361`):
     ```text
     accept = cost < Max(800, wealth * RemapClamped(attempts, 0, 500,
                                                    0.01*scale, 0.03*scale))
              && (cost > wealth * 0.008 * scale || attempts > 500)
     ```
   - при отказе — `discard(item)` (откат `NextItemId`), `:362-363`.

`cost` — `GetConditionAdjustedCost` (`aItem.pas:885-890`): для
`TEquipment` `Max(1, cost - CalculateRepairCost)`, иначе `cost`. Реализовать
либо в мосте (по `condition_percent`/`broken`), либо отложить и считать
`cost` без износа (§5).

### 2.5 Стоимость по типам

| item_type | Функция | Где |
|---|---|---|
| 42 hull (опция) | `hull_generated_cost(weight, level, slot_counts)` | `economy.cpp:67-88` |
| 43 fuel | `fuel_tanks_generated_cost` | `economy.cpp:108-115` |
| 44 engine | `engine_generated_cost` | `economy.cpp:117-125` |
| 45 radar | `radar_generated_cost` | `economy.cpp:127-130` |
| 46 scanner | `scanner_generated_cost` | `economy.cpp:132-135` |
| 47 repair | `repair_robot_generated_cost` | `economy.cpp:137-140` |
| 48 cargo hook | `cargo_hook_generated_cost` | `economy.cpp:142-145` |
| 49 def generator | `def_generator_generated_cost` | `economy.cpp:147-150` |
| 50..67 weapon | `weapon_generated_cost` | `economy.cpp:152-163` |

Все `*_generated_cost` уже округляют до десятков
(`round_and_truncate_to_tens`, `economy.cpp:63-65`), повторно не округлять.

### 2.6 Условие/износ

`condition_percent` — `SeededRandomFloatRange(id*(attempt+11)*123, 10, 100)`
(`ab_ShipAI.pas:334`). В порте есть `seeded_random_float_range`
(`script_fun.cpp:791-796`) и `core::seeded_random_int_range` (`rng.cpp:14`).
Для детерминизма использовать `id`/`attempt`, не `reward_rng_state_`.
Дефолт `ScriptItemObject.condition_percent = 100` (`script_fun.hpp:322`),
поэтому без явной записи предмет всегда «новый».

### 2.7 Изоляция RNG

- `World::rng_state_` (`world.hpp:151`) обслуживает только спавн/бой.
- `World::reward_rng_state_` (`world.hpp:152`) — только награды.
- `compute_reward_roll` RNG не потребляет; `chance_roll`/`jump_hole_roll` и
  `draw(1..110)` снимаются из `reward_rng_state_`.
- `preview`, `random_rewards_disabled`, проверка artefact — RNG не двигают.

## 3. Где живёт resolver и как отдаёт предметы игроку

### 3.1 Слои и CMake

```
srhd_game_arcade          — RewardItem, RewardRoll, compute_reward_roll,
                            RewardFactory (без config/economy/script_fun)
srhd_game_arcade_reward   — EconomyRewardFactory: SelectWeaponInfo,
(новый)                     EquipmentConfig, HullSeries, economy::*_cost
srhd_game_script_fun      — ScriptItemObject, AddItemObject, AddItemToShip
srhd_vita_slice           — связывает всё: create DTO → ScriptItemObject → Ship
```

Новый таргет (рядом с `srhd_game_arcade`, `CMakeLists.txt:252-263`):

```cmake
add_library(srhd_game_arcade_reward STATIC
  src/game/arcade/economy_reward.cpp)
target_link_libraries(srhd_game_arcade_reward PUBLIC
  srhd_game_arcade srhd_game_config srhd_game_economy)
target_compile_options(srhd_game_arcade_reward PRIVATE -Wall -Wextra -Wpedantic)
```

Альтернатива без нового таргета — положить `economy_reward.cpp` в
`srhd_game_script_fun` (`CMakeLists.txt:279-286` уже линкует `config` и
`economy`). Минус: ядро аркады и генератор предметов смешиваются в одном
бинарнике; плюс — меньше целей. Выбор — открытый вопрос §6.4.

### 3.2 Интеграция в `World`

`WorldConfig` (`world.hpp:11-18`) дополняется:

```cpp
bool rewards_enabled = true;   // !RandomRewardsDisabled
unsigned int reward_seed = 1;
RewardProfile reward;
```

`World`:
- `void set_reward_factory(RewardFactory* factory) noexcept;`
- `void kill_ship(int index, int source = -1);` (сигнатура как в
  `docs/a9b5-transitions-rewards-impl.md:156`; старый вызов `kill_ship(1)`
  в `srhd_vita_slice.cpp:2699` продолжает работать);
- `std::vector<Reward> take_rewards();` (тип не меняется, §1.1).

`kill_ship` (`world.cpp:361-388`) перестраивается:

```cpp
void World::kill_ship(int index, int source) {
  if (index < 0 || index >= (int)ships_.size()) return;
  Ship& ship = ships_[index];
  if (!ship.alive || ship.health > 0.0) return;   // идемпотентно
  ship.health = 0.0;
  ship.alive = false;
  ship.velocity_x = ship.velocity_y = 0.0;

  const int player = find_player_index();
  const bool player_alive =
      player >= 0 && ships_[player].alive && ships_[player].health > 0.0;
  if (ship.is_player || !player_alive || ship.team == ships_[player].team)
    return;

  const int living = hostiles_alive(ships_[player].team);
  if (!config_.rewards_enabled) return;

  RewardInput in = make_reward_input(living, ship, source);
  const int chance = draw_reward(0, 100);
  const int jump = draw_reward(0, 100);
  const RewardRoll roll = compute_reward_roll(in, chance, jump);
  if (roll.artefact_path) {
    Reward item;
    if (factory().make_artefact(in, reward_rng_state_, item))
      pending_rewards_.push_back(item);
    return;
  }
  if (!roll.should_roll) return;
  for (int attempt = 0; attempt <= 10000; ++attempt) {
    Reward item;
    const bool weapon = draw_reward(1, 110) > 70;
    if (weapon) factory().make_weapon(in, roll, reward_rng_state_, item);
    else factory().make_equipment(in, roll, reward_rng_state_, item);
    item.condition_percent = seeded_condition(item.item_id, attempt);
    item.cost = condition_adjusted_cost(item);
    if (accept_reward(in, item, attempt, roll.scale)) {
      item.kind = weapon ? RewardKind::kWeapon : RewardKind::kItem;
      pending_rewards_.push_back(item);
      return;
    }
    factory().discard(item);
  }
}
```

`make_reward_input` берёт `danger/approach_danger` из journey/пространства
(пока journey нет — нули или `WorldConfig`, см. §6.6), остальное — из
`config_.reward`; `living` считается после `alive=false` (как
`docs/a9b5-transitions-rewards-impl.md:250-264`). `find_player_index` и
`hostiles_alive` уже есть (`world.cpp:300-308`; индекс игрока — цикл как в
`objective()` `world.cpp:398-404`).

Оба летальных пути уже идут через `kill_ship`: зоны (`world.cpp:109`) и
снаряды (`world.cpp:744`). Дублирование награды исключено проверкой
`was_alive`/идемпотентностью; повторный вызов после `alive=false` — no-op.

### 3.3 Передача предмета игроку (слайс)

Ядро отдаёт DTO `RewardItem`; `ScriptItemObject` создаётся только в слайсе:

```cpp
for (const auto& reward : loop_world.take_rewards()) {
  if (reward.kind == RewardKind::kMoney) {
    player.money += reward.amount;
    player.wealth += reward.amount;
    continue;
  }
  const std::uint32_t handle = add_reward_item(fun, reward); // DTO → ScriptItemObject
  add_item_to_ship(fun, player, handle);                     // те же ветки, что AddItemToShip
}
```

`add_reward_item`:
- `ScriptItemClass cls =` по `reward.cls` (`kEquipment/kWeapon/kArtefact/kHull`);
- `handle = fun.AddItemObject(cls, reward.item_type, reward.config_name)`
  (`script_fun.cpp:3092-3102`);
- заполнить `weight`, `level`, `cost`, `condition_percent`, `owner`
  (`k_owner_uninhabited`), для hull — `hull_points = weight` (как
  `create_generated_equipment`, `script_fun.cpp:2043-2049`).

`add_item_to_ship` повторяет правила `AddItemToShip` (`script_fun.cpp:7278-7331`):
goods → cargo; hull → `inventory[0]` + `equipped_hull`; artefact →
`ShipInfo.artefacts`; equipment/weapon → `ShipInfo.inventory`
(`script_fun.hpp:537-539`). Лучше вынести эти ветки в публичный helper
`ScriptFunState::AddItemToShip(...)` и вызвать его и из builtin, и из слайса —
один путь без дублирования.

### 3.4 Логи слайса

Расширить существующие (`srhd_vita_slice.cpp:2671-2673,2699-2705`):

```text
arcade reward: scale <x> living <n> kind <weapon|equipment|artefact|money> id <n> type <t> w <n> lvl <n> cost <n>
arcade reward: disabled|preview
arcade reward: rejected attempt <n> hook <n> wealth <n>
```

`reward_tier`-лог оставить для совместимости.

## 4. Тесты и приёмка

### 4.1 Host-тесты (`tests/game/arcade/reward_tests.cpp` + CMake по образцу
`CMakeLists.txt:441-444`)

| # | Тест | Ожидание |
|---|---|---|
| R1 | `compute_reward_roll`, living 0/1/2/5 | chance/`should_roll` как §2.1 |
| R2 | scale: living `0→1.56·base`, `5→0.26·base` | `ab_ShipAI.pas:303-310` |
| R3 | scale: jump-hole `0→×3`, `>0→×1.2` | jump-ветка |
| R4 | scale: `danger+approach 50→0.3`, `250→2.0` | RemapClamped |
| R5 | size/level: tech 3/8, 1/7 | §2.3, 0-based `fs` |
| R6 | `random_rewards_disabled` | `should_roll=false` даже при living=0 |
| R7 | `preview` | RNG не двигается, `make_*` не вызывается |
| R8 | artefact_path | только jump-hole + `living==0||preview` + лимит убийств |
| R9 | mapping: `kWeapon` | `item_type ∈ 50..67`, `cls=kWeapon` |
| R10 | mapping: `kItem` | `item_type ∈ 43..49`, `cls=kEquipment` |
| R11 | mapping: artefact path | `item_type ∈ 10..41`, `cls=kArtefact` |
| R12 | mapping: `kMoney` | `amount>0`, предмет не создаётся |
| R13 | две пули/зона+пуля в один тик | ровно одна награда (идемпотентность) |
| R14 | один seed → одинаковый `RewardItem`; разные → разные | детерминизм |
| R15 | reward-хук не меняет бой | хеш `(state,velocity,health,tick)` совпадает |
| R16 | фильтр cargo-hook | при `hook<weight && kills<17` отказ, затем accept |
| R17 | фильтр цены/богатства | `attempt>500`/`attempt>10000` форсируют accept |
| R18 | регрессия | `reward_tier` 1..3, `roll_reward` детерминизм (`transition_tests.cpp:51-62`) |

### 4.2 Приёмка

```sh
cmake -S port/cpp -B /tmp/srhd-a9b13-build
cmake --build /tmp/srhd-a9b13-build
ctest --test-dir /tmp/srhd-a9b13-build -R arcade --output-on-failure
```

- `-Wall -Wextra -Wpedantic` и ASan/UBSan чисто.
- A9b5–A9b12 не сломаны (`transition_tests`, `world_tests`, `ai_tests`,
  `weapons_tests`).
- В логе Vita3K: `arcade rewards: N kind K`, новые `arcade reward:` строки,
  `arcade reward: disabled|preview` при соответствующих флагах.
- Память: DTO не держит декодированных ассетов; иконки — отдельно (§5).

## 5. Отложено

- Полный `SelectWeaponInfo` с маской `Availability` и кастомными оружием:
  в порте нет `TechLevel` (`weapon_info.hpp:52-64`) и `CustomWeaponTypes`.
- `CreateRandomLootItem`: пулы `ArtefactLootPools`/`CustomArtefactLootPools`/
  `UselessItemLootPools` из CFG (`aConst.pas:2240-2380`), `TArtefact.Init`
  (доп. weight/cost), `TArtefactTranclucator`.
- `GetConditionAdjustedCost`/`CalculateRepairCost` (`aItem.pas:885-890`,
  `:1375-1398`): пока считать `cost` без износа или упрощённо.
- `RewardObject`/`RandomRewardsDisabled` на корабле, `Keller`, subportal
  `RepeatPenalty`/`PlayerJumpsThroughSubportal` (`ab_ShipAI.pas:128-149,199`).
- `Galaxy.NextItemId`, `ChaoticRandom`, `ArcadeKellerDefeats`, `AddArcadeReward`
  список, достижения.
- Применение наград к `Galaxy`/сейвам, экран победы, иконки/анимации
  `ABItem/2_0N.gai`, звуки.
- Hull-дропы (ненативны) и `select_hull_series` в награде.
- `danger/approach_danger` из реального `ArcadeJourney`/`ABMap`.

## 6. Открытые вопросы

1. **`roll_reward` vs `compute_reward_roll`.** Оставить `roll_reward` как
   authoritative (проще, но 60%/kind 1..3 расходятся с нативом) или только
   legacy-шим при `reward_factory_ == nullptr` (рекомендуется)?
2. **Семантика `kItem`.** Только оборудование 43..49, или `kItem` покрывает и
   артефакты (jump-hole), и (опционально) корпуса?
3. **Hull-дропы.** Строго нативно (без корпусов) или разрешить
   `allow_hull_drop` как расширение?
4. **Место `EconomyRewardFactory`.** Новый таргет `srhd_game_arcade_reward`
   (чистые слои) или внутрь `srhd_game_script_fun` (меньше целей)?
5. **Reseed `reward_rng_state_`.** На каждое пространство (`enter_space`) или
   один поток на мир? От этого зависят эталонные `item_id` в тестах.
6. **`danger/approach_danger`.** Пока journey не портирован — нули, поля
   `WorldConfig` или временный setter? Влияет на `RewardScale` (R4).
7. **`condition_percent`/`cost`.** Портить ли `CalculateRepairCost` сейчас или
   выдать предмет с `condition=100`, `cost=generated` (deferred)?
8. **Константы `TItemType`.** Оставить локальные 43..49/50..67 в мосте или
   вынести в нейтральный `config/item_types.hpp`, чтобы не тянуть
   `script_fun.hpp`?
