# A2 — аркада: зоны, полигоны, `.opt` и 2D-проекция

Проектный документ (read-only исследование; код порта не менялся). Задача —
зафиксировать точный байтовый формат секций `.map` после зон, формат `.opt`
(видимость полигонов) и дать простую, проверяемую 2D-проекцию для CPU-рендера
карты. Новый файл — только этот документ.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source`; ссылки на порт —
`port/cpp`. Формат дополнительно проверен на реальных `DATA/ABMap/*.map` и
`*.opt` из `DATA/arcade.pkg` (см. таблицы ниже).

## 0. Что уже есть в порту

`parse_arcade_map` (`port/cpp/src/game/arcade/map.cpp:48-109`) читает только
начало файла: magic `0x6D776261`, версию, `SphereRadius`, цвет-буфер, точки и
стоп-линии; на этом парсер останавливается. Структуры —
`port/cpp/include/srhd/game/arcade/map.hpp:8-37`. Секции зон, полигонов и `.opt`
в A1 сознательно отложены (`docs/a1-arcade-map-status.md`).

Порядок секций в `TfAB.LoadMap` жёсткий:

```
header → color buffer → ab_StopLine_Load → ab_Zone_Load → ab_Polygon_Load
```

`source/arcade/ab_MainForm.pas:1607-1616`. `.opt` читается отдельно, только если
`LoadPolygons = True`: для loose-файла это `Path + '.opt'`
(`ab_MainForm.pas:1670-1677`), для ресурса — кэш-ключ `Path + '_'`
(`ab_MainForm.pas:1647-1650`). В обоих случаях буфер сначала разжимается
`ExpandZlibPayloadInPlace`, затем вызывается `ab_Polygon_LoadVisibility`.

## 1. Секции `.map` после стоп-линий

### 1.1 Зоны

После `ab_StopLine_Load` идёт `ab_Zone_Load` (`ab_Zone.pas:418-453`). Все числа
little-endian; `int32` — знаковый 32-бит, `uint32` — беззнаковый, `f32` —
IEEE-754 single.

| Поле | Тип | Байт | Источник |
|---|---:|---:|---|
| `zone_count` | int32 | 4 | `ab_Zone.pas:427` |
| зона[0..zone_count-1] | — | переменно | `ab_Zone.pas:429-442` |
| `link_count` | int32 | 4 | `ab_Zone.pas:443` |
| связь[0..link_count-1] | — | 12 | `ab_Zone.pas:445-450` |

Зона (`ab_Zone.pas:431-441`):

| Поле | Тип | Байт |
|---|---:|---:|
| `Longitude` | f32 | 4 |
| `PolarAngle` | f32 | 4 |
| `RadiusDegrees` | f32 | 4 |
| `Kind` | int32 | 4 |
| `Name` | UTF-16LE, NUL-терминированная | `2*len + 2` |
| `BarrierHealth` | int32 | 4 |
| `GravityStrength` | int32 | 4 |
| `DamagePerTick` | int32 | 4 |
| `BonusFlags` | uint32 | 4 |
| `BonusRespawnClass` | int32 | 4 |

Строка имени **не имеет префикса длины**: `TBufEC.ReadWideString`
(`EC_Buf.pas:796-815`) сначала сканирует UTF-16LE до первого `0x0000`
(`GetWideStringLengthAt`, `EC_Buf.pas:622-645`), затем `ReadWideStringToBuffer`
(`EC_Buf.pas:431-450`) копирует символы вместе с терминатором. Пустое имя —
ровно 2 байта `00 00`.

Зона памяти (`TabZone`, `ab_Zone.pas:12-34`) и связь (`TabZoneLink`,
`ab_Zone.pas:37-46`) содержат ещё рантайм-поля; в файл они не пишутся.

Связь (`ab_Zone.pas:447-450`): `int32 First`, `int32 Last`,
`int32 BarrierLinkMode` — индексы в массив зон в порядке файла.

### 1.2 Полигоны

`ab_Polygon_Load` (`ab_Polygon.pas:307-334`) — последняя секция `.map`:

| Поле | Тип | Байт | Источник |
|---|---:|---:|---|
| `polygon_count` | int32 | 4 | `ab_Polygon.pas:314` |
| полигон[0..polygon_count-1] | — | 28 | `ab_Polygon.pas:318-332` |

Полигон:

| Поле | Тип | Байт | Источник |
|---|---:|---:|---|
| `MapValue30` | int32 | 4 | `ab_Polygon.pas:325` |
| `Vertices[0]` | int32 point, int32 color | 8 | `ab_Polygon.pas:326-329` |
| `Vertices[1]` | int32 point, int32 color | 8 | `ab_Polygon.pas:326-329` |
| `Vertices[2]` | int32 point, int32 color | 8 | `ab_Polygon.pas:326-329` |

Итого `4 + count*28` байт. Если `count < 1`, процедура выходит
(`ab_Polygon.pas:315`); после неё в корректном файле байт не остаётся.

Важно:

- `point` — **индекс в `StopPointIndex`**, то есть порядковый номер точки в
  секции стоп-точек (0..N-1), а не смещение и не координата
  (`ab_Polygon.pas:328`; индекс строится в `ab_StopLine.pas:195-213`).
- `color` — **смещение в `ArcadeMapColorBuffer`**, а не значение цвета
  (`ab_Polygon.pas:329`; та же схема у линий — `ab_StopLine.pas:636-637`).
  Чтение выполняется как `PCardinal(Data + offset)^` при отрисовке
  (`ab_Polygon.pas:294-301`).
- `TabPolygon` в памяти имеет размер `0x34` и поля `Prev/Next`
  (`ab_Polygon.pas:17-22`) — это не формат файла.
- `MapValue30` в отрисовке не используется; на реальных картах он эмпирически
  совпадает с номером материала/группы (см. §3.4).

### 1.3 Проверка на реальных данных

Проверены 8 карт из `DATA/arcade.pkg`; для всех выполняется
`остаток_после_зон == polygon_count*28`, индексы точек `< point_count`, а
смещения цветов `< color_size`. Пример `DATA/ABMap/2Stars.map`:

| Параметр | Значение |
|---|---:|
| версия | 1 |
| `SphereRadius` | 1000.0 |
| цвет-буфер | 22 688 байт |
| точек | 13 097 |
| линий | 4 844 |
| зон / связей | 118 / 80 |
| полигонов | 10 441 |
| тело полигонов | 292 348 = 10 441 × 28 |
| max point index | 13 096 |
| диапазон color offset | 232..22 356 |

## 2. `.opt`: сжатие и формат видимости

### 2.1 Контейнер `.opt`

`.opt` — это **ZL01 + zlib**, а не «голый» zlib:

```
offset 0: "ZL01"                 4 байта
offset 4: u32 uncompressed_size  4 байта, little-endian
offset 8: zlib stream            (RFC 1950; наблюдаемый заголовок 78 DA)
```

`TfAB.LoadMapFile`/`LoadMapResource` вызывают
`Buffer.ExpandZlibPayloadInPlace` (`ab_MainForm.pas:1649,1676`), которая в
свою очередь вызывает `OKGF_ZLib_UnCompress` (`EC_Buf.pas:848-877`). На
реальных `.opt` первые байты после распаковки пакета — `5A 4C 30 31` (`ZL01`)
и u32 размера; это тот же 8-байтовый ZL01-фрейминг, который уже обрабатывает
`ByteBuffer::expand_zlib` (`port/cpp/src/resources/byte_buffer.cpp:413-421`,
`docs/d1-resource-port-status.md:17-20`).

Проверено на `2Stars.opt`: файл 744 773 байта, заявленный размер 9 128 570,
фактический размер после zlib — ровно 9 128 570.

### 2.2 Распакованный payload

После ZL01/zlib (`ab_Polygon_LoadVisibility`, `ab_Polygon.pas:130-194`):

| Поле | Тип | Байт | Источник |
|---|---:|---:|---|
| `LongitudeCellCount` (L) | int32 | 4 | `ab_Polygon.pas:130` |
| `PolarCellCount` (P) | int32 | 4 | `ab_Polygon.pas:131` |
| `GroupCount` (G) | int32 | 4 | `ab_Polygon.pas:133` |
| группа[0..G-1] | — | переменно | `ab_Polygon.pas:134-171` |
| ячейка[0..L*P-1] | — | переменно | `ab_Polygon.pas:172-194` |

Группа:

| Поле | Тип | Байт | Источник |
|---|---:|---:|---|
| `polygon_count` (N) | uint16 | 2 | `ab_Polygon.pas:137` |
| `polygon_index[0..N-1]` | uint16 × N | `2*N` | `ab_Polygon.pas:139-145` |
| `Corners[0..3]` (x,y,z) | f32 × 12 | 48 | `ab_Polygon.pas:146-170` |

`polygon_index` — порядковый номер полигона в `.map` (список
`FirstPolygon → Next`, порядок загрузки; `ab_Polygon.pas:120-129,142`),
а не `MapValue30`.

Ячейка (`cell = 0..L*P-1`):

| Поле | Тип | Байт | Источник |
|---|---:|---:|---|
| `point_count` (A) | uint16 | 2 | `ab_Polygon.pas:175` |
| `point_index[0..A-1]` | uint16 × A | `2*A` | `ab_Polygon.pas:177-184` |
| `group_count` (B) | uint16 | 2 | `ab_Polygon.pas:185` |
| `group_index[0..B-1]` | uint16 × B | `2*B` | `ab_Polygon.pas:186-193` |

`point_index` — порядковый номер стоп-точки (`StopPointIndex`), `group_index` —
номер группы из этого же payload. Ни магии, ни версии, ни CRC, ни явных длин
секций больше нет; конец payload совпадает с концом последней ячейки
(проверено: `p == len`).

### 2.3 Выбор ячейки

`ab_Polygon_SelectVisibilityCell` (`ab_Polygon.pas:200-211`):

```
LongitudeIndex = Round(LongitudeDegrees / 360 * L);  if >= L then 0
PolarIndex     = Round(PolarAngleDegrees / 180 * (P-1)); if >= P then error
cell_index     = LongitudeIndex * P + PolarIndex
```

То есть порядок ячеек — **по долготе, затем по полярному углу**
(`ab_Polygon.pas:209`). В C++ отрицательные/вышедшие за диапазон значения надо
зажимать: исходник проверяет только `>=`, отрицательный индекс не обрабатывает.

### 2.4 Проверка на реальных данных

Для всех 8 проверенных карт `L = 72`, `P = 37`, `L*P = 2664`. На `2Stars.opt`:
`G = 509`. Групповые ссылки **ровно один раз покрывают все 10 441 полигон**;
`max point_index = 13 096`, `max group_index = 508`. Углы групп — мировые
координаты на сфере, длина вектора ≈ `SphereRadius` (1000).

Наблюдение (не контракт): 509 групп соответствуют 509 различным значениям
`MapValue30` (диапазон 0..520, 12 значений отсутствуют); каждая группа содержит
полигоны одного `MapValue30`, порядок групп — по возрастанию присутствующих
значений. Код отрисовки `MapValue30` не читает, поэтому парсер не должен
зависеть от этого соответствия.

## 3. Предлагаемые C++-структуры и расширения парсера

Расширить `ArcadeMap` (`map.hpp`), не ломая существующие поля:

```cpp
struct ArcadeZoneLink {
  std::int32_t first = 0;
  std::int32_t last = 0;
  std::int32_t barrier_link_mode = 0;
};

struct ArcadeZone {
  float longitude = 0.0f;
  float polar_angle = 0.0f;
  float radius_degrees = 0.0f;
  std::int32_t kind = 0;
  std::u16string name;              // без завершающего 0x0000
  std::int32_t barrier_health = 0;
  std::int32_t gravity_strength = 0;
  std::int32_t damage_per_tick = 0;
  std::uint32_t bonus_flags = 0;
  std::int32_t bonus_respawn_class = 0;
};

struct ArcadePolygonVertex {
  std::int32_t point = 0;           // индекс в ArcadeMap::points
  std::int32_t color_offset = 0;    // смещение в ArcadeMap::color_buffer
};

struct ArcadePolygon {
  std::int32_t material = 0;        // MapValue30; смысл см. §2.4
  ArcadePolygonVertex vertices[3];
};

struct ArcadeOptGroup {
  std::vector<std::uint16_t> polygons;                 // индексы ArcadeMap::polygons
  std::array<std::array<float, 3>, 4> corners{};       // мировые XYZ
};

struct ArcadeOptCell {
  std::vector<std::uint16_t> points;                   // индексы ArcadeMap::points
  std::vector<std::uint16_t> groups;                   // индексы ArcadeVisibility::groups
};

struct ArcadeVisibility {
  std::int32_t longitude_cell_count = 0;
  std::int32_t polar_cell_count = 0;
  std::vector<ArcadeOptGroup> groups;
  std::vector<ArcadeOptCell> cells;   // size == L*P, порядок lon*P+polar
};
```

В `ArcadeMap` добавить:

```cpp
std::vector<ArcadeZone> zones;
std::vector<ArcadeZoneLink> zone_links;
std::vector<ArcadePolygon> polygons;
std::optional<ArcadeVisibility> visibility;   // отдельный вызов, не в .map
```

Функции:

```cpp
bool parse_arcade_map(const std::vector<std::uint8_t>& bytes, ArcadeMap& out);
bool parse_arcade_visibility(const std::vector<std::uint8_t>& opt_bytes,
                             ArcadeVisibility& out);
```

Требования к реализации:

- `Reader` в `map.cpp` дополнить `u16()`, `f32()` уже есть, `wide_string()`
  (UTF-16LE до `0x0000`), `remaining()`.
- После линий обязательно читать зоны и связи, затем полигоны. Для корректных
  файлов после полигонов `remaining() == 0`; старые синтетические тесты без зон
  придётся обновить.
- `parse_arcade_visibility` должен сначала развернуть ZL01/zlib. Можно
  переиспользовать `srhd::resources::ByteBuffer::expand_zlib()`
  (`port/cpp/src/resources/byte_buffer.cpp:413-454`) или вынести общий helper;
  `uncompress`/`inflate` уже доступны в сборке (`ZLIB::ZLIB`).
- Все индексы проверять до использования: `point < points.size()`,
  `polygon < polygons.size()`, `group < groups.size()`; смещение цвета —
  `color_offset + 4 <= color_buffer.size()`.
- `L*P` считать в 64-бит с проверкой переполнения и верхнего лимита (например,
  ≤ 1e6 ячеек); `G`, `N`, `A`, `B` — с разумными лимитами.
- Битый элемент лучше пропускать/помечать, а не падать: оригинал часто читает
  без проверок, но порт не должен выходить за буфер.

## 4. Проекция и отрисовка

### 4.1 Соглашение о координатах

`SphericalToVector3D(LongitudeRadians, PolarAngleRadians, Radius)`
(`ab_Global.pas:165-175`):

```
vx = sin(polar) * radius
vy = -cos(polar) * radius
return ( sin(lon) * vx, vy, -cos(lon) * vx )
```

Ориентация (`ab_Global.pas:29-35`): полярный угол 0 — это `-Y`, 90 — экватор,
180 — `+Y`; долгота 0 смотрит в `-Z`, положительная — к `+X`. Перевод градусов
в радианы — `HeadingDegreesToRadians` (`core/aMyFunction.pas:391-396`): при
`>180` один раз вычитается 360, затем умножение на `π/180`.

### 4.2 Точная проекция источника (перспектива)

Источник строит `SphereProjectionMatrix = Perspective * Rotation * View`
(`ab_MainForm.pas:2877-2887`) с константами `SphereCameraDistance = 2300`,
`SphereFieldOfView = 88` (`ab_Global.pas:96,99`), `near = D-R-100`,
`far = D+R+100`, `ProjectionScale = GameScreenWidth`
(`ab_MainForm.pas:2885-2886`). `ProjectPointByMatrix` делает перспективное
деление (`ab_Global.pas:570-632`), после чего
`ScreenX/Y = WorldCenterX/Y + Round(Projected.X/Y)`
(`ab_Polygon.pas:226-229`); `WorldCenter = MapPanel.ClientSize / 2`
(`ab_MainForm.pas:405-406`). Для кадра 960×544 центр — `(480, 272)`.

Эту матрицу можно записать в 2D-виде без 4×4 (алгебраически эквивалентно).
Для камеры в `(lon_v, polar_v)`:

```
c   = unit(Sph(lon_v, polar_v, 1))          // направление на камеру
f   = -c                                    // взгляд в центр
uh  = unit(Sph(lon_v, polar_v + 90, 1))     // up-hint
r   = unit(cross(uh, f))                    // right
u   = cross(f, r)                           // up
cot_half = 1 / tan(fov/2)                   // fov = 88°
near = D - R - 100
```

Для точки `p = Sph(lon, polar, radius)`:

```
p' = p
if bearing != 0:                            // порядок как в источнике
    x' = cos(b) * x + sin(b) * y            // BuildZAxisRotationMatrix
    y' = -sin(b) * x + cos(b) * y
    z' = z
z_view = D - dot(c, p')
if z_view <= near: skip
sx = cx + round(scale * cot_half * dot(p', r) / z_view)
sy = cy + round(scale * cot_half * dot(p', u) / z_view)
```

где `cx, cy` — центр viewport, `scale` — `ProjectionScale` (в оригинале ширина
экрана; в слайсе разумно взять ширину/высоту viewport, см. ниже). Знак `+` у
`sy` не опечатка: в этой системе `+Y` мира — юг, экранный `Y` растёт вниз
(`ab_Global.pas:168-173`, `ab_Polygon.pas:229`).

Проверка формулы на `2Stars`-подобных параметрах (`R=1000`, `D=2300`,
`fov=88°`, `scale=1024`, `lon_v=0`, `polar_v=90`, `bearing=0`): проекция точки
`(R,0,0)` даёт `x ≈ 461.04`, `y = 0`; это совпадает с полной матричной
проекцией. Радиус сферы на экране при этом ≈ `0.4502 * scale`, то есть
`≈ 461 px` — исходная камера «близкая» и для полного обзора глобуса может
обрезать полюса.

### 4.3 Простая ортографическая проекция (рекомендуется для CPU-обзора)

Для дешёвого рендера всей карты перспективу можно заменить ортографией на тот
же базис `c, f, r, u`:

```
if dot(c, p') <= 0: skip                    // дальняя полусфера
sx = cx + S * dot(p', r)
sy = cy + S * dot(p', u)
```

`S` выбирается под viewport: `S = (0.5 * min(W, H) - margin) / R`. Для 960×544,
`R=1000`, `margin=8`: `S ≈ 0.264`. Это не пиксель-в-пиксель с оригиналом, но
сохраняет топологию, устойчиво к перспективным вырождениям и достаточно для
карты. При `bearing != 0` к `p` применяется тот же поворот, что в §4.2.

### 4.4 Стоп-линии и полигоны

**Стоп-линии.** Для каждой `ArcadeLine` с `visible`:

1. `p0 = Sph(points[first])`, `p1 = Sph(points[last])` (координаты уже есть в
   `ArcadePoint`; `position` в оригинале считается в
   `ab_StopPoint_UpdatePosition`, `ab_StopLine.pas:147-160`).
2. Спроецировать обе точки по §4.2 или §4.3.
3. Нарисовать отрезок 2D-примитивом (Bresenham; при наличии только
   `fill_rect` — по 1 px на шаг).
4. Цвет брать из `color_buffer + first_color/last_color` (4 байта), как в
   `ab_StopLine.pas:636-637`; при выходе смещения за буфер — фиксированный
   цвет.

Оригинал собирает `WorldLine` из `Line.First.Position` и `Line.Last.Position`
(`ab_StopLine.pas:323-348`), то есть геометрия та же.

**Полигоны.** Для каждого `ArcadePolygon`:

1. Спроецировать 3 вершины по индексам `point`.
2. MVP: нарисовать 3 отрезка (контур). Это дешевле и не требует
   растеризатора; исходник рисует треугольники
   (`ab_Polygon_Draw`, `ab_Polygon.pas:276-304`), но для CPU-обзора контур
   допустим.
3. Опционально — заливка треугольников через edge-function/барицентрику;
   цвет плоский, из `color_buffer + vertices[0].color_offset`. Интерполяцию
   цветов по вершинам (`Color^` у каждой вершины) и глубину отложить.
4. Backface culling: по знаку 2D-площади; если не уверены в ориентации,
   на первом этапе рисовать обе стороны, чтобы не потерять полигоны.

**Порядок.** Для обзора: заливка/контуры полигонов → стоп-линии → маркеры
точек. Точный z-order оригинала зависит от `WorldLines.SetDepth(200)`
(`ab_MainForm.pas:396-403`) и порядка вызовов процесса; для A2 это
приближение, а не гарантия пиксельного совпадения.

**Ячейки `.opt`.** Если нужна видимость как в игре: выбрать ячейку по §2.3,
спроецировать только её `points` (как `ab_Polygon_ProjectVisiblePoints`,
`ab_Polygon.pas:213-231`), затем рисовать группы этой ячейки. Углы групп
(`Corners`) можно проецировать и брать bounding rect для грязных областей
(`ab_Polygon_QueueUpdateRects`, `ab_Polygon.pas:234-274`). Для полного обзора
карты `.opt` можно игнорировать и рисовать все полигоны/линии из `.map`.

## 5. Валидация, краевые случаи и неоднозначности

- **Счётчики**: отрицательные `zone_count`, `link_count`, `polygon_count`,
  `L`, `P`, `G`, `N`, `A`, `B` — отвергать/обрезать; `L*P` — проверять на
  переполнение и лимит.
- **Индексы**: точка полигона/ячейки < `points.size()`; полигон группы <
  `polygons.size()`; группа ячейки < `groups.size()`. Исходник не проверяет —
  порт обязан.
- **Цвета**: `color_offset + 4 <= color_buffer.size()`. В оригинале это
  указатель в буфер без проверки (`ab_Polygon.pas:329`), при битом файле —
  UB. Fallback: фиксированный цвет.
- **Хвост `.map`**: после полигонов ожидается `remaining == 0`; иначе файл
  битый/неизвестной версии. `count < 1` в оригинале просто завершает загрузку.
- **`.opt`**: проверять `ZL01`, наличие 8 байт, успех zlib, совпадение
  фактического размера с заявленным (на реальных файлах совпадает). При
  отсутствии `.opt` видимость считать пустой и рендерить без неё.
- **Пустые ячейки**: нормальны (`2Stars`, cell 0 пустая). Не делить на
  `group_count`.
- **Проекция**: `z_view <= near` и `w == 0` — пропускать; для ортографии —
  `dot(c,p') <= 0`. Отрезок, у которого одна вершина за камерой, либо
  отбрасывать, либо клипповать; иначе получится «хвост через экран».
- **Округление**: в Delphi `Round` — банковское/FPU-округление; в C++
  `std::lround` может отличаться на .5. Для выбора ячейки это не критично, но
  для golden-тестов зафиксировать.
- **Неоднозначности**:
  - формат значений цвет-буфера и анимация (`AdvanceMapColors`,
    `ab_MainForm.pas:2428-2450`) не разобраны; смещения указывают на
    изменяемые 32-битные поля, а не на простой массив RGBA. Для статического
    рендера читать 4 байта по смещению, но канал/порядок (BGRA/ARGB) не
    доказан;
  - точный смысл `MapValue30` (материал/группа) — эмпирика, не контракт;
  - точный z-order/backface/depth оригинала не восстановлен;
  - `.raw`-файлы рядом с картами в задачу A2 не входят.

## 6. Что отложить

- шейдинг, текстуры, спрайты, `WorldImage`;
- пер-вершинную интерполяцию цветов и анимацию цвет-блоков;
- z-buffer/сортировку и точный порядок слоёв;
- clipping/антиалиасинг;
- режим обзорной карты `ArcadeViewMode = 2` с `ArcadeMapViewPosition`
  (`ab_MainForm.pas:1033-1036`);
- `.raw`, физику, `WorldLine`-сегменты и коллизии.

## 7. План тестов

1. **Синтетика `.map`**: заголовок + 2 точки + 1 линия + 2 зоны (с пустым и
   непустым UTF-16LE именем) + 1 связь + 2 полигона. Проверить точные
   смещения, little-endian, `name`, `point`/`color_offset`, отсутствие хвоста.
2. **Реальный `.map`**: `DATA/ABMap/2Stars.map` — версия 1, R=1000,
   colors=22 688, points=13 097, lines=4 844, zones=118, links=80,
   polygons=10 441; все point/color индексы в диапазоне; `remaining == 0`.
3. **Реальный `.opt`**: `DATA/ABMap/2Stars.opt` — ZL01, declared=9 128 570 ==
   inflated; L=72, P=37, G=509, cells=2 664; групповые ссылки покрывают все
   полигоны ровно один раз; `max point=13 096`, `max group=508`.
4. **Возврат/усечение**: обрезать вход на каждом шаге (magic, цвет-буфер,
   точки, линии, зоны, строки, связи, полигоны, `.opt`-заголовок, zlib);
   ожидать `false`, без чтения за буфер. Отдельно — отрицательные и огромные
   счётчики, `L*P` overflow.
5. **Битые индексы**: point/polygon/group/color offset за границей; проверить
   отказ или безопасный fallback.
6. **Проекция**: юнит-тесты `SphericalToVector3D` на известных углах; точная
   формула §4.2 при `R=1000, D=2300, fov=88°, scale=1024, lon=0, polar=90` —
   точка `(R,0,0)` даёт `x≈461.04`, центр `(0,0)`; ортография §4.3 —
   конечные значения, дальняя полусфера отсекается. Golden-тест на знак
   `bearing`.
7. **Рендер-smoke**: нарисовать все линии и контуры полигонов `2Stars` в
   960×544 BGRA; проверить отсутствие записей за границы под ASan, хэш кадра
   (или PNG) как эталон; отдельно — только выбранная `.opt`-ячейка.
8. **Производительность**: время парсинга `.map`, распаковки/парсинга `.opt`,
   число спроецированных точек/полигонов; зафиксировать бюджет кадра.

## 8. Открытые вопросы

1. Канал/порядок и анимация значений цвет-буфера (`TArcadeMapColorHeader`,
   `AdvanceMapColors`) — нужен ли статический снимок или анимация?
2. `MapValue30`: оставить как `material` или не выставлять в публичную модель?
3. Обязателен ли `.opt` для A2-рендера, или на первом этапе достаточно
   `.map`-геометрии?
4. Какой `ProjectionScale` использовать в слайсе 960×544: ширину viewport,
   высоту с подгонкой сферы, или эмулировать `GameScreenWidth` оригинала?
5. Нужен ли пиксель-в-пиксель с оригиналом (тогда — полная матрица §4.2 и
   подбор `D/fov`), или достаточно ортографического обзора §4.3?
6. Точный z-order и backface-режим оригинала; нужны ли `.raw`-данные.
