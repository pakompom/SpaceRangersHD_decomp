# Дорожная карта крупных систем

Дата: 2026-12-10. Текущее состояние: пакеты D24–D53 перенесены (33 неизвестные
функции, ~266 биндингов, 42 host-теста). Оставшиеся функции упираются в крупные
подсистемы; мелкие «дешёвые» срезы исчерпаны. Ниже — порядок проработки.

## 1. Генерация галактики (приоритет 1)

План: [`docs/galaxy-generation-implementation-plan.md`](galaxy-generation-implementation-plan.md).
Контекстные дизайны: [`galaxy-generation-design.md`](galaxy-generation-design.md),
[`holes-constellations-design.md`](holes-constellations-design.md),
[`planet-science-design.md`](planet-science-design.md).

Срезы:
- **G1** — ✅ `srhd_game_generation`: 73 звезды, координаты, минимальные
  дистанции, фракции; чистая `generate_galaxy(seed, config)` + тесты
  (`docs/g1-galaxy-layout-status.md`).
- **G2** — ✅ 20 созвездий: центры, членство, упрощённое соседство, `visible`/tier
  (`docs/g2-constellations-status.md`).
- **G3** — планеты: количество/исключения, владелец/раса, орбиты, наука/экономика.
- **G4** — мост `apply_generated_galaxy` → `ScriptFunState` + подключение в слайс,
  `verify_vita_run.py`.

Разблокирует: `GalaxySectors`, `StarToCon`, `ConStars`, `ConStar`, `ConNear`,
`SectorVisible` (реальные данные), осмысленные `FindPlanetByAdvancement`,
`BuildListOfQuestPossibleLocations`.

Решения (рекомендуемые, фиксируются в документе плана): seeded LCG-замена
Delphi `System.Random` (с тем же порядком вызовов, помечена как расхождение);
«похожая», а не бит-в-бит карта; координаты `StarInfo` остаются целыми;
источник данных — только читаемые `Lang.dat` + синтетика, без `Main.dat`.

## 2. Экономика и `Buy*` (приоритет 2)

Дизайн: [`docs/buy-ship-design.md`](buy-ship-design.md). Нужны фабрика корабля
(корпус+экипировка+ранги/отношения) и экономика (`MaxRangerWealth`,
`AverageRangerCapital`, `WarDeltaWin`, ростер рейнджеров).

Срезы: (B1) экономические поля/константы; (B2) `ShipRefit`-оболочка;
(B3) `BuyPirate`/`BuyWarrior`/`BuyTransport` после фабрики; (B4) `BuyRanger`.
Разблокирует ~68 вызовов.

## 3. Ходовой цикл и перелёты (приоритет 3)

План: [`docs/travel-bridge-plan.md`](travel-bridge-plan.md). Модуль
`srhd_game_travel` и `ScriptFunState::advance_ship_orders` уже есть (D41/D53).

Срезы: (T1) ✅ `ScriptFunState::advance_turn` (ход: ордера + орбиты) —
`docs/t1-turn-cycle-status.md`;
(T2) ✅ поля `StarInfo::map_diameter`/`generation_seed`, `ShipInfo::seed`/
`engine`/`jump_range`, `PlanetInfo::radius` (`docs/t2-turn-fields-status.md`); (T3) ✅ `OrderTakeOff`/`MakeShipEnterStar` (геометрия) —
`docs/t3-takeoff-enter-star-status.md`; (T4) `ShipCanJump`/`ShipFreeFlight` (двигатель/AI).
Разблокирует ~79 вызовов.

## 4. UI, экраны, аркада (приоритет 4, вне ядра)

`EndGame` (готов состоянием), `StartVideo`, `ShipFace`, `IsFilm`, `StartAB`,
`StartRobots`, `CreateABShip`, `DAddText` — требуют экранов/рендера/аркады,
которых у порта нет. Остаются за пределами горизонтального среза.

## Порядок

G1 → G2 → G3 → G4 → B1..B4 → T1..T4. Внутри каждого среза — один
последовательный коммит (правит `script_fun.*`/слайс/общие доки), а чистые
модули (`srhd_game_generation`, экономика) можно собирать и тестировать
standalone до подключения.
