# A9b17 — RewardFactory: план на уровне кода

Read-only планирование. Этот файл — единственное изменение; `port/cpp`, тесты и
другие документы не трогаются. Основание — `docs/a9b15-rewards-economy-checklist.md`,
сверенное с текущим деревом. Ссылки: `ab_ShipAI.pas` — `source/arcade/`,
`aGalaxy.pas` — `source/game/`, остальные — `port/cpp`.

Цель: заменить упрощённый `Reward{kNone,kMoney,kItem,kWeapon}` на DTO предмета и
чистый интерфейс `RewardFactory`, не ломая A9b5–A9b15, и связать его со
`script_fun` только в отдельном мосте.

## 0. Текущие точки опоры

| Что | Где |
|---|---|
| `RewardKind`, `Reward{kind,amount}` | `world.hpp:38`, `world.hpp:40-43` |
| `WorldConfig` (только физика) | `world.hpp:11-18` |
| `kill_ship(int)`, `take_rewards`, `roll_reward` | `world.hpp:119-123` |
| RNG боя / наград / очередь | `world.hpp:151-153` |
| `kill_ship` (законные вызовы: зона, снаряд) | `world.cpp:109`, `world.cpp:744` |
| legacy-бросок награды | `world.cpp:337-353` |
| `EquipmentSizeFactors` (0-based) | `equipment_config.hpp:16` |
| base sizes `Items.*.AverageSize` | `equipment_config.hpp:24-31` |
| `WeaponInfoTemplate` без `TechLevel` | `weapon_info.hpp:52-64`; загрузка `weapon_info.cpp:98-191` |
| `select_hull_series` | `hull_series.cpp:150-189` |
| `*_generated_cost` | `economy.cpp:67-163` |
| `remap_clamped` | `sph.hpp:13`, `sph.cpp:45-51` |
| `ScriptItemClass` / `ScriptItemObject` | `script_fun.hpp:124-140`, `:292-378` |
| `AddItemObject` | `script_fun.hpp:916-917`, `script_fun.cpp:3092-3102` |
| `create_generated_equipment` | `script_fun.cpp:2030-2051` |
| `item_class_of_type` | `script_fun.cpp:575-619` |
| `average_item_size` (equipment = 0) | `script_fun.cpp:624-664` |
| `pick_random_item_type_from_seed` | `script_fun.cpp:2081-2095` |
| `AddItemToShip` (goods/стек/hull/artefact/equipment) | `script_fun.cpp:7278-7331` |
| контейнеры корабля | `script_fun.hpp:525-539` |
| `money`/`wealth` игрока | `script_fun.hpp:388-389` |
| конфиг в `ScriptFunState` | `script_fun.hpp:816,851-855` |

Слои: `srhd_game_arcade` не линкует `config`/`economy`/`script_fun`
(`CMakeLists.txt:252-263`); `srhd_game_script_fun` уже линкует `config` и
`economy` (`CMakeLists.txt:283-289`). Поэтому DTO и чистая логика — в аркаде,
конкретная генерация — в мосте, запись предметов — в `script_fun`.

## 1. `RewardItem` и интерфейс `RewardFactory`

### 1.1 Новый заголовок `include/srhd/game/arcade/reward.hpp`

`world.hpp` подключает `reward.hpp`, а `using Reward = RewardItem;` сохраняет
`take_rewards` (`world.hpp:123`) и агрегатную инициализацию
`Reward{RewardKind::kNone, 0}` (`world.cpp:343,352`).

