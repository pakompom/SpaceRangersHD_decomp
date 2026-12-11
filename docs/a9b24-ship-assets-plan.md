# A9b24 — GAI-ассеты кораблей: карта, fallback, ключи (план)

Статус: только план. `port/cpp`, `source/`, тесты и другие документы не
менялись; коммитов нет. Основание: `docs/a9b23-ship-anim-binding-plan.md`,
реальные `DATA/arcade.pkg`, `DATA/ships.pkg`, `DATA/mainmenu.pkg` (только
чтение), `gai.hpp`, `gai_anim.hpp`, `gai_cache.hpp`, `Ship` (`world.hpp`).

## 0. Что проверено на реальных пакетах

- В `arcade.pkg` корабельных GAI нет: только `DATA/AB/W01_F.GAI` /
  `W01_S.GAI` (7 кадров, 30 мс, `Flags=0`), `EXPL0_F/S`, `HIT00_F/S`.
- `ships.pkg`: настоящие корабли — HSAI (`DATA/Ship/HS0..5.hai`), не GAI.
  Единственный корабельный GAI: `DATA/Ship/FighterSwarm.gai` — 251×251,
  300 кадров, `Flags=0`, sequence 0, 50 мс; кадры декодируются.
- `mainmenu.pkg`: `DATA/FormMain3/2Ship1..3.gai` (700×700, 201 кадр,
  `Flags=1`, кадр 0 отсутствует) и `2GaalShip.gai` (662×643, 200 кадров,
  `Flags=1`). Это playback/compose-ассеты; кадр 0 пуст.
  `2Ship2` частично декодируется по кадрам, `2Ship1/3` дают ошибки/полный
  canvas; без compose использовать нельзя.
- По `.gi`-превью `2Ship1/2/3` — визуально один и тот же зелёный
  People-корабль, `2GaalShip` — отдельный золотой Gaal. Точный graph key →
  path не подтверждён.
- `W01_F/S` — проверенный плейсхолдер A9b23; он и остаётся безопасным
  default, пока нет compose/стриминга.

## 1. Карта роль/team/state → GAI

| Роль / team | State | Default (проверено) | Кандидат (после compose) |
|---|---|---|---|
| player, `team==0` | alive | `arcade.pkg:DATA/AB/W01_F.GAI` (loop) | `mainmenu.pkg:DATA/FormMain3/2Ship2.gai` |
| player | back (`!before_horizon`) | `arcade.pkg:DATA/AB/W01_S.GAI` | `2Ship2` (нет `_s`-варианта) |
| enemy, `team==1` | alive | `ships.pkg:DATA/Ship/FighterSwarm.gai` (loop) | `mainmenu.pkg:DATA/FormMain3/2GaalShip.gai` |
| ruins/swarm, `team==2` | alive | `ships.pkg:DATA/Ship/FighterSwarm.gai` (loop) | `2GaalShip` |
| любой | dead | `arcade.pkg:DATA/AB/EXPL0_F/S.GAI` (`kOnce`, не ship-клип) | — |
| любой | hit | `arcade.pkg:DATA/AB/HIT00_F/S.GAI` (`kOnce`, overlay) | — |

- `is_player` перекрывает `team`; `team==2` — руины/рой; прочие team →
  default.
- Front/back есть только у `W01_*`; `2Ship*`/`FighterSwarm` — один вид.
- Смерть не запускает ship-клип: `kill_ship` → `EXPL0`, рект/маркер при
  отсутствии ассета.
- `2Ship1/3` не включать: `Flags=1` compose и нестабильный decode.

## 2. Ключи и загрузчик

- `AssetKey = "<pkg>:<path>"`, напр.
  `"mainmenu.pkg:DATA/FormMain3/2Ship2.gai"`; короткие имена запрещены
  (`W01_F.GAI` есть в разных пакетах/контекстах).
- `ClipKey = AssetKey + "#seq"`; `FrameKey = AssetKey + "#" + source_frame`.
- На корабль: `anim_start_tick`, `anim_source`, `anim_asset` (для лога);
  общий `GaiAnimClip` и декодированные кадры делятся между кораблями.
- Один `PackageReader` на пакет, лениво: `arcade.pkg` — всегда; `ships.pkg`
  — для default enemy; `mainmenu.pkg` — только при включённом opt-in.
- `2Ship*`/`2Gaal`: кадр 0 отсутствует → source начинать с 1; `read_file`
  тянет 47–59 МБ, поэтому до `read_range`/стриминга на Vita не включать.
- `Flags=1` → нужен playback-буфер/compose; одиночный `decode_gai_frame`
  для них не является корректным рендером.

## 3. Fallback и логи

- Нет пакета, нет записи, `decode==false`, `present==false`, `Flags!=0` →
  `W01_F` (front) / `W01_S` (back); если и он недоступен → текущий 5×5
  маркер + health bar.
- `W01`/`FighterSwarm` — loop; `EXPL0`/`HIT00` — `kOnce`, после
  `total_ticks` не рисовать.
- Логи без спама: один `arcade ship asset: <key> frames <n> flags <n>`,
  один `arcade ship anim: fallback <idx> <key>`, смена кадра только при
  `src != anim_source`, раз в ~60 тиков — cache stats.

## 4. Тесты

- Inventory (host, skip без `SRHD_GOG_ROOT`): `2Ship2`/`2Gaal` — 201/200
  кадров, `Flags=1`, кадр 0 отсутствует; `FighterSwarm` — 300/`Flags=0`;
  `W01_F/S` — 7/`Flags=0`.
- Decode smoke: `2Ship2` кадр 1, `2Gaal` кадр 1, `FighterSwarm` кадр 0 —
  `present=true`; `2Ship1/3` — ошибка/неполный кадр → fallback.
- Mapping: player/0, enemy/1, ruins/2, `is_player` override, front/back,
  dead→`EXPL0`; неизвестный team → `W01`.
- Keying: один asset у двух кораблей делит кадры; одинаковое имя в разных
  пакетах не алиасится; `ClipKey != FrameKey`.
- Slice/Vita3K: без пакета — маркеры без падения; default-тир не грузит
  `mainmenu.pkg`; opt-in логирует ассет один раз; смерть — один `EXPL0`.
- Прогон:
  ```sh
  cmake -S port/cpp -B /tmp/srhd-a9b24 && cmake --build /tmp/srhd-a9b24
  ctest --test-dir /tmp/srhd-a9b24 -R 'arcade_gai|arcade_anim|arcade_world' \
        --output-on-failure
  ```

## 5. Открытые вопросы

1. Подтвердить graph key → `2Ship2`/`2GaalShip`; `2Ship1/3` — варианты
   People-корабля или отдельные модели?
2. Делать ли compose `Flags=1` и `read_range`/стриминг в A9b24 или оставить
   default `W01`/`FighterSwarm`, а mainmenu-ассеты — отдельной задачей?
3. Игрок по умолчанию: `W01_F` (дёшево, но не корабль) или `2Ship2`
   (59 МБ, нужен compose/стриминг)?
4. Враг: `2GaalShip` (47 МБ, корабль) или `FighterSwarm` (1.3 МБ, вид роя)?
5. Есть ли у кораблей GAI-состояния idle/thrust/hit, или их анимации — только
   HSAI (`EC_CacheHSAI`) и нужен отдельный HSAI-лоадер?
6. Если `2Ship*` — вращение, нужен ли выбор кадра по heading после compose
   (и как калибровать смещение/направление)?
