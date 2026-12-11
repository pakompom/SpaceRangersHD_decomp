# A9b11 — GAI loader: парсинг, кэш, срез (чек-лист)

Планировочный документ (read-only). `port/cpp`, исходники и существующие документы
не менялись; создан только этот файл. Основание — `docs/a9b10-assets-rewards-impl-checklist.md`,
сверено с `GR_gi.pas`, `GI_GAI.pas`, `GI_GAIFile.pas`, `EC_CacheGAI.pas`,
`SE_GAIEffect.pas`, `ab_WorldImage.pas` и портом (`gi_decoder.cpp`).

## 0. Проверенные факты

- Заголовок `.gai` — 0x30: `'gai\0'`, `Version` (+4), `Bounds` (+8, 4×int32),
  `FrameCount` (+0x18), `Flags` (+0x1C), `SequenceTableOffset` (+0x20),
  `SequenceTableSize` (+0x24); +0x28..+0x2F не разобраны (`GR_gi.pas:10-19`).
- Каталог кадров сразу после заголовка: `FrameCount × {DataOffset, DataSize}` по
  8 байт; offset абсолютный от начала blob, `DataOffset==0` — кадра нет
  (`GR_gi.pas:21-24`, `EC_CacheGAI.pas:202-226`).
- Кадр: `word @offset == $4C5A` (`'ZL'`) → zlib до сырого `.gi`, иначе — сырой
  `.gi`; `decode_gi` уже есть (`gi_decoder.cpp:648-660`).
- Sequence table: `{count}` + `count × {aux, seqRelOffset}`; блок
  `{FrameCount, count × {SourceFrame, DelayMs}}`; смещения от начала таблицы
  (`EC_CacheGAI.pas:246-302`). На реальных `W01_F.GAI`/`2_00.gai` — 1 sequence 0.
- В `arcade.pkg`: `W01_F.GAI` 7×20×20, `ABItem/2_00.gai` 30×64×64 — кадры сырые
  `'gi'`; `mainmenu.pkg FormMain3/2Ship1.gai` 201×700×700, `Flags=1`, кадр 0
  отсутствует (~57 МБ). 201 кадр в BGRA ≈ 394 МБ — всё декодировать нельзя.
- Оригинальный GAI-потребитель — `TgaiGI`/`TImageGI`: sequence 0, цикл/стоп по
  `CycleCompleteCallback`; front/back выбирается по горизонту
  (`GI_Image.pas:174-184`, `ab_WorldImage.pas:157-232`).
- **Корабли в оригинале — не GAI**: `TShip2SE` → `TRotateImage5GI` →
  `EC_CacheHSAI` (HSAI), а не `TgaiGI` (`ab_Ship.pas:215-229`,
  `GI_RotateImage5.pas:10-24`). GAI покрывает оружие/эффекты/предметы/стены.
- `PackageReader::read_file` читает запись целиком (`package_reader.cpp:296-326`);
  `read_range` нет. Оригинальный кэш — LRU по `ResidentBytes` с бюджетом
  (`EC_Cache.pas:56-76`), по умолчанию до 384 МБ — для Vita недопустимо.

## 1. Парсинг/декод API и выбор кадра

### 1.1 Новый `include/srhd/assets/gai_decoder.hpp` + `src/assets/gai_decoder.cpp`

- [ ] `struct GaiHeader { bounds, frame_count, flags, sequence_offset, sequence_size }`.
- [ ] `struct GaiFrameEntry { uint32_t offset, size }`.
- [ ] `struct GaiSequenceFrame { uint32_t source_frame, delay_ms }`;
      `struct GaiSequence { std::vector<GaiSequenceFrame> frames }`.
- [ ] `struct GaiCatalog { GaiHeader header; std::vector<GaiFrameEntry> frames;
      std::vector<GaiSequence> sequences; }`.
- [ ] `GaiCatalog parse_gai(const uint8_t* bytes, std::size_t size)`
      — только заголовок/каталог/sequence, без декода кадров.
