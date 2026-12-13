# Комплект для теста вертикального среза на PS Vita

Дата: 2026-12-13. Комплект состоит из VPK приложения и ZIP с **шестью**
лицензионными ресурсами из локальной GOG-установки. Игровые данные не включаются
ни в VPK, ни в Git.

Документ описывает два бинаря:

- `srhd_vita_slice` (title `SRHD00001`) — read-only срез ресурсов, проверяется
  `verify_vita_run.py`;
- `srhd_vita_game` (title `SRHD00002`) — играбельный вертикальный срез,
  проверяется `verify_vita_game_run.py`.

## Играбельный срез `srhd_vita_game`

VPK содержит `sce_sys/param.sfo`, `eboot.bin` и те же четыре шейдера
`shaders/srhd_{sprite_v,texture_f,clear_v,clear_f}.gxp`. Игровых данных внутри
нет: срез работает на детерминированной генерации галактики и на демо-арене
аркады, поэтому установленные GOG-файлы ему не нужны.

Сборка:

```sh
export VITASDK=/usr/local/vitasdk
export PSP2CGC=/home/ing156/projects/maxPayne2VitaPC/local/sony-sdk/bin/psp2cgc
cmake -S port/cpp -B /tmp/srhd-vita-build \
  -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" \
  -DCMAKE_BUILD_TYPE=Release -DPSP2CGC="$PSP2CGC"
cmake --build /tmp/srhd-vita-build -j4
```

Установка и запуск в Vita3K:

```sh
V=/home/ing156/projects/maxPayne2VitaPC/local/vita-tools/vita3k-wsl
export XDG_CONFIG_HOME="$V/profile/config" XDG_CACHE_HOME="$V/profile/cache"
export XDG_DATA_HOME="$V/profile/data" XDG_STATE_HOME="$V/profile/state"
export SDL_VIDEODRIVER=x11 DISPLAY=:0
cd "$V/appimage-4377/squashfs-root"
./AppRun /tmp/srhd-vita-build/srhd_vita_game.vpk          # установка
./AppRun --frontend sdl -B OpenGL -l 2 -r SRHD00002       # запуск
```

Проверка:

```sh
python3 port/cpp/tools/verify_vita_game_run.py \
  --data-root "$V/profile/data/Vita3K/Vita3K/ux0/data/srhd"
```

Бинарь сам проходит маршрут `New Game → карта → сцена → Move → Jump →
End Turn → бой → награда → Save → Load → тот же state_hash` и пишет маркеры
в `ux0:data/srhd/srhd-game.log`; после маршрута остаётся в кадровом цикле, и
маршрут можно пройти руками с пада и тачскрина. Выход — по `START`.

Ограничение кадров для приёмочного прогона — файл
`ux0:data/srhd/srhd-game-frames.txt` (число кадров) или переменная
`SRHD_GAME_FRAMES`; Vita3K переменные окружения не пробрасывает, поэтому
используйте файл.

Готовый комплект для физической Vita: `.local/vita-game-test/` — оба VPK,
пределы кадров и `README.txt` с шагами установки, запуска и сбора логов.
`srhd_vita_game` на железе данных GOG не требует.

## Артефакты

| Файл | Размер | SHA-256 |
|---|---:|---|
| `.local/vita-test/srhd_vita_slice.vpk` | 1 404 655 B | `bbda0f294d4d90557f6d986314768aeada3d8cbb5122a03415d9f5c50f77174c` |
| `.local/vita-test/srhd-vita-test-data.zip` | 246356675 B | см. `SHA256SUMS` |

Контрольные суммы продублированы в `.local/vita-test/SHA256SUMS`.
Внутри ZIP: `DATA/mainmenu.pkg` (SHA-256 исходника
`b1eef6673e617a44303eb0b7aabad4d8e7b7573beb95ca5efaa69dfb8fb2fee0`),
`DATA/scripts.pkg`, `CFG/Eng/Lang.dat` (867 016 B, SHA-256
`bf870591e96e0f57451b4bac829c43d866972ba093fddd9045ad131b1a99c435`),
`CFG/Main.dat`, `CFG/CacheData.dat`, `DATA/english.pkg`, `DATA/arcade.pkg`, извлечённое
подмножество `DATA/FormLoadRobot|FormLoadAB|FormMods|FormLoadQuest/*.gi` (из
`forms.pkg`) и `README.txt`. Больше ничего.

