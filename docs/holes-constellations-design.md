# Чёрные дыры (Hole) и созвездия (Constellation) — чего не хватает порту

Проектировочный документ, не срез: код не менялся. Исследование по
`source/script/aScriptFun.pas` и `source/game/aGalaxy.pas` (далее — `aScriptFun.pas`
и `aGalaxy.pas`) против модели `port/cpp`:

- `port/cpp/include/srhd/game/script_fun/script_fun.hpp:527-558` — `StarInfo`;
- `port/cpp/include/srhd/game/script_fun/script_fun.hpp:594-781` — `ScriptFunState`;
- `port/cpp/src/game/script_fun/script_fun.cpp` — реализация биндингов.

Счётчики живых вызовов взяты из прогона корпуса. `StarHoles 24` подтверждён
`docs/d29-galaxy-accessors-status.md:168`; остальные числа — из того же прогона
(корпус `PC_*.scr` в репозитории отсутствует, поэтому локально перепроверить
состав вызовов нельзя).

## 1. Что уже есть в порте и чего нет

Есть:

| Что | Где |
|---|---|
| `StarInfo{id, handle, name, x, y, control_faction, custom_faction, items, moving_items, no_come_kling}` | `script_fun.hpp:527-558` |
| `ScriptFunState::stars` (id = index+1), `planets`, `ships`, `current_turn`, `main_pirate_planet`, `random_state` | `script_fun.hpp:599,684,686,690` |
| Разрешение handle → запись (`StarFor`, `FindStar`, `ObjectAt`) | `script_fun.hpp:752-775`, `script_fun.cpp:2187-2260` |
| `star_distances` (D32) — пересчёт `TStar.StarDistances` из координат | `script_fun.cpp:624-640` |
| `ControlledSystems` — подсчёт звёзд по `control_faction` | `script_fun.cpp:3218-3229` |
| `seeded_int_range` / `next_random_int_range` — соответствие `SeededRandomIntRange` / `NextRandomIntRange` | `script_fun.cpp:543-554` |
| `delphi_round` (`Round` с округлением к чётному) | `script_fun.cpp:521-524` |

Нет комплектно:

- ни одной записи дыры (`THole`) и ни одного поля `StarInfo`, указывающего на
  созвездие (`TStar.Constellation`, `aGalaxy.pas:654`);
- ни одного вектора созвездий (`TGalaxy.Constellations`, `aGalaxy.pas:278`);
- **ни одного биндинга** из обоих кластеров: `grep` по `StarHoles|HoleCreate2|
  HoleStar|HoleX1|HoleY1|HoleX2|HoleY2|HoleTurnCreate|HoleMap|GalaxyHoles|
  HoleMamaCreate|GalaxySectors|StarToCon|ConNear|ConStars|ConStar|
  SectorVisible` по `port/cpp/{src,include,tests}` пуст. Функции не
  зарегистрированы даже заглушками.

`StarInfo::x/y` — `int32`, тогда как `TStar.Position` и `THole.Position1/2` —
`TPointF` (Single). Для дыр это не мешает: `Position1/2` — внутрисистемные
координаты, не координаты звезды (`aGalaxy.pas:580,582`).

## 2. Нативные записи

### 2.1 `THole` (`aGalaxy.pas:576-597`)

| Поле | Offset | Смысл |
|---|---|---|
| `Id` | 0x04 | Стабильный id, `NextHoleId` (`aGalaxy.pas:218,4327-4338`) |
| `Star1: TStar` | 0x08 | Звезда-вход, указатель; `nil` допустим (`HoleMamaCreate`) |
| `Position1: TPointF` | 0x0C | Внутрисистемные координаты, не карта |
| `Star2: TStar` | 0x14 | Звезда-выход |
| `Position2: TPointF` | 0x18 | — |
| `CreatedTurn: Integer` | 0x20 | Ход создания; срок жизни `CreatedTurn + 200` (`:595,2443`) |
| `HoleType: Integer` | 0x24 | 1 обычная, 2 Blazer, 4 Keller |
| `Graphic: TObjectSE` | 0x28 | Графика, к скриптам отношения не имеет |
| `ArcadeMapName: WideString` | 0x30 | `HoleMap`; также `SkipAB`/`NoEntry` |