- [ ] `slice::Image decode_gai_frame(const GaiCatalog&, const uint8_t* blob,
      std::size_t blob_size, uint32_t frame_index)`:
      offset 0 → `DecodeError` или пустой `Image` (зафиксировать);
      `'ZL'` → снять 2 байта, zlib-inflate, затем `decode_gi`;
      иначе `decode_gi(blob+offset, size)`.
- [ ] `uint32_t gai_sequence_frame(const GaiCatalog&, uint32_t sequence,
      uint32_t frame_in_sequence)`; `gai_sequence_delay(...)`.
- [ ] `uint32_t gai_sequence_count(const GaiCatalog&)`;
      нет таблицы → 1 sequence = все кадры, delay 50 мс (`SingleFrameAnimationSpec`).
- [ ] Опционально `decode_gai_frame(..., offset, size)` для range/стриминга без
      копии всего 57-МБ blob.
- [ ] Валидация: `magic=='gai\0'`, `frame_count<=4096`, `sequence_count<=256`;
      `0x30 + frame_count*8 <= size`; frame/sequence offset+size в границах;
      `seqRelOffset+block <= sequence_size`; проверка переполнений
      `uint64_t`; zlib-выход ≤ `width*height*4`; ошибки — `DecodeError`.

### 1.2 Выбор кадра (семантика)

- [ ] Sequence table есть → играть sequence 0: `source_frame` + `delay_ms`
      (для оружия/эффектов/предметов это основной путь).
- [ ] Таблицы нет → кадр 0 / все кадры с delay 50 мс; не падать.
- [ ] `Flags == 0` → кадры независимы; `Flags != 0` (напр. `2Ship1`) —
      playback/compose как в `TgaiGI`; для среза сначала поддержать независимый
      кадр, composition — только если реальный ассет требует.
- [ ] `'GAI,key[?opts]'`: отрезать `GAI,` и `?…`; `GI,` оставить `decode_gi`;
      неизвестный/пустой ключ → fallback, один лог.
- [ ] delay 0/отрицательный → ≥1 мс (как `SetOneCycleDuration`), чтобы не
      зациклиться в один тик.

## 2. Ленивый кэш/LRU и бюджет памяти

- [ ] Два уровня: `catalog` (маленький, на файл) + LRU декодированных кадров.
- [ ] Ключ кадра: `(package, asset_path, frame_index)`; catalog — без frame.
- [ ] Декодировать только текущий кадр; prefetch следующего/следующей sequence;
      не декодировать все кадры на старте (201×700×700 недопустимо).
- [ ] LRU по байтам: бюджет по умолчанию **12–16 МБ** BGRA-кадров и/или
      **32–64** `TextureHandle`; текущий кадр pinned на время draw.
- [ ] Вытеснение — least-recently-used по `ResidentBytes`; освобождать `Image`
      после GXM `upload`, если CPU-копия не нужна.
- [ ] Не кэшировать 57-МБ blob целиком: хранить catalog + текущий/следующий
      кадр; для несжатых записей добавить `PackageReader::read_range`;
      сжатые записи читаются целиком и распаковываются один раз.
- [ ] Малые AB-файлы (<256 КБ) можно кэшировать blob целиком; крупные — нет.
- [ ] Ошибка/нет файла/битый кадр → один лог, fallback на примитив, без утечек.
- [ ] Логи: `gai: pkg <p> key <k> frames <n> seq <n> bytes <n>`;
      `gai: frame <i>/<n> decode <us> cache <hit|miss|evict>`.
- [ ] Бюджет и лимиты — константы среза/`tools`, не в `srhd_game_arcade`.

## 3. Интеграция в срез: корабль/взрыв и fallback

- [ ] Открывать `arcade.pkg` один раз; каталог `graph key → path` — явная
      таблица в `srhd_vita_slice.cpp`/`tools`, не в game-логике.
- [ ] Эффекты/оружие/предметы (GAI): `wNN_f/s`, `wNNb_f/s`, `EXPL0_*`,
      `HIT00_*`, `ABItem/*`; sequence 0; зацикливание для летящих снарядов,
      стоп после последнего кадра для взрыва (`LoopAnimation=False`).
