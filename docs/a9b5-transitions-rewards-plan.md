# A9b5 — аркада: переходы карт, выход из боя и награды

Планировочный документ, не срез: `port/cpp` и другие документы не меняются,
коммитов нет. Новый файл — только этот. A9b5 детализирует §6
`docs/a9b-arcade-extensions-plan.md:484-548` и продолжает аркадную линию
A9a/A9b, не вводя новых букв в очередь `docs/agent-execution-plan.md`.

Исследование — по `SRHDW-release-2025-10-13/source/arcade`:
`ab_MainForm.pas`, `ab_ShipAI.pas`, `ab_Ship.pas`, `ab_Space.pas`,
`ab_Zone.pas`, `ab_Global.pas`; порт —
`port/cpp/include/srhd/game/arcade/{world,map,camera,sph}.hpp`,
`port/cpp/src/game/arcade/{world,map,camera,sph,collision}.cpp`,
`port/cpp/tools/srhd_vita_slice.cpp`,
`port/cpp/tests/game/arcade/*_tests.cpp`, `port/cpp/CMakeLists.txt`.

Обозначения: `ab_MainForm.pas:2791` — строка Pascal из release-дерева;
`world.cpp:286` — строка порта. Углы — градусы; долгота `[0,360)`, полярный
`0..180`; курс (`bearing`) — по часовой стрелке от «вверх». Расстояния — arc
units на сфере радиуса `SphereRadius` (`ab_Global.pas:95`, по умолчанию 1000),
один тик — 20 мс (`ab_MainForm.pas:590`). Радиус зоны в units:
`Pi * SphereRadius * RadiusDegrees / 180` (`ab_Zone.pas:174`).

> Терминологическая оговорка та же, что в A9/A9a/A9b: A9b5 — подфаза
> аркадной линии, не `docs/agent-execution-plan.md`.

## 0. Цель и текущее состояние

Цель A9b5 — довести до реализуемого плана три связанные вещи:

1. вход игрока в зону выхода `Kind=2/3/4` и детерминированный переход к
   следующей аркадной карте;
2. экран победы, выход из боя (`BeginBattleExit`) и выбор следующей карты
   после победы;
3. награды за уничтожение врагов (`GetRewardItem`/`ApplyDamage`) и
   обновление кампанийных статов без переноса всей экономики в ядро.

Текущее состояние порта (важно: оно уже отличается от A9a-плана):

- `World::objective()` возвращает только `kActive/kVictory/kDefeat`
  (`world.hpp:28`, `world.cpp:286-300`); `kReachedExit` и проверки зон
  `Kind=2..4` нет.
- `World::step()` не принимает ввод, не проверяет зоны выхода, не содержит
  наград: порядок `++tick → update_ai → update_state → advance →
  projectiles → hits` (`world.cpp:389-401`).
- `World::spawn_demo` ставит игрока/ИИ детерминированно, но в центр зоны, а не
  в `ab_Zone_RandomPosition` (`world.cpp:211-274`).
- `ArcadeMap` уже содержит `zones`, `zone_links`, точки и линии
  (`map.hpp:53-62`), но графа аркадных пространств (`TabSpace`) нет.
- Слайс один раз грузит `DATA/ABMap/2Stars.map`, рисует карту и запускает
  `spawn_demo` (`srhd_vita_slice.cpp:2387-2402, 2559-2572`); переходов нет.
- Камера вынесена в `ArcadeCamera` (`camera.hpp:8-23`); анимации
  `D=21000→2300/2300→21000` нет.
- Награды/предметы в порту есть в `script_fun`/`models` (например,
  `CreateGeneratedEquipment`, `script_fun.cpp:2026`), но `srhd_game_arcade`
  от них не зависит и не должен зависеть.

Граница A9b5: headless-модель перехода, победы/выхода и награды. Слайс
отвечает за камеру, загрузку `.map`, экран победы и запись статов в
`Galaxy`/`Player`. Реальные каталоги карт, GAI-ассеты и кампанийный профиль —
отложены (§5.2).

## 1. Вход в зону `Kind=2/3/4` и смена карты

### 1.1 Нативный триггер

Каждый тик в боевом режиме после `UpdateState`/`Advance` всех объектов
(`ab_MainForm.pas:2768-2790`) выполняется проверка:

```text
GetPlayer <> nil
PlayerArcadeShip <> nil
PlayerArcadeShip.Health > 0
PlayerArcadeShip.InsideCurrentZone
PlayerArcadeShip.CurrentZone.Kind in [2..4]
```

Источник: `ab_MainForm.pas:2791-2792`. Если условие истинно, `NextArcadeSpace`
сбрасывается и выбирается выход (`ab_MainForm.pas:2793-2803`):

- `GetPlayer.Order = soJumpHole` → `BeginBattleExit` (`ab_MainForm.pas:2795`);
- иначе → `BeginMapTransition` (`ab_MainForm.pas:2796-2802`).

