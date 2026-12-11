# A2 — аркада: зоны и связи зон (`ab_Zone_Load`)

Проектировочный документ, не срез: код порта не менялся. Исследование по
`SRHDW-release-2025-10-13/source/arcade/ab_Zone.pas`, `ab_StopLine.pas`,
`ab_MainForm.pas` и `source/resources/EC_Buf.pas` против уже существующего
парсера `port/cpp/src/game/arcade/map.cpp` (`parse_arcade_map`) и модели
`port/cpp/include/srhd/game/arcade/map.hpp:8-32`.

Обозначения: `ab_Zone.pas:427` — строка исходника Pascal; `map.cpp:48` — строка
порта. Все многобайтные числа в `.map` читаются little-endian (`EC_Buf.pas:502-542`).

## 1. Место секции зон в потоке `.map`

`TfAB.LoadMap` читает файл строго по порядку (`ab_MainForm.pas:1599-1619`):

| # | Что | Источник |
|---|---|---|
| 1 | magic `UInt32 = $6D776261` | `ab_MainForm.pas:1607` |
| 2 | версия `UInt32` | `ab_MainForm.pas:1608` |
| 3 | `SphereRadius` `Single` | `ab_MainForm.pas:1609` |
| 4 | размер цвет-буфера `Int32`, затем байты | `ab_MainForm.pas:1612-1613` |
| 5 | stop-точки и stop-линии (`ab_StopLine_Load`) | `ab_MainForm.pas:1614` |
| 6 | **зоны и связи зон (`ab_Zone_Load`)** | `ab_MainForm.pas:1615` |
| 7 | полигоны, только если `LoadPolygons` | `ab_MainForm.pas:1616` |

Stop-линии читаются так: `Int32` число точек, по 3 `Single` на точку; затем
`Int32` число линий, по два `Int32` индекса, два байта `Visible`/`Collidable` и,
только при `Visible`, два `Int32` смещения цветов (`ab_StopLine.pas:606-640`).
Секция зон начинается сразу после последней линии, то есть после условных
цветов. Абсолютное смещение заранее неизвестно — оно зависит от числа точек,
линий и их видимости.

Если `Buffer = nil` или `DataSize < 32`, зоны **не читаются вообще**: карта
заменяется синтетической широтой (`ab_MainForm.pas:1603-1604`). Для реального
файла секция зон безусловна: проверки версии или `Kind` вокруг `ab_Zone_Load`
нет (`ab_MainForm.pas:1614-1616`).

Сжатия в секции зон нет. `ExpandZlibPayloadInPlace` вызывается только для
соседнего `.opt` (видимость полигонов, `ab_MainForm.pas:1649,1676`); сам `.map`
читается как есть.

## 2. Точная последовательность чтения (`ab_Zone_Load`, `ab_Zone.pas:419-453`)

Сначала число зон (`ab_Zone.pas:427`):

```
Int32 zone_count
```

Pascal-цикл `for Index := 0 to Count - 1` (`ab_Zone.pas:428`) при `Count <= 0`
не делает ни одной итерации, то есть отрицательное число зон эквивалентно нулю.

На каждую зону — ровно 10 полей в следующем порядке (`ab_Zone.pas:431-440`):

| # | Поле | Тип в потоке | Строка |
|---|---|---|---|
| 1 | `Longitude` | `Single` | `ab_Zone.pas:431` |
| 2 | `PolarAngle` | `Single` | `ab_Zone.pas:432` |
| 3 | `RadiusDegrees` | `Single` | `ab_Zone.pas:433` |
| 4 | `Kind` | `Int32` | `ab_Zone.pas:434` |
| 5 | `Name` | `WideString` (UTF-16LE, zero-terminated) | `ab_Zone.pas:435` |
| 6 | `BarrierHealth` | `Int32` | `ab_Zone.pas:436` |
| 7 | `GravityStrength` | `Int32` | `ab_Zone.pas:437` |
| 8 | `DamagePerTick` | `Int32` | `ab_Zone.pas:438` |
| 9 | `BonusFlags` | `UInt32` | `ab_Zone.pas:439` |
| 10 | `BonusRespawnClass` | `Int32` | `ab_Zone.pas:440` |

Сразу после чтения полей вызывается `ab_Zone_UpdatePosition` (`ab_Zone.pas:441`),
который **не читает буфер**, а вычисляет производные значения:

- `Radius := Pi * SphereRadius * RadiusDegrees / 180` (`ab_Zone.pas:174`);
- `Position := SphericalToVector3D(...)` по `Longitude/PolarAngle/SphereRadius`
  (`ab_Zone.pas:175`).

