# A9 — аркада: HUD, маркеры кораблей и целей

Проектировочный документ (read-only исследование). `port/cpp` и другие
документы не менялись. Задача — зафиксировать, как оригинал рисует маркеры
кораблей, health-бары, offscreen/целевые индикаторы, маркеры выхода и HUD-текст,
и предложить C++-хелперы, совместимые со срезом A9a: CPU-кадр 960×544 BGRA,
перспективная проекция `D=R+1300`, `fov=88`, `scale=960`, центр `(480,272)`.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source/arcade`; ссылки на порт —
`port/cpp`. Углы — в градусах; `bearing` — по часовой стрелке от «вверх»;
позиция — `longitude/polar`; дистанции — arc units, тик — 20 мс
(`ab_MainForm.pas:590`). Константы проекции и `GiScalePixels` — см. A4
(`docs/a4-arcade-projection-design.md`).

Ключевая оговорка: в оригинале «маркер корабля» — это не отдельная точка, а
GAI-спрайт корабля (`Visual`) плюс health-бар; отдельный offscreen-маркер
(`OffscreenMarker`/`OffscreenLabel`) существует, но код его создания в
реконструкции отсутствует (см. §3 и §7). Поэтому ниже разделены проверенные
`file:line` факты и предложения для среза.

## 0. Краткий итог

| Элемент | Как в оригинале | Источник | Что делать порту A9a |
|---|---|---|---|
| Корабль | GAI-спрайт `Ship2`/`Ruins`, размер `VisualDiameter`, глубина 20/30 | `ab_Ship.pas:216-249`, `ab_Ship.pas:681-704` | Пока спрайтов нет: прямоугольник 5×5 (игрок) / 4×4 (ИИ) по A9a |
| Health-бар | 3 px, ширина `EffectOriginSpread`, красный/синий + белый низ | `ab_MainForm.pas:3061-3148` | Рисовать 1:1 поверх маркера |
| Offscreen-маркер | `TObjectSE` у края `WorldPanel`, margin 30 px; подпись `TObjectGI` | `ab_Ship.pas:12-13,728-758` | В A9a — опционально; стрелка у края по таблице §2.1 |
| Список целей | До 8 колец врагов слева-сверху, до 8 союзников справа-сверху, 64×64 | `ab_MainForm.pas:3192-3438` | В A9a — `HOSTILES n`; кольца — A9b |
| Выход | Кольцо зоны `Kind=2/3/4` (красный/зелёный/синий), 32 сегмента | `ab_Zone.pas:179-224`, `ab_MainForm.pas:2791-2804` | Рисовать кольцо по сегментам, §2.3 |
| Выход на карте | Стрелки-звенья `ab_SpaceLink_Draw` | `ab_Space.pas:917-1025` | Не в 3D-бою; A3 уже рисует линии |
| HUD-текст | UI-панели `FPS`/`LInfo`/`LHelp`, victory/defeat; чисел HP/врагов нет | `ab_MainForm.pas:223-340,2511-2577,4046` | `HP 200/200`, `HOSTILES 3`, `ACTIVE/VICTORY/EXIT/DEFEAT` |

## 1. Маркеры кораблей: размер, цвет, видимость, проекция

### 1.1 Что является «маркером» корабля

`TabShip` содержит `Visual: TObjectSE`, `OffscreenMarker: TObjectSE`,
`OffscreenLabel: TObjectGI` и `VisualDiameter` (`ab_Ship.pas:9-14`). Видимый
корабль — это `Visual`, создаваемый в `CreateShipVisual`:

- `CreateSpaceObjectByName('Ship2', GraphKey, ...)` (`ab_Ship.pas:218`);
- `EffectOriginSpread := GiScalePixels(VisualDiameter)` (`ab_Ship.pas:226`);
- `CollisionRadius := Diameter / 2 * 1.1` (`ab_Ship.pas:230`).

`GiScalePixels` в этой сборке — тождественная функция (`GR_Main.pas:4485-4489`),
поэтому `EffectOriginSpread` равен `VisualDiameter` в пикселях. Типичные
диаметры: игрок — `GetPlayer.Graphic.Size.X` (`ab_MainForm.pas:435-439`), ИИ —
`Round(RemapClamped(Hitpoints, 150, 900, 50, 80))` (`ab_Space.pas:235,317,408`),
Keller — 90..128 (`ab_Space.pas:476,515,521`). Отсюда health-бар ИИ шириной
50..80 px, игрока — примерно 64..100 px.

Для среза спрайтов нет; A9a использует точки-заменители: игрок 5×5
`{255,220,80,255}`, ИИ 4×4 `{255,80,80,255}` (`docs/a9a-arcade-loop-slice-plan.md:652-668`).
Это не пиксель-в-пиксель с GAI, но сохраняет семантику «свой/чужой» и
проекцию/отсечение.

### 1.2 Проекция и видимость

Обновление визуала — `TabShip.UpdateVisuals` (`ab_Ship.pas:653-760`):

1. `Position := GetWorldPosition` (`ab_Ship.pas:663`) — сфера радиуса
   `SphereRadius` (`ab_Object.pas:124-129`).
2. `ProjectPointByMatrix(SphereProjectionMatrix, Position)` (`ab_Ship.pas:664`) —
   матрица кадра из `ab_MainForm.pas:2877-2888`.
3. `Visual.SetPosition(MakePointF(Position.X, Position.Y))` — позиция в
   локальных координатах `WorldPanel` (центр `0,0`) (`ab_Ship.pas:672`).

Горизонт и полушария (`ab_Ship.pas:665-705`):

| Условие | Поведение |
|---|---|
| `Position.Z <= SphereHorizonDepth` и `> SphereFarHorizonDepth` | `HorizonAlpha` растёт от 0 к 1 (`ab_Ship.pas:667-668`) |
| `Position.Z > SphereHorizonDepth` и `< SphereNearHorizonDepth` | `HorizonAlpha` падает от 1 к 0 (`ab_Ship.pas:669-670`) |
| иначе | `HorizonAlpha := 1` (`ab_Ship.pas:671`) |
| `not IsDepthBeforeSphereHorizon(Position.Z)` (за горизонтом) | alpha `128`, размер спрайта вдвое меньше, `ShipBackDepth=30` (`ab_Ship.pas:681-692`) |
| перед горизонтом | alpha `255`, полный размер, `ShipFrontDepth=20` (`ab_Ship.pas:694-704`) |

`IsDepthBeforeSphereHorizon` — строгое `< SphereHorizonDepth`
(`ab_Global.pas:337-341`), для `R=1000`, `D=2300` это `0.551176097`
(A4 §6.4). Глубины 20/30 — это не пиксели, а z-порядок слоёв
(`ab_Global.pas:114-120`).

Дополнительно:

- невидимость: `BonusTicks[abkInvisibility] > 0` и `RevealTicks <= 0` дают
  `OtherInvisibleAlpha=0.2` / `PlayerInvisibleAlpha=0.5`
  (`ab_Ship.pas:673-680`, `ab_Global.pas:143-144`); исключение — сам игрок;
- мёртвый корабль: alpha уменьшается на 10 за обновление, при `<10` визуал
  отцепляется (`ab_Ship.pas:707-715`);
- режимы 1/3 (переход камеры): alpha дополнительно ремапится по
  `SphereCameraDistance` (`ab_Ship.pas:716-719`);
- угол спрайта — `GetProjectedHeading`, байт `0..255`; почти нулевые углы
  (>=254 или <=2) схлопываются в 0 (`ab_Ship.pas:721-727`).

Для среза правило простое: **рисовать маркер только если
`project.valid && project.front`** (строго перед горизонтом); задняя полусфера,
`depth<=0`/`>=1` и точки за near/far не рисуются (A9a §5.1,
`srhd_vita_slice.cpp:2413-2434`).

### 1.3 Health-бар

`TfAB.DrawShipHealthBars` (`ab_MainForm.pas:3061-3148`) — единственный
«health-индикатор» в 3D-бою. Условия (`ab_MainForm.pas:3077-3079`):

```text
Ship.Visual <> nil
and Ship.Visual.IsAttachedToSpace
and Ship.Visual.GetDepth = ShipFrontDepth   // строго перед горизонтом
and Ship.StateCC                            // не «выключен» анимацией/боссом
and (not invisible or revealed or Ship = PlayerArcadeShip)
```

Геометрия (`ab_MainForm.pas:3081-3089`):

| Поле | Значение | Строка |
|---|---|---|
| `CenterX` | `Round(Visual.Position.X) + WorldCenterX` | `3081` |
| `CenterY` | `Round(Visual.Position.Y) + WorldCenterY` | `3082` |
| `Width` | `Ship.EffectOriginSpread` (= `VisualDiameter`) | `3083` |
| `Height` | `3` | `3084` |
| `FilledWidth` | `Round(Health / MaxHealth * Width)` | `3085` |
| `TopLeft.Y` | `CenterY + EffectOriginSpread div 2` | `3086` |
| `Bottom` | `Top + 3` | `3088-3089` |
| `X` | `CenterX - Width div 2` … `+FilledWidth` | `3092-3095` |

Цвета: заполненная часть — красный `$FFFF0000` (`ab_MainForm.pas:3098-3103`),
пустая — синий `$FF0000FF` (`ab_MainForm.pas:3125-3141`); нижние вершины
треугольников — белые `$FFFFFFFF`, то есть низ бара имеет белую градиентную
кромку. В BGRA-порту это `Color{255,0,0,255}` / `{0,0,255,255}` / `{255,255,255,255}`;
градиент можно заменить на две строки: цвет и белая нижняя кромка.

Бар рисуется в порядке объектов `FirstArcadeObject` и только для `TabShip`
(`ab_MainForm.pas:3069-3076`); стены и прочие `TabHit` его не получают.
`WorldCenterX/Y` — `MapPanel.ClientSize div 2` (`ab_MainForm.pas:405-406`),
для 960×544 это `(480,272)`. В порту `project()` уже возвращает экранные
`x,y` с центром, поэтому `CenterX/CenterY` можно брать напрямую.

Замечание: бар привязан к *квадрату спрайта* (`EffectOriginSpread`), а не к
радиусу коллизии. Для заменяющих точек в срезе нет `EffectOriginSpread`;
предлагается добавить в `Ship` поле `visual_diameter` (по умолчанию 64 для
игрока, 50..80 для ИИ) и считать `width` из него (§4).

## 2. Целевые/offscreen-маркеры и маркеры выхода

### 2.1 Offscreen-маркер и подпись

Поля: `OffscreenMarker: TObjectSE` и `OffscreenLabel: TObjectGI`
(`ab_Ship.pas:12-13`). Позиционирование — в `TabShip.UpdateVisuals`
(`ab_Ship.pas:728-758`), только если существует `PlayerArcadeShip` и у данного
корабля `OffscreenMarker <> nil`:

1. `Bearing := PlayerArcadeShip.BearingAndDistanceTo(Self)`
   (`ab_Ship.pas:733`).
2. `BearingDeltaDegrees := WrapHeadingDegrees(PlayerProjectedHeading + delta)`
   (`ab_Ship.pas:734`), затем нормализация в `(-180,180]`
   (`ab_Ship.pas:735`).
3. `ViewSize := ArcadeBattleScreen.WorldPanel.ClientSize` (`ab_Ship.pas:736`) —
   для 960×544 это `960×544`.
4. Позиция — кусочно-линейно по краю с отступом 30 px
   (`ab_Ship.pas:737-753`), в локальных координатах `WorldPanel` с центром
   `(0,0)`.
5. `OffscreenLabel.SetPosition(TruncatePointF(OffscreenMarker.Position))` —
   подпись следует за маркером (`ab_Ship.pas:754`).
6. Угол маркера:
   `HeadingDegreesToByte(WrapHeadingDegrees(PointBearing(marker, Visual) - Bearing.BearingDeltaDegrees))`;
   при совпадении позиций — 0 (`ab_Ship.pas:755-757`).

Кусочная карта (локальные координаты, `W=960`, `H=544`,
`mx=W/2-30=450`, `my=H/2-30=242`):

| `Δ` (град.) | Край | `x` | `y` | Строки |
|---|---|---|---|---|
| `[-45,45]` | верх | `mx * Δ/45` | `-my` | `737-740` |
| `(45,90]` | правый | `+mx` | `my * (Δ-90)/45` | `745-748` |
| `(90,135]` | правый | `+mx` | `my * (Δ-90)/45` | `745-748` |
| `(135,180]` | низ | `(180-Δ)/45 * mx` | `+my` | `741-742` |
| `[-90,-45)` | левый | `-mx` | `(-Δ-90)/45 * my` | `749-750` |
| `[-135,-90)` | левый | `-mx` | `(-Δ-90)/45 * my` | `751-752` |
| `[-180,-135]` | низ | `-(180+Δ)/45 * mx` | `+my` | `743-744` |
| иначе | — | `100` | `100` | `753` |

Контрольные точки при 960×544 (`screen = (480 + x, 272 + y)`):

| `Δ` | Локально | Экран |
|---:|---|---|
| `0` | `(0,-242)` | `(480,30)` |
| `±45` | `(±450,-242)` | `(930,30)` / `(30,30)` |
| `±90` | `(±450,0)` | `(930,272)` / `(30,272)` |
| `±135` | `(±450,+242)` | `(930,514)` / `(30,514)` |
| `180` / `-180` | `(0,+242)` | `(480,514)` |
| `30` | `(300,-242)` | `(780,30)` |
| `60` | `(450,-161.33)` | `(930,110.67)` |

**Важно:** в реконструкции есть только `Free` маркера/подписи
(`ab_Ship.pas:184-193`) и их позиционирование; код создания (`OffscreenMarker := ...`,
`OffscreenLabel := ...`) отсутствует. Неизвестны: GraphKey/ассет, размеры,
цвет и то, скрывается ли маркер, когда корабль уже на экране. Явной проверки
«корабль on-screen» в `UpdateVisuals` нет — вероятно, её выполняет сам
`TObjectSE`/`TObjectGI` или невосстановленный код. Для A9a это открытый
вопрос; в срезе можно рисовать стрелку у края только для врагов, у которых
`!project.front`, как это делает большинство игр, но это будет отклонением от
подтверждённого кода.

### 2.2 Список целей и кольца здоровья (scanner)

`TfAB.UpdateShipStatusIcons` (`ab_MainForm.pas:3192-3438`) — экранный HUD
(не проекция!), показывающий статус врагов и сопровождаемых кораблей. Он
включается только если (`ab_MainForm.pas:3200-3205`):

```text
PlayerArcadeShip <> nil
and (GetPlayer = nil or GetPlayer.CountActiveArtefacts(Scanner) > 0)
and ExitCode = 0
and ArcadeViewMode <> 5
```

Иначе все 8 слотов врагов и 8 слотов союзников очищаются. Это важно: без
артефакта-сканера в оригинале **нет** верхних колец, но health-бары над
кораблями всё равно есть.

Размеры и ассеты (`ab_MainForm.pas:3208-3211`):

| Параметр | Значение | Строка |
|---|---|---|
| `RingWidth`, `RingHeight` | `GiScalePixels(64)` = 64 | `3208-3209` |
| `IconWidth`, `IconHeight` | `Round(64 * 0.75)` = 48 | `3210-3211` |
| Кольцо | `Bm.ABItem.<suffix>_Ring` | `3248,3339` |
| Иконка | та же GAI-картинка корабля, 48×48 | `3223-3240` |
| Reward-фон/иконка | `ABArtSlot` + предмет, если есть анализатор | `3266-3299` |

Раскладка:

- враги (`PlayerArcadeShip.InitialEnemies`, первые 8): слева-сверху
  `PosX=5, PosY=5`, шаг `+RingWidth` (`ab_MainForm.pas:3352-3414`);
- союзники (`TrackedShips`, первые 8): справа-сверху
  `PosX=GameScreenWidth-5-RingWidth`, шаг `-RingWidth`
  (`ab_MainForm.pas:3415-3435`);
- иконка смещена на `(RingWidth-IconWidth)/2 = 8` px внутри кольца
  (`ab_MainForm.pas:3354-3355,3363-3366,3426-3429`);
- reward-иконка/фон — внизу кольца, `(PosX+31, PosY+60)`
  (`ab_MainForm.pas:3385,3410`).

Кадр кольца — по здоровью (`ab_MainForm.pas:3368-3371,3431`):

```text
// враг с reward-иконкой (анализатор активен)
frame = Round((1.04 - Health * 0.96 / MaxHealth) * SequenceFrameCount)
// иначе
frame = Round((1 - Health / MaxHealth) * SequenceFrameCount)      // враг и союзник
```

То есть кольцо — это «убывающий по здоровью» спрайт, а не рисованная дуга;
цвет задаёт сама последовательность кадров `_Ring`. В порту без GAI можно
нарисовать кольцо/квадрат цветом команды и текстом `HOSTILES n` (см. §3.3).

Для целей ИИ (не HUD) действует отдельное правило видимости:
`FindNearestEnemy`/`FindNearestEnemyWithBearing` пропускают только
`Health >= 1` и `(invisible <= 0 or RevealTicks > 0)`
(`ab_Ship.pas:285-297,311-325`). Это семантика «кого можно таргетить», её
стоит повторить в `hostiles_alive`/AI, а не в рендере.

### 2.3 Маркеры выхода/objective

В 3D-бою отдельного «указателя на выход» нет. Выход — это зона
`Kind in [2..4]`; вход в неё при `Health > 0` запускает переход
(`ab_MainForm.pas:2791-2804`). Сами зоны рисуются как окружности на сфере в
`ab_Zone_UpdateImages` (`ab_Zone.pas:179-224`):

| `Kind` | Цвет (R,G,B) | Смысл в бою |
|---:|---|---|
| `1` | `255,255,255` белый | старт/безопасная зона |
| `2` | `255,0,0` красный | выход (trigger) |
| `3` | `0,255,0` зелёный | выход (trigger) |
| `4` | `0,0,255` синий | выход (trigger) |
| `5` | `0,155,155` | барьер |
| `6` | `0,255,255` | барьер |
| `20` | `255,255,0` | специальная зона без картинки |
| иначе | `200,200,0` | прочее |

Геометрия (`ab_Zone.pas:196-215`): 32 сегмента `WorldLine`, `Step := 360/31`,
первая точка при `bearing = -Step`, затем 32 шага (замыкание круга). Радиус
зоны в arc units — `Zone.Radius` (`ab_Zone.pas:173-175`); точки считаются
через `AdvanceSphericalStateOnCurrentSphere` и `SphericalToVector3D`.
Для `Kind <> 20` в центре зоны создаётся `WorldImage` `'GI,Bm.PI.Path4'`
(`ab_Zone.pas:216-222`), который сам отсекается по горизонту
(`ab_WorldImage.pas:190-220`).

Отсечение линий — `ab_WorldLine_Update` (`ab_WorldLine.pas:125-184`):

- обе точки проецируются (`ab_WorldLine.pas:142-143`);
- если хотя бы одна **не** перед горизонтом (`not IsDepthBeforeSphereHorizon`),
  сегмент скрывается целиком, если `ShowBehindSphere=False`
  (`ab_WorldLine.pas:144-152`) — у зон это так (`ab_Zone.pas:203,213`);
- иначе сегмент добавляется/обновляется в `WorldLines`
  (`ab_WorldLine.pas:155-180`); `Kind=2` анимирован, `Kind<3` — тип 0,
  `=3` — 1, иначе 2 (`ab_WorldLine.pas:158-161`).

В порту кольцо выхода можно рисовать 32 отрезками: спроецировать оба конца
сегмента, пропустить сегмент, если любой конец `!valid || !front`, иначе
`draw_line` цветом `Kind` (1 px). Это даст «дырявое» кольцо у горизонта, как в
оригинале. Проверка входа в зону — отдельная логика objective (`A9a §4`), не
часть HUD.

### 2.4 Выход на 2D-карте (для контекста)

В режиме `ArcadeViewMode=2` (галактическая карта) связи между звёздами
рисуются стрелками `ab_SpaceLink_Draw` (`ab_Space.pas:917-1025`):

- `ArrowLength := GiScalePixels(ArcadeMapNodeRadius) * 0.5 = 30` px при
  `ArcadeMapNodeRadius=60` (`ab_Space.pas:934`, `ab_Global.pas:109`);
- полуширина `GiScalePixels(7) = 7` px (`ab_Space.pas:939-940`);
- тело/наконечник — 11 точек (`ab_Space.pas:941-953`);
- подсветка — две линии с alpha `$40FFFFFF`..`$C0FFFFFF`
  (`ab_Space.pas:984-987`, `1003-1008`);
- заливка — треугольники цветами `ArcadeMapPalette[AppearanceIndex*6 + 0..3]`
  (`ab_Space.pas:981-999`; палитра — `ab_Global.pas:128-134`).

Это не 3D-бой и не HUD корабля; в A9a не требуется. Если порт захочет
повторить карту, проще использовать уже существующие линии A3/A4 и не тащить
11-точечную геометрию.

## 3. HUD: элементы, текст, что может нарисовать порт

### 3.1 Какие HUD-элементы есть в оригинале

Аркадный экран — обычная UI-форма `TfAB`; раскладка задаётся панелями
(`ab_MainForm.pas:223-340`):

| Элемент | Имя/назначение | Строка |
|---|---|---|
| `MainPanel` | весь экран `GameScreenWidth×GameScreenHeight` | `230-232` |
| `Map` | фон/карта на весь экран | `233-235` |
| `SE` (`WorldPanel`) | 3D-сцена, центр/начало в центре экрана, размер полный | `236-241,312` |
| `UpdateObj` | контейнер обновляемых контролов | `242-244` |
| `FPS` | счётчик FPS | `245-246` |
| `LInfo` | инфо-строка; изначально выключена | `247-251,376` |
| `LHelp` (`BattleHelpLabel`) | контекстная подсказка | `252-256,322` |
| `ABInfo` | доп. инфо для варианта ресурсов 2 | `257-258` |
| `PanelWeapon`, `PRight`, `PItem` | панель оружия/правый блок/предмет | `259-264` |
| `PanelWin`, `PanelWinHide`, `WinText`, `WinItem`, `WinShr` | победа | `265-276` |
| `PanelMenuLose`, `PanelLoseHide`, `PanelLose`, `LoseKeyPress`, `LoseShr` | поражение | `277-288` |
| `ButAuto`/`ButManual`, `ButPlay`/`ButPause`, `ButShip` | автопилот/пауза/корабельный экран | `318-337` |
| Кнопки `F1..F5`, иконки `W1..W5` (C/P/P2/I) | слоты оружия | `326-334` |

Чисел «HP» и «hostiles» в боевом HUD **нет**: здоровье показывают health-бары
над кораблями (§1.3), а врагов — до 8 колец слева-сверху при сканере (§2.2).
`LHelp` в 3D-сцене получает строку `Help.ABSphere`
(`ab_MainForm.pas:4046`); `LInfo` выключена (`ab_MainForm.pas:376`); дата
перелёта (`Turn`) обновляется только в режиме карты
(`ab_MainForm.pas:2929-2937`). Информация о количестве выходов
(`InfoExit := Space.OutgoingCount`) и опасности — это панель информации о
зоне/карте (`ab_MainForm.pas:4019-4031`), не боевой HUD.

Состояние победы/поражения:

- поражение: `DefeatCountdownTicks=150` при входе (`ab_MainForm.pas:370`), пока
  игрок мёртв, счётчик уменьшается каждый тик; на `<=0` — game end
  (`ab_MainForm.pas:2511-2537`); панель поражения и текст `FormAB.TextExit`
  (`ab_MainForm.pas:2543-2561`, текст на `2553`);
- в без-Galaxy демо-режиме дополнительно `DefeatPanel` после 150 тиков
  (`ab_MainForm.pas:2540-2576`);
- победа: `TabShip.Destroy` замечает отсутствие живых врагов и вызывает
  `ShowVictory` (`ab_Ship.pas:157-181`); панель `PanelWin`.

### 3.2 HUD-текст в терминах среза

Срез уже умеет рисовать текст 5×7 (`srhd::ui::draw_text`,
`port/cpp/src/ui/text/font.cpp:76-116`) и прямоугольники
(`srhd::ui::fill_rect`, `port/cpp/src/ui/text/compose.cpp:52-73`). Для HUD
достаточно:

| Строка | Значение | Позиция (960×544) | Цвет |
|---|---|---|---|
| `HP 200/200` | `Ship.health`/`max_health` | `(12, 12)`, scale 1 | белый |
| `HOSTILES 3` | `hostiles_alive()` | `(12, 24)`, scale 1 | красноватый |
| `ACTIVE` / `VICTORY` / `EXIT REACHED` / `DEFEAT` | `ObjectiveState` | `(12, 36)` | зелёный/жёлтый/синий/красный |
| полоса HP | `120×8` | `(12, 520)` | фон `{20,24,30}`, заливка по `health/max` |

Полоса: фон `120×8`, заливка `round(120*hp/max)` цветом
`{60,200,90}` (или жёлтый/красный по порогам), рамка 1 px. Это ближе к
привычному HUD, но не к оригиналу; в оригинале числовой полосы нет. Если нужен
паритет — оставить только health-бары над кораблями и текст состояния.

### 3.3 Что порт может рисовать без GAI/UI-скинов

| Оригинал | Замена в срезе | Примечание |
|---|---|---|
| Health-бар 3 px | `fill_rect` 3 строки/3 px | 1:1 по §1.3 |
| GAI-спрайт корабля | 4×4/5×5 rect | A9a §5.3 |
| Offscreen-маркер | треугольник/стрелка 7×7 у края | по §2.1 |
| Кольца врагов/союзников | текст `HOSTILES n` / `ALLY n` | GAI-кольца — A9b |
| Кольцо выхода `Kind=2..4` | 32 отрезка цветом `Kind` | 1 px, по сегментам |
| Weapon/bonus панель | текстом `W1..W5`, `BONUS` | GAI-иконки — A9b |
| Победа/поражение | текст + панель-прямоугольник | паритет по смыслу |

Порядок отрисовки, как в `TfAB.DrawFrame` (`ab_MainForm.pas:3483-3491`):
сначала мир (`ab_Polygon_Draw`/карта/линии зон), затем health-бары, затем
status-иконки/HUD, затем контролы. В срезе:
`карта → кольца зон → маркеры/спрайты → health-бары → offscreen-стрелки →
HUD-текст`. Маркеры и бары нужно клиппить к `Image` (это уже делает
`fill_rect`/`draw_text`).

## 4. Предлагаемые C++-хелперы

### 4.1 Разделение зависимостей

`docs/a9a-arcade-loop-slice-plan.md:679-681` требует, чтобы
`srhd_game_arcade` не зависел от `srhd::ui`/`srhd::render`. Поэтому:

- **чистая математика/модель** — в `game/arcade` (`hud.hpp` + `hud.cpp`):
  проекция маркера, кусочная карта offscreen, фракция здоровья, состояние
  objective, параметры бара/кольца;
- **растеризация** — в слайсе/`tools` (или отдельном `ui`-компоненте):
  `fill_rect`, `draw_text`, `draw_line`, загрузка текстур. Камера также живёт
  в слайсе (A9a §5.1).

### 4.2 `projection.hpp` (поднять из слайса)

Сейчас `project` и `draw_line` — локальные лямбды в
`port/cpp/tools/srhd_vita_slice.cpp:2413-2459`. Их стоит вынести в
`srhd::game::arcade` по A4:

```cpp
namespace srhd::game::arcade {

struct ArcadeCamera {
  double longitude_deg = 0.0;
  double polar_deg = 90.0;
  double bearing_deg = 0.0;
  double sphere_radius = 1000.0;
  double camera_distance = 2300.0;
  double fov_deg = 88.0;
  double projection_scale = 960.0;
  double viewport_width = 960.0;
  double viewport_height = 544.0;
  double near_plane() const { return camera_distance - sphere_radius - 100.0; }
  double far_plane()  const { return camera_distance + sphere_radius + 100.0; }
};

struct ArcadeProjected {
  bool valid = false;
  bool front = false;
  double x = 0.0;       // экранный x (центр уже включён)
  double y = 0.0;       // экранный y
  double depth = 0.0;   // 0 near .. 1 far
  double view_z = 0.0;
};

ArcadeProjected arcade_project_point(const SphericalState& state,
                                     const ArcadeCamera& camera);
double arcade_horizon_depth(const ArcadeCamera& camera);
} // namespace srhd::game::arcade
```

Возвращать сразу `x,y` с центром `(W/2,H/2)` (как в слайсе
`srhd_vita_slice.cpp:2431-2432`), а не смещение — так проще рисовать. Для
golden-тестов A4 §6.2 хранить и смещение, и `depth`/`front`.

### 4.3 `hud.hpp` (чистые функции)

```cpp
namespace srhd::game::arcade {

struct HudViewport { double width = 960.0, height = 544.0, margin = 30.0; };
struct EdgeAnchor { double x = 0.0, y = 0.0; bool fallback = false; };

// §2.1: Δ в градусах, уже нормализовано в (-180,180].
EdgeAnchor offscreen_anchor(double bearing_delta_deg,
                            const HudViewport& view);

enum class ObjectiveState { kActive, kReachedExit, kVictory, kDefeat };

struct HudModel {
  double health = 0.0, max_health = 1.0;
  int hostiles = 0;
  ObjectiveState objective = ObjectiveState::kActive;
  bool scanner = false;      // кольца — A9b
};

double health_fraction(const HudModel& model);
const char* objective_text(ObjectiveState state);

} // namespace srhd::game::arcade
```

`offscreen_anchor` — точный порт таблицы §2.1; возвращает локальные координаты
`WorldPanel` (центр `0,0`). Экран: `sx = 480 + anchor.x`, `sy = 272 + anchor.y`.
Тесты — по контрольным точкам §2.1.

### 4.4 Растеризаторы в слайсе

```cpp
using srhd::slice::Image;
using srhd::ui::Color;