Состав VPK (проверено `unzip -l`): `sce_sys/param.sfo`, `eboot.bin`,
`shaders/srhd_{sprite_v,texture_f,clear_v,clear_f}.gxp`. **Никаких exe/ассетов
Space Rangers внутри нет.** Title ID `SRHD00001`, имя `Space Rangers GXM Slice`.

## Установка на Vita

1. Скопировать `srhd_vita_slice.vpk` на Vita (USB/ftp/карта) и установить
   VitaShell'ом. Для GXM-дисплея нужна штатная прошивка 3.65+ с
   `vs0:sys/external/libpgf.suprx` — на реальной Vita она системная.
2. Распаковать `srhd-vita-test-data.zip` так, чтобы получился путь:

   ```text
   ux0:data/srhd/DATA/mainmenu.pkg
   ux0:data/srhd/DATA/scripts.pkg
   ux0:data/srhd/CFG/Eng/Lang.dat
   ```

   Не переименовывать: приложение читает `<root>/DATA/mainmenu.pkg`,
   `<root>/DATA/scripts.pkg` и `<root>/CFG/Eng/Lang.dat`, где `<root>` по
   умолчанию `ux0:data/srhd` (можно переопределить переменной `SRHD_GOG_ROOT`,
   но на Vita проще оставить значение по умолчанию). Язык в слайсе зашит —
   `Eng`; файл `Rus/Lang.dat` в комплект не входит.
3. Запустить `Space Rangers GXM Slice`. Ожидаемые записи в
   `ux0:data/srhd/srhd-slice.log`:

   ```text
   reading package
   decoding resource
   decode: 40x704 stride 160 bytes 112640 checksum 4023632054_3519354986
   loading language configuration
   language configuration: checksum 1 blocks 74 micro modules 274 weapons 18 hull fragility 1
   language configuration us 580705
   building reward list
   reward list: count 79 text Level three micromodule. Builds up engine and radar power via enhancements to energy conversion.\r\n
   reading galaxy accessors
   galaxy accessors: group 1 2 bad 1 speed 42 owner 0 planet 1 race 0 faction 0 nokling 0 planets 1 tech 7
   running equipment bindings
   equipment bindings: own 7 total 7 armor 4 weight 100 micro 1 special 0
   equipment special: type 42 special 80 weight 22 hull type 9
   running ship improvement
   ship improvement: answer 0 armor 12 cost 2850 micro 76
   reading star neighbourhood
   star neighbourhood: count 3 self 1 near 1 dist 50 enemy 50 cf Pirates
   running ship service
   ship service: free 65 fuel 5 refuel 50 broken 0
   running pirate status and tags
   pirate status: rank 2 clan 1 fear 0 tags acd
   running galaxy planet queries
   galaxy queries: find 1 coalition 1 dominator 1 noland 1 nojump 1 hull 3 pilot 3
   running space distances
   space distances: ship 50 planet 100 stars 2500
   running rank and pirate status
   rank pirate: rank 0 next 100 ptype 2 onside 1 clan 1 prison 0 win 3
   running holes
   holes: count 1 touching 1 x 1065 turn 10 map arc
   running ship orders
   ship orders: takeoff 1 follow 6 target 2 move 1 x 30 turn 6
   running skills and stats
   skills: acc 6 career 2 kills 5 battle 2 end 4 screen 27
   running planet advancement
   planet advancement: high 1 eco 2
   running star transit list
   star transit: count 2 bestlow 1
   running constellations
   constellations: count 2 members 2 same 1 near 1
   running truce
   truce: first 0 second 0 link 1
   running talk and partners
   talk partners: type 3 wealth 100 partners 1 talk 1
   running game date
   game date: 1 December 3301
   running text quest and state
   text quest: count 1 state 1
   running quest locations
   quest locations: count 2 first 1
   running hull fragility
   hull fragility: suspect 94 loaded 1
   running achievements and misc
   misc: talk 0 home 7 group 1 inscript 1
   running order advance
   order advance: x 30 cleared 1 jump 4 data 2
   running game script
   script: turn 33 war 5 -2 7 seed 123456 stars 2 hash 0_3452828733 roundtrip 1
   loading script definition
   script definition: version 6 vars 5 stars 1 places 0 items 0 groups 1 relations 0 states 1 dialogs 1 messages 7 answers 7 init_code 0 turn_code 1
   scanning script containers
   script container: MS_Begin.scr version 6 vars 137 stars 0 places 0 items 0 groups 7 states 0 dialogs 0 messages 0 answers 0   (×40, по одному на файл)
   script containers: files 40 ok 40 failed 0 vars 1375 stars 44 places 15 items 18 groups 94 states 137 dialogs 214 messages 795 answers 893 code_bytes 683090
   running mission scripts
   script variable declared: MS_Begin_GoSB   (порядок и число зависят от контейнеров)
   mission script: MS_Begin.scr ships 7 stars 2 states 13/15 codes 99/108 tips 6 sounds 0 dialog 105 calls 67
   mission script: MS_Blazer.scr ships 1 stars 2 states 0/1 codes 73/79 tips 0 sounds 0 dialog 94 calls 23
   mission script: MS_Keller.scr ships 2 stars 2 states 1/2 codes 154/166 tips 0 sounds 0 dialog 202 calls 21
   mission script: MS_PB.scr ships 1 stars 1 states 0/1 codes 22/23 tips 0 sounds 2 dialog 28 calls 0
   mission script: MS_SB1.scr ships 1 stars 1 states 0/0 codes 0/0 tips 0 sounds 0 dialog 0 calls 0
   mission script: MS_SB2.scr ships 1 stars 1 states 0/1 codes 10/11 tips 0 sounds 0 dialog 12 calls 0
   mission script: MS_Terron.scr ships 1 stars 2 states 1/2 codes 66/74 tips 0 sounds 0 dialog 95 calls 8
   mission scripts: files 7 ok 7 failed 0 stars 11 states 15/22 codes 424/461 tips 6 sounds 2 dialog 536 calls 119
   entering frame loop
   exited cleanly
   ```

