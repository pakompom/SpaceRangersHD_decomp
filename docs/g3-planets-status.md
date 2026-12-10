# G3 — генерация галактики: планеты

## Что сделано

Третий срез генератора (`docs/galaxy-generation-implementation-plan.md`).
`srhd_game_generation` теперь наполняет `GeneratedGalaxy::planets`, домашнюю и
специальную звёзды, главную пиратскую планету и `map_diameter`. Standalone:
слайс/VPK не менялись (модуль не подключён), тестов **43** (`generation_tests`
расширены: G2 tier-правило уточнено, добавлен `test_planets`).

## Модель

`GeneratedPlanet{id, star, index_in_star, orbit_radius, orbit_angle_degrees,
orbital_velocity, radius, owner, race, government, economy,
research_level_percent, research_level_step, is_main_pirate_planet,
invention_levels[20]}`. `GeneratedStar::system_radius`. В `GeneratedGalaxy` —
`planets`, `home_star`, `home_planet`, `special_star`, `main_pirate_planet`,
`map_diameter`.

## Алгоритм (сверено с `aGalaxy.pas`/`aPlanet.pas`)

- **Число планет** (`aGalaxy.pas:4582-4591`): индекс 2 → 7/0 (Solar), 0..4 → 6/3,
  70 → 3/спец-10 (главная пиратская), 71 → 5/спец-11 (специальная звезда), иначе
  `NextRandomIntRange(3,6)` по `Star.RandomState` и `Inhabited` с клампами
  (`div 2 + rand(0,1)`, `≤ round(2·Total/3)`, `≤ 3`).
- **Звезда**: `system_radius` — fallback-константа (в оригинале из `Main.dat`).
- **Seed планеты** — из потока A (`NextRandomIntRange(100000, MaxInt, ...)`),
  дальше `InitGenerated` использует собственный LCG планеты.
- **Орбита** (`aPlanet.pas:690-696`): первая `radius + system_radius + 350`,
  далее `prev.orbit + prev.radius + radius + 200 + Round(200 − remap(k,1,6,0,200))`
  (`k` = число уже добавленных планет); строго возрастает.
- **Скорость/угол** (`:697-698`): `(rand(0,1)·2−1)·(4.5 − k/2)`, угол 0..359.
- **Владелец/раса** (`aPlanet.pas:547-560`): по индексу созвездия —
  `0,6→Maloc`, `1,5→Peleng`, `2,7→Human`, `3,8→Feyan`, `4,9→Gaal`, иначе
  `rand(0,4)`; owner == race (0..4). Необитаемые — `owner=oiUninhabited(6)`,
  `race=0`. Главная пиратская планета — `owner=oiPirate(7)`, флаг.
- **Правительство/экономика** (`:753-766`): government `rand(0,4)`; экономика по
  весам Ag/Mixed/Industrial (fallback `1/1/1`, включая буквальный двойной вес Ag)
  → 0..2.
- **Наука** (`:769-775`, `3635-3677`): уровни 1, затем
  `InitialInventionBoostCount` (5..9 по расе) инкрементов случайных треков
  (уровень ≤ 3), `research_level_percent=rand(20,40)`,
  `research_level_step=rand(5,10)`.
- **Дом/спец/пират**: `home_star/home_planet` — первая планета расы игрока (иначе
  первая обитаемая, иначе первая); `special_star=71`; `main_pirate_planet` —
  пиратская планета звезды 70.
- **Tier/visible** пересчитаны от домашнего созвездия: home → tier 0 и visible;
  прямые соседи → tier 1 и visible; соседи соседей → tier 2; остальные → tier 3.
- **map_diameter** — максимум по звёздам `Round(last.orbit + last.radius + 800)·2`.

## Проверка

`test_planets`: число планет по индексам; орбиты строго возрастают в звезде;
угол 0..359; `|v| ≤ 4.5`; `owner 0..7`, `race 0..4` (0 у необитаемых),
`economy 0..2`; `invention_levels 1..3`; `main_pirate_planet` помечена и на
звезде 70; домашнее созвездие tier 0 и visible; `map_diameter` по формуле.
`test_constellations` уточнён: `visible ⇔ tier ≤ 1`. Детерминизм сравнивает и
планеты/сводные поля. host Release и ASan — **43/43**.

## Отложено / расхождения

- Владелец/раса берутся по `Star.Constellation`, а не по `ContainsPoint`
  (геометрии нет); балансировка на наименее представленную расу опущена.
- Радиус планеты/звезды — fallback-константы (нет `Main.dat`-шаблонов).
- `SelectCurrentInvention` упрощён (без `RequiredMainTech`/`Chance`); спутники,
  кольца, товары, население, магазины, поверхностный лут, астероиды — отложены.
- `government` без `GovernmentRollThresholds`.
- **G4**: мост `apply_generated_galaxy` → `ScriptFunState` + слайс/verify.
- VPK/`verify_vita_run.py` не менялись.
