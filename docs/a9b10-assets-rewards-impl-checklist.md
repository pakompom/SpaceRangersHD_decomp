# A9b10 — аркада: спрайты и награды (чек-лист реализации)

Планировочный документ (read-only). `port/cpp` и существующие документы не
менялись; создан только этот файл. Основание — `docs/a9b5-transitions-rewards-impl.md`
и `docs/a9-arcade-hud-markers-design.md`, сверено с текущим кодом и с реальным
`DATA/arcade.pkg`.

## 0. Проверенные факты

- Срез уже рисует маркеры кораблей 5×5/4×4, health-бар и offscreen-квадраты в
  `screen_bases[2]` (`srhd_vita_slice.cpp:2608-2658`); спрайтов нет.
  `World::reward_tier(seed)` — детерминированный 1..3
  (`world.cpp:348-353`), без типов/цены/шанса.
- `kill_ship` — единая точка смерти, но без `source`, наград и кампанийной
  дельты (`world.cpp:337-346`); вызывается из урона зон (`world.cpp:95`) и
  снарядов (`world.cpp:626-628`). `step` — `:640-656`.
- `decode_gi` есть (`gi_decoder.cpp:648-661`), но `decode_gai` нет. `.gai`-кадр
  может быть сырым `.gi` или `'ZL'`-zlib-потоком (`word $4C5A`).
- `PackageReader::read_file` читает запись целиком (`package_reader.cpp:297`);
  range/стриминга нет.
- CPU `fill_rect`/`draw_text` непрозрачны (`compose.cpp:52-73`). GXM умеет
  только axis-aligned quad без blend/tint/rotate (`gxm_renderer.cpp:750-833`);
  blend state не включён, fragment shader просто возвращает `tex2D`.
- `arcade.pkg` содержит AB-спрайты оружия/эффектов/стен/предметов. **Спрайтов
  кораблей `Ship.HS.*`/`Ruins.*` в нём нет**; в `mainmenu.pkg` лежат
  `DATA/FormMain3/2Ship1..3.gai` (59-62 МБ), но маппинг graph key → файл не
  подтверждён (см. §5).

## 1. Загрузка спрайтов (GAI/GI) из `arcade.pkg`

### 1.1 Пути и роли

| Роль | Ключ/путь в пакете | Файлы |
|---|---|---|
| Оружие W01/W02/W05 и др. | `GAI,Bm.AB.wNN_f/s`, `wNNa_f`, `wNNb_f` | `DATA/AB/W01_F.GAI`, `W01_S.GAI`, `W01A_F.GAI`, `W01B_F.GAI`; аналогично W02/W03/W04/W05/W07/W08/W09/W10/W11/W12/W13/W14/W15/W16/W17/W18 |
| Взрывы/попадания | `Bm.Weapon.Expl`, `Bm.AB.expl0_s`, `Bm.AB.hit00_f/s` | `DATA/AB/EXPL0_F.GAI`, `EXPL0_S.GAI`, `HIT00_F.GAI`, `HIT00_S.GAI` |
| Предметы/кольца | `ItemAB.<Kind>`, `Bm.ABItem.*_Ring` | `DATA/ABItem/2_00..2_07.gai` (анимация) и `2_00..2_07.gi` (иконка), `2_Ring.gai`, `2_Unknown.gai` |
| Фон/стены/точки | `Bm.ABWall.*`, `Bm.AB.*` | `DATA/AB/1BG00.GAI`, `2BG00.GAI`, `1wall00..05.gai`, `2wall00..05.gai`, `1SP_BG.GI`, `2SP_BG.GI`, `2StopPoint0_f/s.gi` |
| Корабли/руины | `SE.Ship.HS.1..5`, `SE.Ruins.Keller` | не в `arcade.pkg`; кандидат — `mainmenu.pkg DATA/FormMain3/2Ship*.gai` |
| Центр зоны | `GI,Bm.PI.Path4` | пути `DATA/PI/Path4.gi` в проверенных пакетах нет — уточнить пакет |

- [ ] Зафиксировать каталог `graph key → package path + sequence/frame` в
  слайсе/`tools`, не в `srhd_game_arcade`.