4. Нажать `START` для выхода. Дополнительно создаются:
   - `ux0:data/srhd/srhd-slice-image.ppm` — декодированный ресурс (P6, 40×704,
     BGRA→RGB); на ПК можно сконвертировать в PNG;
   - `ux0:data/srhd/srhd-slice-perf.txt` и `.csv` — метрики загрузки, decode,
     frame p50/p95, CPU-времени и heap (см. `docs/c2-performance-baseline.md`).
   - `ux0:data/srhd/srhd-slice-memory.csv` — снимки памяти по этапам загрузки
     и до/после завершения renderer-а.

В актуальном отчёте `frames` содержит общее число кадров, `sampled_frames` —
число записей последнего окна, максимум 1024. CSV сохраняет исходные ID кадров
и статус GPU-замера. GPU-процентили вычисляются по готовым записям. Метрика
`submit_to_observed_completion` включает очередь GPU и задержку опроса.
Поле `sampled_heap_peak_bytes` содержит максимум наблюдений этапов и кадров.

### Автоматический прогон

Если создать `ux0:data/srhd/srhd-perf-frames.txt` с числом (например `600`),
приложение само выйдет после этого числа кадров — удобно для замеров без ввода.
Удалить файл для ручного режима.

## Ожидаемые контрольные значения

- `mainmenu.pkg` → entry `DATA/FormMain3/MicroText.gi`: 4 737 байт → 40×704,
  stride 160, 112 640 байт BGRA8888.
- `scripts.pkg` → entry `DATA/Script/MS_PB.scr`: 4 122 байта → контейнер
  script-definition version 6 (5 переменных, 1 звезда, 1 группа, 1 состояние,
  1 диалог, 7 сообщений, 7 ответов; `turn_code` непустой).
- FNV-1a decoded pixels: `4023632054_3519354986`
  (десятичное `17281368086586660970`) — совпадает с host и Vita3K.
