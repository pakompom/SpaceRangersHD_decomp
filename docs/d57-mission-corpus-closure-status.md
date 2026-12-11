# D57 — закрытие неизвестных функций корпуса миссий

## Что сделано

Закрыты последние 16 функций корпуса миссий. `srhd_script_symbols` по реальному
`DATA/scripts.pkg` теперь даёт **missing functions 0** (было 52 в исходном
аудите `docs/remaining-functions-audit.md`). Строк регистрации биндингов
`286 → 302`.

### Деньги и экономика

- `GalaxyMoney` (aScriptFun.pas:607ABC): пять формул `ComputeScaled*Money`
  (aGalaxy.pas:8744-8783) над `AverageRangerCapital` и фактором цены топлива
  владельца, с мягким ограничением `(x - cap) * 0.3 + cap`. Виды: 0 Mini,
  1 Small, 2 Average, 3 Big, 4 Huge; прочий вид — ошибка, как в оригинале.

### Очереди боёв и видео

- `StartVideo` (629330): очередь роликов и `GVideoStatus`; без аргументов —
  размер очереди.
- `CreateABShip` (61C740) и `ConvertToABShip` (61C920): staging кораблей
  аркадного боя (`StagedArcadeShip`: graph key, команда, масштабы HP/урон,
  метка, reward).
- `StartAB` (61CEC0): переносит staging в `QueuedArcadeBattle`, поднимает
  `GABStatus`, отвечает 1; второй аргумент сохраняет двойственность
  int/string (id фона или имя карты).
- `StartRobots` (61D078): очередь планетарного боя с пятью подписями, префикс
  `621` к стартовому тексту и `GRobotStatus`.

### Квесты и состояние игрока

- `PlayerQuestInProgress` (62E224): 1, пока у игрока есть незавершённый квест
  (с фильтром по планете).
- `ScriptRun` (61C268): запуск скрипта по имени; script-host с реестром по
  имени файла в порту нет, поэтому привязка записывает запрос и отвечает 0
  («не запущен»).
- `ShipFace` (61DB5C): `PortraitFaceId` с тремя ключевыми словами оригинала
  (`Init`/`New`/`Path`); портретов нет, `Path` отвечает пустой строкой.
- `IsFilm` (62C680): признак режима воспроизведения карты.
- `OrderForsage` (61F550): `AfterburnerActive`; запись держится только при
  наличии слота afterburner.
- `ShipChangeStar` (62C5B4): перенос корабля на другую звезду с очисткой
  привязки к планете.
- `GetRelationPlanet` (6087A0): `TPlanet.RelationToShip`; необитаемая планета
  даёт 100, иначе хранимое отношение рейнджера.
- `ShipCalcParam` (62E59C): `RefreshDerivedStats(True)` — только запись запроса.
- `DAddText` (60D5A4): буфер текста диалога со свёрткой `<clr>`/`<clrEnd>`.
- `BuyDomikExtremal` (61F0E0): спавн доминаторского корабля на планете с
  видом и серией.

## Проверка

`test_queues_and_media` в `script_fun_tests`: деньги (30 и 75), очереди AB/PB/
видео с их статусными переменными, staging и перенос кораблей, квест в работе и
завершённый, портрет, film, afterburner без слота и со слотом, перенос на
звезду, отношение планеты, текст диалога и спавн доминатора. Release и ASan —
**81/81**.

`srhd_script_symbols` по `scripts.pkg`: **missing functions 0**, missing
variables 106 (все — переменные сопровождения и локальные имена скриптов).

## Отложено

- Переменные-спутники (`CurShip`, `GABStatus`, `GQuestStatus`, `GRobotStatus`,
  `GVideoStatus`, `Kling`) живут в записях скриптов, а не в состоянии порта;
  это отдельная работа по script-host.
- Реальные исполнители мини-игр (аркадный бой, роботы), видеоплеер и портреты.