`InitializeGraphic` обнуляет `ArcadeMapName` (`aGalaxy.pas:4361`), поэтому
`HoleCreate2` создаёт дыру с пустым именем аркады, пока `HoleMap` его не задаст.

### 2.2 `TConstellation` (`aGalaxy.pas:512-574`)

| Поле | Offset | Смысл |
|---|---|---|
| `Id` | 0x04 | `NextConstellationId`, 1..20 |
| `HomeDistanceTier: Byte` | 0x08 | 0 дом/сосед, 1..2 рубежи, 3 далеко |
| `Visible: Boolean` | 0x09 | `Script.SectorVisible` |
| `MapCenter: TPointF` | 0x0C | Центр на карте |
| `Stars: TList` | 0x18 | Заимствованные `TStar` |
| `AdjacentConstellations: TList` | 0x1C | Заимствованные `TConstellation`; **взаимность добавляется генерацией** |
| `OutlineSegments` и прочая геометрия | 0x20… | Контуры, полигоны, лучи |

Методы, важные для кластера:

- `AddStar` — `Stars.Add(Star); Star.Constellation := Self` (`:7425-7429`);
  обратной операции «убрать звезду» нет.
- `ClearStars` чистит только список, `Star.Constellation` не трогает
  (`:7465-7470`).
- `GetName` — локализация по **позиции** в `Galaxy.Constellations`, не по `Id`
  (`:7815-7822`); `SF_Name` для `TConstellation` возвращает именно её
  (`aScriptFun.pas:4484`).
- `RestoreHiddenForm` — восстановление контуров из backup (`:7061-7075`).
  Скриптовых полей не меняет.

### 2.3 `TStar` и галактика

- `TStar.Constellation: TConstellation` — `aGalaxy.pas:654`.
- `TStar.GenerationSeed` (`:617`), `MapDiameter` (`:622`),
  `DaysSincePlayerVisit` (`:643`), `IsConstellationVisible`
  (`:693,10996-11001`) — нужны автоспавну дыр, но не геттерам/сеттерам.
- `ComputeMapDiameter` — `:10616-10627`: последняя планета `(Radius+Orbit.Radius+800)*2`,
  иначе `(SystemRadius+800)*2`.
- `TGalaxy.Holes` (`:227`), `TGalaxy.Constellations` (`:278`),
  `ConstellationCount := 20` (`:277,846`), `NextConstellationId/NextHoleId`
  (`:216-218`). `GalaxySectors` — это именно `Constellations`, отдельной
  сущности «сектор» нет.

## 3. Кластер дыр