`InsideCurrentZone` вычисляется в `TabShipAI.UpdateState` через
`ab_Zone_FindContainingOrNearest` (`ab_ShipAI.pas:376-385`,
`ab_Zone.pas:469-498`). Функция перебирает только зоны `Kind < 5`, проверяет
`Distance < Zone.Radius` и возвращает `True` при первом попадании
(`ab_Zone.pas:483-493`). `Zone.Radius` — units, не градусы
(`ab_Zone.pas:172-175`).

### 1.2 Что означает `Kind=2/3/4`

| Kind | Роль | Источник |
|---|---|---|
| 0 | обычная зона спавна ИИ/предметов | `ab_MainForm.pas:2302-2305` |
| 1 | зона спавна игрока (белая) | `ab_MainForm.pas:2295-2301` |
| 2 | выход (красный) | `ab_Zone.pas:188-189` |
| 3 | выход (зелёный) | `ab_Zone.pas:190` |
| 4 | выход (синий) | `ab_Zone.pas:191` |
| 5 | стена/барьер | `ab_Zone.pas:192`, `ab_MainForm.pas:2315-2325` |
| 6..8 | стены/барьеры при наличии врагов | `ab_MainForm.pas:2315-2325` |
| 10 | специальная зона (не выход) | `ab_Zone.pas:562-575` |

Важно: `Kind=2/3/4` **не кодирует адрес следующей карты**. Все три вида — один
и тот же триггер «выйти из текущего пространства». Куда именно лететь, решает
маршрут `RouteSpaces`/`NextArcadeSpace`; цвет/вариант выхода выбирается по
`ab_SpaceLink_FindExit` из цветовой секции карты (`ab_MainForm.pas:2194-2245`),
а не по `Kind`. Поэтому в порту достаточно проверки `kind ∈ {2,3,4}` и
отдельного выбора следующего пространства.

### 1.3 Нативная последовательность смены карты

1. `BeginMapTransition` (`ab_MainForm.pas:2055-2071`):
   `CloseVictory`, `ArcadeViewMode=1`, отмена подбора груза, удаление всех
   аркадных объектов кроме `PlayerArcadeShip`, `TransitionSpeed=10`.
2. `TimerTakt`, режим 1 (`ab_MainForm.pas:2712-2724`): `SphereCameraDistance`
   растёт шагом до 1000 (ускорение `+20`, замедление `−5`) до
   `SphereRadius + SphereFarCameraOffset` (=`R+20000`), затем `EnterMapView`.
3. `EnterMapView` (`ab_MainForm.pas:2074-2143`): `ArcadeViewMode=2`, камера
   `1000 + SphereNearCameraOffset`, строится `ShipPath`; если
   `NextArcadeSpace=nil`, маршрут пересчитывается
   `BuildSpaceRoute(RouteSpaces, CurrentArcadeSpace, EndArcadeSpace)`
   (`ab_MainForm.pas:2127-2132`).
4. Движение по карте (`ab_MainForm.pas:2594-2637`): корабль идёт по
   `ShipPath` к `NextArcadeSpace`; по прибытии
   `CurrentArcadeSpace := NextArcadeSpace` и узел удаляется из маршрута
   (`ab_MainForm.pas:2608-2611`). Если в пространстве есть корабли и
   `RandomRange(1,100) <= Danger`, вызывается `EnterCurrentSpace`
   (`ab_MainForm.pas:2612-2622`); иначе маршрут продолжается без боя.
5. `EnterCurrentSpace` (`ab_MainForm.pas:2146-2421`): режим 3, загрузка
   `SelectedMapName` (скриптовый случай) или `CurrentArcadeSpace.MapPath`
   (`ab_MainForm.pas:2180-2186`), пересборка зон/связей/стен, спавн игрока в
   `Kind=1` (fallback `Kind=0`) и ИИ в `Kind=0`
   (`ab_MainForm.pas:2290-2310`), снимок камеры
   `view=player`, `bearing=0`, `D=R+20000`
   (`ab_MainForm.pas:2413-2417`).
6. `TimerTakt`, режим 3 (`ab_MainForm.pas:2698-2710`): `D` уменьшается шагом
   `Max(10, (D-(R+Near))/20)` с ускорением `+50`/`−10` до `R+Near`
   (=2300), затем `ResetBattleControls`.

`SphereNearCameraOffset=1300`, `SphereFarCameraOffset=20000`
(`ab_Global.pas:97-98`). `BuildSpaceRoute` — обратный Дейкстра по
`Danger + 0.001` (`ab_MainForm.pas:3664-3738`), поэтому маршрут детерминирован
при одинаковых весах.

### 1.4 Что добавляет порт

В `World` вводится latch-событие выхода, но не загрузка карт:

```cpp
enum class ObjectiveKind { kActive, kReachedExit, kVictory, kDefeat };
enum class ExitReason { kNone, kZone, kVictoryExit, kJumpHole, kBattleExit };

struct ExitEvent {
  ExitReason reason = ExitReason::kNone;
  int from_space = -1;
  int exit_zone = -1;
  int tick = 0;
};
```