- [ ] Взрыв: кадр по номеру тика/возрасту; по завершении цикла — удалить объект;
      fallback — расширяющийся/затухающий rect (текущее поведение).
- [ ] Front/back по горизонту (как `ab_WorldImage`): выбирать `_f`/`_s` по
      `IsDepthBeforeSphereHorizon`; alpha/angle — из world-состояния.
- [ ] Корабль: пока **HSAI-лоадера нет**, рисовать текущий 5×5/4×4 rect или
      подтверждённый GAI-ассет (если `Ship.HS.*` реально GAI); не выдавать
      `2Ship1.gai` за корабельный без проверки пары key→path.
- [ ] Порядок: базовая карта/линии → GAI взрывы/оружие → корабли → health/offscreen
      → HUD; динамику не запекать в `ArcadeMapCache.base`.
- [ ] CPU: `blit` в `screen_bases[2]` с clip и `src-over`; не писать за границы.
- [ ] GXM: только если есть `draw_quad(tex, angle, alpha, tint)`+blend; иначе
      CPU-путь; при `kInvalidTexture` — примитив, без «серых» квадратов.
- [ ] Отсутствие `arcade.pkg`/GAI/sequence — маркеры, зоны и HUD работают как
      сейчас; ровно один лог на ассет.

## 4. Тесты и приёмка

### 4.1 Host-тесты (`tests/assets/gai_decoder_tests.cpp`, `-Wall -Wextra -Wpedantic`)

- [ ] Синтетический `.gai`: raw-кадр, `'ZL'`-кадр, битый offset/size, offset 0,
      `frame_count`/`sequence_count` за лимитом, переполнение таблицы.
- [ ] Sequence: default 0, source frame/delay, отсутствие таблицы, битый
      `seqRelOffset`.
- [ ] `decode_gai_frame` на реальном `W01_F.GAI`/`2_00.gai` (если ассет есть):
      одинаковый blob → одинаковый `Image`; размеры/формат совпадают с `decode_gi`.
- [ ] Кэш: повторный ключ не декодирует; LRU/eviction/бюджет; крупный blob не
      кэшируется целиком.
- [ ] CPU blit: alpha 0/128/255, clip на границах, ASan; GXM — blend/alpha.
- [ ] Fallback: нет пакета/ключа/кадра → примитивы, без исключений наружу.

### 4.2 Приёмка

```sh
cmake -S port/cpp -B /tmp/srhd-a9b11-build
cmake --build /tmp/srhd-a9b11-build
ctest --test-dir /tmp/srhd-a9b11-build -R "gai|arcade|assets" --output-on-failure
```

- [ ] A5–A9b10 не сломаны; ASan/UBSan чисто.
- [ ] Старт аркады не декодирует все кадры; RSS стабилен в цикле кадров.
- [ ] Визуально: взрывы/оружие не «прыгают» при повороте камеры, alpha без
      чёрных квадратов; при отсутствии ассетов — прежние маркеры.

## 5. Открытые вопросы

1. Корабли: `Ship.HS.*` — это HSAI (`EC_CacheHSAI`) или GAI? Нужен ли отдельный
   HSAI-лоадер в A9b11, или корабли остаются прямоугольниками?
2. `'ZL'`: снимать ровно 2 байта перед zlib или `OKGF_ZLib_UnCompress` имеет
   свой формат? Подтвердить на реальном ZL-кадре (в проверенных AB-файлах ZL нет).
3. `Flags != 0` (playback/compose) обязателен для оружия/эффектов или только для
   корабельных `2Ship1.gai`? Делать composition сейчас или отложить?
4. Источник каталога `graph key → package path`: config/data index или явная
   таблица в срезе? Где лежат `Ship.HS.*`, `Ruins.*`, `GAI,Bm.PI.Path4`?
5. Бюджет: 12–16 МБ кадров достаточно для 960×544 + эффектов? Нужен ли
   `read_range` уже в A9b11 или достаточно `read_file` для малых AB?
6. GXM: добавлять `draw_quad`/blend/tint/rotate сейчас или A9b11 только CPU?
7. Масштаб 700×700 → 50–80 px и pivot/origin: CPU downscale или GXM linear?
