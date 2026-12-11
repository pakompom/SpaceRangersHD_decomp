# A9b44 — аркада: поворот спрайта

## Что сделано

- `blit_sprite_rotated(dst, src, cx, cy, scale, angle_deg, alpha=1)`:
  обратное вращение вокруг центра (экранные оси, положительный угол —
  по часовой), nearest, alpha-composite, клип; bounding-reach по
  повёрнутым полуосям.
- `font_tests`: нулевой угол == `blit_sprite` в том же центре, 180°
  переносит угол, пиксели непрозрачны.
- Слайс крутит ship-спрайт по `ship.state.bearing` (0°/360° нормализация):
  `arcade sprite rotation: 0`.

## Проверка

Vita3K **PASS**; VPK 1 229 281 B. Release и ASan — **78/78**.

## Отложено

- Ориентация по курсу движения (velocity) вместо bearing, HSAI-палитры,
  нормализация zv, data-driven масштаб.