```cpp
#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace srhd::game::arcade {

// Значение kItem/kWeapon сохранено для совместимости с A9b12; уточнение
// класса предмета живёт в RewardItem::cls.
enum class RewardKind { kNone, kMoney, kItem, kWeapon };

// Не зависит от ScriptItemClass: ядро аркады не должно включать script_fun.
enum class RewardItemClass : std::uint8_t {
  kNone = 0, kEquipment, kWeapon, kArtefact, kHull,
};

struct RewardItem {
  // Первые два поля — в прежнем порядке, чтобы Reward{kind, amount}
  // продолжал компилироваться (world.cpp:343,352).
  RewardKind kind = RewardKind::kNone;
  int amount = 0;                    // kMoney; для предметов 1
  RewardItemClass cls = RewardItemClass::kNone;
  std::uint32_t item_type = 0;       // TItemType (0..75)
  std::uint32_t item_id = 0;         // детерминированный id (для condition)
  int weight = 0;
  int level = 0;                     // 1..8
  int cost = 0;                      // condition-adjusted, уже округлён
  int condition_percent = 100;       // 10..100 из SeededRandomFloatRange
  std::uint32_t owner = 6;           // k_owner_uninhabited
  bool custom = false;               // ConfigBlockName для кастомных
  std::u16string config_name;        // пусто для стандартных
};
using Reward = RewardItem;
```

`amount` для `kItem`/`kWeapon` не несёт смысла (остаётся `1`), чтобы старые
тесты и лог `srhd_vita_slice.cpp:2703` читали `kind`/`amount` без падения.

### 1.2 Профиль, вход и результат (в том же `reward.hpp`)

```cpp
struct RewardProfile {
  int tech_level = 3;                 // TGalaxy.TechLevel, 0..8
  int wealth = 0;                     // TPlayer.Wealth
  int base_cargo_hook_power = 0;
  int black_hole_kills = 0;
  int hyperspace_kills = 0;
  int keller_defeats = 0;
  bool keller_present = false;
  int repeat_penalty = 0;             // SubportalRewardPenaltyTurns
  bool random_rewards_disabled = false;
  double luck_scale = 1.0;
  double drop_value_modifier = 1.0;   // Galaxy.GetArcadeDropValueModifier
  double difficulty_reward_scale = 1.0;
  std::array<double, 5> size_factors{2.0, 1.5, 1.0, 0.7, 0.5};
  bool allow_hull_drop = false;       // ненативная опция
};

struct RewardInput {
  int living_enemies = 0;             // после alive=false
  double danger = 0.0;                // ArcadeJourney::danger(zone)
  double approach_danger = 0.0;       // пока 0, см. §5
  bool jump_hole = false;             // order_black_hole
  bool preview = false;
  RewardProfile profile;
};

struct RewardRoll {
  bool should_roll = false;
  bool artefact_path = false;         // jump-hole / preview
  double scale = 0.0;
  double min_size = 0.0;
  double max_size = 0.0;
  int min_level = 0;
  int max_level = 0;
};

// Чистая: RNG не трогает; броски переданы снаружи.
RewardRoll compute_reward_roll(const RewardInput& in, int chance_roll,
                               int jump_hole_roll);
```

### 1.3 Интерфейс фабрики

```cpp
class RewardFactory {
 public:
  virtual ~RewardFactory() = default;

  // Каждый метод либо заполняет out и возвращает true, либо false (нет
  // конфига/кандидатов). rng — только наградной поток World.
  virtual bool make_weapon(const RewardInput&, const RewardRoll&,
                           std::uint32_t& rng, RewardItem& out) = 0;
  virtual bool make_equipment(const RewardInput&, const RewardRoll&,
                              std::uint32_t& rng, RewardItem& out) = 0;
  virtual bool make_artefact(const RewardInput&, std::uint32_t& rng,
                             RewardItem& out) = 0;
  // Ненативно: вызывается только при profile.allow_hull_drop.
  virtual bool make_hull(const RewardInput&, std::uint32_t& rng,
                         RewardItem& out) {
    (void)rng;
    (void)out;
    return false;
  }
  // Откат выбранного id/побочных эффектов; по умолчанию no-op.
  virtual void discard(const RewardItem&) {}
};
```

### 1.4 Изменения `World`

```cpp
// world.hpp:11-18
struct WorldConfig {
  // ... прежние поля ...
  bool rewards_enabled = true;        // !RandomRewardsDisabled
  unsigned int reward_seed = 1;
  RewardProfile reward;
};

// world.hpp:119-123
void kill_ship(int index, int source = -1);   // старый kill_ship(1) валиден
void set_reward_factory(RewardFactory* factory) noexcept;
```

