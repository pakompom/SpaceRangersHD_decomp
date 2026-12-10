# Локации квестов и созвездия: `BuildListOfQuestPossibleLocations` и кластер `GalaxySectors`/`StarToCon`/`ConStars`/`ConStar`/`SectorVisible`/`ConNear`

Проектировочный документ (read-only исследование; код порта не менялся). Цель —
описать точную семантику `BuildListOfQuestPossibleLocations` и кластера
созвездий, чего не хватает модели `port/cpp`, и в каком порядке это можно
вводить.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source` (далее `source/...`),
ссылки на порт — по `port/cpp/...`. Счётчик живых вызовов
`BuildListOfQuestPossibleLocations` — 26 (`docs/d23-array-status.md:72`,
`docs/d29-galaxy-accessors-status.md:168`); для остальных функций числа взяты из
`docs/holes-constellations-design.md` (корпус `PC_*.scr` в репозитории
отсутствует, локально перепроверить нельзя).

## 1. Короткий вывод

- `BuildListOfQuestPossibleLocations` в порте **не реализована и не
  зарегистрирована**. Её алгоритм целиком читается из
  `source/script/aScriptFun.pas:10006-10076`; он не использует RNG и не читает
  `InventionLevels`.
- Основная часть входов уже есть в `StarInfo`/`ScriptFunState`
  (`control_faction`, `custom_faction`, `battle`, `x/y`) и в готовом
  `star_distances()` (`port/cpp/src/game/script_fun/script_fun.cpp:646-661`).
- Не хватает четырёх вещей: `StarInfo::constellation`,
  `ConstellationInfo` (с `visible`/`stars`/`adjacent`), поля
  `ScriptFunState::keller_target_star` и именованной константы
  `k_ship_type_kling = 0`.
- Кластер созвездий (`GalaxySectors`, `StarToCon`, `ConStars`, `ConStar`,
  `SectorVisible`, `ConNear`, а также `ConName`/`Name`) **полностью отсутствует**
  в порте: нет ни записей, ни биндингов (`grep` по
  `port/cpp/{src,include,tests}` пуст).
- `BuildList` можно реализовать **сейчас** как честный последовательный срез
  поверх host-заполненных звёзд, созвездий и кораблей: генерация для этого не
  обязательна. Но **достоверный вывод на реальных данных** блокируется
  генерацией (членство/видимость созвездий, `Battle`, ростеры и приказы
  Kling-кораблей) и симуляцией Keller (`KellerTargetStar`).
- `HomeDistanceTier` не читается ни одним биндингом из целевого набора; поле
  можно завести для будущей генерации, но поведения оно сейчас не даёт.
- `InventionLevels`/advancement к `BuildList` отношения не имеют: их читает
  только уже портированная `FindPlanetByAdvancement`
  (`aScriptFun.pas:11587`).

## 2. Что есть в порте и чего нет

| Что | Где | Состояние |
|---|---|---|
| `StarInfo{id, handle, name, x, y, control_faction, custom_faction, battle, no_come_kling, random_state}` | `port/cpp/include/srhd/game/script_fun/script_fun.hpp:571-603` | есть |
| `PlanetInfo{... invention_levels[20], economy, owner, star ...}` | `script_fun.hpp:508-560` | есть |
| `ShipInfo{star, type_id, order, order_target, ...}` | `script_fun.hpp:366-500` | есть |
| `HoleInfo` + `ScriptFunState::holes` + `kHole` | `script_fun.hpp:605-625,664`; `script_fun.cpp:2321-2357,3598-3755` | есть (D38) |
| `star_distances()` — аналог `TStar.StarDistances` | `script_fun.cpp:636-661` | есть |
| `ArrayData` write-back, `delphi_round`, `next_random_int_range` | `port/cpp/include/srhd/script/value.hpp:69-79`; `script_fun.cpp:521-524,540-554` | есть |
| `StarInfo::constellation` | — | **нет** |
| `ConstellationInfo` + `ScriptFunState::constellations` | — | **нет** |
| `ScriptObjectKind::kConstellation` | `script_fun.hpp:67-75` | **нет** |
| `ScriptFunState::keller_target_star` | — (есть только `keller_research_star`, `script_fun.hpp:803`) | **нет** |
| `BuildListOfQuestPossibleLocations` | — | **нет** |
| `GalaxySectors`/`StarToCon`/`ConStars`/`ConStar`/`SectorVisible`/`ConNear`/`ConName` | — | **нет** |
| Автоприсвоение созвездия в `AddStar` | `script_fun.cpp:2207-2220` | нет (и не должно быть — см. §4.3) |

## 3. `BuildListOfQuestPossibleLocations`

### 3.1 Входы, выход и запись массива

Сигнатура: `BuildListOfQuestPossibleLocations(list, star, minDistance, maxDistance[, exclude...])`
(`aScriptFun.pas:10006`). Раскладка аргументов — как у остальных `SF_*`:
`av[0]` — результат, `av[1]` — `list`, `av[2]` — `star`, `av[3]` —
`minDistance`, `av[4]` — `maxDistance`, `av[5..High(av)]` — звёзды-исключения.

- Минимум аргументов: `High(av) < 4` → исключение
  (`aScriptFun.pas:10009`); это 4 прикладных аргумента, т.е. в порте
  `require_min_argc(argument_count(av), 4, ...)` (см. семантику
  `argument_count` — `script_fun.cpp:59-61`: `av.size()-1`).
- `av[1]`: если `vkEmpty` — конвертировать в пустой массив; если не массив —
  исключение `"... - not array"` (`aScriptFun.pas:10010-10015`). В порте —
  `array_argument(av[1], "BuildListOfQuestPossibleLocations")`.
- `av[1].GetArray.Clear` (`aScriptFun.pas:10019`) — это **`TVarArrayEC.Clear`**,
  который через `ClearStorage` ставит `Count := 0`
  (`source/script/EC_Expression.pas:2491-2520`). Placeholder-ячейку, как
  скриптовый `ArrayClear` (`script_fun.cpp:5146-5155`), здесь **не** добавляют.
  В порте нужно чистить `ArrayData::items` **и** `ArrayData::named`.
- `av[0]` в конце = `Count` (`aScriptFun.pas:10075`).
- Если после всех фильтров `Count = 0`, в массив добавляется одна пустая ячейка
  `vkEmpty` (`aScriptFun.pas:10076`); в порте — `Value()`.
- Массив мутируется на месте; ячейки — `vkDword` с handle звезды
  (`aScriptFun.pas:10034-10036`).

### 3.2 Точный алгоритм

Далее `S` — звезда `av[2]`, `D[i]` — отсортированный по возрастанию
`S.StarDistances`, `D[0]` — сама `S` (расстояние 0).

1. **Очистка** `list` (§3.1).
2. **Первый проход — кандидаты** (`aScriptFun.pas:10020-10040`):
   ```
   I := 1
   while I < Galaxy.Stars.Count and D[I].Distance <= MaxDistance:
       Candidate := D[I].Star
       if D[I].Distance >= MinDistance
          and Candidate.ControlFaction = sfCoalition
          and Candidate.Status.CustomFaction = ''
          and Candidate.Battle = 0
          and Galaxy.KellerTargetStar <> Candidate
          and Candidate.IsConstellationVisible:
           Allowed := True
           for J := 5 .. High(av):
               if TStar(av[J]) = Candidate: Allowed := False
           if Allowed: list.Add(Dword(Candidate))
       I := I + 1
   ```
   - Индекс начинается с `1`: сама звезда `S` не попадает в список.
   - Цикл останавливается на **первом** `Distance > MaxDistance`, а не
     продолжает (список отсортирован). `Distance < MinDistance` не
     останавливает, а только отсеивает.
   - Сравнения `KellerTargetStar <> Candidate` и исключения — по указателю, в
     порте — по handle.
3. **Второй проход — вычистить системы с Kling** (`aScriptFun.pas:10041-10054`):
   идём по `list` с конца; для каждой звезды, если в её ростере
   `Star.Ships` есть хоть один `TShip.TypeId = stKling`, ячейка удаляется.
   Корабли-не-Kling не влияют.
4. **Третий проход — цели доминиаторских Kling** (`aScriptFun.pas:10055-10073`):
   по всем `Galaxy.Stars` (с индекса 0); если `Star.ControlFaction =
   sfDominators`, то для каждого Kling-корабля этой звезды с
   `OrderTarget is TStar` берётся `Candidate := OrderTarget as TStar` и
   удаляется из `list`, если он там есть. `Count` пересчитывается после каждого
   удаления; цикл досрочно останавливается, если список опустел.
5. **Финал** (`aScriptFun.pas:10074-10076`): `av[0] := list.Count`; если 0 —
   одна пустая ячейка.

Замечания, которые нельзя потерять:

- Все сравнения звёзд — по указателю/handle, не по `Id`.
- `OrderTarget` — `TObject` (`source/game/aShip.pas:167`), поэтому проверка
  `is TStar` обязательна: цель-планета/дыра/корабль игнорируется.
- RNG не участвует; `InventionLevels`, `Economy`, наука — не читаются.

### 3.3 Поля и вердикт: что моделируется, а что требует генерации

| Вход | Источник в оригинале | В порте | Вердикт |
|---|---|---|---|
| `Galaxy.Stars.Count`, список | `aGalaxy.pas:278` | `state.stars` | есть |
| `Star.StarDistances` | `aGalaxy.pas:652`, пересчёт `:11061-11082` | `star_distances()` `script_fun.cpp:646-661` | есть; пересчитывается на лету |
| `ControlFaction` | `aGalaxy.pas:633` | `StarInfo::control_faction` `script_fun.hpp:593` | есть |
| `Status.CustomFaction` | `aGalaxy.pas:36` | `StarInfo::custom_faction` `script_fun.hpp:600` | есть |
| `Battle` | `aGalaxy.pas:634` | `StarInfo::battle` `script_fun.hpp:595` | есть (хост/симуляция) |
| `KellerTargetStar` | `aGalaxy.pas:249` | **нет**; `keller_research_star` — другое поле (`script_fun.hpp:803`) | добавить `keller_target_star`; по умолчанию 0 = nil |
| `IsConstellationVisible` | `aGalaxy.pas:10997-11000` | **нет** | нужно `StarInfo::constellation` + `ConstellationInfo::visible` |
| `Star.Ships` (ростер) | `aGalaxy.pas:625` | выводится из `ShipInfo::star` (`script_fun.hpp:372`, как `StarShips`, `script_fun.cpp:4634-4660`) | структура есть; данных нет без генерации/хоста |
| `TShip.TypeId = stKling` | `aGalaxyStruct.pas:11` (`stKling = 0`) | `ShipInfo::type_id == 0`; константы `k_ship_type_kling` нет | добавить `k_ship_type_kling = 0` |
| `Ship.OrderTarget is TStar` | `aShip.pas:167` | `ShipInfo::order_target` handle (`script_fun.hpp:395`) + `ObjectAt(...)->kind` | структура есть; приказы Kling — только симуляция |
| `InventionLevels`/advancement | — | `PlanetInfo::invention_levels` | **не вход** `BuildList` |

Итог по вердикту:

- **Моделируется сейчас (host/тест):** дистанции, отсечки, фракция,
  `custom_faction`, `battle`, исключения, запись массива — без генерации.
- **Моделируется после добавления полей, но осмысленно только с данными:**
  видимость созвездия, `keller_target_star`, ростер/`type_id`/`order_target`
  кораблей. Поля можно завести и заполнять хостом; на реальных данных их
  заполняет генерация/симуляция.
- **Требует генерации/симуляции для достоверного вывода:** раскладка и
  членство созвездий, начальная `Visible`, значения `Battle`, AI-приказы
  Kling-кораблей, `KellerTargetStar` (миссия Keller). Без этого `BuildList`
  эквивалентна только на явных фикстурах, а не на «настоящей» галактике.

### 3.4 Про advancement (чтобы не приписать лишнего)

`BuildListOfQuestPossibleLocations` **не читает** `Planet.InventionLevels` и не
вызывает `CalcValue`. Формула advancement и выбор планеты живут в
`SF_FindPlanetByAdvancement` (`aScriptFun.pas:11587-11644`) и уже портированы
(`script_fun.cpp:4085-4135`). Квестовый сценарий может вызывать обе функции
подряд, но это разные входы.

## 4. Кластер созвездий

### 4.1 Точная семантика функций

| Функция | Pascal | Входы/выход | Что читает/пишет |
|---|---|---|---|
| `GalaxySectors` | `aScriptFun.pas:8795-8807` | 0 арг. → `Count`; 1 арг. → handle по 0-based индексу, иначе 0 | `Galaxy.Constellations` |
| `StarToCon` | `aScriptFun.pas:1699-1704` | `High(av)=1`; `av[0]=Dword(TStar(av[1]).Constellation)` | `TStar.Constellation`, без nil-проверки |
| `ConNear` | `aScriptFun.pas:1707-1731` | `High>=2`; 1, если любой `av[2..High]` — сосед `av[1]`, иначе 0 | `AdjacentConstellations`, сравнение указателей |
| `ConStars` | `aScriptFun.pas:1734-1742` | `High=1`; `av[0]=Stars.Count` | `Constellation.Stars` |
| `ConStar` | `aScriptFun.pas:1745-1756` | `High=2`; индекс `<0` или `>=Stars.Count` → 0, иначе handle | `Constellation.Stars[index]` |
| `SectorVisible` | `aScriptFun.pas:8854-8870` | `High>=1`; читает `Visible`, при 2-м арг. пишет | `Visible`; при `=1` и `MainPiratePlanet` в этом созвездии — `RestoreHiddenForm` всех созвездий |
| `ConName` | `aScriptFun.pas:1545-1553` | `High=1`; строка имени | `TConstellation.GetName` |
| `Name` (ветка) | `aScriptFun.pas:4484` | `TConstellation` → `GetName` | `GetName` |

Детали:

- `GalaxySectors` — это **именно** `Galaxy.Constellations`; отдельной сущности
  «сектор» нет (`aGalaxy.pas:278`). Индекс скриптовый, 0-based.
- `StarToCon` не проверяет `nil`: `TStar(nil).Constellation` даёт AV. Порт
  должен выбрать наблюдаемый сигнал (см. §8).
- `ConNear` — это **проверка соседства**, не поиск ближайшего. Порядок
  `AdjacentConstellations` не важен, важно только равенство.
- `SectorVisible`: при `Sector = nil` `av[0]` не присваивается; запись
  `Visible` выполняется только для не-nil. Ветка `RestoreHiddenForm` — чистая
  геометрия контуров (`aGalaxy.pas:7062-7075`) и скриптовых полей не меняет:
  в `script_fun` её можно не эмулировать.
- `GetName` (`aGalaxy.pas:7815-7822`) берёт локализацию по **позиции** в
  `Galaxy.Constellations` (`IndexOf(Self)+1`), не по `Id`. В порте без
  локализации имя хранится строкой в `ConstellationInfo::name`.

### 4.2 Записи и поля

Нужны только скриптово-наблюдаемые части `TConstellation`
(`aGalaxy.pas:512-530`):

```cpp
// TConstellation (source/game/aGalaxy.pas:512-530), наблюдаемая скриптами часть.
struct ConstellationInfo {
  std::uint32_t id = 0;                  // 1-based, порядок = Galaxy.Constellations
  std::uint32_t handle = 0;              // objects index + 1 (kConstellation)
  std::u16string name;                   // GetName fallback (локализации нет)
  bool visible = false;                  // TConstellation.Visible (:516)
  std::vector<std::uint32_t> stars;      // TConstellation.Stars (:519), handle, порядок AddStar
  std::vector<std::uint32_t> adjacent;   // AdjacentConstellations (:520), handle
  std::uint8_t home_distance_tier = 3;   // HomeDistanceTier (:515); целевые биндинги не читают
};
```

Дополнительно:

- `StarInfo::constellation` — `std::uint32_t` handle созвездия, `0` = не
  назначено (зеркало `TStar.Constellation`, `aGalaxy.pas:654`).
- `ScriptObjectKind::kConstellation` (`script_fun.hpp:67-75`);
  `ScriptFunState::constellations` (id = index+1, как `stars`/`holes`).
- Хелперы по образцу `HoleFor/FindHole/AddHole`:
  `AddConstellation`, `FindConstellation`, `ConstellationFor`,
  `AssignStarToConstellation(con, star)`. `AssignStarToConstellation`
  повторяет `AddStar`: `con.stars.push_back(star.handle)` и
  `star.constellation = con.handle` (`aGalaxy.pas:7425-7429`); обратной
  операции «убрать звезду» в оригинале нет, `ClearStars` не трогает
  `Star.Constellation` (`aGalaxy.pas:7465-7470`).
- `HomeDistanceTier` ни одним `SF_*` не читается (`grep` по
  `aScriptFun.pas` пуст; используется только в `aKling.pas:901`,
  `fGameSettings.pas:533` и в `InitializeConstellationDistanceTiers`,
  `aGalaxy.pas:5987-6009`). Поле заводится «на вырост», поведения не даёт.

### 4.3 Как сделать созвездия осмысленными

Два легальных источника данных:

1. **Host-seeded фикстуры (для среза и тестов).** Хост/тест создаёт 2–N
   `ConstellationInfo`, вручную выставляет `visible`, `stars`, `adjacent`,
   `name`, и вызывает `AssignStarToConstellation`. Это детерминированно и не
   изобретает поведение.
2. **Генерация (для «настоящей» галактики).** `GenerateGalaxyLayout`
   (`aGalaxy.pas:6229-6511`) создаёт 20 созвездий, назначает звёзды
   (`Constellation.AddStar`, `:7425-7429`), строит соседство по общим сегментам
   контуров (`:6171-6222`), а `InitializeConstellationDistanceTiers` +
   начальная `Visible` задаются на стадиях кампании
   (`aGalaxy.pas:5987-6009`, `source/screens/fGameSettings.pas:494-501`).
   Только после этого `StarToCon`, `SectorVisible`, `ConNear`,
   `IsConstellationVisible` становятся эквивалентны оригиналу.

Чего делать **нельзя**: присваивать созвездие «по индексу» (`AddStar` сам,
`index mod 20` и т.п.). Это не поведение оригинала, а изобретение порта; как
продакшн-правило неверно. Допустимо только как явная фикстура теста/хоста.

## 5. Рекомендуемый порядок срезов

Предлагаемый порядок — от дешёвого и полностью наблюдаемого к зависящему от
генерации:

1. **Срез A: записи и биндинги созвездий поверх host-seeded данных.**
   - `ConstellationInfo`, `StarInfo::constellation`, `kConstellation`,
     `ScriptFunState::constellations`, `Add/Assign/Find/ConstellationFor`.
   - `GalaxySectors`, `StarToCon`, `ConStars`, `ConStar`, `SectorVisible`
     (без `RestoreHiddenForm`), `ConNear` поверх `adjacent`.
   - `Name`/`ShortName` для `kConstellation` (ветка не нужна — общий
     `info->name`, `script_fun.cpp:169-202`); опционально `ConName`.
   - Разблокирует `StarToCon` (14), `SectorVisible` (13), `GalaxySectors` (8),
     `ConStars` (2), `ConStar` (1).
2. **Срез B: поля для `BuildList` и сама функция.**
   - `ScriptFunState::keller_target_star` (handle, 0 = nil; не путать с
     `keller_research_star`), `k_ship_type_kling = 0`.
   - Хелпер ростера звезды (общий с `StarShips`: скан `state.ships` по
     `ship.star == star.handle`).
   - `BuildListOfQuestPossibleLocations` целиком по §3.2, с тестами на
     фикстурах. Генерация не требуется.
3. **Срез C (отдельно, не в `script_fun`): генерация/симуляция.**
   - Раскладка 20 созвездий, членство, контуры, соседство, начальная
     `Visible`, `HomeDistanceTier`, `Battle=0`.
   - AI-приказы Kling (`OrderTarget`), миссия Keller (`KellerTargetStar`).
   Только этот срез делает вывод A/B «настоящим» на реальной галактике.

Отложить: `RestoreHiddenForm`/геометрию контуров, `MapCenter`,
`HideSpecialConstellation`, save/load созвездий, `HomeDistanceTier` как
наблюдаемое поведение, полную симуляцию Keller/доминиаторов.

## 6. План тестов (детерминированный, host-seeded)

Стиль — `port/cpp/tests/game/script_fun/script_fun_tests.cpp` (`Program` +
`declare` + `make_program`). RNG в кластере и `BuildList` не участвует, поэтому
все сценарии детерминированы.

**Созвездия (срез A):**

1. Хост создаёт 2–3 `ConstellationInfo`, заполняет `stars`/`adjacent`/`name`,
   `AssignStarToConstellation` ставит обе стороны.
2. `GalaxySectors()` → число; `GalaxySectors(i)` → handle; `i<0`/`i>=count` → 0.
3. `StarToCon`: звезда с членством → handle; без членства → 0; nil-звезда —
   зафиксировать выбранный сигнал.
4. `ConStars`; `ConStar` (0, валидный, отрицательный, большой → 0).
5. `ConNear`: прямой сосед → 1; не сосед → 0; несколько кандидатов; пустой
   `adjacent` → 0.
6. `SectorVisible`: чтение; запись `1`/`0`; nil-созвездие не падает;
   `main_pirate_planet` → планета → звезда → созвездие; проверить, что
   `RestoreHiddenForm` не меняет скриптовых полей.
7. `Name`/`ConName` для `kConstellation` → `name`; `kHole` уже `"NameError"`.

**`BuildList` (срез B):**

8. Отсечки: звезда `S` в (0,0); другие на расстояниях 10/20/30; `min=10`,
   `max=20` → проходит только 20; `S` не попадает; `max<10` → пусто;
   `min>max` → пусто.
9. Фильтры: `sfPirates`/`sfDominators` не проходят; непустой
   `custom_faction` не проходит; `battle != 0` не проходит.
10. `keller_target_star == candidate` исключает только этого кандидата.
11. `visible`/членство: `visible=true` проходит; `false` — нет; `constellation=0`
    — нет (зафиксировать как выбранное расхождение с AV).
12. Исключения `av[5..]`: перечисленные handle удаляются; повторные — без
    эффекта.
13. Второй проход: кандидат с Kling (`type_id=0`) в ростере удаляется;
    с не-Kling (ranger/pirate) — остаётся.
14. Третий проход: доминиаторская звезда с Kling и `order_target` = кандидат
    → кандидат удаляется; `order_target` на планету/дыру игнорируется;
    цель, которой нет в списке, — без эффекта.
15. Пустой результат → одна пустая ячейка, `av[0]=0`.
16. Массив предварительно заполнен мусором → полностью очищается (и `items`,
    и `named`).
17. Arity `<4` → исключение; не-массив → исключение.

## 7. Чек-лист интеграции

- [ ] Один последовательный срез `script_fun`; правит только
      `port/cpp/include/srhd/game/script_fun/script_fun.hpp`,
      `port/cpp/src/game/script_fun/script_fun.cpp` и тесты.
- [ ] Новые записи аддитивны; существующие биндинги не меняют поведение.
- [ ] `constellations` — порядок создания, `id = index+1`,
      `handle` в общем `objects` (`kConstellation`), чтобы handle не
      пересекались с `kHole`/`kStar`.
- [ ] `AssignStarToConstellation` ставит обе стороны; автоматического
      присвоения в `AddStar` нет.
- [ ] `BuildList` чистит `items` и `named`, пишет handle'ы, сохраняет порядок
      проходов (кандидаты → Kling-ростер → цели доминиаторов Kling).
- [ ] `keller_target_star` — отдельное поле; `keller_research_star` не трогать.
- [ ] `k_ship_type_kling = 0` рядом с `k_ship_type_pirate`/`k_ship_type_ranger`
      (`script_fun.hpp:238,241`).
- [ ] Ростер звезды — общий хелпер с `StarShips`, сранение `ship.star` с
      handle звезды.
- [ ] `RestoreHiddenForm` в `SectorVisible` — no-op (геометрия).
- [ ] Обновить только собственную D-доку; не трогать `acceptance-status.md`,
      `c2-performance-baseline.md`, `vita-test-kit.md`, `agent-execution-plan.md`.
- [ ] `ctest`, ASan/Debug, Vita `psp2cgc`, `verify_vita_run.py` — зелёные.

## 8. Риски и открытые вопросы

Риски:

1. **Nil-семантика.** `StarToCon` на nil-звезде (`aScriptFun.pas:1702`) и
   `IsConstellationVisible` на несвязанном созвездии (`aGalaxy.pas:10999`)
   в оригинале дают AV. Порт должен выбрать сигнал (0/исключение) и
   зафиксировать расхождение тестом.
2. **Пространство handle.** `kConstellation` требует веток в `Name`/
   `ShortName` только если имя не задано; `kHole` уже обработан
   (`script_fun.cpp:189-204`). Смешивать handle созвездий и звёзд нельзя.
3. **`Ship.TypeId`.** `stKling = 0` — валидный `type_id`, но сейчас нет
   константы; легко случайно сравнить с `k_owner_*` или `k_star_faction_*`.
4. **Ростер звёзд.** Порт выводит `Star.Ships` из `ShipInfo::star`; оригинал
   держит список `TStar.Ships`, включающий часть docked/hyperspace-кораблей.
   После появления симуляции нужно подтвердить эквивалентность (особенно
   `InHyperspace`/`OrderTarget`).
5. **Кэш дистанций.** Оригинал пересчитывает `StarDistances` при генерации/
   загрузке и не обновляет при смене координат (`aGalaxy.pas:652`), порт
   считает на лету. Расхождение возможно только если скрипт двигает звезду
   после генерации.
6. **Точность координат.** `StarInfo::x/y` — `int32`, оригинал
   `TStar.Position` — `TPointF` (Single). `StarDistances` хранит `Round`, но
   на границах округления целые и дробные координаты могут дать разницу в 1.
7. **`SectorVisible` при nil.** В оригинале `av[0]` не присваивается; порт
   вернёт 0 — малое, но наблюдаемое расхождение.
8. **`BuildList` без генерации.** На пустой/частичной модели результат будет
   пустым или отфильтрованным не как в игре; это ожидаемо и должно быть
   покрыто явными фикстурами, а не выдаваться за «настоящую» галактику.

Открытые вопросы:

1. Добавлять ли `ConstellationInfo`/`kConstellation` сейчас, или дождаться
   генератора контуров? (Рекомендация: сейчас, host-seeded.)
2. Какой сигнал выбрать для nil-звезды в `StarToCon`/`BuildList`: `ScriptError`
   или 0? (AV оригинала наблюдаемо не воспроизвести.)
3. Считать ли несвязанную звезду (`constellation = 0`) «невидимой» в
   `BuildList` (рекомендация: да, иначе тесты без полной модели невозможны)?
4. Нужен ли `home_distance_tier` в записи уже сейчас, если ни один целевой
   биндинг его не читает? (Дёшево, но поведения не даёт.)
5. Моделировать ли `KellerTargetStar` как handle на `ScriptFunState` с
   host-сеттером, учитывая, что в оригинале его ставит только симуляция
   (`aKling.pas:997-1019`), а скриптового биндинга нет?
6. Включать ли `ConName` в тот же срез, что и `Name`-ветку созвездия?
7. Точное число живых вызовов `ConNear`/`StarToCon`/`SectorVisible` требует
   корпуса `PC_*.scr`, которого в репозитории нет.
