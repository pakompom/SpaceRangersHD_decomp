# D54 — `CapitalShipStats` и `GalaxyDiffLevels`

## Что сделано

По `docs/remaining-functions-audit.md` (п.9, обе категории (a)) закрыты две
функции. Неизвестных функций `33 → 31`, строк регистрации биндингов
`275 → 277`.

### CapitalShipStats (aScriptFun.pas:12811)

- `ScriptItemObject`: поля `capital_ship`, `interceptors_enabled`, `energy`,
  `energy_max` ( quartet `THull.CapitalShip/InterceptorsEnabled/Energy/EnergyMax`).
- Аргумент — корабль (берётся его `equipped_hull`) или хендл hull-предмета;
  без второго аргумента — запрос `CapitalShip`.
- Сеттер: `capital_ship = 1` включает `interceptors_enabled` и ставит
  `energy_max` (третий аргумент или 1000), `energy` зажимается к новому
  максимуму; `capital_ship <> 1` выключает перехватчики и обнуляет обе
  energy-поля.

### GalaxyDiffLevels (aScriptFun.pas:8758)

- `ScriptFunState::difficulty_levels[8]`, по умолчанию 1 (пресет «норма»,
  `fGameSettings2.pas:453`).
- С индексом — `(level + 1) * 50`, индекс маскируется `& 7`
  (`TGalaxyDifficultyIndex = 0..7`); без — `Round(total * 0.125)` по всем
  восьми. Значения по умолчанию дают 100 обоими формами.

## Проверка

`test_capital_ship_and_difficulty` в `script_fun_tests`: запрос/сеттер/сброс
капитального корабля, клэмп энергии к 500, маскирование индексов 9/-1, и
таблица `{0..7}` (50/400/среднее 225). Release и ASan — **81/81**.

## Отложено

- Ежедневная регенерация `GetHull.Energy` (aShip.pas:2078) с
  `GetHullEnergyRegeneration` — требует модель навыков/текущего дня.
- Запуск перехватчиков (`LaunchInterceptors`, aShip.pas:13722) — нужен
  звёздный движок и отношение кораблей.
