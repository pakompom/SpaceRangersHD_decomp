# D32 — звёздный состав и соседство

## Что сделано

D31 оставил среди лидеров `Dist` (83) и `StarNearbyStars` (51). `Dist` требует
позиций планет/мест/предметов (орбиты), которых у порта нет, поэтому D32 берёт
**звёздное соседство** — оно опирается только на координаты звёзд, которые
`StarInfo` уже хранит. Неизвестных функций `109 → 105`, биндингов
`184 → 189`.

`Dist`/`Angle`/`Dist2Star` и планетарные позиции уходят в отдельную задачу
(«космическая геометрия»).

| Функция | Живых вызовов |
|---|---:|
| `StarNearbyStars` | 51 |
| `GalaxyStars` | 44 |
| `DistToNearestEnemySystem` | 2 |
| `StarCustomFaction` | 2 |
| `StarNearbyStarsDist` | 0 (парная, добавлена) |

## Модель

`StarInfo` получил `custom_faction` (`TStar.Status.CustomFaction`). Она нужна
`StarCustomFaction` и `DistToNearestEnemySystem`; очистка не пересчитывает
`control_faction`, потому что `ResetControlFaction` (`aGalaxy.pas:10474`) читает
стоянки кораблей и владение планетами, которых порт не симулирует.

Добавлены константы `k_star_faction_coalition/dominators/pirates` (0/1/2).

## StarDistances

`TStar.StarDistances` (`aGalaxy.pas:652`) — список **всех** звёзд галактики,
включая саму звезду (индекс 0, расстояние 0), отсортированный по округлённому
`PointDistance` по возрастанию. Порт пересобирает его на лету из целых координат
`StarInfo::x/y` (`star_distances`): `Round(sqrt(dx²+dy²))`, `std::stable_sort`
сохраняет порядок создания для равных расстояний — как bubble-sort оригинала,
который равные не меняет.

`GalaxyStars()` — `Galaxy.Stars.Count` (без проверки аргументов, как в
оригинале). `StarNearbyStars(star, i)` / `StarNearbyStarsDist(star, i)` —
`StarDistances[i].Star`/`.Distance` при `i` в `[0, Stars.Count)`, иначе `0`/`0`;
nil-звезда отвечает `0`. `DistToNearestEnemySystem(star)` идёт по списку до
первой звезды с `control_faction = sfDominators` **или** непустым
`custom_faction` и отвечает её расстоянием, иначе `-1` (nil-звезда — `-1`, где
оригинал разыменовывает nil).

## Что показал прогон

- host `ctest` — 38/38 (Release и ASan).
- Корпус: `109 → 105` (добавленные `StarNearbyStarsDist` в корпусе не
  вызывается).
- Vita3K, блок `reading star neighbourhood` (три звезды на прямой
  `(0,0)`, `(30,40)`, `(60,80)`, вторая — доминаторская):
  ```
  star neighbourhood: count 3 self 1 near 1 dist 50 enemy 50 cf Pirates
  ```

## Проверка

- `script_fun_tests`: `test_star_neighbourhood` — count, self на индексе 0,
  ближайший сосед, расстояния `50/100/100` с порядком при равенстве,
  `DistToNearestEnemySystem` (`-1` без врага, `50` после назначения доминатора),
  чтение/запись `StarCustomFaction`.
- Vita-сборка, прогон Vita3K, `verify_vita_run.py` → `PASS`.

## Известные расхождения

- `StarDistances` в оригинале — кэш, который пересобирается при генерации и
  загрузке, а сеттеры координат его не трогают; порт считает список при каждом
  вызове, поэтому после `ShipSetCoords`/смены координат он сразу актуален.
- `StarCustomFaction('')` не вызывает `ResetControlFaction` (см. модель выше).
- `Dist`/`Angle`/`StarNearbyStars` для планет/мест/предметов не перенесены:
  `TPlanet.GetPosition = PolarToPoint(Orbit)` и `TScriptPlace.GetPoint` требуют
  модели орбит (радиус+угол от звезды), которой у порта нет.
