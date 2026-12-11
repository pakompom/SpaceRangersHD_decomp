# A9b35 — аркада: HSAI-анимация и кэш кадров

## Что сделано

- `HsaiAnimClip`/`make_hsai_anim_clip(file, frame_ms=40, tick_ms=16)` —
  равномерная анимация, ceil до тика, минимум 1; `hsai_anim_source_frame`
  (loop/once, `start_tick`), `hsai_anim_finished`.
- `HsaiFrameCache` — LRU по (ключ, индекс), лимиты count/bytes, `Stats`;
  инъектируемый `Loader`; вытеснение считает `evictions`.
- `hsai_anim_tests` / `hsai_cache_tests`: клипы/границы/start_tick,
  hits/misses/evictions, capacity, повторная загрузка, отсутствие loader.
- Слайс: `arcade hsai anim: f0 0 f4 1 loop 4 once 4`,
  `arcade hsai cache: hits 1 misses 1` (реальный x0.hai).
- Velf-пад `kSceModuleDataGap` увеличен до 0x2000 (рост бинаря).

## Проверка

Vita3K **PASS**; VPK 1 219 089 B. Release и ASan — **75/75**.

## Отложено

- HSAI-палитры из отдельных файлов, ship-анимации по состояниям,
  opt-in compose, z-buffer/Gouraud.