Затем число связей (`ab_Zone.pas:443`):

```
Int32 link_count
```

На каждую связь — три поля (`ab_Zone.pas:447-449`):

| # | Поле | Тип в потоке | Строка |
|---|---|---|---|
| 1 | `First` — индекс зоны | `Int32` | `ab_Zone.pas:447` |
| 2 | `Last` — индекс зоны | `Int32` | `ab_Zone.pas:448` |
| 3 | `BarrierLinkMode` | `Int32` | `ab_Zone.pas:449` |

`ab_ZoneLink_UpdateDistance` (`ab_Zone.pas:450`) снова не читает поток, а
вычисляет `Distance` между центрами `First`/`Last` через
`ComputeSphericalBearingAndDistance` (`ab_Zone.pas:382`).

Особенности кодирования `WideString`: длина в потоке не хранится.
`GetWideStringLengthAt` идёт по словам UTF-16LE до нулевого слова
(`EC_Buf.pas:622-638`), а `ReadWideString`/`ReadWideStringToBuffer` потребляют
`Count * 2 + 2` байта, включая терминатор (`EC_Buf.pas:431-448,795-814`).
Пустая строка — это ровно 2 нулевых байта. Если терминатора нет до конца
буфера, `EnsureReadable` бросает исключение (`EC_Buf.pas:195-201`).

`GetSingle` заменяет NaN на `0` и пишет предупреждение в лог
(`EC_Buf.pas:544-567`); остальные числовые поля читаются без преобразований.

Важно: порядок в потоке **не совпадает** с раскладкой `TabZone` в памяти.
В записи `Kind` лежит по смещению `$78`, `Name` — по `$5C`
(`ab_Zone.pas:25,32`), но в файле `Kind` идёт четвёртым, а `Name` — пятым
(`ab_Zone.pas:434-435`). Копировать запись целиком нельзя, нужен пофайловый
разбор.

Поля `TabZone`, которых нет в потоке: `Prev/Next`, `RouteIndex`,
`RouteDistance`, `Routes`, `WorldLines`, `WorldImage`, `NextBonusTick`,
`Segments` (`ab_Zone.pas:12-34`). Они создаются в рантайме
(`ab_Zone_Add` выделяет запись нулями, `ab_Zone.pas:116`) либо строятся позже
(`ab_Zone_BuildAllRoutes`, `ab_Zone.pas:674-691`). У связи в потоке нет
`Prev/Next`, `Distance`, `WorldLine`, `Segments` (`ab_Zone.pas:37-46`).

### Как связи ссылаются на зоны и точки

`First`/`Last` — это **0-based порядковые номера зон в порядке загрузки**:
`ab_Zone_Get` идёт от `FirstZone` и уменьшает индекс (`ab_Zone.pas:285-301`),
а зоны добавляются в конец списка (`ab_Zone.pas:107-123`). На stop-точки
связи не ссылаются. Обратное преобразование делают барьерные связи: для
`BarrierLinkMode = 1` и совместимых `Kind` создаются stop-точки из координат
зон и затем stop-линия (`ab_MainForm.pas:2344-2372`, второй вариант для `Kind=5`
— `ab_MainForm.pas:2376-2382`).

### Что из этих полей читает геймплей

| Поле | Использование | Источник |
|---|---|---|
| `Longitude/PolarAngle` | поиск зон, случайные позиции, состояние стен | `ab_Zone.pas:479-499,505-526`; `ab_MainForm.pas:2336` |
| `Radius` (производное) | попадание в зону, дистанции, радиус стены | `ab_Zone.pas:486,518,545,708`; `abWall.pas:80` |
| `RadiusDegrees` | только вход в `ab_Zone_UpdatePosition` | `ab_Zone.pas:174` |
| `Kind` | цвет, маршруты при `Kind < 5`, стены `5..8`, `Kind 10`, `<= 1` | `ab_Zone.pas:188-195,483,515,571,683`; `ab_MainForm.pas:2315-2334` |
| `Name` | имя ресурса стены `GAI,Bm.ABWall.<suffix>.<Name>` | `abWall.pas:66-72` |
| `BarrierHealth` | `MaxHealth` стен `Kind=5..8` | `ab_MainForm.pas:2322-2334` |
| `GravityStrength` | выбор гравитационной зоны и знак силы | `ab_Zone.pas:542`; `ab_Object.pas:277-280` |
| `DamagePerTick` | урон/лечение в зоне; обнуляется при разрушении стены | `ab_Object.pas:291-302`; `abWall.pas:130-131` |
| `BonusFlags` | маска бонусов, бит 31 — скрыть иконку | `ab_Item.pas:185-196` |
| `BonusRespawnClass` | пара `min/max` в `BonusRespawnSeconds[class*2 .. +1]` | `ab_Item.pas:223-224` |
| `Link.First/Last` | маршрутизация и создание барьерных линий | `ab_Zone.pas:601-613`; `ab_MainForm.pas:2344-2372` |
| `Link.BarrierLinkMode` | режим 1 — коллизионные барьерные связи | `ab_MainForm.pas:2344,2379` |