| Функция | Живых вызовов | Что читает/пишет | Чего требует | Вердикт |
|---|---:|---|---|---|
| `GalaxyHoles` (`aScriptFun.pas:8982-8995`) | н/д («если есть») | `Galaxy.Holes.Count`, `Holes[index]` | список дыр | дёшево |
| `StarHoles` (`:8404-8432`) | 24 | скан `Galaxy.Holes`, `Star1/Star2`, счётчик/индекс | список + сравнение указателей | дёшево |
| `HoleCreate2` (`:8997-9036`) | 7 | создаёт `THole`, `Star1/2`, `Position1/2`, `CreatedTurn`, `HoleType=1` | `SeededRandomIntRange`, `CurrentTurn`; графика/фильм не нужны | дёшево (см. RNG) |
| `HoleStar1` (`:9038-9050`) | н/д | чтение/запись `Star1` | поле | дёшево |
| `HoleStar2` (`:9053-9065`) | 1 | чтение/запись `Star2` | поле | дёшево |
| `HoleX1` (`:9068-9080`) | 13 | `Round(Position1.X)` | поле + `Round` | дёшево |
| `HoleY1` (`:9083-9095`) | 13 | `Round(Position1.Y)` | поле | дёшево |
| `HoleX2` (`:9098-9110`) | 8 | `Round(Position2.X)` | поле | дёшево |
| `HoleY2` (`:9113-9125`) | 8 | `Round(Position2.Y)` | поле | дёшево |
| `HoleTurnCreate` (`:9128-9141`) | 15 | `CreatedTurn` | поле | дёшево |
| `HoleMap` (`:9144-9157`) | 6 | `ArcadeMapName` | строковое поле | дёшево |
| `HoleMamaCreate` (`:4590-4642`) | н/д | `BlazerShip`, `GetPlayer.Position`, `SafeRadius`, ближайшая звезда, `SeededRandomIntRange` | Blazer-корабль, позиции игрока, геометрия звезды | **не дёшево, отложить** |

Точные детали, которые нельзя потерять:

- `StarHoles(star)` с одним аргументом — **число** дыр со `Star1 = star` или
  `Star2 = star`; с двумя аргументами — **handle** дыры с 0-based номером
  (`Wanted`), иначе 0 (`aScriptFun.pas:8413-8430`). Порядок — порядок
  `Galaxy.Holes` (создание).
- Сравнение идёт по **указателю** `Hole.Star1 = Star` (`:8420`). В порте это
  значит: аргумент и поле дыры должны быть в одном пространстве — **скриптовый
  handle звезды**, включая `0 = nil`. `HoleStar1/2` возвращают `Cardinal(Hole.Star1)`,
  то есть скриптовый handle звезды.
- `HoleCreate2` не двигает генератор: `Angle`/`Radius` считаются как
  `SeededRandomIntRange(0,359, Galaxy.RandomState)` и
  `SeededRandomIntRange(1000,2000, Galaxy.RandomState)` (`:9016-9023`).
  `SeededRandomIntRange` — чистая функция от seed (`aMyFunction.pas:33-34`),
  поэтому позиции точно воспроизводятся портовым `seeded_int_range(..., state.random_state)`
  без изменения `random_state`. Сайд-эффекты `PrimaryFilm`/`StarMapScreen`
  (`:9026-9035`) — графика, в порте пропускаются.
- `HoleX1..Y2` используют `Round` от `Single`; порт хранит `double` и округляет
  `delphi_round` (round-half-even), что совпадает с `System.Round`.
- `HoleMamaCreate` создаёт `HoleType = 2`, `Star1 := BlazerShip.CurrentStar`,
  `Star2` — ближайшая по `PointDistanceSquared` звезда (`:4597-4627`); без
  Blazer-модели воспроизвести нельзя.

## 4. Кластер созвездий

| Функция | Живых вызовов | Что читает/пишет | Чего требует | Вердикт |
|---|---:|---|---|---|
| `GalaxySectors` (`aScriptFun.pas:8794-8807`) | 8 | `Constellations.Count`, `Constellations[index]` | список созвездий | дёшево, если список заполнен |
| `StarToCon` (`:1698-1704`) | 14 | `TStar.Constellation` | членство звезды | дёшево, если членство заполнено |
| `ConStars` (`:1733-1742`) | 2 | `Constellation.Stars.Count` | список звёзд созвездия | дёшево, если членство заполнено |
| `ConStar` (`:1744-1756`) | 1 | `Constellation.Stars[index]` | список звёзд | дёшево, если членство заполнено |
| `SectorVisible` (`:8853-8870`) | 13 | чтение/запись `Visible`; `MainPiratePlanet.CurrentStar.Constellation`; `RestoreHiddenForm` | `Visible` + членство + `main_pirate_planet`; restore — геометрия | дёшево для наблюдаемого, restore — no-op |
| `ConNear` (`:1706-1731`) | н/д («если есть») | `AdjacentConstellations` | граф соседства | **нужна генерация/граф** |