`kZone` — автоматический вход в `Kind=2..4`, `kVictoryExit` — подтверждение
на панели победы, `kJumpHole`/`kBattleExit` — ветки выхода из боя. Слайс
вызывает `World::request_exit(reason)` после подтверждения на панели; ядро
больше ничего про экран не знает.

В `WorldConfig`:

```cpp
bool jump_hole_exit = false;      // slice: GetPlayer.Order = soJumpHole
int ai_ship_count = 3;
bool rewards_enabled = true;      // !RandomRewardsDisabled
unsigned int reward_seed = 1;
```

`World::step()` после `advance`/`resolve_projectile_hits` вызывает
`update_objective_and_exit()`:

```text
player = найти is_player
player_alive = player != null && player.health > 0
if player_alive:
    for zone in zones_:
        if zone.kind in {2,3,4}:
            radius = pi * R * zone.radius_degrees / 180
            if spherical_distance(player.state, zone, R) < radius:
                exit_event_ = ExitEvent{
                    reason = jump_hole_exit ? kJumpHole : kZone,
                    from_space = current_space_, exit_zone = zone_index,
                    tick = tick_ }
                objective_ = kReachedExit
                break
```

Правила:

- событие ставится **один раз**; повторные тики внутри зоны его не меняют;
- `take_exit_event()` забирает событие и очищает latch;
- если игрок мёртв в тот же тик, событие не ставится (натив требует
  `Health > 0`, `ab_MainForm.pas:2791`);
- победа и выход не взаимоисключающи: `enemies_defeated()` и
  `exit_event()` — отдельные флаги. Если последний враг погиб и игрок в
  `Kind=2..4` в один тик, натив сначала показывает победу, затем
  `BeginMapTransition` её закрывает (`ab_Ship.pas:157-181` +
  `ab_MainForm.pas:2791-2804`); в порту приоритет отдаётся событию выхода, а
  `kVictory` остаётся наблюдаемым флагом для тестов/HUD.

Загрузка следующей карты остаётся в слайсе/сессии:

```cpp
void World::enter_space(const ArcadeMap& map, unsigned int seed);
void World::request_exit(ExitReason reason); // панель победы/скрипт
// enter_space копирует zones/points/lines, очищает ships/projectiles/rewards/exit,
// сбрасывает objective в kActive и вызывает spawn_demo-подобный спавн.
```

Сессия на `ExitEvent` делает:

```text
if reason in {kJumpHole, kBattleExit}: BeginBattleExit-ветка (без новой карты)
else:
    route = journey.plan_route(from_space, end_space)
    next = journey.next_space()
    if next >= 0:
        map = map_catalog.load(journey.space(next).map_path)
        world.enter_space(map, journey.seed_for(next))
```

Проверка `Kind=2..4` не зависит от `zone_links` и цвета карты — это упрощение
относительно нативной раскраски, но сохраняет игровую логику.

## 2. Победа, экран победы и выбор следующей карты

### 2.1 Условие победы

Победа фиксируется не в общем objective-апдейте, а при уничтожении корабля.
`TabShip.Destroy` ищет в `PlayerArcadeShip.Enemies` первый `TabShipAI`; если
такого нет (`Index >= Count`), то (`ab_Ship.pas:157-181`):

- `PlayerArcadeShip.StopThrust`, `SetTurnInput(0)`;
- `ArcadeAutopilotEnabled=False`, `ArcadeEnemiesDefeated=True`;
- здоровье всех `TabWall` срезается до `Min(20, Health)`;
- вызывается `ShowVictory`, если это не Keller-энкаунтер
  (`ab_Ship.pas:180`).

Проверка выполняется только пока `PlayerArcadeShip <> nil`
(`ab_Ship.pas:154-157`). Поэтому «игрок и последний враг погибли в один тик»
зависит от порядка `Destroy`: если игрок обнулил `PlayerArcadeShip` первым,
победы не будет. В порту это надо закрепить детерминированным порядком
(§4.2).

### 2.2 Экран победы и выход из него

`ShowVictory` (`ab_MainForm.pas:4405-4464`) строит панель `PanelWin` из
`ListedObjects` (имена предметов-наград, `ab_MainForm.pas:4417-4441`),
добавляет подпись «выход» и включает `PanelWinHide`. Если игрок ни разу не
стрелял, выдаётся достижение `CheckNoShotsArcadeVictoryAchievement`
(`ab_MainForm.pas:4458-4462`). `CloseVictory` скрывает панели и чистит
`WinItem` (`ab_MainForm.pas:4467-4478`).

Выход из панели (`ab_MainForm.pas:696-722`): `ESC`/`SPACE` при активной
`VictoryPanel`; если игрок жив и это победа — подтверждение, затем
`BeginBattleExit`, если `soJumpHole` или есть `ActiveArcadeRequest`, иначе
`BeginMapTransition` (`ab_MainForm.pas:700-709`). `TAB` лишь скрывает/показывает
панель (`ab_MainForm.pas:721-722`).

### 2.3 `BeginBattleExit`

`BeginBattleExit` (`ab_MainForm.pas:3849-3890`):

- `GetPlayer.GetHull.HullPoints := PlayerArcadeShip.Health`
  (`ab_MainForm.pas:3859`);
