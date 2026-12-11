# A9b13 — аркада: ArcadeJourney

## Что сделано

- `ArcadeJourney` — граф зон с опасностью (`kind`), `next_space(current)` (сосед с
  минимальной опасностью, tie по id), `should_enter_battle(danger, seed)` (xorshift,
  `1+r%100 <= danger`).
- Слайс: `arcade journey: next 28 battle 0`.

## Спеки (параллельно)

- `docs/a9b13-rewards-economy-impl.md` — маппинг `RewardKind` на реальные предметы
  (weapon/hull/equipment), формулы/гейтинг, `RewardFactory`, мост в script_fun.
- `docs/a9b13-gai-decode-impl.md` — `parse_gai`/`decode_gai_frame` (raw/ZL,
  origin, пустые кадры), LRU, `blit_sprite`, демо-взрыв `EXPL0_F`.

## Тесты

`arcade_journey_tests`: минимальная опасность, tie, крайние зоны, бросок боя
(0/100/детерминизм). Release и ASan — **62/62**.

## Проверка

`arcade journey: next 28 battle 0`; Vita3K **PASS**; VPK 1 188 408 B.

## Отложено

- Реальные награды/экономика, GAI-декод/спрайты, полный zoom/map-travel state
  machine, кэш карты.
