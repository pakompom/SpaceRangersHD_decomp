# A9b28 — аркада: заливка треугольников (план)

Планировочный документ (read-only). `port/cpp` и существующие документы не
менялись; создан только этот файл. Основание — HEAD `7f422ed` (A9b27),
`docs/a9b26-map-raster-plan.md`, `docs/a9b27-map-raster-status.md` (заливка в
«Отложено»), `docs/a2-arcade-polygons-render-design.md` §4.4.

Текущий факт: `map_raster.cpp` рисует только stop-линии; `options.include_polygons`
(`map_raster.hpp:11`) объявлен, но нигде не читается. Полигоны рисуются лишь
контурами в старом A4-срезе (`srhd_vita_slice.cpp:2481-2504`). Цель — заливать
треугольники `ArcadePolygon` (`map.hpp:47-51`) в `rasterize_map`, детерминированно,
с clipping и статистикой, без GXM/UI.

## 1. Точка входа и проходы

Расширить `rasterize_map` (`map_raster.cpp:70-102`) порядком:

1. фон не трогаем (его заливает вызывающий/кэш);
2. если `options.include_polygons` — проход заливки треугольников;
3. затем существующий проход линий (stop-линии остаются поверх заливки);
4. обводку полигонов добавить вторым проходом после заливки (тонкая, 1 px,
   тем же `line`), чтобы границы материала были видны.

Проверки полигона до доступа: `polygon.points[i]` в `[0, map.points.size())`;
`polygon.color_offsets[0]` валиден через `color_at` (fallback уже есть,
`map_raster.cpp:16-27`). Битый полигон — пропуск, не падение.

```cpp
if (options.include_polygons) {
  for (const ArcadePolygon& poly : map.polygons) {
    // 1) индексы в границах
    // 2) project_point для 3 углов (radius точки или options.radius)
    // 3) culling -> fill_triangle
  }
}
```

## 2. Проекция и culling

Для каждого угла — `project_point(camera, lon, polar, radius, sx, sy)`
(`camera.cpp:39-63`), радиус берётся как у линий (`map_raster.cpp:85-86`).
Куллинг:

- **полусфера/near-far:** если хотя бы один угол не проецируется — весь
  треугольник отбросить (A4-паритет, без частичного клипа); считать
  `culled_polygons`.
- **экранный bbox:** после `lround` clamp bbox к `[0,w-1]×[0,h-1]`; если
  пустой — `culled_polygons` (offscreen).
- **вырожденность:** `area2 = cross(p1-p0, p2-p0)`; `|area2| < 1` (в
  целочисленных пикселях) — пропуск, `degenerate_polygons`.
- **ориентация (backface):** по умолчанию не отсекать (поверхность-оболочка,
  углы на реальных картах могут быть в любой намотке). Заливка знако-независима
  (см. §3). Опциональный флаг `cull_backfaces` — по знаку `area2`; добавить
  только после подтверждения намотки на `2Stars.map`.
- **порядок:** сначала file order (паритет A4). Если на реальных картах видны
  наложения — stable sort видимых треугольников по среднему `zv`
  (дальние первыми, painter); z-buffer не вводить.

## 3. Алгоритм заливки (edge-function)

Взвешенный по площади/полуплоскостям растеризатор без деления на интерполяцию:

```cpp
struct Vtx { int x, y; double depth; };
void fill_triangle(Image& dst, Vtx a, Vtx b, Vtx c,
                   const Color& color, MapRasterStats& stats) {
  const long area = edge(a, b, c);          // (b.x-a.x)*(c.y-a.y)-...
  if (area == 0) return;                    // защита от деления
  const int minx = max(0, min3(a.x,b.x,c.x));
  const int maxx = min(w-1, max3(...));
  const int miny = max(0, min3(a.y,b.y,c.y));
  const int maxy = min(h-1, max3(...));
  for (int y = miny; y <= maxy; ++y)
    for (int x = minx; x <= maxx; ++x) {
      const long w0 = edge(b, c, {x,y});
      const long w1 = edge(c, a, {x,y});
      const long w2 = edge(a, b, {x,y});
      if ((w0|w1|w2) >= 0 || (w0|w1|w2) <= 0)   // обе намотки
        put(dst, x, y, color, stats);           // put уже клипует/считает
    }
}
```

- `edge` — целочисленный cross в 64-бит (`long long`), чтобы bbox 960×544 не
  переполнял.
- Условие «все ≥0 или все ≤0» делает заливку независимой от намотки; на
  общих рёбрах соседние треугольники могут писать пиксель дважды — это
  допустимо (цвет непрозрачный), но `stats.pixels` считать только по факту
  записи.
- `put` (`map_raster.cpp:29-43`) переиспользуется: он уже проверяет границы,
  пишет BGRA и инкрементит `stats.pixels`.
