# A9b23 — привязка GAI-анимации к кораблям (план)

Статус: только план. `port/cpp`, тесты и другие документы не менялись;
коммитов нет. Основание: `gai_anim.hpp/.cpp` (`GaiAnimClip`,
`gai_anim_source_frame`), `gai_cache.hpp/.cpp`, `Ship` (`world.hpp:61-97`),
`World::tick()` (`world.cpp:768-782`), срез
(`srhd_vita_slice.cpp:2569-2813`). A9b22 уже дал чистый clip/tick-код; здесь —
только привязка к `Ship` и срезу.

## 1. Clip и state на корабль

- Clip общий на `(asset, sequence)`: в срезе
  `std::unordered_map<std::string, GaiAnimClip> gai_clips`; ключ —
  `asset_path + '#' + sequence`. Строится один раз:
  `make_gai_anim_clip(file.sequences[seq], kTickMs)`.
- State — на корабль; добавить в `Ship` минимальные поля:
  ```cpp
  int anim_start_tick = 0; // = tick_ при спавне/респавне
  int anim_source = -1;    // последний source, только для лога
  ```
- `World::spawn_demo`/`respawn` ставят `ship.anim_start_tick = tick_`
  (`world.cpp:234-330`). `kill_ship` state не трогает: смерть — отдельный
  `EXPL0`-эффект, не ship-клип.
- Каждый кадр: `src = gai_anim_source_frame(clip, GaiAnimMode::kLoop,
  world.tick(), ship.anim_start_tick)`. `src < 0` → маркер/фолбэк.
  Отдельный `GaiAnimState` не нужен: `start_tick` + чистые функции уже дают
  позицию; разные корабли с одним asset просто имеют разный `start_tick`.
- `anim_source` обновлять после отрисовки; он же — гейт лога смены кадра.

## 2. Выбор ассета

- Оригинальные корабли — HSAI, не GAI (`ab_Ship.pas`, `EC_CacheHSAI`);
  `Ship.HS.*`/`Ruins.*` в `arcade.pkg` нет (`a9b10` §0).
- Таблица в срезе, не в `srhd_game_arcade`:
  ```cpp
  struct ShipSprite { const char* path; int sequence; double scale; };
  ShipSprite gai_ship_sprite(const Ship& s); // is_player/team -> path
  ```
- Проверенный плейсхолдер: `player -> DATA/AB/W01_F.GAI`,
  `hostile -> DATA/AB/W01_S.GAI`, `sequence 0`, `scale ~3.0`.
  `mainmenu.pkg DATA/FormMain3/2Ship*.gai` (59-62 МБ, `Flags=1`, 201 кадр)
  включать только после подтверждения key→path и стриминга/`read_range`.
- Front/back (`_f`/`_s`) — по `is_before_sphere_horizon` (как
  `ab_Hit`/`ab_WorldImage`); стадии `W01A/B` — позже.
- Блит: `(sx,sy)` из `project_point` +
  `(origin_x, origin_y) * scale`; `blit_sprite`. При `present == false`,
  промахе loader'а или `src < 0` — текущий 5×5 маркер + health bar.

## 3. Источник тика

- Единственный clock — `World::tick()` (`world.cpp:768`): один `step()` = один
  тик; `tick_` сбрасывается в 0 в `respawn`.
- `kTickMs` — одна константа среза (`16`, зафиксировать; `delay` в
  `make_gai_anim_clip` уже переводится в тики с `ceil`). Реальный ms-таймер
  не нужен.
- В кадровом цикле среза: ровно один `loop_world.step()` до отрисовки/логов,
  затем читать `world.tick()`. Без `step()` анимация стоит (текущий срез
  статичен — A9b22 §7).
- `ArcadeSession::tick()` не clock: он ведёт фазы и `respawn`, но не шагает
  `World` в бою (`session.cpp`).

## 4. Ключи кэша

- Один `GaiFrameCache` на весь цикл аркады. Ключ ассета — канонизированный
  путь в пакете (`DATA/AB/W01_F.GAI`, верхний регистр, `/`); не короткое имя.
  `GaiFrameCache` сам добавляет `#<source_frame>` (`gai_cache.cpp:7-9`).
- Загрузчик dispatch'ит по ключу через ленивый реестр:
  ```cpp
  struct GaiAsset { GaiFile file; std::vector<std::uint8_t> blob; };
  std::unordered_map<std::string, GaiAsset> gai_assets;
  ```
  Промах реестра → `PackageReader` (один `arcade.pkg`), `read_file(path)`,
  `parse_gai`; сохранить blob, иначе `decode_gai_frame` не сможет читать кадр.
- Кадры декодировать лениво только для текущего `source_frame`.
  `present=false` кэшируется (`get` вернёт `false`); ошибки loader'а не
  кэшировать — ретрай. `get()==false` трактовать как «не рисовать», не как
  «нет ассета».
- Clip-key и cache-key разные: `(asset, sequence)` для клипа,
  `(asset, source_frame)` для кадра. Одинаковые asset у разных кораблей делят
  и клип, и декодированные кадры.

## 5. Логи (без спама)

- Ассет один раз: `arcade gai asset: <path> frames <n> seq <n>`;
  ошибка один раз: `arcade gai asset: fail <path> <reason>`.
- Смена кадра (только при `src != ship.anim_source`):
  `arcade ship anim: <idx> <path> seq <n> src <f> tick <t>`.
- Фолбэк один раз на корабль: `arcade ship anim: fallback <idx> <path>`.
- Раз в ~60 тиков: `arcade gai cache: hits <n> misses <n> evict <n>
  bytes <n>` из `stats()`/`bytes()`.
- Сохранить `arcade gai` (parse) и `arcade gai frame`/`origin`; старый
  одиночный `arcade anim`/`arcade blit` заменить ship-строками.

## 6. Тесты

- `gai_anim_tests`: добавить разные `start_tick` (два корабля — разные
  source), выбор клипа по индексу sequence, `kOnce` → `-1`,
  `gai_anim_finished` на границе, пустой sequence.
- `gai_cache_tests`: два разных asset-key с одним index не алиасятся;
  hit/miss/bytes считаются по каждому ключу; `present=false` кэшируется.
- `world_tests`: `spawn_demo` ставит `anim_start_tick == tick()`;
  `respawn` обнуляет тик и старт; `kill_ship` не ломает state.
- Срез (Vita3K): за 100 тиков есть несколько `arcade ship anim:` на разных
  `tick`; `arcade gai cache: hits > 0`; нет строки на каждый кадр; при
  отсутствии пакета — маркеры без падения.
- Прогон:
  ```sh
  cmake -S port/cpp -B /tmp/srhd-a9b23 && cmake --build /tmp/srhd-a9b23
  ctest --test-dir /tmp/srhd-a9b23 -R 'arcade_gai|arcade_anim|arcade_world' \
        --output-on-failure
  ```

## 7. Открытые вопросы

1. Корабельные ассеты: подтвердить `2Ship*.gai` (стриминг) или оставить
   `W01`-плейсхолдер на A9b23?
2. `anim_start_tick`/`anim_source` в `Ship` или параллельный вектор в срезе
   (без правок `world.hpp`)?
3. `kTickMs`: 16, 20 или 30? И шагать ли `World` каждый кадр или фиксированной
   демо-пачкой?
4. Нужен ли `Ship::kind`/hull для выбора спрайта, или в демо достаточно
   `is_player`/`team`?
5. Делать ли front/back и `W01A/B`-стадии сразу или отдельной задачей?
6. Хватает ли 64 кадров / 2 MiB на 4 корабля + эффекты, или поднять бюджет?