Детали:

- `StarToCon` разыменовывает `TStar(av[1].GetDword).Constellation` без проверки
  на `nil` (`:1702`): на nil-звезде оригинал падает по AV. Порт должен выбрать
  сигнал (ошибка скрипта или 0) — это наблюдаемое расхождение, как в D29.
- `SectorVisible`: `Visible` читается/пишется только когда `Sector <> nil`
  (`:8861-8865`). `RestoreHiddenForm` вызывается, только если записали `1` и
  `MainPiratePlanet.CurrentStar.Constellation = Sector` (`:8866-8868`); это
  чинит **контуры** и никаких скриптовых полей не меняет. Для `script_fun`
  состояния `RestoreHiddenForm` можно не эмулировать.
- `ConNear` проверяет `Neighbor = Candidate` по указателям (`:1717-1727`);
  список `AdjacentConstellations` строится генерацией из общих сегментов
  контуров (`aGalaxy.pas:6171-6221`, взаимность — `:6220-6221`).
- `GalaxySectors` и `StarToCon` возвращают/принимают `TConstellation`-указатель —
  в порте это должен быть скриптовый handle созвездия (см. §6).

## 5. Что требует генерации или симуляции

Без генерации галактики верного поведения созвездий и авто-жизни дыр не будет.
Точные места:

1. **Раскладка 20 созвездий**: `GenerateGalaxyLayout` (`aGalaxy.pas:6228-6511`),
   `ConstellationCount := 20` (`:846`), id 1..20, `ResetGeneratedMapShape`
   (`:7452-7463`), `MapCenter` (`:6298-6345`).
2. **Назначение звёзд**: `Constellation.AddStar` в цикле по звёздам
   (`:6420-6449`); правило индексов `I mod 18`, `18`, `I mod 19`, 70/71 → 19
   плюс перераспределение по площади/`Random` (`:6427-6446`).
3. **Соседство и контуры**: `BuildConstellationPolygonsAndAdjacency`
   (`:6171-6221`), `SharesOutlineSegment` (`:7439-7450`),
   `BuildConstellationOutlineJunctions` (`:6013`), `HideSpecialConstellation`
   для id 20 (`:6514-6515`, вызов `source/screens/fGameSettings.pas:326`).
4. **Начальная видимость**: только созвездия, делящие контур с домашним,
   становятся `Visible := True` (`fGameSettings.pas:498-500`); `HomeDistanceTier`
   — `InitializeConstellationDistanceTiers` (`aGalaxy.pas:5985-6009`).
5. **Скрытая форма**: `RestoreHiddenForm` (`:7061-7075`) — восстановление
   контуров, чистая геометрия.
6. **Жизнь дыр**: создание при загрузке (`:2196-2215`), удаление через 200
   ходов / по типу (`:2437-2474`), случайный спавн после 300-го хода по
   `RandomHoleSpawnRollMaximum`, `GenerationSeed`, `MapDiameter`,
   `DaysSincePlayerVisit`, `Visible`, `GetPlayer` (`:2476-2518`). Всё это —
   симуляция `NextDay`, для биндингов не нужно.

Вывод: **геттеры/сеттеры дыр моделируются без генерации; созвездия — только
если кто-то заполнит членство/соседство.** «Простое назначение сектора»
(например `index mod 20`) — изобретение порта, а не поведение оригинала; как
продакшн-правило оно неверно и допустимо только как явная фикстура.

## 6. Предлагаемый дизайн порта

### 6.1 Новые записи (`script_fun.hpp`, рядом с `StarInfo`/`ScriptFunState`)

