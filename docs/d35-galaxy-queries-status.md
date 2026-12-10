# D35 — запросы по галактике и флаги

## Что сделано

После D34 крупные цели упирались в новые подсистемы, но нашёлся ещё один
самодостаточный набор: `FindPlanet` (поиск планеты у звезды) и
`ControlledSystems` (счёт звёзд фракции) идут по уже имеющимся полям, а флаги
`NoLanding`/`NoJump`, `HullType`, `ShipPilotRace` — тонкие обёртки над одним
значением. Неизвестных функций `97 → 91`, биндингов `197 → 203`.

| Функция | Живых вызовов |
|---|---:|
| `FindPlanet` | 28 |
| `NoLanding` | 15 |
| `ControlledSystems` | 14 |
| `NoJump` | 4 |
| `HullType` | 1 |
| `ShipPilotRace` | 1 |

## Биндинги

- `FindPlanet(star, filters[, min%, max%])` — планеты звезды, которые не
  исключает ни один токен `NotMaloc/NotPeleng/NotPeople/NotFei/NotGaal/NotKling/
  NotPirateClan/NotNone`, затем одна по окну дробей:
  `I := Round((Count-1)*min); J := Round((Count-1)*max); I +=
  NextRandomIntRange(0, J-I, Star.RandomState)`. Пустой фильтр — все планеты;
  нет совпадений — `0`.
- `ControlledSystems(faction)` — число звёзд с этим `ControlFaction` и пустым
  `Status.CustomFaction`.
- `NoLanding(planet|ruins[, flag])` — блок `NoLanding` у планеты или руин.
- `NoJump([flag])` — `GetPlayer.NoJump`.
- `HullType(ship|hull[, type])` — `THull.HullType`; для корабля — через
  установленный корпус.
- `ShipPilotRace(ship[, race])` — `TShip.PilotRace`, `-1` для nil-корабля.

## Модель

- `StarInfo::random_state` (`TStar.RandomState`) — поток для выбора планеты.
- `PlanetInfo::no_landing`, `ShipInfo::no_landing`, `ShipInfo::pilot_race`.
- `ScriptFunState::no_jump` (флаг игрока).

## Что показал прогон

- host `ctest` — 38/38 (Release и ASan).
- Корпус: `97 → 91`.
- Vita3K, блок `running galaxy planet queries`:
  ```
  galaxy queries: find 1 coalition 1 dominator 1 noland 1 nojump 1 hull 3 pilot 3
  ```

## Проверка

- `script_fun_tests`: `test_galaxy_planet_queries` — `FindPlanet` с фильтрами
  владельцев (выбор единственной подходящей и `0` при полном исключении),
  `ControlledSystems`, запись `NoLanding`/`NoJump`, `HullType` (по предмету и
  через корабль), чтение/запись `ShipPilotRace`.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- `FindPlanet` при пустом фильтре включает все планеты: у оригинала `J` после
  пропущенного цикла фактически не определён, порт трактует это как «фильтров
  нет».
- `Star.RandomState` в оригинале — поле звезды, инициализируется при генерации;
  порт держит его на `StarInfo` со стартом 0.
- `ShipPilotRace`/`HullType` — тонкие: `pilot_race` пишется, но `RaceToOwner`-
  потребители (`IsMicroModuleRaciallyRestricted`) в порту не моделируются.
