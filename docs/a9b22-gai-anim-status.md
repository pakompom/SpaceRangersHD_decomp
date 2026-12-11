# A9b22 — аркада: анимация GAI

## Что сделано

- `GaiAnimClip` (`source_frames/delay_ticks/total_ticks`) из `GaiSequence`;
  `ceil(delay_ms/tick_ms)`, min 1; пустая последовательность — 50 мс.
- `gai_anim_source_frame` (loop/once, `start_tick`, отрицательный elapsed → первый)
  и `gai_anim_finished`.
- `gai_anim_tests`: ceil/сумма, границы кадров, loop/once, пустая последовательность.
- Слайс: `arcade anim: f0 0 f7 1 f11 2 loop 5 once 5`.

## Спеки (параллельно)

- `docs/a9b22-map-cache-code-final.md` — финальный план `ArcadeMapCache`.
- `docs/a9b22-reward-delivery-plan.md` — `RewardItem`→`ScriptItemObject`, выдача.

## Проверка

`arcade anim: f0 0 f7 1 f11 2 loop 5 once 5`; Vita3K **PASS**; VPK 1 201 371 B.
Release и ASan — **67/67**.

## Отложено

- Привязка клипов к кораблям/эффектам, кэш карты, реальная выдача наград.