`World` хранит `RewardFactory* reward_factory_ = nullptr;`. При
`reward_factory_ == nullptr` `kill_ship` остаётся legacy-шимом на
`roll_reward` (`world.cpp:337-353`), что сохраняет
`transition_tests.cpp:51-86` и лог `srhd_vita_slice.cpp:2701-2705`. Идемпотентность:
ранний выход, если `ship.alive == false || ship.health > 0` до обнуления (как
сейчас проверяется `was_alive` в `world.cpp:367`).

## 2. Выбор предмета, масштаб, gating (формулы + file:line)

### 2.1 Шанс броска — `ab_ShipAI.pas:298-302`

```text
should_roll = !random_rewards_disabled &&
              (living == 0 ||
               (living == 1 && chance_roll * luck_scale > 50) ||
               (living >= 2 && chance_roll * luck_scale > 60));
```

`chance_roll` — `RandomRange(0,100)` из `reward_rng_state_` (`world.hpp:152`).
При `should_roll == false` RNG больше не двигается. `preview` и
`random_rewards_disabled` не должны потреблять броски.

### 2.2 Масштаб — `ab_ShipAI.pas:303-310`

```text
scale = drop_value_modifier
      * remap_clamped(living, 0, 5, 1.56, 0.26)
      * difficulty_reward_scale;
if (jump_hole)
  scale *= (living == 0) ? 3.0 : 1.2;
else
  scale *= remap_clamped(danger + approach_danger, 50, 250, 0.3, 2.0);
```

`remap_clamped` — `sph.hpp:13`, реализация `sph.cpp:45-51`. Деления на ноль нет
(границы проверяются до деления).

### 2.3 Размеры и уровни — `ab_ShipAI.pas:311-314`

Натив 1-based, порт 0-based (`equipment_config.hpp:16`):

```text
// fs = RewardProfile::size_factors
min_size  = remap_clamped(tech, 3, 8, fs[3], fs[4]);  // fs[4]/fs[5] в нативе
max_size  = remap_clamped(tech, 3, 8, fs[1], fs[3]);  // fs[2]/fs[4] в нативе
min_level = Round(remap_clamped(tech, 3, 8, 0, 0.75) * 7 + 1);
max_level = Round(remap_clamped(tech, 1, 7, 0.5, 1) * 7 + 1);
```

Смещение индексов: `fs[2] -> [1]=1.5`, `fs[4] -> [3]=0.7`,
`fs[5] -> [4]=0.5` (`equipment_config.hpp:16`). `Round` — Delphi
`nearbyint`-подобное округление (как `economy.cpp:10-12`).

### 2.4 Артефактная ветка — `ab_ShipAI.pas:167-192`

```text
artefact_path =
  keller_defeats == 0 && !keller_present && jump_hole &&
  (living == 0 || preview) &&
  (living + black_hole_kills < 20 || jump_hole_roll > repeat_penalty + 30);
```

Ветка не зависит от `should_roll` и `scale`; вызывается до обычного цикла
(§2.5). `preview` не меняет `NextItemId`/RNG (натив сохраняет и восстанавливает
`RandomState`, `ab_ShipAI.pas:153-197`).

### 2.5 Обычный цикл — `ab_ShipAI.pas:315-364`

```text
attempts = 0;
while (true) {
  weapon = draw(1, 110) > 70;              // ~36%, :318
  if (weapon) {
    weapon_tech = RandomRange(max(1, tech - 1), min(8, tech + 1)); // :319
    info = SelectWeaponInfo(draw(1,100000), availability_unrestricted,
                            min(weapon_tech + 1, 8),
                            max(1, weapon_tech - 1));              // :320
    weight = RandomRange(Round(info.average_size * min_size),
                         Round(info.average_size * max_size));    // :321
  } else {
    item_type = PickRandomItemType(43..49);                        // :325
    base = EquipmentConfig::base_size_for(item_type);              // :24-31
    weight = RandomRange(Round(base * min_size),
                         Round(base * max_size));                  // :326
  }
  level = RandomRange(min_level, max_level);                       // :322/:327
  condition_percent = SeededRandomFloatRange(
      item.id * (attempts + 11) * 123, 10, 100);                   // :334
  ++attempts;
  if (attempts > 10000) accept();                                  // :336-344
  if (base_cargo_hook_power > 0 && base_cargo_hook_power < weight &&
      black_hole_kills + hyperspace_kills < 17) reject();          // :345-351
  accept_if(cost < max(800, wealth * remap_clamped(attempts, 0, 500,
                     0.01 * scale, 0.03 * scale))
            && (cost > wealth * 0.008 * scale || attempts > 500)); // :352-361
}
```

