# D38 — дыры (`GalaxyHoles`, `StarHoles`, `Hole*`, `HoleCreate2`)

## Что сделано

Параллельный дизайн (`docs/holes-constellations-design.md`) показал, что весь
кластер дыр — это поля новой записи `THole` плюс чистая позиция
`SeededRandomIntRange`, а созвездия требует генерации. D38 берёт дыры целиком.
Неизвестных функций `83 → 74`, биндингов `216 → 227`.

| Функция | Живых вызовов |
|---|---:|
| `StarHoles` | 24 |
| `HoleTurnCreate` | 15 |
| `HoleX1` | 13 |
| `HoleY1` | 13 |
| `HoleX2` | 8 |
| `HoleY2` | 8 |
| `HoleCreate2` | 7 |
| `HoleMap` | 6 |
| `HoleStar2` | 1 |
| `GalaxyHoles`, `HoleStar1` | по вызову/ноль, добавлены парными |

## Модель

- `HoleInfo` (`THole`, `aGalaxy.pas:576`): `id`, `handle`, `star1`/`star2`
  (**скриптовые handle** звёзд, `0 = nil`), `position1_x/y`, `position2_x/y`
  (`float`, как `TPointF.Single`), `created_turn`, `hole_type`,
  `arcade_map_name`.
- `ScriptFunState::holes` — `TGalaxy.Holes` в порядке создания;
  `kHole` добавлен в `ScriptObjectKind`, хелперы `AddHole`/`HoleFor`/`FindHole`.
- `SF_Name`/`SF_ShortName` для дыры отвечают `NameError` (как оригинал:
  `THole` не в списке именованных типов).

## Семантика

- `GalaxyHoles([index])` — число дыр или handle по индексу.
- `StarHoles(star[, index])` — число дыр, где `Star1 = star` или `Star2 = star`
  (сравнение по handle), либо handle дыры по 0-based индексу; порядок — порядок
  создания.
- `HoleStar1/2(hole[, star])`, `HoleX1/Y1/X2/Y2(hole[, v])` (`Round(Single)`),
  `HoleTurnCreate`, `HoleMap` — чтение/запись полей; nil-дыра даёт `0`/`""`.
- `HoleCreate2(star1, star2[, arcade_map])` — создаёт обычную дыру
  (`hole_type = 1`, `created_turn = CurrentTurn`). Позиции
  `X = sin(Angle)*Radius`, `Y = cos(Angle)*-Radius`, где `Angle`/`Radius` берутся
  `SeededRandomIntRange(0,359)`/`(1000,2000)` от **неизменяемого**
  `Galaxy.RandomState` — все четыре отрисовки используют одно значение, поэтому
  оба конца совпадают, как в оригинале. `HeadingDegreesToRadians` считается
  через новый модуль `space`.

## Что показал прогон

- host `ctest` — 39/39 (Release и ASan).
- Корпус: `83 → 74`.
- Vita3K, блок `running holes` (две звезды, `turn = 10`, дефолтный
  `random_state`):
  ```
  holes: count 1 touching 1 x 1065 turn 10 map arc
  ```

## Проверка

- `script_fun_tests`: `test_holes` — `HoleCreate2` создаёт дыру, `GalaxyHoles`
  считает/индексирует, `StarHoles` считает/индексирует, `HoleStar1/2` возвращают
  звёзды, `HoleX1 == HoleX2` (общий seed), `HoleTurnCreate`, `HoleMap`
  читает/пишет.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- `HoleMamaCreate` (Blazer-дыра) не перенесён: нужны `BlazerShip`, позиция
  игрока и геометрия `SafeRadius`.
- Созвездия (`GalaxySectors`, `StarToCon`, `ConStars`, `ConStar`,
  `SectorVisible`, `ConNear`) — отдельный срез (`docs/holes-constellations-design.md`,
  D38-B): нужна модель `ConstellationInfo` и членство звёзд, которое заполняет
  генерация или хост.
- Авто-спавн/истечение дыр по ходам и save/load новых записей не моделируются.
- Положение дыры хранится `float` (как `Single`); `Round` — `delphi_round`.