- `InHyperspace := False`, кроме заказов `soJump`/`soJumpHole`
  (`ab_MainForm.pas:3860`);
- при `ActiveArcadeRequest <> nil`: `ReportSurvivingShips`, завершение
  arcade-запроса `CompleteQueuedArcadeBattle(2)`, возврат в скриптовый экран
  (`ab_MainForm.pas:3862-3869`); иначе `RequestedScreenId := screenStarMap`
  (`ab_MainForm.pas:3870`);
- очистка Keller-награды, `ArcadeViewMode=5`, `Next/Current=EndArcadeSpace`
  (`ab_MainForm.pas:3871-3884`).

`FinishCampaignTransition` (`ab_MainForm.pas:2997-3050`) решает, запускать ли
ход галактики/звёздную карту или завершать кампанию. Это кампанийная логика,
в ядро не переносится.

### 2.4 Выбор следующей карты

После победы следующая карта не выбирается на экране победы. Она выбирается
на карте маршрутов:

- `EnterMapView` строит маршрут `CurrentArcadeSpace → EndArcadeSpace`
  (`ab_MainForm.pas:2127-2132`);
- клик по узлу перестраивает маршрут от текущего или последнего узла
  (`ab_MainForm.pas:913-953`), `CTRL` добавляет узел к существующему
  маршруту;
- движение к `NextArcadeSpace` и вход в бой/пропуск боя — §1.3 п.4
  (`ab_MainForm.pas:2608-2622`);
- `MapPath` узла назначается из конфигурации `ABMap` по числу исходящих
  связей (`Portal`) и весу `Priority` (`ab_MainForm.pas:1948-1990`), кроме
  синтетических стартового/конечного узлов (`BoundaryKind=1`,
  `ab_MainForm.pas:1955`).

В порту это модель `ArcadeJourney` (§4.1): маршрут и выбор узла — headless,
реальный каталог `ABMap` — адаптер слайса.

## 3. Награды и кампанийные статы

### 3.1 `TabShipAI.GetRewardItem`

`GetRewardItem(Preview)` (`ab_ShipAI.pas:105-204`) — единая точка выдачи
награды за убийство и её превью:

| Шаг | Правило | Источник |
|---|---|---|
| guard | нужны `GetPlayer` и `PlayerArcadeShip` | `ab_ShipAI.pas:117` |
| `RewardObject` | артефакт, отданный скриптом; при `Preview=False` возвращается и обнуляется | `ab_ShipAI.pas:118-125` |
| отключение | если `RewardObject=nil`, а `RandomRewardsDisabled=True` — `nil` | `ab_ShipAI.pas:126` |
| subportal | штраф за повторные прыжки через субпортал | `ab_ShipAI.pas:128-149` |
| живые враги | `LivingEnemies` — число `TabShip` с `Health>0` в `PlayerArcadeShip.Enemies` | `ab_ShipAI.pas:151-157` |
| RNG | сохранить `RandomState`, поставить `InitialRandomSeed`, выключить `ChaoticRandom`, сохранить `NextItemId` | `ab_ShipAI.pas:158-168` |
| особый путь | `Order=soJumpHole`, `KellerDefeats=0`, нет Keller, `(LivingEnemies=0 or Preview)` и лимит убийств → `CreateRandomLootItem(ilpArcadeBattle, 6, ...)` | `ab_ShipAI.pas:169-194` |
| восстановление | вернуть `RandomState`/`ChaoticRandom`/`NextItemId`; при `Preview` `NextItemId` не расходуется | `ab_ShipAI.pas:195-200` |
| subportal event | `AddGalaxyEvent('PlayerJumpsThroughSubportal')` только при реальной выдаче | `ab_ShipAI.pas:201` |

`Preview=True` используется для иконок награды у врагов при наличии
артефакта-анализатора (`ab_MainForm.pas:3278`, `ab_MainForm.pas:3386`).

### 3.2 Награда в `ApplyDamage`

`TabShipAI.ApplyDamage` (`ab_ShipAI.pas:206-370`) при переходе `Health > 0` в
`Health <= 0` и если погибший враждебен игроку (`Enemies.IndexOf(
PlayerArcadeShip) >= 0`):

1. считает `LivingEnemies` (`ab_ShipAI.pas:253-255`);
2. обновляет статы (`ab_ShipAI.pas:256-267`):
   - `soJumpHole`: `BlackHoleKillCount++`, достижение `HOLEMAN`;
   - иначе: `HyperspaceKillCount++`, `HOLEMAN`, и
     `AddRankPoints(2)`, если `InHyperspace` и владелец не пират;
3. `Reward := GetRewardItem(False)` (`ab_ShipAI.pas:273`);
4. если награда есть: для Keller — в `ArcadeKellerReward`; иначе
   `ClearPlayerHoldEntries`, `ScriptItemsAct(satOnABItemDrop)`,
   `Artefacts.Insert(0)`/`Inventory.Add`, `AddArcadeRewardToList`
   (`ab_ShipAI.pas:274-289`);
