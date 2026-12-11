# A9b11 — аркада: 8 сенсоров и CameraTransition

## Что сделано

- `Ship.obstacle_distances[8]/obstacle_levels[8]/next_obstacle_scan_tick`; скан раз
  в 4 тика по пеленгам `bearing+i·45`, уровни: `≤60→3, ≤120→2, ≤180→1`, иначе 0.
  Обход: при `levels[0]≥3` поворот в сторону меньшего уровня (`+100` если правее
  чище, `−100` если левее).
- `CameraTransition` (zoom-out `+20/−5`, zoom-in `+50/−10`) в `srhd_game_arcade`.
- Слайс: `arcade camera: steps 934 d 21000`.

## Спеки (параллельно)

- `docs/a9b11-gai-loader-impl-checklist.md` — `parse_gai`/`decode_gai_frame`,
  LRU/бюджет, CPU/GXM, fallback.
- `docs/a9b11-reward-resolver-impl-checklist.md` — `RewardKind/Item/Profile`,
  формулы/гейтинг, изолированный RNG, `take_rewards`.

## Тесты

`arcade_ai_tests`: 8 сенсоров, стена впереди → level[0]=3, поворот переопределён.
`arcade_transition_state_tests`: zoom-out/in достигают цели. Release и ASan —
**61/61**.

## Проверка

`arcade camera: steps 934 d 21000`; Vita3K **PASS**; VPK 1 188 574 B.

## Отложено

- GAI-спрайты, reward resolver, полный zoom/map-travel state machine.