- [ ] Открывать `arcade.pkg` один раз; для кораблей — отдельный
  `mainmenu.pkg` только если маппинг подтверждён.
- [ ] Поиск путей регистронезависимый (PackageReader уже fold-ит ASCII);
  предусмотреть fallback верхний/нижний регистр (`.GAI` vs `.gai`).
- [ ] Для больших `.gai` (ship 60 МБ) добавить `read_range(entry, offset, size)`
  или потоковое чтение кадров; `read_file` целиком допустим только для
  маленьких AB-файлов.

### 1.2 Декод `.gai`

- [ ] Новый `include/srhd/assets/gai_decoder.hpp` + `src/assets/gai_decoder.cpp`:
  - заголовок `0x30`: `gai\0`, version, `Bounds` (+8), `FrameCount` (+0x18),
    `Flags` (+0x1C), `SequenceTableOffset` (+0x20), `SequenceTableSize` (+0x24);
  - каталог кадров с `0x30`: `FrameCount × {DataOffset, DataSize}`;
  - кадр `DataOffset==0` — отсутствует; `word @offset == $4C5A` — zlib
    (`uncompress`) до сырого `.gi`, иначе — сырой `.gi`;
  - sequence table: `+0` count, далее `count × {aux, seqOffset}` (смещения от
    начала таблицы); блок `{FrameCount, count × {SourceFrameIndex, DelayMs}}`;
  - default sequence 0; нет таблицы → один кадр/все кадры с delay 50 мс.
- [ ] Валидация до чтения: размеры/offset/size в границах blob'а, `FrameCount`
  и `PlaneCount` с верхним лимитом, `FrameCount*8` не переполняет, zlib-выход
  ограничен (`width*height*4`).
- [ ] `decode_gi` вызывать только на распакованном кадре; ошибки — исключение
  `DecodeError`, без падений.
- [ ] Host-test: синтетический `.gai` с raw-кадром, `ZL`-кадром, sequence 0,
  битым offset/размером.

### 1.3 Кэш и память

- [ ] Кэш в слайсе: ключ `(package, graph_key/path, frame_index)`; значение —
  `Image` (CPU) или `TextureHandle` (GXM), плюс `w/h`, origin, delay.
- [ ] Ленивый декод только текущего кадра; prefetch следующего кадра/sequence;
  не декодировать все кадры на старте.
- [ ] LRU/лимит: например ≤8-16 МБ CPU-спрайтов и ≤32-64 текстуры; вытеснение
  по времени/памяти; освобождать `Image` после upload (если CPU не нужен).
- [ ] Не держать весь `mainmenu` 60-МБ `.gai` в памяти: хранить только каталог
  кадров + текущий/следующий кадр; при невозможности — отложить ship-спрайты.
- [ ] Логи: `arcade assets: pkg <name> loaded <n> frames <n> bytes <n>`.
- [ ] Ошибка/отсутствие ассета — один лог, fallback на примитив; без утечек.

## 2. Отрисовка кораблей, взрывов и зон

### 2.1 Общий выбор пути

- [ ] CPU-путь (проще, без API): `Image overlay = base`; `blit_sprite` с
  clip, поворотом, per-pixel `src-over`; рисовать в отдельный scratch, не в
  кэш базовой карты.
- [ ] GXM-путь (быстрее, больше правок): расширить `Renderer`:
  `draw_quad(tex, x,y,w,h, angle, alpha, tint)` или добавить uniform'ы
  `uAngle/uAlpha/uTint` в `srhd_sprite_v.cg`/`srhd_texture_f.cg`;
  включить `SCE_GXM_BLEND_FUNC(SRC_ALPHA, ONE_MINUS_SRC_ALPHA)`; сохранить
  батчинг и текущий `upload`.
- [ ] Выбрать один основной путь до реализации; второй — fallback.

### 2.2 Что рисовать

- [ ] Корабль: `VisualDiameter` (игрок ~64, ИИ 50..80); угол —
  `projected heading`; alpha: front/back-горизонт, мёртвый/невидимка;
  при отсутствии спрайта — текущий 5×5/4×4 rect.