`NextBonusTick` не загружается и остаётся нулём после `ab_Zone_Add`
(комментарий `ab_Zone.pas:31` описывает `-1`, но в загрузчике это поле не
выставляется). Для порта это отдельное решение, см. раздел 5.

## 3. Предлагаемые C++-структуры и расширение `parse_arcade_map`

Добавить в `map.hpp` рядом с `ArcadePoint/ArcadeLine`:

```cpp
// Значения в сыром виде, как в .map. radius/position — производные,
// как в ab_Zone_UpdatePosition (ab_Zone.pas:171-177).
struct ArcadeZone {
  float longitude = 0.0f;
  float polar_angle = 0.0f;
  float radius_degrees = 0.0f;
  std::int32_t kind = 0;
  std::u16string name;                 // UTF-16LE, без терминатора
  std::int32_t barrier_health = 0;
  std::int32_t gravity_strength = 0;
  std::int32_t damage_per_tick = 0;
  std::uint32_t bonus_flags = 0;
  std::int32_t bonus_respawn_class = 0;

  double radius = 0.0;                 // Pi * sphere_radius * radius_degrees / 180
  std::array<double, 3> position{};    // SphericalToVector3D(...)
  std::int32_t next_bonus_tick = 0;    // рантайм, в файле отсутствует
};

// Связь зон. first/last — 0-based индексы в ArcadeMap::zones.
struct ArcadeZoneLink {
  std::int32_t first = 0;
  std::int32_t last = 0;
  std::int32_t barrier_link_mode = 0;
  double distance = 0.0;               // производное, в файле отсутствует
};

struct ArcadeMap {
  // ... существующие поля ...
  std::vector<ArcadeZone> zones;
  std::vector<ArcadeZoneLink> zone_links;
};
```

`std::u16string` сохраняет исходные UTF-16LE имена без потерь; в UTF-8 можно
конвертировать позже, при загрузке ресурсов стен. Если в проекте принят только
`std::string`, достаточно хранить имена как ASCII (они являются идентификаторами
ресурсов), но тогда нужно явно оговорить замену не-ASCII.

Расширение парсера (`map.cpp`):

1. После цикла линий (`map.cpp:82-108`) читать `zone_count` и зоны; затем
   `link_count` и связи. Reader уже умеет `i32/u32/f32/u8` (`map.cpp:13-38`);
   добавить `u16` и `read_wide_string(std::u16string&)`, сканирующий слова до
   `0x0000` с проверкой границы и потреблением терминатора.
2. Минимальный размер зоны — 38 байт (3×4 + 4 + 2 пустого имени + 5×4), связи —
   12 байт. По ним можно заранее ограничить `reserve`, чтобы не выделять память
   под заведомо битый `count`.
3. Индексы связей проверять на попадание в `zones.size()`; в Pascal
   `ab_Zone_Get` вернул бы `nil` (`ab_Zone.pas:300`), а последующее обращение к
   `Link.First.Kind` упало бы. Порт должен вернуть `false`.
4. Чтобы не ломать существующий API и тест `map_tests.cpp:39-40`, добавить
   необязательный выход смещения:
   `bool parse_arcade_map(const std::vector<std::uint8_t>&, ArcadeMap&,
   std::size_t* consumed = nullptr);`
   Это понадобится `ab_Polygon_Load`, который читает хвост после зон
   (`ab_MainForm.pas:1616`).
5. `radius`/`position`/`distance` можно оставить нулевыми до появления общих
   сферических хелперов; сырых значений достаточно для последующей игры.

## 4. Краевые случаи и валидация

