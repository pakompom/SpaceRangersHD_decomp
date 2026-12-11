# A9b22 — выдача аркадных наград: план кода

Read-only планирование. Меняется только этот файл; `port/cpp`, тесты и другие
docs не трогаются. Основание: `docs/a9b19-reward-status.md` и текущее дерево.

## 1. Точки опоры

- DTO и фабрика: `port/cpp/include/srhd/game/arcade/reward.hpp:7-38`,
  `port/cpp/src/game/arcade/reward.cpp:14-40`.
- Legacy-очередь: `world.hpp:40-42,125-126,156`, `world.cpp:348-397`.
- Предметы: `script_fun.hpp:292-372`, `AddItemObject` —
  `script_fun.hpp:916`, `script_fun.cpp:3092-3102`.
- Корабль/деньги/инвентарь: `script_fun.hpp:388-389,537`, `player_ship` —
  `script_fun.hpp:752`.
- Семантика вложения: `AddItemToShip` — `script_fun.cpp:7272-7331`.
- Слайс/логи: `port/cpp/tools/srhd_vita_slice.cpp:2680-2696,2737-2743`.

Слои: `srhd_game_arcade` не линкует `script_fun`; мост выдачи делать отдельным
таргетом/файлом, линкуя оба.

## 2. Маппинг `RewardItem` → `ScriptItemObject`

1. Добавить в `RewardItem` поле `std::uint32_t item_type = 0;` (TItemType).
2. `SimpleRewardFactory::make` заполняет `item_type` детерминированно:
   - `kMoney` → `item_type=0`, объект не создаётся;
   - `kItem` → `ScriptItemClass::kEquipment`, `item_type = 43..49`;
   - `kWeapon` → `ScriptItemClass::kWeapon`, `item_type = 50..67`;
   - `kHull` → `ScriptItemClass::kHull`, `item_type = 42` (фабрика пока не
     бросает hull, маппинг поддержать заранее).
3. Функция `make_script_item(state, item)`:
   - `handle = state.AddItemObject(cls, item.item_type, name)`;
   - `ScriptItemObject& o = *state.ItemObjectFor(handle)`;
   - `o.weight = item.size` (для hull также `hull_points`), `o.level =
     item.level`, `o.cost = item.cost`, `o.owner = state.player_race`;
   - вернуть `handle`.
4. Не смешивать `RewardItemClass` и `ScriptItemClass`: маппинг только в мосте,
   аркада остаётся без include `script_fun`.

## 3. Выдача в инвентарь/деньги

1. Вынести тело `AddItemToShip` (`script_fun.cpp:7278-7331`) в helper
   `append_item_to_ship(ScriptFunState&, ShipInfo&, std::uint32_t handle)`;
   builtin только парсит аргументы и вызывает helper.
2. Новый мост `include/srhd/game/arcade/reward_delivery.hpp` +
   `src/game/arcade/reward_delivery.cpp` (таргет
   `srhd_game_arcade_reward_bridge`, линк `srhd_game_arcade` +
   `srhd_game_script_fun`):
   ```cpp
   struct DeliveryResult {
     bool ok = false;
     bool money = false;
     std::uint32_t handle = 0;
     int amount = 0;
   };
   DeliveryResult deliver_reward(script_fun::ScriptFunState& state,
                                 std::uint32_t ship_handle,
                                 const arcade::RewardItem& item);
   ```
3. `kMoney`: `ship.money += item.amount`, объект не создаётся.
4. Остальные классы: `make_script_item` + `append_item_to_ship`.
5. `ship_handle == 0` или неизвестный корабль — `ok=false`, без throw; решение
   логируется хостом.

## 4. Интеграция с `World`

1. Убрать локальный `struct Reward` из `world.hpp:40-42`; подключить
   `reward.hpp` и `using Reward = RewardItem;` (первые поля `kind, amount`
   сохраняют старую агрегатную инициализацию).
2. `pending_rewards_` → `std::vector<RewardItem>`, `take_rewards()` возвращает
   `std::vector<RewardItem>`.
3. `kill_ship` вместо `roll_reward` вызывает `SimpleRewardFactory::make` с
   `RewardInput{living=hostiles_alive(0), danger=60, max_size=5,
   max_level=5}`; RNG — только `reward_rng_state_` (один xorshift-шаг на
   убийство, как сейчас `world.cpp:390-393`).
4. `roll_reward` оставить тонкой совместимой обёрткой над фабрикой либо
   удалить после правки `transition_tests`; вызывать её из `kill_ship` больше
   не обязательно.
5. `respawn` (`world.cpp:238`) уже чистит `pending_rewards_` — поведение
   сохранить.

## 5. Логи (`srhd_vita_slice.cpp`)

- Расширить `arcade reward:`: добавить `type=%u`, `kind=%d`, `amount`.
- `arcade rewards:` — по одной строке на drop:
  `arcade drop: kind class type size level cost amount`.
- После выдачи:
  `arcade deliver: ship money handle kind type amount ok`;
  отдельно `arcade deliver: no player ship`.
- Ошибки `AddItemObject`/class/type — `arcade deliver: reject ...`.

## 6. Тесты

- `arcade_reward_tests`: детерминизм сохранить; добавить проверки
  `item_type` в диапазоне класса, money → `item_type==0`, size/level/cost без
  изменений.
- `arcade_transition_tests`: `Reward` → `RewardItem`; проверять `kind`,
  `item_class`, `size`, `level`; `take_rewards` по-прежнему очищает очередь.
- Новый `arcade_reward_delivery_tests` (линк моста): money увеличивает
  `ShipInfo::money`; equipment/weapon/hull попадают в `inventory` (hull — в
  слот 0 и `equipped_hull`), поля `weight/level/cost` выставлены;
  `ship_handle=0` не меняет состояние.
- `script_fun_tests`: после рефакторинга `AddItemToShip` старые проверки
  (`:2343-2360,2516-2550,2913-2963`) должны пройти без изменения ожиданий.
- Прогон: Release и ASan, `ctest -R
  'arcade_reward|arcade_transition|script_fun'`; слайс — Vita3K PASS.

## 7. Открытые вопросы

1. Где держать мост: отдельный `srhd_game_arcade_reward_bridge` или только
   внутри `srhd_vita_slice.cpp`?
2. Диапазоны `item_type` — временный стенд-ин до реальных генераторов?
   Включать ли `kCustomWeapon`/артефакты сразу?
3. Выдавать всегда в `ScriptFunState::player_ship` или передавать handle
   корабля из хоста (важно для наград не игроку)?
4. `kMoney` — только `ShipInfo::money`, или синхронно `wealth`?
5. Нужна ли побитовая совместимость старых дропов (`roll_reward`) или можно
   менять последовательность RNG/тесты?
6. Откуда брать `danger`: пока константа 60, или хост передаёт
   `ArcadeJourney::danger(zone)` в `World`?
7. `kHull` сейчас недостижим из `SimpleRewardFactory` — включать его в бросок
   или оставить только маппинг?