- [ ] Взрыв/попадание: кадр по возрасту/тику, зацикливание/стоп по
  `SequenceFrameCount`, удаление после последнего кадра; fallback —
  расширяющийся/затухающий rect.
- [ ] Зона: кольцо 32 сегмента по `Kind` (1/2/3/4/5/6/20), посегментное
  отсечение `!valid || !front`; опционально центр `Path4`; fallback — кольцо
  без спрайта.
- [ ] Порядок: базовая карта → кольца зон → корабли/взрывы → health-бары →
  offscreen → HUD; динамику не запекать в `ArcadeMapCache.base`.
- [ ] CPU: `blit_sprite` не пишет за границы (ASan), корректно смешивает
  alpha 0/128/255; поворот 0/90/180/±произвольный.
- [ ] GXM: проверить blend, tint, поворот UV/вершин, отсутствие «серых»
  alpha-квадратов и z-fighting с UI.

## 3. Награды: данные, шанс/масштаб и точка интеграции

### 3.1 Типы данных (`reward.hpp`)

- [ ] `RewardKind {kWeapon, kEquipment, kArtefact}`;
  `RewardItem {kind,id,item_type,level,weight,condition_percent,cost,preview}`.
- [ ] `RewardProfile {tech_level, wealth, luck_scale, drop_value_modifier,
  difficulty_reward_scale, base_cargo_hook_power, black_hole_kills,
  hyperspace_kills, keller_present, keller_defeats, repeat_penalty,
  random_rewards_disabled, size_factors[5]}`.
- [ ] `RewardInput {living_enemies,danger,approach_danger,jump_hole,preview,
  profile}`; `RewardRoll {should_roll,artefact_path,scale,min/max_size,
  min/max_level}`.
- [ ] `compute_reward_roll(in, chance_roll, jump_hole_roll)` — чистая функция.
- [ ] `RewardResolver` (weapon/equipment/artefact) + `StubRewardResolver` для
  host-тестов; `discard(item)` для отката `NextItemId`.

### 3.2 Формулы (сохранить 1:1)

- [ ] Шанс: `living==0`; `(living==1 && roll*luck_scale>50)`;
  `(living>=2 && roll*luck_scale>60)`; `random_rewards_disabled` → `false`.
- [ ] Масштаб: `drop_value_modifier * RemapClamped(living,0,5,1.56,0.26) *
  difficulty_reward_scale`; jump-hole `×3.0` при `living==0`, иначе `×1.2`;
  обычный путь `× RemapClamped(danger+approach_danger,50,250,0.3,2.0)`.
- [ ] Размеры/уровни — по `ab_ShipAI.pas:311-314`; `size_factors` 0-based:
  `[1]=1.5`, `[3]=0.7`, `[4]=0.5` (нативные `[2],[4],[5]`).
- [ ] `artefact_path`: только jump-hole, нет Keller, `living==0 || preview`,
  лимит убийств/`repeat_penalty`; для него `scale=0`, size/level=0.
- [ ] `condition_percent` — от `id`/attempt, не из reward-RNG.
- [ ] Отдельный `reward_rng_state_`; не трогать боевой `rng_state_`; не
  расходовать RNG при `preview`, `disabled` и проверке artefact.

### 3.3 Интеграция в `World`

- [ ] `kill_ship(int index, int source = -1)`: после `alive=false` считать
  `living`, при живом игроке — `award_reward`, затем latch победы
  (`enemies_defeated_`); зонный урон и снаряды идут через ту же точку.
- [ ] `WorldConfig`: `rewards_enabled`, `reward_seed`, `RewardProfile`;
  `current_space_`/journey даёт `danger/approach_danger`.
- [ ] Хранить `std::vector<RewardItem> rewards_` и `CampaignDelta`;
  `take_rewards()`, `take_campaign_delta()` очищают.
- [ ] `reward_tier` оставить как совместимый helper или выразить через
  resolver; не ломать `arcade_transition_tests`.
- [ ] Слайс: забрать награды после `kill_ship`/боя, связать `kind/id` с
  `ABItem/2_0N.gai` (анимация) и `.gi` (иконка), `2_Ring.gai` — кольцо;
  применить дельту к `Galaxy` — отложено.