```cpp
// THole (aGalaxy.pas:576-587). Звёзды — скриптовые handle, 0 = nil,
// как указатели TStar в оригинале.
struct HoleInfo {
  std::uint32_t id = 0;        // 1-based
  std::uint32_t handle = 0;    // objects index + 1 (kind kHole)
  std::uint32_t star1 = 0;     // TStar handle, 0 = nil
  std::uint32_t star2 = 0;
  double x1 = 0.0, y1 = 0.0;   // Position1 (Single в оригинале)
  double x2 = 0.0, y2 = 0.0;   // Position2
  std::int32_t created_turn = 0;
  std::int32_t hole_type = 1;  // 1 обычная, 2 Blazer, 4 Keller
  std::u16string arcade_map_name;
};

// TConstellation (aGalaxy.pas:512-574), только скриптово-наблюдаемая часть.
struct ConstellationInfo {
  std::uint32_t id = 0;        // 1-based, 1..20
  std::uint32_t handle = 0;    // objects index + 1 (kind kConstellation)
  bool visible = false;        // TConstellation.Visible
  std::u16string name;         // GetName fallback, если нет локализации
  std::vector<std::uint32_t> stars;      // скриптовые handle звёзд, порядок AddStar
  std::vector<std::uint32_t> adjacent;   // handle созвездий, из генерации
  std::uint8_t home_distance_tier = 3;
};
```

- В `StarInfo` добавить `std::uint32_t constellation = 0;` (`TStar.Constellation`,
  handle созвездия; 0 — не назначено).
- В `ScriptFunState` добавить `std::vector<HoleInfo> holes;` и
  `std::vector<ConstellationInfo> constellations;` (id = index+1, как у
  `stars`/`planets`).
- В `ScriptObjectKind` добавить `kHole`, `kConstellation`, чтобы handle были
  уникальны в общем пространстве `objects` и не могли случайно совпасть с
  чужим handle. Тогда `object_full_name`/`object_short_name`
  (`script_fun.cpp:169-202`) нужны ветки: `kHole → "NameError"`
  (оригинал: `THole` не `TStar/TConstellation/TPlanet/TShip/TItem`,
  `aScriptFun.pas:4493`), `kConstellation → name` (оригинал `:4484`).
- Хелперы по образцу `StarFor`: `HoleFor(handle)`, `FindHole(id)`,
  `ConstellationFor(handle)`, `FindConstellation(id)`, `AddHole(...)`,
  `AddConstellation(...)`. `AddStar` **не должен** сам придумывать созвездие;
  членство ставит либо хост/тест, либо будущий генератор через
  `AssignStarToConstellation(constellation, star)`, повторяющий
  `AddStar`+`Star.Constellation` (`aGalaxy.pas:7425-7429`).

### 6.2 Где что живёт

| Данные | Место | Почему |
|---|---|---|
| `HoleInfo` | `ScriptFunState::holes` | аналог `TGalaxy.Holes`; вектор сохраняет порядок создания |
| `ConstellationInfo` | `ScriptFunState::constellations` | аналог `TGalaxy.Constellations` |
| Членство звезды | `StarInfo::constellation` (handle) | зеркало `TStar.Constellation`; `AddStar` ставит обе стороны |
| Список звёзд созвездия | `ConstellationInfo::stars` (handle) | `ConStars`/`ConStar` и обратный обход |
| Соседство | `ConstellationInfo::adjacent` | `ConNear`; заполняется только генерацией/хостом |
| Контуры, полигоны, `MapCenter` | **не в `script_fun`** | отдельный геометрический модуль, если понадобится |

### 6.3 Рекомендуемый первый D-slice и порядок

Название среза — рабочее (D38); финальное имя за техлидом.

**D38-A — дыры (без генерации), целиком дёшево и верно:**

1. `HoleInfo` + `AddHole` + `kHole` + `HoleFor/FindHole`.
2. Биндинги: `GalaxyHoles`, `HoleStar1/2`, `HoleX1/Y1/X2/Y2`,
   `HoleTurnCreate`, `HoleMap`, `StarHoles`.