5. иначе `RewardObject` — тот же путь + `RefreshDerivedStats` (`ab_ShipAI.pas:290-299`);
6. иначе бросок предмета по `LivingEnemies`/`LuckScale`
   (`ab_ShipAI.pas:300-302`), `RewardScale` и генерация
   (`ab_ShipAI.pas:303-366`).

`AddArcadeRewardToList` кладёт предмет в `ListedObjects`, откуда его берёт
экран победы (`ab_ShipAI.pas:228-232`, `ab_MainForm.pas:4417-4441`).

### 3.3 Формулы `RewardScale` и генерация

```text
scale = GetArcadeDropValueModifier
      * RemapClamped(LivingEnemies, 0, 5, 1.56, 0.26)
      * GalaxyDifficultyTuning[7].ArcadeRewardScale
if jump_hole:
    scale *= (LivingEnemies == 0) ? 3 : 1.2
else:
    scale *= RemapClamped(Danger + ApproachDanger, 50, 250, 0.3, 2)
```

Источник: `ab_ShipAI.pas:304-312`. Далее из `TechLevel` считаются
`MinSize/MaxSize/MinLevel/MaxLevel` (`ab_ShipAI.pas:313-316`), с шансом ~70%
генерируется оружие (`CreateGeneratedWeapon`) или 30% — оборудование
(`CreateGeneratedEquipment`), с фильтрами по cargo hook, цене/богатству и
`ConditionPercent` (`ab_ShipAI.pas:317-366`). Предмет вставляется в
`Inventory` на позицию 1, затем `RefreshDerivedStats` и `ListedObjects`
(`ab_ShipAI.pas:340-361`).

### 3.4 Кампанийные статы

Помимо перечисленного, меняются:

| Стат/действие | Где |
|---|---|
| `GetHull.HullPoints := Health` | `ab_MainForm.pas:3859` |
| `InHyperspace` | `ab_MainForm.pas:3860` |
| `HyperspaceKillCount`/`BlackHoleKillCount` | `ab_ShipAI.pas:259,264` |
| `AddRankPoints(2)` | `ab_ShipAI.pas:266` |
| достижения `HOLEMAN`, no-shot victory | `ab_ShipAI.pas:260,265`; `ab_MainForm.pas:4458-4462` |
| `ArcadeKellerDefeats` | `ab_ShipAI.pas:368` |
| `ArcadeEnemiesDefeated` | `ab_Ship.pas:172`, сброс `ab_MainForm.pas:2047` |
| `ScoreScreen.RecordPlayerResult(False)` при поражении | `ab_MainForm.pas:2516` |
| `ReportSurvivingShips` | `ab_MainForm.pas:3864` |
| `NextItemId`, `RandomState`, `ChaoticRandom` | `ab_ShipAI.pas:158-168,195-200` |

Число/сила врагов (`PopulateObjects`) зависит от `Danger`,
`ApproachDanger`, `HyperspaceKillCount`, `TechLevel`, `Wealth`,
`StrengthInBestRanger` и `GalaxyDifficultyTuning` (`ab_Space.pas:188-278`).
В A9b5 это не реализуется — только точка подключения профиля.

### 3.5 Модель для порта

Чтобы не тянуть экономику и `Galaxy` в `srhd_game_arcade`, ядро получает
headless-модель и интерфейс генератора:

```cpp
struct RewardItem {
  enum class Kind { kWeapon, kEquipment, kArtefact } kind = Kind::kEquipment;
  std::uint32_t id = 0;
  int item_type = 0;          // TItemType / ItemType
  int level = 0;
  int weight = 0;
  int condition_percent = 100;
  bool preview = false;
};

struct RewardInput {
  int living_enemies = 0;
  double danger = 0.0;
  double approach_danger = 0.0;
  int tech_level = 0;
  int wealth = 0;
  int base_cargo_hook_power = 0;
  int black_hole_kills = 0;
  int hyperspace_kills = 0;
  bool jump_hole = false;
  bool random_rewards_disabled = false;
  bool preview = false;
  double luck_scale = 1.0;
  double drop_value_modifier = 1.0;
  double difficulty_reward_scale = 1.0;
};

struct RewardRoll {
  bool should_roll = false;
  double scale = 0.0;
  int min_size = 0, max_size = 0;
  int min_level = 0, max_level = 0;
};

RewardRoll compute_reward_roll(const RewardInput& in, double chance_roll);
```

Генерация конкретного предмета — через интерфейс, реализуемый слайсом или
`script_fun`/`srhd_game_item`:

```cpp
class RewardResolver {
 public:
  virtual ~RewardResolver() = default;
  virtual RewardItem make_weapon(const RewardInput&, const RewardRoll&,
                                 std::uint32_t& rng) = 0;
  virtual RewardItem make_equipment(const RewardInput&, const RewardRoll&,
                                    std::uint32_t& rng) = 0;
  virtual RewardItem make_artefact(std::uint32_t& rng) = 0;
};
```

`World` при уничтожении корабля формирует `RewardRequest` и вызывает
resolver; результат складывает в `rewards_` и `ListedObjects`-аналог. Если
resolver не установлен, работает детерминированная заглушка
`kind=kEquipment, id = rng % N`, чтобы host-тесты не зависели от GOG.