- `CFG/Eng/Lang.dat` → контрольная сумма `.dat` сходится, 74 корневых блока,
  из них `MicroModuls` с 274 подблоками; таблица микро-модулей на это даёт
  274 записи, 195 специальных и 11 с `CustomTag`.
- Прогон пары `BuildListOfMMByPriority`/`BonusText` по этой таблице
  (`building reward list`) даёт **79** шаблонов в полосе `Priority` 0..100 и
  текст первого из них — `Level three micromodule. Builds up engine and radar
  power via enhancements to energy conversion.` с развёрнутым
  `<bonSpeed>` → `+20` в `<color=255,240,100>`. Строка обрывается на 100
  символах, `
`/`
` печатаются escape-ами, чтобы лог остался построчным.
- Время строки `language configuration us …` в логе плавает от запуска к
  запуску; `verify_vita_run.py` сверяет только её форму, а суммарная цена
  загрузки видна в `load_us` perf-отчёта.
- Срез G4 (`generating galaxy`) генерирует галактику один раз и применяет её
  через мост: `galaxy generation: stars 73 planets 332 sectors 20
  galaxiesectors 20 …`, все 73 звезды, 332 планеты и 20 созвездий с
  двусторонней согласованностью; `StarToCon`/`ConStars`/`SectorVisible`/
  `ConNear` отвечают по сгенерированному графу.
- Срез B2 (`running ship refit`) поднимает деньги и корпус через `ShipRefit`:
  `ship refit: answer 1 money 100000000 weight 400`.
- Срез B3 (`running buy ship creators`) создаёт пирата/транспорт/воина от
  планеты: `buy ships: pirate type 3 ptype 0 transport type 2 ttype 1
  warrior type 4 wtype 0`.
- Срез B4 (`running buy ranger`) создаёт рейнджера с карьерой:
  `buy ranger: type 1 careers 1`.
- Срез T1 (`advancing turn cycle`) делает ход: сдвиг приказа и поворот
  орбиты — `turn cycle: x 2 angle 30 turn 2`.
- Срез T3 (`running takeoff and enter star`): `order t3: takeoff 5 enter 3
  hyper 1`.
- Срез T4 (`running jump check and free flight`): `jump t4: a 1 b 0 c 1 d 0`.
- Загрузчик `Items.*` (`equipment configuration: hull 500 fuel 40 engine 40
  radar 30 scanner 30 hook 40`).
- Срез C2 (`equipment spawn`): корабль получает корпус/топливо/двигатель —
  `equipment spawn: hull 350 fuel 20 engine 1 jump 17`.
- Срез C3: `HullType` из `Lang.dat` (**89** серий), `select_hull_series`;
  лог `hull series: count 89`.
- Срез C4: `SizePercent`/`CostPercent` корпуса; `hull series pick: index 80
  size 100`.
- Срез C5: слоты корпуса — `hull slots: fuel 1 radar 1 weapon 5 art 4`.
- Срез C6: цена корпуса `CalculateGeneratedHullCost` —
  `hull slots: … cost 13960`.
- Срез C7: цены топлива/двигателя/радара/сканера —
  `equipment costs: engine 500 radar 550`.
- Срез C8a: магазин планеты — `planet shop: items 9 first_cost 78950`.
- Срез C8b: покупка в свободные слоты — `equipment buy: count 4 money
  988400`.
- Срез C8c: ремонт-робот/крюк/деф — `planet shop: items 15`, `equipment buy:
  count 7 money 979750`.
- Срез C8d: оружие — `planet shop: items 19`, `equipment buy: count 11
  money 925460`.
- Срез C8e: выбор лучшего предложения и замена с перепродажей —
  `equipment buy: count 11 money 922670`.
- Срез C8f: оценка по статам — `equipment buy: count 11 money 922670`.
- Срез U1: HUD-оверлей — `building hud overlay`, `ui overlay: panels 4`.
- Срез U2/U3: битмап-текст и CPU-кадр 960×544 — `ui frame: 960x544 hud`.
- Срез U4: экраны инвентарь/магазин/карта — `ui screens: 3 inventory 8 shop 8
  map 3`.