- Оптимизация (не обязательна в MVP): инкрементальные `w += dW` по строкам;
  bbox + edge-function достаточно для 10 441 треугольника.

## 4. Цвета

- Плоский цвет из `color_offsets[0]` (как A4 и `a2` §4.4): `color_at(map,
  offset)` → запись `b,g,r,255`.
- Индексы углов `color_offsets[1..2]` в MVP игнорируются; пер-вершинная
  интерполяция (Gouraud) и `AdvanceMapColors` — отложены.
- При невалидном offset — существующий fallback `{255,255,255,255}` (A4
  использовал `{200,220,120,255}`; при желании выровнять fallback отдельно).
- Обводка полигона — тем же цветом, что заливка, поверх (или на 1 тон темнее).

## 5. Статистика

Расширить `MapRasterStats` (`map_raster.hpp:14-18`), сохранив старые поля:

```cpp
struct MapRasterStats {
  int segments = 0;            // как сейчас: нарисованные линии
  int culled = 0;              // как сейчас: линии за полусферой
  int pixels = 0;              // все записанные пиксели (линии + заливка)
  int polygons = 0;            // залито треугольников
  int polygon_outlines = 0;    // обведено (если включено)
  int culled_polygons = 0;     // полусфера / near-far / offscreen
  int degenerate_polygons = 0; // |area| == 0
};
```

Лог в срезе (`srhd_vita_slice.cpp:2767`): добавить
`polys <filled>/<culled> deg <n>`; строка `arcade raster:` остаётся
совместимой для acceptance A9b27.

## 6. Тесты (`map_raster_tests.cpp`)

Добавить в существующий файл (без новой цели CMake):

1. **Заливка площади:** треугольник вокруг центра на 64×64 — центральный
   пиксель непрозрачен, `stats.polygons == 1`, `stats.pixels` ≈ площади;
   вне треугольника — прозрачен.
2. **Обе намотки:** поменять порядок вершин (CW/CCW) — обе заливают одинаково.
3. **Куллинг:** угол в задней полусфере (`longitude=180`) — `polygons == 0`,
   `culled_polygons == 1`, пикселей нет.
4. **Экранный клип:** треугольник, выходящий за кадр, не пишет за границы
   (проверка под ASan), bbox усечён.
5. **Вырожденность:** три коллинеарные/совпадающие точки — `polygons == 0`,
   `degenerate_polygons == 1`, без деления на ноль.
6. **Флаг:** `include_polygons=false` — полигоны не заливаются;
   `true` — заливаются; линии рисуются в обоих случаях.
7. **Цвет:** `color_buffer {r,g,b,a}` на `color_offsets[0]` даёт в памяти
   `b,g,r,255`; неверный offset — fallback, без падения.
8. **Битые индексы:** `points[i]` вне диапазона — пропуск, без падения.
9. **Детерминизм:** два прогона на одинаковых входах — идентичные `pixels`.
10. **Регрессия:** тесты линий (`draws_front_lines`, `culls_hidden_lines`,
    `uses_colour_buffer`) остаются зелёными; `-Wall -Wextra -Wpedantic`,
    ASan/UBSan чисто.

Проверки:

```sh
cmake -S port/cpp -B /tmp/srhd-a9b28-build
cmake --build /tmp/srhd-a9b28-build
ctest --test-dir /tmp/srhd-a9b28-build -R arcade --output-on-failure
```

## 7. Порядок работ

1. `MapRasterStats` + `fill_triangle` (edge-function, 64-бит, bbox-clip).
2. Проход полигонов в `rasterize_map` под `include_polygons` + обводка.
3. Тесты 1–9; ASan/UBSan.
4. Срез: лог `polys`; прогон `2Stars.map` (10 441 полигон), бюджет кадра.
5. Обновить status-документ A9b28; заливка уходит из «Отложено» A9b27.

## 8. Открытые вопросы

1. **Намотка/backface:** заливать обе стороны (план) или ввести
   `cull_backfaces` по знаку площади после проверки на реальных картах?
2. **Порядок и перекрытия:** file order достаточно или нужен painter-sort по
   среднему `zv`; когда (и нужен ли) z-buffer?
3. **Цвет:** плоский из `color_offsets[0]` (план) или сразу интерполировать
   `color_offsets[0..2]` по барицентрике?
4. **Обводка:** рисовать контур поверх заливки всегда, только при заливке или
   сделать опцией (`MapRasterOptions`)?
5. **Частичный клип:** отбрасывать весь треугольник при одном невидимом угле
   (A4-паритет) или клиповать ребра к near/экрану, чтобы не терять крупные
   приграничные полигоны?
6. **`.opt`-видимость:** игнорировать (как сейчас) или фильтровать полигоны по
   выбранной ячейке `ArcadeVisibility` до заливки?