Кампанийные изменения оформляются как дельта, а не как прямая запись в
`Galaxy`:

```cpp
struct CampaignDelta {
  int hyperspace_kills = 0;
  int black_hole_kills = 0;
  int rank_points = 0;
  int hull_points_after_exit = -1; // -1 — не менять
  bool clear_in_hyperspace = false;
  bool no_shot_victory = false;
  int keller_defeats = 0;
};

struct BattleExitSnapshot {
  ExitReason reason = ExitReason::kNone;
  double hull_points = 0.0;
  bool clear_in_hyperspace = false;  // натив: кроме soJump/soJumpHole
  int surviving_ships = 0;           // ReportSurvivingShips-аналог
};
BattleExitSnapshot World::battle_exit_snapshot() const;
```

Слайс применяет дельту к `Player`/`Galaxy` один раз при `take_campaign_delta()`.

## 4. Предлагаемая машина состояний и структуры

### 4.1 Уровни ответственности

| Уровень | Что хранит | Зависимости |
|---|---|---|
| `srhd_game_arcade` | бой, `ObjectiveKind`, `ExitEvent`, `RewardInput/Roll`, `ArcadeJourney`, `CampaignDelta` | только STL и `map/sph/camera` |
| `ArcadeSession` (новый, тот же target или header-only) | `World`, `ArcadeJourney`, текущий `ArcadeMap`, фазу перехода, таймер камеры | `srhd_game_arcade` |
| слайс `srhd_vita_slice.cpp` | загрузка `.map`, камера/рендер, экран победы, запись в `Player/Galaxy` | всё выше + UI/данные |

Ядро остаётся без `srhd::ui`, `srhd::render`, GOG/GAI.

### 4.2 Фазы и порядок

```cpp
enum class ArcadePhase {
  kBattle,       // World::step, ввод, ИИ, снаряды
  kVictory,      // бой остановлен, панель победы (слайс)
  kZoomOut,      // D: R+1300 -> R+20000
  kMap,          // маршрут/выбор узла
  kZoomIn,       // D: R+20000 -> R+1300
  kBattleExit,   // выход в кампанию/звёздную карту
  kDefeat,
};
```

Порядок боевого тика (предложение, минимально меняющее текущий порт):

```text
++tick
apply_input(input)                 // если будет введён InputState
update_ai()
update_state() для всех
advance() для всех                 // здесь же zone-damage
advance_projectiles()
resolve_projectile_hits()          // kill_ship() ровно один раз
update_objective_and_exit()        // §1.4
```

Ключевое изменение — единая функция `kill_ship(index, source)`: она ставит
`alive=false`, вызывает reward-хук и `CampaignDelta` **до** подсчёта
objective. Это закрывает текущую дыру: zone damage в `advance` может
обнулить `health`, но не `alive` (`world.cpp:83-110`), а
`hostiles_alive()` смотрит только `alive` (`world.cpp:276-283`).

Порядок разрешения «последний враг и игрок в зоне выхода»:

1. `kill_ship` фиксирует победу (`enemies_defeated_`), если врагов не осталось;
2. `update_objective_and_exit` ставит `ExitEvent`, если игрок жив и в
   `Kind=2..4`;
3. `objective()` возвращает `kReachedExit`, если событие есть, иначе
   `kVictory`/`kDefeat`/`kActive`;
4. слайс по `ExitEvent` либо запускает переход, либо `BeginBattleExit`.

### 4.3 `ArcadeJourney`

```cpp
struct ArcadeSpace {
  int id = -1;
  std::string map_path;
  double danger = 0.0;
  double approach_danger = 0.0;
  bool boundary = false;          // синтетические старт/финиш
  std::vector<int> links;         // исходящие связи
};

class ArcadeJourney {
 public:
  void set_spaces(std::vector<ArcadeSpace> spaces, int start, int end);
  bool plan_route(int from, int to);  // Дейкстра: cost = danger + 1e-3
  bool at_end() const;
  int next_space() const;             // -1, если маршрут пуст
  int arrive();                       // снимает голову маршрута
  bool should_enter_battle(int space, std::uint32_t seed) const;
  std::uint32_t seed_for(int space) const;
};
```

`should_enter_battle` — прямой аналог `RandomRange(1,100) <= Danger`
(`ab_MainForm.pas:2618`), но с отдельным детерминированным потоком
`seed_for(space)`, чтобы выбор боя не сдвигал боевой RNG.

### 4.4 Слайс: переход камеры

Камера не входит в `World`, но формулы стоит вынести в чистую функцию, чтобы
тестировать без GPU:

```cpp
struct CameraTransition {
  double distance = 0.0;
  double speed = 0.0;
  bool zoom_in = false;
};
// one tick; near=R+1300, far=R+20000
void advance_camera_transition(CameraTransition& t, double near_distance,
                               double far_distance);
```