`condition_percent` зависит от `id` и `attempts`, **не** от `reward_rng`
(`ab_ShipAI.pas:334`); в порте для этого есть
`seeded_random_float_range` (`script_fun.cpp:791-796`), но её надо либо
продублировать в мосте, либо вынести в общий `core/rng` (сейчас
`core::seeded_random_int_range`, `rng.cpp:14`). При отказе — `discard(item)` и
откат `NextItemId` (`ab_ShipAI.pas:362-363`); в порте это откат `item_id`.

### 2.6 Выбор оружия — `aGalaxy.pas:8382-8428`

`SelectWeaponInfo` в порте отсутствует. Реализовать в мосте:

```text
candidates = item_type 50..67 где template.availability in {0}      // :8397-8404
             и TechDistance(template.tech_level) == 0;               // :8393
nearest    = кандидат с минимальным TechDistance, если candidates пуст;
result     = candidates[SeededRandomIntRange(0, count - 1, seed)]
             ?? nearest ?? первый шаблон;                            // :8417-8428
TechDistance(t) = max(0, t - max_tech, min_tech - t);
```

Пробел: `WeaponInfoTemplate` (`weapon_info.hpp:52-64`) не содержит `TechLevel`.
Добавить `std::int32_t tech_level = 0;` и чтение `TechLevel` рядом с
`AverageSize` (`weapon_info.cpp:174-178`; параметр натива — `aConst.pas:2538`).

### 2.7 Стоимость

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
| 50..67 weapon | `weapon_generated_cost(weight, level, avg_size, cost_factor, owner)` | `economy.cpp:152-163` |

Все функции уже округляют до десятков (`economy.cpp:63-65`); повторно не
округлять. `GetConditionAdjustedCost` (`aItem.pas:885-890`) — износ сразу
(§5, вопрос 7) или `cost = generated`, `condition = 100` (deferred).

### 2.8 Изоляция RNG

- `World::rng_state_` (`world.hpp:151`) — спавн/бой, не трогать.
- `World::reward_rng_state_` (`world.hpp:152`) — только `RewardFactory`.
- `compute_reward_roll` чистая: `chance_roll`, `jump_hole_roll`, `draw(1,110)`,
  `draw(1,100000)`, weight/level берутся из `reward_rng_state_` в `World`.
- `preview`, `random_rewards_disabled`, артефактная проверка (`HasMatching...`,
  cargo hook) RNG не двигают (`ab_ShipAI.pas:153-197`).

## 3. Мост в `script_fun` (AddItemObject / inventory / money)

### 3.1 Размещение и CMake

Рекомендуемый вариант — отдельный таргет рядом с `srhd_game_arcade`
(`CMakeLists.txt:252-263`):

```cmake
add_library(srhd_game_arcade_reward STATIC
  src/game/arcade/economy_reward.cpp)
target_include_directories(srhd_game_arcade_reward PUBLIC include)
target_compile_features(srhd_game_arcade_reward PUBLIC cxx_std_17)
target_link_libraries(srhd_game_arcade_reward PUBLIC
  srhd_game_arcade srhd_game_config srhd_game_economy)
target_compile_options(srhd_game_arcade_reward PRIVATE -Wall -Wextra -Wpedantic)
```

Альтернатива — положить файл в `srhd_game_script_fun` (`CMakeLists.txt:283-289`),
но это смешивает ядро аркады и генератор предметов (открытый вопрос 4).

`EconomyRewardFactory` реализует §1.3:

