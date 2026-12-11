# A9b48 — аркада: спрайты демо-мира

## Что сделано

- В блок `loop_world` (4 корабля, 100 тиков) добавлен рендер ship-спрайтов:
  состояние по каждому кораблю, кадр через отдельный `HsaiFrameCache`,
  проекция с глубиной, масштаб `sprite_scale_for_depth`, поворот
  `relative_sprite_angle(travel, screen_up)`, блит `blit_sprite_rotated`.
- Видимых кораблей после куллинга — 1 (остальные за полушарием):
  `arcade ship sprites demo: drawn 1 frame 17` (thrust).
- Heap не вырос (`heap_peak 6972016`).

## Проверка

Vita3K **PASS**; VPK 1 229 980 B. Release и ASan — **78/78**.

## Отложено

- Кэш HSAI по пакету/ассету между блоками, depth для спрайтов, HSAI-палитры,
  нормализация zv.