struct MarkerStyle { int w = 4, h = 4; Color color; };
void draw_marker(Image& img, const ArcadeProjected& p, MarkerStyle s);
void draw_health_bar(Image& img, const ArcadeProjected& p, double spread,
                     double health, double max_health);
void draw_offscreen_arrow(Image& img, const EdgeAnchor& a, Color color);
void draw_zone_ring(Image& img, const ArcadeCamera& cam,
                    const ArcadeZone& zone, Color color);
void draw_hud(Image& img, const HudModel& model);

void draw_line(Image& img, int x0, int y0, int x1, int y1, Color c);
```

- `draw_marker`: `fill_rect(img, round(p.x)-s.w/2, round(p.y)-s.h/2, s.w, s.h, s.color)`.
- `draw_health_bar`: `width = clamp(round(spread), 4, 200)`, `h=3`,
  `x = round(p.x) - width/2`, `y = round(p.y) + round(spread/2)`;
  `filled = round(health/max*width)`; красная/синяя заливка, белая кромка.
  Вызывать только при `p.valid && p.front`.
- `draw_offscreen_arrow`: экран `(480+a.x, 272+a.y)`; например ромб/треугольник
  5×5, направленный от центра к маркеру (или по нативному углу §2.1, если
  удастся восстановить ассет).
- `draw_zone_ring`: `step = 360/31`; для `k=-1..30` вычислить точки
  `bearing = k*step` через `advance_along_bearing(zone, bearing, zone.radius_units, R)`,
  спроецировать; если оба конца `valid && front` — `draw_line`; цвет — по
  таблице §2.3. `draw_line` — Bresenham, как в слайсе
  `srhd_vita_slice.cpp:2435-2459` (лучше поднять в `srhd::ui`).
- `draw_hud`: `draw_text("HP ...")`, `draw_text("HOSTILES ...")`,
  `draw_text(objective_text(...))`; HP-полоса `fill_rect`.
- Кэш HUD: рисовать текст/полосу в `Image 240×48` и перерисовывать только при
  изменении `health`, `hostiles`, `objective` (A9a §5.4). Маркеры — каждый
  кадр.

Цвета: `Color{255,0,0,255}` (красный), `{0,0,255,255}` (синий),
`{255,255,255,255}` (белый), игрок `{255,220,80,255}`, ИИ `{255,80,80,255}`
(A9a §5.3). Нативные литералы `$FFFF0000`/`$FF0000FF` — это не BGRA-порядок
байт, а упакованный цвет оригинального формата; в C++ задавать поля `Color`,
а не копировать hex.

### 4.5 Что добавить в модель `Ship`

Для health-бара и будущих спрайтов:

```cpp
struct Ship {
  // ...
  double visual_diameter = 64.0;  // EffectOriginSpread/VisualDiameter
  bool invisible = false;         // BonusTicks[abkInvisibility] > 0
  int reveal_ticks = 0;
  bool state_cc = true;           // аналог TabHit.StateCC
};
```

`visual_diameter` задавать при спавне: игрок 64, ИИ 50..80 по
`ab_Space.pas:235,317,408`. Для среза можно оставить 32..64, чтобы бар был
читаемым; главное — одна формула `width = visual_diameter` и клиппинг.

## 5. Тест-план

Все тесты — host, без GPU и GOG-файлов; новый файл
`port/cpp/tests/game/arcade/hud_tests.cpp` (создать в реализации, не в этом
документе). Камера — каноническая `lon=0,polar=90,bearing=0,R=1000,D=2300,
fov=88,scale=960`, центр `(480,272)`, `horizon_depth=0.551176097` (A4 §6.2/§6.4).

### 5.1 Проекция и маркеры

| # | Сценарий | Ожидание |
|---|---|---|
| H1 | игрок `Sph(0,90,R)` | `(480,272)`, `front=true`, маркер игрока в центре |
| H2 | ИИ в `Sph(20,80,R)` | `x=480+259.833304*0.9375=723.59`, `y=272+133.955917*0.9375=397.58`, `front=true` |
| H3 | `+X (R,0,0)` | `x=480+461.036105*0.9375=912.22`, `y=272`, `depth=0.739130435`, `front=false` → маркер не рисуется |
| H4 | центр `(0,0,0)` | `(480,272)`, `depth=0.739130435`, `front=false` → не рисуется |
| H5 | точка на горизонте | `front=false` (строгое `<`), маркер отсутствует |
| H6 | точка за near/far | `valid=false`, маркер отсутствует |

Проверка A4 §6.2: `Scale=1024`→`x,y` из таблицы; для 960 умножить на
`0.9375` (глубина не меняется). Допуск `max|Δ|<1e-6` для `project`,
`±1 px` для округления.

### 5.2 Offscreen-направление

`offscreen_anchor` тестируется таблицей §2.1:

| `Δ` | Ожидаемый `(x,y)` | Экран |
|---:|---|---|
| `0` | `(0,-242)` | `(480,30)` |
| `30` | `(300,-242)` | `(780,30)` |
| `45` | `(450,-242)` | `(930,30)` |
| `60` | `(450,-161.333)` | `(930,110.667)` |
| `90` | `(450,0)` | `(930,272)` |
| `135` | `(450,242)` | `(930,514)` |
| `180` | `(0,242)` | `(480,514)` |
| `-45` | `(-450,-242)` | `(30,30)` |
| `-90` | `(-450,0)` | `(30,272)` |
| `-135` | `(-450,242)` | `(30,514)` |
| `-180` | `(0,242)` | `(480,514)` |

Дополнительно: все точки лежат на прямоугольнике `±450/±242` (margin 30),
`fallback` не срабатывает для `|Δ|<=180`; значения за пределами диапазона
нормализуются до теста.

### 5.3 Health-бар и кольца

| # | Сценарий | Ожидание |
|---|---|---|
| H7 | `health=max` | `filled=width`, синей части нет; низ белый |
| H8 | `health=max/2` | `filled=width/2`, красная слева, синяя справа |
| H9 | `health=0` | красной части нет; рисуется только синий фон |
| H10 | бар у `x=0`/`x=959`/`y=543` | клиппинг без OOB (ASan) |
| H11 | зона `Kind=2` перед камерой | 32 сегмента ≈ 32 вызовам `draw_line`, цвет красный |
| H12 | зона за горизонтом/на задней полусфере | все сегменты пропущены (0 линий) |
| H13 | один конец сегмента за горизонтом | сегмент пропущен, соседние видны |

### 5.4 Список целей и HUD

| # | Сценарий | Ожидание |
|---|---|---|
| H14 | 8 врагов, 3 убиты | в HUD `HOSTILES` уменьшается на 3; кольца (A9b) — 5 |
| H15 | враг `health=max`/`max/2` | кадр кольца `Round((1-h/max)*Frames)` |
| H16 | `health` после урона | HUD-текст `HP` меняется; полоса укорачивается |
| H17 | `ObjectiveState` | `ACTIVE/VICTORY/EXIT REACHED/DEFEAT` |
| H18 | нет сканера | кольца не рисуются; health-бары остаются |
| H19 | текст/бар на границе | клиппинг, ASan чистый |

### 5.5 Приёмочные команды и логи

```sh
cmake -S port/cpp -B /tmp/srhd-a9-hud-build
cmake --build /tmp/srhd-a9-hud-build
ctest --test-dir /tmp/srhd-a9-hud-build -R arcade --output-on-failure
```

Ожидаемые строки журнала (дополнить A9a §6.6):

```text
arcade markers: ships <n> visible <n> culled <n> offscreen <n>
arcade hud: hp <n>/<max> hostiles <n> state ACTIVE|VICTORY|EXIT|DEFEAT
arcade render: lines <n> polys <n> markers <n>
```

Критерии: H1–H19 зелёные; `arcade_*` регрессия A5/A6/A8 не сломана; сборка с
`-Wall -Wextra -Wpedantic` без предупреждений; ASan/UBSan без ошибок.

## 6. Риски и неоднозначности

1. **Создание offscreen-маркера не восстановлено.** В `ab_Ship.pas` есть
   только `Free` и позиционирование; нет `Create`, GraphKey, размеров, цвета,
   текста подписи. Всё, что говорит документ о внешнем виде маркера, —
   вывод из позиционной формулы; визуал — открытый вопрос.
2. **Нет проверки «маркер только для offscreen».** В `UpdateVisuals` маркер
   позиционируется для любого корабля с непустым `OffscreenMarker`, без
   проверки `project.front`. Вероятно, скрытие делает ассет/сцена, но это не
   подтверждено.
3. **Разрешение.** `GiScalePixels` — identity (`GR_Main.pas:4485-4489`),
   оригинальная база — 1024×768 (A4 §7.6), порт — 960×544. Размеры в
   документе даны в «оригинальных» px; при переносе в 960 либо оставить
   литералы (проще, но на ~6% крупнее относительно кадра), либо умножить на
   `0.9375`. Для health-бара лучше считать от `visual_diameter`, а не от
   глобального масштаба.
4. **Кольца целей — HUD, а не проекция.** `UpdateShipStatusIcons` рисует их
   на `MapPanel` в экранных координатах и только при сканере; это не
   «маркеры в мире». Нельзя путать с offscreen-стрелками.
5. **Отсечение кольца выхода — по сегментам.** `ab_WorldLine_Update` скрывает
   сегмент, если хотя бы один конец за горизонтом; это даёт разрывы у
   горизонта. Если рисовать кольцо как единый спрайт, поведение будет другим.
6. **Цвета.** Нативные `$FFFF0000`/`$FF0000FF` — упакованные цвета
   оригинального формата (не BGRA-байты). В порту использовать `Color{r,g,b,a}`;
   не копировать hex в память BGRA.
7. **Нет alpha-блендинга в CPU-кадре.** Оригинальные GAI-спрайты и градиенты
   полупрозрачны; `fill_rect`/`draw_text` в срезе непрозрачны. Для A9a это
   приемлемо; полноценные спрайты — A9b.
8. **Порядок и перекрытия.** Оригинал рисует health-бары в порядке
   `FirstArcadeObject`, а маркеры — как дети сцены с глубинами 20/30; при
   перекрытии маркеров/баров возможны отличия. В срезе рекомендован
   детерминированный порядок индексов `ships_`.
9. **`HOSTILES` в HUD — срезное удобство.** В оригинале числа нет; это
   добавление порта. Если нужен паритет, оставить только кольца/бары.
10. **Невидимость/Reveal.** В A9a ещё нет `BonusTicks`; health-бар и маркер
    не должны рисоваться для невидимого ИИ, когда это появится
    (`ab_Ship.pas:673-680,288,314`).

## 7. Открытые вопросы

1. Где и чем создаются `OffscreenMarker`/`OffscreenLabel`? Нужны GraphKey,
   размеры, цвет, текст подписи и правило «показывать только offscreen».
2. Должен ли порт рисовать offscreen-стрелку только для врагов, только для
   целей ИИ или для всех кораблей? В реконструкции это не выражено.
3. Нужен ли в A9a верхний список целей (кольца) или достаточно `HOSTILES n`?
   Кольца зависят от артефакта-сканера и GAI-последовательности `_Ring`.
4. Рисовать ли health-бар всем кораблям (как в оригинале) или только игроку и
   видимым врагам? Оригинал — всем `TabShip` перед горизонтом.
5. Кольцо выхода: 32 сегмента по `ab_Zone_UpdateImages` (с фазой `-Step`) или
   упрощённые 32 сегмента от `0°`? Рекомендация — точная фаза, чтобы совпасть
   с оригиналом.
6. Нужна ли отдельная стрелка-указатель на выход в 3D-бою? В оригинале её
   нет: только кольцо зоны `Kind=2..4` и переход при входе.
7. Масштаб размеров при 960×544: литералы (как в оригинале) или `*0.9375`?
   Рекомендация — литералы для UI/HUD, `visual_diameter` для баров.
8. Как эмулировать полупрозрачность/градиенты без блендинга: непрозрачные
   цвета в A9a или простой per-row градиент (белая кромка бара)?
