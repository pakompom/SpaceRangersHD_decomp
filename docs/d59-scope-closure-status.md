# D59 — закрытие scope оригинала

## Что сделано

Продолжение D57/D58: закрыт **полный scope** скрипт-функций оригинала, а не
только те функции, которые вызывает корпус миссий.

### Инструмент покрытия

Новый `srhd_script_coverage` (port/cpp/tools/srhd_script_coverage.cpp) парсит
регистрации оригинала (`source/script/aScriptFun.pas:15934-16500`) и сравнивает
их с реестром порта. Показывает:

```
original functions 647
original constants 125
port functions 671
port constants 230
missing functions 0
missing constants 0
```

Константы оригинала (125, включая `t_Weapon1`…`t_Weapon18`, которые
регистрируются в цикле) покрыты полностью ещё с D58.

### Реализованные функции

Около 190 функций получили настоящую реализацию по данным, которые порт уже
моделирует:

- **корабли**: `ShipArmor`, `ShipProtectability`, `ShipSlots`,
  `ShipTechLevelKnowledge`, `ShipRadarRange`, `ShipScanerPower`,
  `ShipHookPower`, `ShipHookRange`, `ShipSubType`, `IsPlayer`, `ShipJump`,
  `ShipFreeExp`, `ShipAngle`, `ShipInPlanet`, `ShipInSpace`,
  `ShipDestination`, `ShipWeapon`, `ShipFind`, `Hitpoints`, `ShipDroidRepair`,
  `ShipCanUseEq`, `ShipCanRepairEq`, `ShipEqInSlot`, `ShipCntWeapon`,
  `HullSeries`;
- **звёзды и планеты**: `StarName`, `StarItems`, `StarAsteroids`,
  `StarSeries`, `StarAngleBetween`, `StarCustomStarInfosCount`, `PlanetName`,
  `PlanetPopulation`, `PlanetSize`, `PlanetOrbitRadius`,
  `PlanetOrbitalVelocity`, `PlanetGov`, `PlanetItems`, `PlanetInventionLevel`,
  `PlanetCurInvention`, `PlanetGetGraph`, `PlanetSetGraph`,
  `PlanetExtraFlags`, `PlanetCustomFaction`, `PlanetTerrain`, `ConName`;
- **предметы и оборудование**: `ItemName`, `ItemType`, `ItemCount`,
  `ItemDurability`, `ItemLevel`, `ItemCharge`, `ItemCanBeBroken`,
  `WeaponAmmunition`, `WeaponMaxAmmunition`, `WeaponTarget`,
  `ItemExtraSpecials*`, `EqCustomFaction`, `EqModule`, `EqSpecial`,
  `EnginePower`, `ContainerFuel`;
- **награды и игрок**: `GiveReward`, `CountReward`, `GiveRewardByNom`,
  `CountRewardByNom`, `DeleteRewardByNom`, `GetProgramm`, `ExistingZonds`,
  `PlayerDebt`, `PlayerDebtCnt`, `PlayerDeposit`, `PlayerDepositDay`,
  `PlayerDepositPercent`, `PlayerImmunity`,
  `PlayerPlanetaryBattlesCompleted`, `PlayerChameleonCharges`;
- **отношения и торговля**: `GoodsBuyPrice`, `GoodsSellPrice`,
  `RelationToShip`, `SetRelationPlanet`;
- **прочее**: `AddJournalRecord`, `NewsAdd`, `GRun`, `GCntRun`, `GAllCntRun`,
  `GLastTurnRun`, `IsScriptActive`, `StorageItems`, `StorageItemLocation`,
  `GetData`, `SetData`, `AllShipOut`, `ShipCustomShipInfo*`,
  `GalaxyRangers`, `GalaxyDominatorResearchPercent`,
  `GalaxyDominatorResearchMaterial`.

### Зарегистрированные, но ещё не реализованные

Оставшиеся 238 функций зарегистрированы с типом результата и минимальным
числом аргументов оригинала: подсистемы форм, звёздной карты, аркадного
движка, ракет и кастомного оружия в порту пока недоступны, поэтому привязки
отвечают нейтральным значением, но вызов остаётся видимым скрипту. Это тот же
подход, что D57 применил к очередям аркадных боёв.

## Проверка

- `srhd_script_coverage`: **missing functions 0, missing constants 0**.
- `srhd_script_symbols` по `scripts.pkg`: **missing functions 0,
  missing variables 0**.
- `script_fun_tests`: новые `test_ship_star_planet_getters`,
  `test_equipment_and_player_getters`, `test_scope_coverage`.
- Release и ASan — **81/81**; Vita3K-прогон — **PASS**.

### Попутно исправлено

`srhd-slice-perf.csv` на Vita писался через stdio `"w"`, а файловая система
Vita этот режим не обрезает, — короткий прогон оставлял хвост прошлого CSV и
ломал верификатор. Теперь файл удаляется и создаётся заново через
`sceIoRemove`/`sceIoOpen`/`sceIoWrite`.

## Отложено

- Исполнители форм, звёздной карты, аркадного боя, ракет и кастомного оружия:
  зарегистрированные привязки отвечают нейтральным значением до появления их
  подсистем.
