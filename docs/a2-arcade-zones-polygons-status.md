# A2 — аркада: зоны, ссылки, полигоны

## Что сделано

Расширен `parse_arcade_map` (по `docs/a2-arcade-zones-design.md` и
`docs/a2-arcade-polygons-render-design.md`):

- Зоны: `count`, затем для каждой `f32 lon/polar/radius`, `i32 kind`,
  UTF-16LE NUL-строка имени, `i32 BarrierHealth/GravityStrength/DamagePerTick`,
  `u32 BonusFlags`, `i32 BonusRespawnClass`.
- Ссылки зон: `count` + по 3×`i32` (`first/last/barrier_link_mode`).
- Полигоны: `count` + 28 байт (material + 3×(`point_index`, `color_offset`)).
  Индексы валидируются.

Слайс: `arcade map: version 1 points 13097 lines 4844 zones 118 links 80 polys
10441` (совпадает с разбором `2Stars`).

## Спеки

- `docs/a2-arcade-zones-design.md` — точный байтовый порядок зон/ссылок.
- `docs/a2-arcade-polygons-render-design.md` — полигоны, `.opt` (ZL01+zlib),
  проекция сферы (перспектива `D=2300`, `fov=88°`; ортографический fallback),
  план рендера/куллинга.

## Тесты

`arcade_map_tests` расширены: зона (поля/имя/флаги), ссылка, полигон; отказ на
плохом вводе. Release и ASan — **53/53**.

## Слайс и проверка

Vita3K: **PASS**, 60 кадров, `heap_peak` 6 972 016 B; VPK 1 167 538 B.

## Дальше (A3)

- Рендер карты: проекция точек, линии/полигоны, цвета из буфера (Bresenham/заливка).
- `.opt`-видимость; затем корабли/физика/игровой цикл аркады.
