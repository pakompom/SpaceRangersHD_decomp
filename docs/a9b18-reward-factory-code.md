# A9b18 — RewardFactory: код-план

Read-only планирование; этот файл — единственное изменение. Уточняет
`docs/a9b17-reward-factory-plan.md` до уровня конкретных типов, формул и тестов.
Ссылки: `source/arcade/ab_ShipAI.pas`, `source/game/aGalaxy.pas`,
`source/game/aItem.pas`, `source/game/aConst.pas`; порт — `port/cpp`.

Слои не меняются: `srhd_game_arcade` не линкует `config`/`economy`/`script_fun`
(`CMakeLists.txt:252-263`), `srhd_game_script_fun` линкует `config` и `economy`
(`CMakeLists.txt:283-289`). Поэтому DTO и `DefaultRewardFactory` — в аркаде,
генерация из конфигов — в отдельном мосте.

## 1. `RewardItem`, интерфейс и default-фабрика

### 1.1 `include/srhd/game/arcade/reward.hpp` (новый)

Порядок первых двух полей сохраняет `Reward{kind, amount}` (`world.cpp:343,352`)
и `drops.front().kind` (`srhd_vita_slice.cpp:2701-2705`).

```cpp
namespace srhd::game::arcade {

enum class RewardKind { kNone, kMoney, kItem, kWeapon };  // как world.hpp:38
enum class RewardItemClass : std::uint8_t {
  kNone = 0, kEquipment, kWeapon, kArtefact, kHull,       // без ScriptItemClass
};

struct RewardItem {
  RewardKind kind = RewardKind::kNone;   // первые два поля — прежний Reward
  int amount = 0;                        // kMoney; у предметов 1
  RewardItemClass cls = RewardItemClass::kNone;
  std::uint32_t item_type = 0;           // TItemType 0..75, script_fun.hpp:189-203
  std::uint32_t item_id = 0;             // детерминированный id для condition
  int weight = 0;
  int level = 0;                         // 1..8
  int cost = 0;                          // уже округлён до десятков
  int condition_percent = 100;           // 10..100
  std::uint32_t owner = 6;               // k_owner_uninhabited
  bool custom = false;
  std::u16string config_name;
};
using Reward = RewardItem;               // world.hpp:40-43

struct RewardProfile {
  int tech_level = 3;                    // TGalaxy.TechLevel, 0..8
  int wealth = 0;                        // TPlayer.Wealth
  int base_cargo_hook_power = 0;
  int black_hole_kills = 0;
  int hyperspace_kills = 0;
  int keller_defeats = 0;
  bool keller_present = false;
  int repeat_penalty = 0;                // SubportalRewardPenaltyTurns
  bool random_rewards_disabled = false;
  double luck_scale = 1.0;
  double drop_value_modifier = 1.0;      // Galaxy.GetArcadeDropValueModifier
  double difficulty_reward_scale = 1.0;
  std::array<double, 5> size_factors{2.0, 1.5, 1.0, 0.7, 0.5};  // 0-based
  bool allow_hull_drop = false;
};

struct RewardInput {
  int living_enemies = 0;
  double danger = 0.0;                   // ArcadeJourney::danger(zone)
  double approach_danger = 0.0;
  bool jump_hole = false;                // order_black_hole
  bool preview = false;
  RewardProfile profile;
};

struct RewardRoll {
  bool should_roll = false;
  bool artefact_path = false;
  double scale = 0.0;
  double min_size = 0.0;
  double max_size = 0.0;
  int min_level = 0;
  int max_level = 0;
};

// Чистая: RNG не трогает, броски переданы снаружи.
RewardRoll compute_reward_roll(const RewardInput& in, int chance_roll,
                               int jump_hole_roll);

class RewardFactory {
 public:
  virtual ~RewardFactory() = default;
  // Заполняет out и возвращает true, либо false (нет награды/конфига).
  // rng — только наградной поток World.
  virtual bool make(const RewardInput&, const RewardRoll&, std::uint32_t& rng,
                    RewardItem& out) = 0;
  virtual void discard(const RewardItem&) {}  // откат item_id/побочек
};

} // namespace srhd::game::arcade
```