3. `HoleCreate2` с `seeded_int_range(..., state.random_state)` для позиций,
   `created_turn = state.turn`, `hole_type = 1`, `arcade_map_name.clear()`.
4. Тесты (см. §7).

**D38-B — созвездия (механизм, без генерации):**

5. `ConstellationInfo` + `StarInfo::constellation` + `kConstellation` +
   `AddConstellation`/`AssignStarToConstellation`.
6. Биндинги `GalaxySectors`, `StarToCon`, `ConStars`, `ConStar`,
   `SectorVisible` (без `RestoreHiddenForm`).
7. `ConNear` — только поверх `adjacent`, который заполняет хост/тест; иначе
   всегда 0.
8. Ветки `Name`/`ShortName` для `kHole`/`kConstellation`.

**Отложить:**

- `HoleMamaCreate` — нужны `BlazerShip`, позиция игрока, `SafeRadius`;
- авто-спавн/истечение дыр и `NextDay`;
- генерация раскладки, контуры, `MapCenter`, `HomeDistanceTier`,
  `HideSpecialConstellation`/`RestoreHiddenForm`, `ConNear` с настоящим графом;
- save/load новых записей.

### 6.4 Если нужен настоящий граф/геометрия

Чистую геометрию/раскладку лучше делать **отдельным модулем** до правки
`script_fun`:

- `include/srhd/game/galaxy/constellations.hpp` + `src/game/galaxy/constellations.cpp`:
  20 узлов, `MapCenter`, контуры/полигоны, площадь, `ContainsPoint`,
  `SharesOutlineSegment`, `BuildAdjacency`, `AssignStars`.
- Он не зависит от `script_fun`; `script_fun` только читает готовые
  `constellations`/`StarInfo::constellation`.
- Это единственный путь к верному `ConNear`, `StarToCon` и `SectorVisible`
  после `HideSpecialConstellation`.

## 7. План тестов (детерминированный)

В стиле `port/cpp/tests/game/script_fun/script_fun_tests.cpp` (Program + declare).

Дыры (D38-A):

1. `GalaxyHoles()` → число; `GalaxyHoles(i)` → handle; `i` вне диапазона → 0.
2. `HoleStar1/2` чтение и запись, включая запись `0` (nil); чтение nil-дыры → 0.
3. `HoleX1/Y1/X2/Y2`: запись `int`, чтение через `Round`/`delphi_round`
   (проверить отрицательные и `.5`).
4. `HoleTurnCreate` чтение/запись; `HoleMap` чтение/запись, nil-дыра → `""`.
5. `StarHoles(star)` — счётчик для дыр, где звезда `Star1` **и** где `Star2`;
   `StarHoles(star, k)` — k-я по порядку создания; `k` вне диапазона → 0;
   `star = 0` не совпадает с обычными дырами.
6. `HoleCreate2(star1, star2)`: `created_turn == state.turn`, `hole_type == 1`,
   `arcade_map_name` пуст; позиции равны заранее посчитанным
   `seeded_int_range(0,359,seed)`/`seeded_int_range(1000,2000,seed)` для
   заданного `state.random_state`; **`random_state` не изменился**.
7. Arity-ошибки для каждой функции.

Созвездия (D38-B):

8. Хост создаёт 2–3 `ConstellationInfo`, вручную заполняет `stars`/`adjacent`.
9. `GalaxySectors()` / `GalaxySectors(i)` / вне диапазона.
10. `ConStars`, `ConStar` (включая отрицательный и большой индекс → 0).
11. `StarToCon`: звезда с членством → handle созвездия; без членства → 0;
    nil-звезда → выбранный сигнал (ошибка или 0) — зафиксировать тестом.
12. `AssignStarToConstellation` ставит обе стороны; `ClearStars`-аналог
    (если появится) не чистит `StarInfo::constellation`, как в оригинале
    (`aGalaxy.pas:7465-7470`).
