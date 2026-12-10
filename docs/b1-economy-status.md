# B1 — экономика: поля и бюджеты

## Что сделано

Первый срез плана `docs/economy-buy-implementation-plan.md`. Чистый модуль
`srhd_game_economy` с экономическими полями и четырьмя бюджетными функциями,
без биндингов (`Buy*` пока не портированы). Standalone: слайс/VPK не менялись,
тестов **45** (новый `economy_tests`).

## Модуль

`include/srhd/game/economy/economy.hpp`, `src/game/economy/economy.cpp`,
`tests/game/economy/economy_tests.cpp`.

- `EconomyConfig{max_ranger_wealth=3000, average_ranger_capital=3000,
  average_ranger_strength=1, best_ranger_strength=1, current_turn=0,
  war_delta_win{0,0,0}}` (`aGalaxy.pas:842-845,1069`).
- `faction_control_percent(held,total)` = `Round(held/total*100)`, `total<=0 → 0`
  (`aGalaxy.pas:8068`).
- `ranger_budget` (`aPlanet.pas:3742-3759`): при `turn<300` — `MaxRangerWealth`
  без броска; иначе `Min(AverageRangerCapital, Round(Remap(unit,0,1,0.4,0.6)*
  MaxRangerWealth))`; потолок 500000; `Round(B*0.01*MoneyPercent)`.
- `transport_budget` (`:3761-3782`): `Remap(unit,0,1,0.2,0.4)`, потолок 600000.
- `pirate_budget` (`:3785-3799`): `Remap(unit,0,1,0.3,0.5)`, потолок 800000.
- `warrior_budget` (`:3814-3852`): пиратская ветка — потолок 800000,
  remap по `Dominators+Coalition`, опциональный `WarDeltaWin[2]`, затем
  `Kind=rand(0,9)` → 1/2/3; коалиционная — потолок 900000, remap по
  `Coalition` (`*1.2..*0.7`), `WarDeltaWin[0]`, `pirate_kind=0`.
- ГСЧ перенесён точно (`next_random_unit_float`/`next_random_int_range`/
  `remap_clamped`/`delphi_round`); `seed` шагает ровно как в §2.3.

## Поля/константы в `script_fun`

- `ScriptFunState`: `economy::EconomyConfig economy`, `transport_count`,
  `ranger_count`, `days_since_last_npc_ship_spawn`.
- `PlanetInfo`: `home_ranger_count`, `home_transport_count`,
  `is_main_pirate_planet`.
- Константы: `k_ship_type_transport/warrior/tranclucator`,
  `k_transport_type_*`, `k_warrior_type_*`.
- (Счётчик `faction_control_percent(state,faction)` и сам `economy::*` —
  в B3, где появляются биндинги.)

## Проверка

`economy_tests`: дефолты; `faction_control_percent` (2/4→50, 1/3→33, 0/0→0);
для каждого бюджета — совпадение с ручным эталоном (локальная копия ГСЧ) и
число бросков; потолки 500000/600000/800000; `MoneyPercent` 0/100/200;
пиратская/коалиционная ветки `warrior_budget` (kind и бюджет). host Release и
ASan — **45/45**.

## Дальше

- **B2**: `ShipRefit` (деньги с клампом, подъём корпуса, `RefreshDerivedStats`).
- **B3**: фабрика «корабль от планеты» + `BuyPirate/BuyWarrior/BuyTransport`,
  линковка `srhd_game_economy` в `script_fun`.
- VPK/`verify_vita_run.py` не менялись.