Формулы: `ab_MainForm.pas:2698-2710` (zoom-in) и `2712-2724` (zoom-out),
константы `ab_Global.pas:97-98`. Слайс применяет результат к
`ArcadeCamera::distance` (`camera.hpp:14`) и по достижении цели меняет
`ArcadePhase`.

### 4.5 Предлагаемые файлы

| Файл | Содержимое |
|---|---|
| `include/srhd/game/arcade/world.hpp` | `ObjectiveKind::kReachedExit`, `ExitReason`, `ExitEvent`, `RewardItem`, `RewardInput/Roll`, `CampaignDelta`, `enter_space`, `take_exit_event`, `take_rewards`, `take_campaign_delta` |
| `src/game/arcade/world.cpp` | `kill_ship`, `update_objective_and_exit`, reward-хук |
| `include/srhd/game/arcade/journey.hpp` + `src/game/arcade/journey.cpp` | `ArcadeSpace`, `ArcadeJourney` |
| `include/srhd/game/arcade/reward.hpp` + `src/game/arcade/reward.cpp` | `compute_reward_roll`, `RewardResolver`-заглушка |
| `include/srhd/game/arcade/transition.hpp` + `src/game/arcade/transition.cpp` | `advance_camera_transition` |
| `tools/srhd_vita_slice.cpp` | загрузка карты по `ExitEvent`, камера, панель победы, запись `CampaignDelta` |
| `tests/game/arcade/transition_reward_tests.cpp` | детерминированные тесты §5.1 |

CMake: добавить новые `.cpp` в `srhd_game_arcade` и тест-таргет рядом с
`arcade_world_tests` (`CMakeLists.txt:252-257, 453-456`).

## 5. Детерминированные тесты и отложенное

### 5.1 Host-тесты (без GOG, GPU и реальных карт)

Все миры создаются с явным seed; вход/награда используют фиксированный
`RewardResolver` или его заглушку.

**Выход в `Kind=2..4`**

- параметризованно `Kind=2`, `3`, `4`: игрок в центре зоны → ровно один
  `ExitEvent` с `reason=kZone`; повторные `step` без `take` не создают второй.
- `Kind=0/1/5/10` → события нет, `objective()==kActive`.
- игрок с `health=0` в зоне `Kind=2` → события нет
  (`ab_MainForm.pas:2791`).
- `jump_hole_exit=true` → `reason=kJumpHole`; иначе `kZone`.
- игрок с нулевой скоростью в зоне остаётся в ней N тиков — событие не
  дублируется.

**Победа/выход**

- смерть последнего врага → `enemies_defeated()==true`, игроку обнулены
  `thrust`/`turn_input`; `objective()==kVictory` при отсутствии `ExitEvent`.
- `request_exit(kBattleExit)` → `ExitEvent.reason=kBattleExit`, карта не
  запрашивается; `battle_exit_snapshot().hull_points == player.health`.
- `request_exit(kVictoryExit)` → событие перехода, `reason` отличается от
  `kBattleExit`.
- смерть игрока и последнего врага в один тик: при вызове
  `kill_ship(enemy)` до `kill_ship(player)` — победа; обратный порядок —
  поражение. Это фиксирует нативную зависимость от `Destroy`
  (`ab_Ship.pas:154-181`).
- `take_exit_event()` очищает событие; второй вызов возвращает `nullopt`.

**Маршрут**

- синтетический граф `A→B→D` (dangers 10/10) и `A→C→D` (dangers 20/1):
  `plan_route` выбирает более дешёвый путь; при равенстве — меньший `id`.
- `arrive()` строго снимает голову; `at_end()` истинно только после
  последнего узла.
- `should_enter_battle(space, seed)` детерминирован: один seed → один ответ;
  `Danger=0` → всегда `false`, `Danger=100` → всегда `true`.
- `enter_space(map, seed)` заменяет зоны/линии, очищает корабли/снаряды/
  награды/exit, снова создаёт игрока в `Kind=1` и ИИ в `Kind=0`, `tick`
  не уменьшается.

**Награды**

- `compute_reward_roll` при `living_enemies=0` даёт `should_roll=true` и
  `scale≈1.56*base`, при `5` — `0.26*base`; jump hole при 0 — `×3`, при >0 —
  `×1.2` (`ab_ShipAI.pas:305-311`).
- danger remap: `Danger+ApproachDanger=50 → 0.3`, `250 → 2.0`
  (`ab_ShipAI.pas:312`).
- `random_rewards_disabled=true` → награды нет даже при `living_enemies=0`
  (`ab_ShipAI.pas:126,302`).
- `preview=true` не вызывает `RewardResolver::make_*` с реальной выдачей и не
  уменьшает `NextItemId`; `preview=false` вызывает ровно один раз.
- один смертельный удар → ровно одна награда; два снаряда в один тик не
  дублируют её.
- zone-damage смерть также вызывает `kill_ship` ровно один раз (проверка
  унификации урона).
- `RewardResolver` с фиксированным `id` даёт одинаковый `RewardItem` при
  одном seed и разный при разных seed.
- включение/выключение reward-хука не меняет траекторию кораблей: два мира с
  одинаковым вводом и разными resolver-ами дают одинаковый хеш
  `(state, velocity, health, tick)`.