```cpp
class EconomyRewardFactory final : public RewardFactory {
 public:
  EconomyRewardFactory(const config::EquipmentConfig& equipment,
                       std::vector<config::WeaponInfoTemplate> weapons,
                       config::HullSeriesTable hulls,
                       std::vector<std::uint32_t> artefact_types);
  // make_weapon -> SelectWeaponInfo + weapon_generated_cost
  // make_equipment -> pick_random_item_type_from_seed + *_generated_cost
  // make_artefact -> случайный item_type из artefact_types + average_item_size
  // make_hull -> select_hull_series + hull_generated_cost
};
```

`average_item_size` (`script_fun.cpp:624-664`) уже даёт размеры артефактов
10..41; для equipment/weapon он возвращает 0, поэтому мост берёт base size из
`EquipmentConfig` (`equipment_config.hpp:24-31`) и `info.average_size`.

### 3.2 DTO → `ScriptItemObject`

Запись выполняется в слайсе (`port/cpp/tools/srhd_vita_slice.cpp`), не в
`World`:

```cpp
std::uint32_t add_reward_item(ScriptFunState& fun, const RewardItem& r) {
  const ScriptItemClass cls =
      r.cls == RewardItemClass::kEquipment ? ScriptItemClass::kEquipment
    : r.cls == RewardItemClass::kWeapon    ? ScriptItemClass::kWeapon
    : r.cls == RewardItemClass::kArtefact  ? ScriptItemClass::kArtefact
    : r.cls == RewardItemClass::kHull      ? ScriptItemClass::kHull
    : ScriptItemClass::kNone;
  if (cls == ScriptItemClass::kNone) return 0;
  const std::uint32_t handle = fun.AddItemObject(cls, r.item_type, r.config_name);
  ScriptItemObject& item = *fun.ItemObjectFor(handle);
  item.weight = r.weight;
  item.level = r.level;
  item.cost = r.cost;
  item.condition_percent = r.condition_percent;
  item.owner = r.owner;
  item.custom = r.custom;             // если поле есть/добавить
  if (cls == ScriptItemClass::kHull) item.hull_points = r.weight;
  return handle;
}
```

`AddItemObject` (`script_fun.hpp:916-917`, `script_fun.cpp:3092-3102`) создаёт
запись и регистрирует handle. Заполнение повторяет
`create_generated_equipment` (`script_fun.cpp:2030-2051`): clamp уровня 1..8,
`owner`, для hull — `hull_points = weight`. `item_class_of_type`
(`script_fun.cpp:575-619`) можно не использовать, т.к. класс уже в DTO, но
он полезен как assert-проверка соответствия `item_type`.

### 3.3 Раскладка по контейнерам

Правила `AddItemToShip` (`script_fun.cpp:7278-7331`) и контейнеры
(`script_fun.hpp:525-539`):

```text
money            -> player.money += amount; player.wealth += amount;
                    (script_fun.hpp:388-389)
goods            -> ShipInfo::cargo_goods[item_type] (weight/cost)
countable        -> merge в inventory, иначе push_back
hull             -> inventory.insert(begin) + equipped_hull + equipped_flag
artefact         -> ShipInfo::artefacts.push_back
equipment/weapon -> ShipInfo::inventory.push_back
```

Лучше вынести ветки в публичный helper
`ScriptFunState::AddItemToShip(std::uint32_t ship_handle, std::uint32_t item_handle)`
и вызывать его и из builtin `AddItemToShip` (`script_fun.cpp:7278`), и из
слайса — один путь без расхождений. Money — отдельно, до вызова helper:

```cpp
for (const RewardItem& r : loop_world.take_rewards()) {
  if (r.kind == RewardKind::kMoney) {
    player->money += r.amount;
    player->wealth += r.amount;
    continue;
  }
  const std::uint32_t handle = add_reward_item(fun, r);
  if (handle != 0) fun_state.AddItemToShip(player->handle, handle);
}
```

### 3.4 Логи слайса

Сохранить существующий `arcade rewards:` (`srhd_vita_slice.cpp:2701-2705`) и
добавить рядом:

```text
arcade reward: scale <x> living <n> kind <money|equipment|weapon|artefact|hull> id <n> type <t> w <n> lvl <n> cost <n>
arcade reward: disabled|preview
arcade reward: rejected attempt <n> hook <n> wealth <n>
```

## 4. Тесты и приёмка

### 4.1 Unit-тесты чистой логики

