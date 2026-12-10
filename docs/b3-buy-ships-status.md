# B3 — BuyPirate / BuyTransport / BuyWarrior

## Что сделано

Третий срез экономики (`docs/economy-buy-implementation-plan.md`), скелетно.
Биндинги `BuyPirate/BuyTransport/BuyWarrior` портированы с точной экономикой и
идентичностью; экипировка/серии корпусов/производные статы ждут загрузчиков
`Main.dat` (задокументированное расхождение). Слайс упражняет создателей, VPK/
verify обновлены. `ShipRefit` (B2) и три `Buy*` убрали 4 имени из missing
(33 → **29**).

## Фабрика

`create_buy_ship` (в `script_fun.cpp`): `AddShip`, затем `type_id`, `owner`,
`pilot_race`, `money` = бюджет, `star`/`planet`/`home_planet` от планеты,
`creation_turn`. Экипировка не создаётся (скелет), документировано.

## Биндинги

- **BuyPirate(planet[, money_percent])** (`aScriptFun.pas:4425`): `nil`-планета →
  0 без изменения RNG; временно снимается `is_main_pirate_planet` и
  восстанавливается; бюджет `economy::pirate_budget` (шагает
  `planet->random_state`); `stPirate`, `PirateType=0`; owner `oiPirate` для
  пиратской планеты, иначе раса; ранги от игрока (кламп 3); счётчик
  `pirate_clan_count`/`pirate_count`.
- **BuyTransport(planet[, kind[, money_percent]])**: kind `0→ttTransport`,
  `1→ttLiner`, `2→ttDiplomat`, иначе `ttTransport` (случайный подтип при kind 0
  сведён к транспорту); бюджет `economy::transport_budget`; `stTransport`;
  `transport_count`/`home_transport_count`.
- **BuyWarrior(planet[, money_percent])**: пиратская ветка (`owner=oiPirate`) —
  `stPirate`, `PirateType` из `warrior_budget` (1..3), owner пират,
  `pirate_clan_count`; коалиционная — `stWarrior`, `WarriorType=wtRegular`, owner
  = раса планеты. Доли фракций считаются по `StarInfo` (custom_faction
  исключается).

## Слайс и проверка

Блок `running buy ship creators`: планета (owner human, race 2, seed 1234),
затем `BuyPirate/BuyTransport(planet,1)/BuyWarrior`; лог
`buy ships: pirate type 3 ptype 0 transport type 2 ttype 1 warrior type 4
wtype 0`. `verify_vita_run.py` пинует строку. Vita3K: **PASS**, 60 кадров,
frame p50/p95 16 657/16 912 мкс, `heap_peak` 6 953 392 B; VPK 1 092 870 B.

## Тесты

`test_buy_ship_builtins` (host): бюджет из `economy::*` для пирата/транспорта/
воина (сверится с ручным seed); тип/подтип/владелец/раса/star/planet;
`planet->random_state` шагает ровно на бюджет; `nil` → 0 и без шага; счётчики;
kind-маппинг транспорта; `MoneyPercent` 200 удваивает; пиратская/коалиционная
ветки воина. Release и ASan — **45/45**.

## Дальше / отложено

- **B4**: `BuyRanger` (карьера/навыки/квесты).
- `BuyBigWarrior`/флагман и реальная экипировка (`BuyEquipmentAtLocation`,
  серии корпусов, цены/слоты) — после загрузчиков `Main.dat`.
- `TrainSkillsAutomatically`/`RefreshDerivedStats` — no-op.
