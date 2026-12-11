# A9b41 — аркада: рендер ship-клипов

## Что сделано

- `ship_sprite_frame(state, tick, start_tick=0, frame_ms=40, tick_ms=16)`:
  local-кадр = elapsed / ticks_per_frame; loop → `% count`, one-shot →
  клампинг на последний; результат `first_frame + local`.
- `ship_animation_tests`: idle wrap, thrust/attack offset, one-shot клампинг,
  нулевой `tick_ms`.
- Слайс: в world-блоке читает `x0.hai`, строит `HsaiVisualState` по каждому
  кораблю, берёт кадр через `HsaiFrameCache`, проецирует позицию и блитит;
  `arcade ship sprites: drawn 1 frame 35` (атакующий игрок).
- Heap не вырос: `heap_peak 6972016`.

## Проверка

Vita3K **PASS**; VPK 1 226 064 B. Release и ASan — **77/77**.

## Отложено

- Реальный размер/ориентация спрайта, корабли с разными HSAI, кэш base,
  HSAI-палитры, нормализация zv.
