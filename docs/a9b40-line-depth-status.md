# A9b40 — аркада: depth-тест линий

## Что сделано

- `MapRasterOptions::depth_test_lines` (только при `depth_test`):
  `line_depth` идёт по Брезенхему, интерполирует `1/z` между концами
  (`t = step / steps`), сравнивает с буфером (epsilon `1e-12`), при
  прохождении обновляет буфер и пишет пиксель.
- `MapRasterStats::line_depth_rejected`; линии проецируются через
  `project_point_depth`, порядок (полигоны → линии) не меняется.
- `map_raster_tests`: линия за ближним треугольником — по умолчанию
  рисуется, с флагом часть пикселей отклоняется и `pixels` меньше.
- Слайс: `arcade raster line depth: rejected 1194`, линий 7023→5829;
  depth полигонов не изменился.

## Проверка

Vita3K **PASS**; VPK 1 225 050 B. Release и ASan — **77/77**.

## Отложено

- Рендер ship-клипов, кэш base, HSAI-палитры, нормализация zv.