Одна точка входа `make` уточняет `a9b17 §1.3`: `make_weapon/equipment/artefact/
hull` становятся приватными деталями `EconomyRewardFactory`, а не виртуальным
контрактом. `RewardKind::kItem/kWeapon` сохранены для старых тестов, уточнение
класса живёт в `RewardItem::cls`.

### 1.2 `DefaultRewardFactory` — `src/game/arcade/reward.cpp` (новый в `srhd_game_arcade`)

Побитово повторяет legacy-путь, без `config`/`economy`:

- xorshift из `world.cpp:378-384`, затем `World::roll_reward`
  (`world.cpp:337-353`): 60% `kNone`; иначе `kind ∈ {kMoney,kItem,kWeapon}`,
  `amount = 1 + (state>>8)%3 + (living>2 ? 1 : 0)`;
- `rng` двигается ровно теми же шагами, что сейчас `reward_rng_state_`;
- `World::roll_reward` остаётся тонкой обёрткой над фабрикой, чтобы
  `transition_tests.cpp:51-62` не менялись.

```cpp
class DefaultRewardFactory final : public RewardFactory {
 public:
  bool make(const RewardInput&, const RewardRoll&, std::uint32_t& rng,
            RewardItem& out) override;  // legacy roll_reward
};
```

### 1.3 Минимальные правки `World`

```cpp
// world.hpp:11-18
struct WorldConfig {
  /* ... */
  bool rewards_enabled = true;     // !RandomRewardsDisabled
  unsigned int reward_seed = 1;
  RewardProfile reward;
};

// world.hpp:119-123
void kill_ship(int index, int source = -1);   // старый kill_ship(1) валиден
void set_reward_factory(RewardFactory* factory) noexcept;
```

`World` держит `RewardFactory* reward_factory_ = nullptr`. При `nullptr`
`kill_ship` (`world.cpp:361-388`) берёт `DefaultRewardFactory` (побитово прежний
результат); при установленной фабрике — `compute_reward_roll` + `make`.
Идемпотентность: ранний выход, если `ship.alive == false || ship.health > 0`,
до записи в `pending_rewards_`, как `was_alive` в `world.cpp:367`.

### 1.4 `EconomyRewardFactory` — `src/game/arcade/economy_reward.cpp`

Новый таргет `srhd_game_arcade_reward` (линк `srhd_game_arcade`,
`srhd_game_config`, `srhd_game_economy`) по образцу `CMakeLists.txt:252-263`:

```cpp
class EconomyRewardFactory final : public RewardFactory {
 public:
  EconomyRewardFactory(const config::EquipmentConfig& equipment,
                       std::vector<config::WeaponInfoTemplate> weapons,
                       config::HullSeriesTable hulls,
                       std::vector<std::uint32_t> artefact_types);
  bool make(...) override;  // weapon/equipment/artefact/(hull)
};
```

Источники: `equipment_config.hpp:16,24-31`; `weapon_info.hpp:52-64` и загрузка
`weapon_info.cpp:98-191`; `hull_series.cpp:150-189`; `economy.cpp:67-163`;
`pick_random_item_type_from_seed` (`script_fun.cpp:2081-2095`),
`average_item_size` (`script_fun.cpp:624-664`),
`seeded_random_float_range` (`script_fun.cpp:791-796`).
Запись DTO в инвентарь — в слайсе через `AddItemObject`
(`script_fun.cpp:3092-3102`) и `AddItemToShip` (`script_fun.cpp:7278-7331`);
money — прямо в `ShipInfo::money/wealth` (`script_fun.hpp:388-389`).

## 2. Формулы выбора и масштаба

Все формулы — натив, порт 0-based там, где массивы 1-based.