- Срез U5: выделение строк и управление UP/DOWN/LEFT/RIGHT.
- Срез U6: адресная покупка по Return (`TranslateVitaButton`), скролл-окно.
- Срез U7: раскладка из UI-конфига (`ui layout: elements 2`).
- Срез U8: навигация через `srhd_ui_input` (`apply_menu_key`/`TranslateVitaButton`).
- Срез U9: `run_main_screen_state_loop`, колесо/`UiEvent`, сброс предмета —
  `ui loop: visits 3`.
- Срез U10: раскладка из реального `Main.dat` (`ML.MainForm.Panel`, 11
  GraphButton) — `ui main controls: 11`.
- Срез U11: hit-test по реальной раскладке и курсор от правого аналога.
- Срез U12: индекс ресурсов `CFG/CacheData.dat` (`cache index: entries 7268`).
- Срез U13: клики по кнопкам MainForm (PM_Ship/Gal/Quest → экраны).
- Срез U14: реальный GI-арт из `mainmenu.pkg` (`ui art: 700 x 700`).
- Срез U15: реальный арт HUD-кнопок (`FormMain2/3`) из `english.pkg` —
  `ui button art: 7`.
- Срез U16: арт оставшихся кнопок из `forms.pkg` — `ui button art: 10`.
- Срез U17: все 11 кнопок MainForm с реальным артом (`ui button art: 11`).
- Срез U18: Return на карте входит в звезду (переход к кораблю/инвентарю).
- Срез A1 аркады: парсер `.map` — `arcade map: version 1 points 13097 lines 4844`.
- Срез A2 аркады: зоны/ссылки/полигоны — `zones 118 links 80 polys 10441`.
- Срез A3 аркады: рендер линий карты — `arcade render: lines 4586`.
- Срез A4 аркады: перспектива и полигоны — `arcade render: lines 2705 polys
  5843`.
- Срез A5 аркады: сферическая физика/`World::step` —
  `arcade world: tick 10 lon 215 polar 78 speed 2`.
- Срез A6 аркады: гравитация/урон зон — `arcade world: … hp 200`.
- Срез A7 аркады: модуль коллизий и отражение stop-линий.
- Срез A8 аркады: оружие/снаряды — `arcade world: … shots 1`.
- Срез A9a аркады: цикл (spawn/AI/цель) — `arcade loop: ships 4 hostiles
  3 objective 0 hp 200`.
- Срез A9b1 аркады: follow-камера и маркеры — `arcade markers: ships 4
  visible 1`.
- Срез A9b2 аркады: перепроекция карты под follow-камеру + health bars.
- Срез A9b3 аркады: homing-снаряды (W01, 4°/тик).
- Срез A9b4 аркады: граф зон/next-hop (`arcade nav: zones 118 hop 28`) +
  `repel_overlaps`.
- Срез A9b5 аркады: переходы/награды — `arcade exit: objective 0 reward 1`.
- Срез A9b6 аркады: offscreen-маркеры — `arcade offscreen: 3`.
- Срез A9b7 аркады: phase/exit state machine — `arcade phase: 0 exit 0`.
- Срез A9b8 аркады: W02 (фазы) и W05 (TurnDelta/Disrupt).
- Срез A9b9 аркады: манёвры ИИ — `arcade ai: maneuver 2`.
- Срез A9b10 аркады: сенсоры/обход (`arcade avoid: …`).
- Срез A9b11 аркады: 8 сенсоров + `CameraTransition` (`arcade camera: steps
  934 d 21000`).
