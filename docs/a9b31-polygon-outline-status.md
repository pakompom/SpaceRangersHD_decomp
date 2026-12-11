# A9b31 — аркада: обводка полигонов

## Что сделано

- `MapRasterOptions::include_polygon_outlines`: после заливки треугольник
  обводится тремя рёбрами цветом `color_offsets[0]`, затемнённым 3/5.
- `MapRasterStats`: `polygon_outlines`/`outline_pixels`; пиксели обводки не
  смешиваются с линиями и заливкой (`line` → `put` → `--stats.pixels`).
- Вырожденные треугольники (`edge == 0`) не обводятся (3938 из 4319).
- `map_raster_tests`: флаг off/on, счётчики, затемнённый цвет, изоляция от lines.
- Слайс: `arcade raster outlines: 3938 pixels 53149`.

## Проверка

Vita3K **PASS**; VPK 1 205 877 B. Release и ASan — **72/72**.

## Отложено

- Сортировка полигонов по глубине (painter) — нужен zv из проекции;
  Gouraud/текстуры; HSAI; compose с base.