| Шаг | Формула | Натив | Порт |
|---|---|---|---|
| Gating | `living==0 ∥ (living==1 ∧ roll*luck>50) ∥ (living≥2 ∧ roll*luck>60)`, и `not RandomRewardsDisabled` | `ab_ShipAI.pas:298-300` | `compute_reward_roll` |
| Scale | `drop_mod * remap(living,0,5,1.56,0.26) * difficulty_scale` | `ab_ShipAI.pas:303-304` | `sph.hpp:13`, `sph.cpp:45-50` |
| Jump hole | `living==0 ? scale*3 : scale*1.2` | `ab_ShipAI.pas:306-309` | — |
| Danger | `scale *= remap(danger+approach,50,250,0.3,2.0)` | `ab_ShipAI.pas:310` | `journey.hpp:16` |
| Sizes | `min=remap(tech,3,8,fs[3],fs[4])`, `max=remap(tech,3,8,fs[1],fs[3])` | `ab_ShipAI.pas:311-312`; `aConst.pas:1316` | `equipment_config.hpp:16` |
| Levels | `min=Round(remap(tech,3,8,0,0.75)*7+1)`, `max=Round(remap(tech,1,7,0.5,1)*7+1)` | `ab_ShipAI.pas:313-314` | `economy.cpp:9-11` (Round) |
| Artefact path | `keller_defeats==0 ∧ !keller_present ∧ jump_hole ∧ (living==0 ∨ preview) ∧ (living+bh_kills<20 ∨ roll>penalty+30)` | `ab_ShipAI.pas:167-170` | `compute_reward_roll` |
| Weapon? | `draw(1,110) > 70` (~36%) | `ab_ShipAI.pas:318` | loop |
| Weapon tech | `draw(max(1,tech-1), min(8,tech+1))` | `ab_ShipAI.pas:319-321` | loop |
| Weapon pick | `SelectWeaponInfo(draw(1,100000), {availability_unrestricted}, max(1,wt-1), min(wt+1,8))` | `aGalaxy.pas:8383-8428` | мост |
| Equipment type | `PickRandomItemType(43..49)` | `ab_ShipAI.pas:329` | `script_fun.cpp:2081-2095` |
| Weight | `draw(Round(base*min_size), Round(base*max_size))` | `ab_ShipAI.pas:321,330` | `equipment_config.hpp:24-31`, `weapon_info.cpp:174-178` |
| Level | `draw(min_level, max_level)` | `ab_ShipAI.pas:322,331` | loop |
| Condition | `SeededRandomFloatRange(id*(attempts+11)*123, 10, 100)` | `ab_ShipAI.pas:334` | `script_fun.cpp:791-796` |
| Accept | `attempts>10000 ∥ (cost<max(800, wealth*remap(attempts,0,500,0.01*scale,0.03*scale)) ∧ (cost>wealth*0.008*scale ∨ attempts>500))` | `ab_ShipAI.pas:336-363` | loop |

`TechDistance(t) = max(0, t-max_tech, min_tech-t)` (`aGalaxy.pas:8391-8398`);
при пустом наборе — ближайший по `TechDistance`, затем первый шаблон.
`WeaponInfoTemplate` (`weapon_info.hpp:52-64`) сейчас **без** `TechLevel`:
добавить `std::int32_t tech_level = 0;` и читать `TechLevel` рядом с
`AverageSize` (`weapon_info.cpp:174-178`).

### 2.1 Стоимость (не округлять повторно — уже до десятков, `economy.cpp:63-65`)

| `item_type` | Функция | Где |
|---|---|---|
| 42 hull (опция) | `hull_generated_cost(weight, level, slots)` | `economy.cpp:67-88` |
| 43 fuel | `fuel_tanks_generated_cost` | `economy.cpp:108-115` |
| 44 engine | `engine_generated_cost` | `economy.cpp:117-125` |
| 45 radar | `radar_generated_cost` | `economy.cpp:127-130` |
| 46 scanner | `scanner_generated_cost` | `economy.cpp:132-135` |
| 47 repair | `repair_robot_generated_cost` | `economy.cpp:137-140` |
| 48 cargo hook | `cargo_hook_generated_cost` | `economy.cpp:142-145` |
| 49 def generator | `def_generator_generated_cost` | `economy.cpp:147-150` |
| 50..67 weapon | `weapon_generated_cost(weight, level, avg_size, cost_factor, owner)` | `economy.cpp:152-163` |