- Срез A9b12 аркады: reward resolver — `arcade rewards: 0 kind -1`.
- Срез A9b13 аркады: `ArcadeJourney` (`arcade journey: next 28 battle 0`).
- Срез A9b14 аркады: GAI-парсер (`arcade gai: frames 35 seq 1`).
- Срез A9b15 аркады: GAI frame decode (`arcade gai frame: 6 x 8`).
- Срез A9b16 аркады: CPU blit спрайта (`arcade blit: 6 x 8`).
- Срез A9b17 аркады: origin кадра из GI-bounds (`arcade gai origin: 63,73`).
- Срез A9b18 аркады: `ArcadeSession` zoom→travel→zoom (`arcade session: phase 0`).
- Срез A9b19 аркады: reward factory (`arcade reward: class 1 … cost 2000`).
- Срез A9b20 аркады: LRU-кэш кадров GAI (`arcade gai cache: hits 1 misses 1`).
- Срез A9b21 аркады: respawn (`arcade respawn: ships 4 phase 0 projectiles 0`).
- Срез A9b22 аркады: анимация GAI по тикам (`arcade anim: f0 0 f7 1 …`).
- Срез A9b23 аркады: выдача награды (`arcade deliver: ok 1 money 0 items 1`).
- Срез A9b24 аркады: анимация на корабль (`arcade ship anim: 1 1 0 0`).
- Срез A9b25 аркады: CPU map cache (`rebuilds 1 uploads 1 updates 1`).
- Срез A9b26 аркады: GXM in-place update кэша карты (`uploads 1 updates 1`).
- Срез A9b27 аркады: растеризация карты в кэш (`arcade raster: segments 1805 …`).
- Срез A9b28 аркады: compose-слой GAI (`arcade compose: required 0`).
- Срез A9b29 аркады: заливка полигонов (`arcade raster polys: 4319 …`).
- Срез A9b30 аркады: реальный ship-спрайт W01_F (`18 x 16`).
- Срез A9b31 аркады: обводка полигонов (`arcade raster outlines: 3938 …`).
- Срез A9b32 аркады: compose с base (`2GaalShip`, 661×642).
- Срез A9b33 аркады: HSAI (`x0.hai`, 64 кадра 128×128).
- Срез A9b34 аркады: painter-сортировка полигонов.
- Срез A9b35 аркады: HSAI-анимация и FIFO/LRU-кэш кадров.
- Срез A9b36 аркады: ship-состояния idle/thrust/attack/hit.
- Срез A9b37 аркады: opt-in compose (`2Ship1`, маркер/env).
- Срез A9b38 аркады: per-pixel z-buffer (`tests 36218 rejected 3726`).
- Срез A9b39 аркады: ship visual state из мира (`attack 1`).
- Срез A9b40 аркады: depth-тест линий (`rejected 1194`).
- Срез A9b41 аркады: рендер ship-клипов (`drawn 1 frame 35`).
- Срез A9b42 аркады: LRU-кэш базовых `.gi`.
- Срез A9b43 аркады: центрирование спрайта (`pivot -64 -64`).
- Срез A9b44 аркады: поворот спрайта по bearing.
- Срез A9b45 аркады: перспективный масштаб спрайта (`177%`).
- Срез A9b46 аркады: ориентация по velocity (`rotation 6`).
- Срез A9b47 аркады: поворот в системе камеры (`screen up 0`).
- Срез A9b48 аркады: спрайты демо-мира (`drawn 1 frame 17`).
- Срез A9b49 аркады: общий HSAI-кэш (`hits 1 misses 4`).
- Срез A9b50 аркады: painter-порядок спрайтов.
- Срез A9b51 аркады: второй HSAI (`x1`, ключ кэша по ассету).
- Срез A9b52 аркады: третий HSAI (`x2`, ruins).
- Срез A9b53 аркады: depth-тест спрайтов (`rejected 0`).
- Срез A9b54 аркады: спрайты против depth-буфера карты.
- Срез A9b55 аркады: полоски здоровья (`hull bars 1`).
- Срез A9b56 аркады: depth-масштаб hull bars (`width 57`).
- Срез A9b57 аркады: единый depth-буфер спрайтов/кэша.
- Срез A9b58 аркады: полоски щитов (`shield bars 1`).
- Срез A9b59 аркады: симуляция щитов (`shield sim 100`).
- Срез A9b60 аркады: задержка регенерации щита (`delay 5`).
- Срез A9b61 аркады: щит только вне боя (`calm 20`).
- Срез A9b62 аркады: зональный урон через щит (`zone 25`).
- Срез A9b63 аркады: заряд оружия (`90% ammo 9/10`).
- Срез A9b64 аркады: реген патронов (`ammo recharge 6`).
- Срез A9b65 аркады: реген патронов вне боя (`ammo calm 6`).
- Срез A9b66 аркады: HUD-заряд оружия (`weapon hud 100%`).
- Срез A9b67 аркады: живой HUD-текст игрока (`hud text: HP 200  HOSTILES 3`).
- Срез A9b68 аркады: HUD по дизайну §3.2 (`hud: hp 200/200 hostiles 3 state ACTIVE`).
- Срез D58 скриптов: scope-константы, хостовые переменные и общий scope
  контейнеров (`script definition: version 6 vars 12`, `vars 1655` по корпусу).
