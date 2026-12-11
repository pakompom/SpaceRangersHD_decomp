# A9b12 — аркада: reward resolver

## Что сделано

- `RewardKind {kNone,kMoney,kItem,kWeapon}`, `Reward{kind,amount}`.
- `World::roll_reward(seed, living_enemies)` — изолированный xorshift: шанс 60%,
  вид 1..3, размер 1..3 (+1 при >2 врагах); детерминизм.
- `kill_ship` выдаёт одну награду за смерть врага при живом игроке
  (`reward_rng_state_`), `take_rewards()` забирает и очищает.
- Слайс: убивает врага и логирует `arcade rewards: 0 kind -1`.

## Спеки (параллельно)

- `docs/a9b12-gai-loader-impl.md` — GAI header/catalog/sequence, LRU, CPU blit,
  fallback.
- `docs/a9b12-zoom-maptravel-impl.md` — `ArcadePhase` zoom/travel, `ExitEvent`,
  `ArcadeJourney`.

## Тесты

`arcade_transition_tests`: детерминизм `roll_reward`, одинаковые дропы за убийства
по seed, очистка `take_rewards`, смерть игрока без награды. Release и ASan —
**61/61**.

## Проверка

`arcade rewards: 0 kind -1`; Vita3K **PASS**; VPK 1 187 910 B.

## Отложено

- Реальная экономика/предметы наград, GAI-спрайты, zoom/map-travel state machine,
  кэш карты.