**Кампанийная дельта**

- обычное убийство: `hyperspace_kills+1`, `black_hole_kills+0`,
  `rank_points+2` при `InHyperspace && owner != pirate`;
- `soJumpHole`: `black_hole_kills+1`, `hyperspace_kills+0`;
- `take_campaign_delta()` очищает дельту; повторный вызов — нули;
- `HullPoints` выставляется один раз на выходе, а не на каждом тике.

**Детерминизм**

- 10 000 тиков с фиксированным вводом и seed → одинаковый хеш состояния и
  одинаковый список наград;
- все координаты конечны, нет NaN/Inf;
- переход `kZoomOut`→`kMap`→`kZoomIn` завершается за конечное число тиков,
  `D` не выходит за `[R+1300, R+20000]`.

### 5.2 Что отложено

- **Реальный каталог карт.** Парсинг `ABMap`-конфигурации (`Portal`,
  `Priority`, `Path`), `SelectedMapName`, `ActiveArcadeRequest`,
  `BoundaryKind`, генерация `ABSpaceBuild` и настоящий граф пространств. В
  A9b5 — синтетический `ArcadeJourney` и одна карта `2Stars.map`.
- **GAI-ассеты и UI.** Спрайты `Ship.HS.*`, `Ruins`, иконки наград
  `Bm.Items/ABArtSlot`, `ItemAB.*`, звуки `Sound.ab_*`, палитры,
  `WorldImage`, звёздное поле, анимация цветов карты.
- **Кампанийный профиль.** `Galaxy`, `GalaxyDifficultyTuning`,
  `TechLevel/Wealth/StrengthInBestRanger`, `NextItemId`, `ChaoticRandom`,
  `SubportalRewardPenalty`, `ScoreScreen`, достижения, сейвы.
- **Полная генерация предметов.** `CreateRandomLootItem`,
  `CreateGeneratedWeapon/Equipment`, condition/cost/cargo-hook фильтры,
  превью наград анализатором (`ab_ShipAI.pas:317-366`,
  `ab_MainForm.pas:3259-3300`).
- **Полный `PopulateObjects`** по `Danger`/kill-count
  (`ab_Space.pas:188-278`).
- **Keller/боссы/скриптовые энкаунтеры** и `soJumpHole`-специфика, кроме
  выбора ветки выхода.
- **Поражение и 150-тиковый countdown** (`ab_MainForm.pas:370,2511-2538`) —
  остаётся в текущем виде `kDefeat` или отдельной подфазой.
- **Сглаживание камеры `CameraFollowStep=14`** и перепроекция карты каждый
  тик — A9b1/A9b2.

## 6. Открытые вопросы

1. **Приоритет победы и выхода в один тик.** Натив сначала показывает победу,
   затем `BeginMapTransition` её закрывает (`ab_Ship.pas:180`,
   `ab_MainForm.pas:2791-2804`). План отдаёт приоритет `ExitEvent`, оставляя
   `kVictory` наблюдаемым. Подтвердить, что это ожидаемое поведение тестов.
2. **Семантика `Kind=2/3/4`.** Все три вида считаются равнозначными, а
   выбор «какой выход» идёт по маршруту. Нужно ли порту воспроизводить
   цветовую привязку `ExitLink`/`AppearanceIndex` (`ab_MainForm.pas:2194-2245`)
   или достаточно визуального цвета `Kind`?
3. **Пропуск боя без врагов/Danger.** Натив при прибытии в узел может не
   входить в бой, если врагов нет или `RandomRange(1,100) > Danger`
   (`ab_MainForm.pas:2618`). Оставлять ли это в A9b5 или всегда входить в
   пространство?
4. **RNG-потоки.** Предлагается отдельный `reward_rng` и `journey_rng`, чтобы
   награда/выбор боя не сдвигали боевой xorshift. Согласовать с A9a/тестами
   детерминизма.
5. **Граница генерации предметов.** Оставить `RewardResolver` в
   `srhd_game_arcade` с реализацией в слайсе/`srhd_game_item`, или ядру
   разрешено зависеть от `models/item.hpp`? План — интерфейс, без зависимости.
6. **Владелец кампанийной дельты.** Кто применяет `CampaignDelta` к
   `Player/Galaxy`: слайс или отдельный `CampaignAdapter`? Нужно, чтобы
   headless-тесты не тянули `Galaxy`.
7. **Реальные карты для приёмки.** Достаточно ли `2Stars.map` с зонами
   `Kind=2..4` для среза, или нужен второй реальный `.map` из `arcade.pkg`?
   Если зон нет — тесты используют синтетические `ArcadeMap`.
8. **Поражение.** Входит ли 150-тиковый countdown в A9b5, или он остаётся
   отдельной задачей? План не меняет текущий `kDefeat`.
9. **Экран победы.** Должен ли слайс автоматически переходить после победы,
   или ждать `ESC/SPACE`, как натив (`ab_MainForm.pas:700-709`)? План
   сохраняет ожидание ввода.