- Срез D59 скриптов: полный scope оригинала — 671 host-функция и 230
  констант (`srhd_script_coverage`: missing functions 0, missing constants 0).
- Срез D8b: скриптовый движок выполняет init/turn-code реальных MS_PB/MS_Begin
  (`script engine: started 2 ran 2 left 2 shared 3`).
- Срез D8c: активные скрипты и их scopes сериализуются в runtime save; хеш
  состояния теперь включает скриптовый блок (`hash 0_490693055`).
- Срез D8d: сериализуется всё скриптовое состояние — корабли, планеты, звёзды,
  предметы, очереди и журнал (`hash 0_1078777306`).
- Срез D10b: runtime публикует chaotic-правило скриптам и выполняет
  unequip-часть `RebuildEquipmentCache` для корабля игрока.
- Срез D10c: домен планетарных боёв — `RobotsMap` из Lang.dat, история боёв и
  `MarkRobotsMapAsUsed` с настоящей записью.
- Emulator-only ориентир: frame p50/p95 ≈ 16 658/16 771 мкс, холодный decode
  ≈ 4.2 мс. На физической Vita значения будут другими — это baseline, а не
  норма.

## Диагностика

- `error: Could not open package: ux0:data/srhd/DATA/mainmenu.pkg` — ZIP
  распакован не в тот каталог или файл не скопирован.
- `language configuration failed: Could not open file:
  ux0:data/srhd/CFG/Eng/Lang.dat` — не скопирован файл конфигурации; слайс в
  этом случае не падает, а продолжает прогон с пустой таблицей микро-модулей.
- `error: texture upload failed` / чёрный экран — проверьте наличие шейдеров
  в VPK и поддержку GXM прошивкой; в Vita3K нужен сконфигурированный профиль
  с firmware 3.74.
- `decode: ... checksum` отличается от контрольного — не совпала версия
  `mainmenu.pkg` (нужен build `2025-10-13`, SHA-256 `Rangers.exe`
  `83300344…29ed98`).
- Нет записей в логе — приложение не запустилось; проверьте title ID и установку.

## Проверка логов и метрик

Скопированные с Vita `srhd-slice.log` и `srhd-slice-perf.{txt,csv}` можно проверить
автоматически:

```sh
python3 port/cpp/tools/verify_vita_run.py --data-root <каталог с логами>
```

Скрипт сверяет последовательность сообщений, контрольный хеш декодирования,
количество кадров, процентили и соответствие CSV; при успехе печатает JSON
со статусом `PASS`.

## Воспроизводимая сборка

Из Linux/WSL с VitaSDK и `psp2cgc`:

```sh
export SRHD_GOG_ROOT="/mnt/c/Program Files (x86)/GOG Galaxy/Games/Space Rangers HD A War Apart"
export VITASDK=/usr/local/vitasdk
export PSP2CGC=/home/ing156/projects/maxPayne2VitaPC/local/sony-sdk/bin/psp2cgc
./port/cpp/tools/package-vita-test.sh
```

Скрипт собирает VPK, копирует его в `.local/vita-test/`, создаёт ZIP с
`DATA/mainmenu.pkg`, `DATA/scripts.pkg` и `CFG/Eng/Lang.dat` и обновляет
`SHA256SUMS`. Хэши могут отличаться при изменении
исходников/компилятора — сверяйте по фактическому `SHA256SUMS`.

## Лицензии

`srhd-vita-test-data.zip` содержит лицензионные игровые файлы и предназначен
только для локального теста владельцем игры: не публиковать, не добавлять в Git
и не распространять. VPK содержит только собственный код и шейдеры;
сторонние лицензии перечислены в `docs/third-party.md` и `NOTICE.md`.
