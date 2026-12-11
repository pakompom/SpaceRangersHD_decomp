# A9b16 — аркада: CPU blit спрайта

## Что сделано

- `ui::blit_sprite(dst, src, x, y, scale, alpha)` — nearest-scale, clip и
  src-over alpha-композит BGRA.
- Слайс декодирует `EXPL0_F` кадр 1 и кладёт его на MAP-кадр (scale 3);
  лог `arcade blit: 6 x 8`.
- `font_tests`: alpha-композит (красный канал ~128 при alpha 128) и клиппинг.

## Спеки (параллельно)

- `docs/a9b16-gai-origin-compose-plan.md` — bounds кадра из GI-заголовка,
  `origin = frame.bounds − gai.bounds`, `GaiFrameImage`.
- `docs/a9b16-zoom-maptravel-final-plan.md` — `ArcadeSession` (zoom→travel→zoom),
  `ExitEvent`, journey hand-off.

## Проверка

`arcade blit: 6 x 8`; Vita3K **PASS**; VPK 1 194 525 B. Release и ASan —
**63/63**.

## Отложено

- Origin из GI-bounds, LRU-кэш кадров, полный zoom/map-travel state machine,
  реальные награды, кэш карты.
