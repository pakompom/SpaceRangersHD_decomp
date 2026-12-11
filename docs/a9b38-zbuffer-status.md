# A9b38 — аркада: per-pixel z-buffer

## Что сделано

- `MapRasterOptions::depth_test` + перегрузка
  `rasterize_map(…, std::vector<float>& depth)`: буфер `width*height` хранит
  `1/zv` (больше = ближе), очищается в 0 в начале.
- `fill_triangle_depth`: перспективно-корректная интерполяция `1/z` по
  барицентрикам (`w_i / area`), сравнение с epsilon `1e-12`; ближний
  пиксель проходит, дальний отклоняется.
- `MapRasterStats::depth_tests/depth_rejected`; painter-сортировка
  сохранена (информативный overdraw, порядок не влияет на результат).
- `map_raster_tests`: два компланарных треугольника — второй отклоняется,
  первый цвет остаётся; без `depth_test` считает только painter.
- Слайс: `arcade raster depth: tests 36218 rejected 3726 bytes 2088960`;
  перекрытия перестали перекрываться повторно (`polygon_pixels` 36218→32492).

## Проверка

Vita3K **PASS**; VPK 1 224 775 B. Release и ASan — **77/77**.
`heap_peak` не вырос (буфер живёт внутри rebuild).

## Отложено

- Depth для линий, наклон/нормализация `zv`, кэш base, HSAI-палитры,
  привязка состояний к миру.