`tests/game/arcade/reward_tests.cpp`, CMake по образцу
`CMakeLists.txt:439-442` (линк только `srhd_game_arcade`):

| # | Тест | Ожидание |
|---|---|---|
| R1 | chance: living 0/1/2/5 | `should_roll` как §2.1 |
| R2 | scale: living 0 -> `1.56*base`, 5 -> `0.26*base` | §2.2 |
| R3 | scale: jump-hole living 0 -> x3, living>0 -> x1.2 | §2.2 |
| R4 | scale: danger+approach 50 -> x0.3, 250 -> x2.0 | §2.2 |
| R5 | size/level: tech 3/8 и 1/7, 0-based fs | §2.3 |
| R6 | `random_rewards_disabled` | `should_roll=false`, RNG не двигается |
| R7 | `preview` | `make_weapon/equipment` не зовутся, RNG не двигается |
| R8 | artefact_path: jump-hole + living==0/preview + лимит kill | §2.4 |
| R9 | `compute_reward_roll` не трогает переданные `rng` | чистота функции |

### 4.2 Мост/интеграция

`tests/game/arcade/reward_bridge_tests.cpp` (линк `srhd_game_arcade_reward`
+ `srhd_game_script_fun`):

| # | Тест | Ожидание |
|---|---|---|
| B1 | `make_weapon` детерминирован по seed, `item_type` 50..67, `level` 1..8 | `aGalaxy.pas:8382` |
| B2 | `make_equipment` даёт 43..49, cost = `*_generated_cost` | §2.7 |
| B3 | `make_artefact` даёт 10..41, weight = `average_item_size` | `script_fun.cpp:624-664` |
| B4 | DTO -> `ScriptItemObject` заполняет weight/level/cost/condition/owner | §3.2 |
| B5 | hull -> `inventory[0]` + `equipped_hull`; artefact -> `artefacts`; equipment/weapon -> `inventory` | §3.3 |
| B6 | money -> `money`/`wealth` | `script_fun.hpp:388-389` |
| B7 | двойной `kill_ship` в одном тике (зона+пуля) -> одна награда | идемпотентность |
| B8 | legacy: `reward_tier` 1..3 и `roll_reward` детерминизм | `transition_tests.cpp:51-62` |
| B9 | старые `kill_ship`/`take_rewards` тесты проходят | `transition_tests.cpp:69-86` |

### 4.3 Приёмка

```bash
cmake -S port/cpp -B /tmp/srhd-a9b17-build
cmake --build /tmp/srhd-a9b17-build
ctest --test-dir /tmp/srhd-a9b17-build -R arcade --output-on-failure
```

Критерии:

- `-Wall -Wextra -Wpedantic` без новых предупреждений; ASan/UBSan чисто.
- A9b5–A9b16 не сломаны; `arcade_transition_tests` зелёный.
- В Vita-логе `srhd_vita_slice` видны новые `arcade reward:` строки.
- При `reward_factory_ == nullptr` поведение `kill_ship`/`roll_reward`
  побитово прежнее.

## 5. Открытые вопросы

1. `roll_reward` — оставить только legacy-шимом при
   `reward_factory_ == nullptr` или удалить после миграции тестов?
2. `kItem` покрывает только оборудование (43..49) или ещё артефакты; hull —
   только через `allow_hull_drop`?
3. Hull-дропы: строго выключены или включаемая опция профиля?
4. `EconomyRewardFactory`: отдельный `srhd_game_arcade_reward` или внутрь
   `srhd_game_script_fun`?
5. `danger`/`approach_danger`: брать из `ArcadeJourney::danger(zone)`
   (`journey.hpp:16`) сразу или пока нули + поля `WorldConfig`?
6. `condition_percent`/`cost`: считать износ (`GetConditionAdjustedCost`)
   сразу или `condition=100`, `cost=generated` (deferred)?
7. `SelectWeaponInfo`: добавлять `WeaponInfoTemplate::tech_level` и полную
   таблицу 50..67 или временный fallback на первый шаблон?
8. RNG для `SeededRandomFloatRange(id*...)`: дублировать helper в мосте или
   вынести в общий `core/rng`?