13. `SectorVisible(con)` чтение; `SectorVisible(con,1/0)` запись; nil-созвездие;
    путь `main_pirate_planet` (планета → звезда → созвездие) без падения.
14. `ConNear` на заполненном `adjacent` → 1/0; на пустом → 0.
15. `Name`/`ShortName`: `kHole` → `"NameError"`, `kConstellation` → имя.

Интеграция: прогнать короткий `Program`, дергающий оба кластера подряд, сверить
`state.holes.size()`, `state.constellations.size()` и значения переменных; затем
`ctest`, ASan/Debug, Vita-сборка и `verify_vita_run.py` по общей процедуре.

## 8. Чек-лист интеграции

- [ ] Срез — один последовательный; правит только `script_fun.hpp`/`.cpp`
      (плюс тесты). `port/cpp` в этом исследовании не трогается.
- [ ] Геометрия/раскладка (если делается) — сначала отдельный модуль
      `game/galaxy/constellations.*`, без зависимости от `script_fun`.
- [ ] Новые поля/записи аддитивны; существующие биндинги не меняют поведение.
- [ ] handle дыр/созвездий — в общем `objects` (`kHole`/`kConstellation`),
      чтобы `Name` и посторонние handle не пересекались.
- [ ] `StarHoles`/`HoleStar1/2` работают с **handle** звёзд, `0 = nil`.
- [ ] `HoleCreate2` не двигает `random_state` (чистый `seeded_int_range`).
- [ ] `SectorVisible` не эмулирует `RestoreHiddenForm` (геометрия).
- [ ] Обновить только свою D-доку (не `acceptance-status.md`,
      `c2-performance-baseline.md`, `vita-test-kit.md`,
      `agent-execution-plan.md`).
- [ ] `ctest`, ASan/Debug, Vita `psp2cgc`, `verify_vita_run.py` — зелёные.

## 9. Риски и открытые вопросы

1. **Ключевой риск созвездий** — без генерации нет верного членства/соседства.
   Любая автоматическая «нарезка» звёзд по индексу разойдётся с оригиналом;
   допустима только явная фикстура хоста.
2. **Пространство handle**: `kHole`/`kConstellation` требует веток в
   `Name`/`ShortName`; иначе `Name` вернёт `""` вместо `"NameError"` для дыры.
   Альтернатива (отдельное пространство id) рискованна из-за пересечений.
3. **Точность `HoleCreate2`**: нужно подтвердить, что порт считает `Sin/Cos` и
   приведение к `Single` так же, как Delphi, иначе `HoleX1..Y2` разойдутся на
   единицу на границах. `SeededRandomIntRange` уже совпадает.
4. **`StarToCon` на nil** — оригинал падает по AV (`aScriptFun.pas:1702`);
   порт должен выбрать наблюдаемо-эквивалентный сигнал.
5. **`main_pirate_planet`** в порте никто не выставляет (только читает
   `PlanetPirateClan`, `script_fun.cpp:3690-3692`); для `SectorVisible` хост
   должен задать его как handle планеты, у которой `PlanetInfo::star` —
   handle звезды.
6. **`HoleMamaCreate`** не воспроизводим без Blazer-корабля/позиции игрока —
   не выдавать за «дёшево».
7. **Сохранение**: `THole.SaveToBuffer` пишет `Star.Id` (`aGalaxy.pas:4365-4379`),
   а скрипты используют handle; при будущем save/load понадобится пересчёт
   handle ↔ id. Сейчас не моделируется.
8. **Корпус вызовов** (`PC_*.scr`) отсутствует в репозитории; реальные паттерны
   использования `StarToCon`/`SectorVisible`/`ConNear` (сравнения, выбор звезды
   в секторе) нужно подтвердить на данных перед реализацией `ConNear`.