`GetConditionAdjustedCost` (`aItem.pas:885-890`) — либо применять сразу, либо
`cost = generated`, `condition = 100` (см. §4, вопрос 6).

### 2.2 Изоляция RNG

- `rng_state_` (`world.hpp:151`) — спавн/бой, не трогать.
- `reward_rng_state_` (`world.hpp:152`) — только фабрика.
- `preview`, `random_rewards_disabled`, артефактная проверка и cargo hook RNG не
  двигают (`ab_ShipAI.pas:153-197`).

## 3. Тесты

### 3.1 Unit `tests/game/arcade/reward_tests.cpp` (линк `srhd_game_arcade`)

| # | Проверка | Ожидание |
|---|---|---|
| R1 | gating living 0/1/2/5 | §2 gating |
| R2 | scale living 0 → `1.56*base`, 5 → `0.26*base` | `ab_ShipAI.pas:303` |
| R3 | jump-hole living 0 → ×3, >0 → ×1.2 | `:306-309` |
| R4 | danger+approach 50 → ×0.3, 250 → ×2.0 | `:310` |
| R5 | sizes/levels tech 3/8 и 1/7, 0-based fs | `:311-314` |
| R6 | `random_rewards_disabled` → `should_roll=false`, RNG не двигается | `:300` |
| R7 | `preview` → `make` не зовётся, RNG не двигается | `:153-197` |
| R8 | artefact_path по §2 | `:167-170` |
| R9 | `compute_reward_roll` не трогает `rng` | чистота |
| R10 | `DefaultRewardFactory` побитово = `World::roll_reward(seed, n)` | `world.cpp:337-353` |

### 3.2 Мост `tests/game/arcade/reward_bridge_tests.cpp` (линк `srhd_game_arcade_reward` + `srhd_game_script_fun`)

| # | Проверка | Ожидание |
|---|---|---|
| B1 | `make` weapon: `item_type 50..67`, `level 1..8`, детерминизм по seed | `aGalaxy.pas:8383` |
| B2 | equipment 43..49, `cost = *_generated_cost` | `economy.cpp:108-150` |
| B3 | artefact 10..41, `weight = average_item_size` | `script_fun.cpp:624-664` |
| B4 | DTO → `ScriptItemObject`: weight/level/cost/condition/owner | `script_fun.cpp:3092-3102` |
| B5 | hull → `inventory[0]+equipped_hull`; artefact → `artefacts`; equipment/weapon → `inventory` | `script_fun.cpp:7278-7331` |
| B6 | money → `money`/`wealth` | `script_fun.hpp:388-389` |
| B7 | legacy `reward_tier`/`roll_reward` и двойной `kill_ship` — без регрессии | `transition_tests.cpp:51-86` |

### 3.3 Приёмка

```bash
cmake -S port/cpp -B /tmp/srhd-a9b18-build
cmake --build /tmp/srhd-a9b18-build
ctest --test-dir /tmp/srhd-a9b18-build -R 'arcade|reward' --output-on-failure
```

Критерии: `-Wall -Wextra -Wpedantic` без новых предупреждений; ASan/UBSan
чисто; `arcade_transition_tests` и `arcade_transition_state_tests` зелёные; при
`reward_factory_ == nullptr` результат `kill_ship`/`roll_reward` побитово прежний.

## 4. Открытые вопросы

1. `make` как единственная точка входа или сохранить per-class методы из
   `a9b17 §1.3`?
2. `DefaultRewardFactory` — отдельный файл в `srhd_game_arcade` или оставить
   legacy-шим в `World` до миграции тестов?
3. `kItem` покрывает только оборудование 43..49 или ещё артефакты; hull — только
   через `allow_hull_drop`?
4. `condition_percent`/`cost`: считать `GetConditionAdjustedCost` сразу или
   `condition=100`, `cost=generated` (deferred)?
5. `SelectWeaponInfo`: добавлять `WeaponInfoTemplate::tech_level` и полную
   таблицу 50..67 или временный fallback на первый шаблон?
6. RNG `SeededRandomFloatRange(id*...)`: дублировать в мосте или вынести в
   общий `core/rng`?