| Случай | Поведение Pascal | Предложение для порта |
|---|---|---|
| `DataSize < 32` / пустой буфер | синтетическая широта, зоны не читаются (`ab_MainForm.pas:1603-1604`) | оставить текущий отказ `parse_arcade_map`; fallback — отдельно |
| `zone_count <= 0` | ноль итераций (`ab_Zone.pas:428`) | трактовать как 0, не ошибка |
| `link_count <= 0` | ноль итераций (`ab_Zone.pas:444`) | трактовать как 0 |
| Огромный `count` | цикл дойдёт до `EnsureReadable` и бросит исключение | заранее проверить `count` против остатка/минимума |
| Обрыв посреди записи | `EnsureReadable` бросает (`EC_Buf.pas:195-201`) | вернуть `false` |
| `Name` без нулевого слова | `GetWideStringLengthAt` дойдёт до конца, затем `EnsureReadable` бросит | вернуть `false` |
| NaN в `Single` | заменяется на `0` (`EC_Buf.pas:562-566`) | повторить замену или явно отклонить |
| Индекс связи вне диапазона | `ab_Zone_Get` → `nil`, позже падение | вернуть `false` |
| `BonusRespawnClass` вне `0..2` | индекс в `BonusRespawnSeconds[0..5]` без проверки — UB (`ab_Item.pas:224`) | валидировать `0..2` или безопасно клампить |
| Неизвестный `Kind` | допустим: цвет по умолчанию, маршрутов нет при `>= 5` | не ограничивать |
| Само-связь/дубли связей | не запрещены | не запрещать |
| Хвост после связей (полигоны) | читается `ab_Polygon_Load` при `LoadPolygons` | вернуть `consumed`, не считать хвост ошибкой |
| zlib | в секции зон отсутствует | не расширять |

Можно отложить: вычисление `Position`/`Distance`, построение маршрутов
(`RouteIndex`, `RouteDistance`, `Routes`), `WorldLines`/`WorldImage`/`Segments`,
спавн бонусов по `NextBonusTick`, конвертацию имён в UTF-8 и разбор полигонов
(`ab_Polygon_Load`, `.opt`). Нельзя откладывать сами поля таблицы из раздела 2:
без них не находятся ни границы полигонов, ни последующая игровая логика.

## 5. План тестов и исходные неоднозначности

Синтетический буфер (расширить `port/cpp/tests/game/arcade/map_tests.cpp`,
хелперы `put_u32/put_f32` уже есть, добавить `put_u16`/`put_wide`): magic,
версия, радиус, цвет-буфер, точки/линии, затем зоны и связи.

Проверки:

1. Счастливый путь: 2 зоны с разными `Kind`, пустым и непустым именем, 1 связь;
   сверить все поля, `name`, 0-based индексы и что парсер остановился ровно
   после связи (через `consumed`).
2. Пустое имя потребляет ровно 2 байта — следующее поле `BarrierHealth`
   читается без сдвига.
3. `zone_count = 0`, затем `link_count` — связи читаются, зон нет.
4. `zone_count < 0` и `link_count < 0` — эквивалент нуля, без ошибок.
5. Обрыв: после `zone_count`; внутри `Name` без терминатора; после индексов
   связи — `false`.
6. `link.first/last` вне диапазона — `false`.
7. Заведомо огромный `count` — быстрый `false`, без длинного цикла/переполнения.
8. NaN в `longitude` — `0` (если повторяем `GetSingle`).
9. `consumed` указывает на первый байт после связей; произвольный «полигонный»
   хвост не влияет на успех.
10. Если реализованы производные: `radius == Pi*R*deg/180`, `distance` между
    центрами, `position` по принятой сферической конвенции.

Неоднозначности:

- `ab_Zone_Load` — реконструированный Pascal с адресом `$68D4AC`; порядок полей
  взят из `ab_Zone.pas:427-451`. Бинарного diff в репозитории нет, но раскладка
  `TabZone` (`ab_Zone.pas:12-34`) подтверждает, что запись не копируется как
  структура, а читается по полям.
- Семантика отрицательных счётчиков выведена из Pascal-цикла `for 0 to Count-1`,
  явной проверки в коде нет.
- Проверки версии/наличия секции зон нет; неясно, существуют ли реальные `.map`
  без зон. Для версии 1 (`2Stars.map`, `docs/a1-arcade-map-status.md:8`) секция
  присутствует.
- `NextBonusTick` после загрузки равен нулю, хотя комментарий говорит о `-1`;
  это поведение рантайма, а не формата.
- `BonusRespawnClass` и индексы связей в нативном коде не валидируются —
  значения вне диапазона дают UB/`nil`, поэтому политика порта (отказ vs clamp)
  должна быть выбрана явно.
- Точная формула `ComputeSphericalBearingAndDistance`/`SphericalToVector3D` и
  соглашения углов лежат вне `ab_Zone.pas`; для производных полей нужен общий
  модуль сферической геометрии.
