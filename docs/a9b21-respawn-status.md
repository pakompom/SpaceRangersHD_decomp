# A9b21 — аркада: respawn нового боя

## Что сделано

- `World::respawn(seed)` очищает `ships_/projectiles_/pending_rewards_`, сбрасывает
  `tick_/phase_/exit_reason_` и переселяет на сохранённых зонах с новым seed.
- `ArcadeSession::set_respawn_seed`; в `kMapTravel` после `next_space` вызывается
  `respawn(seed + space)` до `kZoomIn`.
- `session_tests`: сброс фазы/тика/кораблей/причины выхода.
- Слайс: `arcade respawn: ships 4 phase 0 projectiles 0`.

## Спеки (параллельно)

- `docs/a9b21-map-cache-slice.md` — порядок правок слайса под `ArcadeMapCache`.
- `docs/a9b21-gai-animation-plan.md` — `gai_anim` clip/sequence по тикам.

## Проверка

`arcade respawn: ships 4 phase 0 projectiles 0`; Vita3K **PASS**; VPK 1 200 116 B.
Release и ASan — **66/66**.

## Отложено

- Кэш карты, реальная выдача наград в инвентарь/деньги, анимация GAI.