## 4. Тесты, приёмка, отложенное

### 4.1 Host-тесты

- [ ] GAI: raw/ZL кадры, sequence table, битые offset/size → `DecodeError`;
  одинаковый blob → одинаковый `Image`.
- [ ] Кэш: повторный ключ не декодирует; LRU/лимит/eviction; регистр пути.
- [ ] CPU blit: alpha 0/128/255, clip на границах, поворот 0/90/180, ASan.
- [ ] GXM: blend/tint/rotate не ломают соседние quad'ы; fallback при
  `kInvalidTexture`.
- [ ] Reward: living `0→1.56`, `5→0.26`; jump `0→×3`, `>0→×1.2`; danger
  `50→0.3`, `250→2.0`; disabled → no roll; preview не двигает RNG.
- [ ] Один смертельный удар/урон зоны → ровно одна награда; порядок
  `kill_ship(enemy)`/`kill_ship(player)`; детерминизм 10 000 тиков.
- [ ] Fallback: отсутствует `arcade.pkg`/GAI/Path4 — маркеры/зоны работают
  примитивами.

### 4.2 Приёмка

```sh
cmake -S port/cpp -B /tmp/srhd-a9b10-build
cmake --build /tmp/srhd-a9b10-build
ctest --test-dir /tmp/srhd-a9b10-build -R arcade --output-on-failure
```

Логи:

```text
arcade assets: pkg <name> loaded <n> frames <n> bytes <n>
arcade sprite: <role> path <p> frame <i>/<n> alpha <a> angle <d>
arcade reward: scale <x> living <n> kind <weapon|equipment|artefact> id <n>
arcade reward: disabled|preview
```

- [ ] A5–A9b9 не сломаны; `-Wall -Wextra -Wpedantic` чисто; ASan/UBSan чисто.
- [ ] Старт аркады не декодирует все кадры; память не растёт в кадрах.
- [ ] Визуально: корабль/взрыв/зона не «прыгают» при повороте камеры;
  alpha не даёт чёрных квадратов; при отсутствии ассетов — прежние маркеры.

### 4.3 Отложено

- Реальная генерация `CreateRandomLootItem`/`CreateGeneratedWeapon/Equipment`,
  `Galaxy.NextItemId`, `ChaoticRandom`, `RewardObject`, Keller/subportal.
- Полный каталог `ABMap`, `ApproachDanger`, `SelectedMapName`, `Priority`.
- Хвосты/трейлы `TShip2SE`, звуки, полные анимации взрывов и UI победы.
- Все корабельные `Ship.HS.*`/`Ruins.*` спрайты и стриминг 60-МБ GAI.
- Цвет выхода/`ExitLink`, `PoPath4`-фон зоны вне подтверждённого пакета.

## 5. Открытые вопросы

1. Куда маппятся `Ship.HS.1..5`, `Ship.People.Ranger`, `Ruins.Keller`?
   Использовать `mainmenu.pkg DATA/FormMain3/2Ship1..3.gai` или другой пакет?
2. Где лежит `GI,Bm.PI.Path4` (центр зоны)? В `arcade.pkg` пути `PI/Path4` нет.
3. Основной путь — CPU blit или GXM quads? Если GXM — расширяем `Renderer` и
   shader сейчас или оставляем CPU-fallback до A9b11?
4. Нужны ли в A9b10 корабельные спрайты (тяжёлый стриминг), или только
   W01/W05/EXPL0/HIT00/ABItem, а корабли — прямоугольники?
5. Реальный resolver экономики или `StubRewardResolver` в A9b10? Какие поля
   `RewardProfile` брать из `Galaxy` уже сейчас?
6. `reward_tier` сохраняем как совместимый API или заменяем на
   `compute_reward_roll` (влияет на golden-логи/тесты)?
7. `2_0N.gai` — анимация дропа, `2_0N.gi` — иконка/кольцо? Подтвердить
   назначение файлов ABItem.
8. Формула alpha для GAI: straight или premultiplied? Оригинал использует
   texture stage; для CPU/GXM выбрать `src-over` и проверить на реальном кадре.
