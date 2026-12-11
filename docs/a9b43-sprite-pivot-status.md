# A9b43 — аркада: центрирование спрайта

## Что сделано

- `centered_sprite(anchor_x, anchor_y, width, height, scale=1)` →
  `SpritePlacement`: top-left = anchor − floor(размер·scale/2); отрицательный
  масштаб клампится в 0.
- `ship_animation_tests`: центр 128×64, масштаб ×2, нулевой спрайт, отрицательный
  масштаб, нечётный размер (floor).
- Слайс блитит ship-спрайт по центру точки проекции вместо top-left;
  `arcade ship sprites: drawn 1 frame 35`, `arcade sprite pivot: -64 -64`.

## Проверка

Vita3K **PASS**; VPK 1 228 103 B. Release и ASan — **78/78**.

## Отложено

- Ориентация по bearing, реальный масштаб из данных, HSAI-палитры,
  нормализация zv.
