# A9b12 — GAI loader: code-level implementation plan

Статус: планировочный документ (read-only). `port/cpp`, исходники и остальные
документы не менялись; создан только этот файл. Основание —
`docs/a9b11-gai-loader-impl-checklist.md` и `docs/a9b10-assets-rewards-impl-checklist.md`.

Сверено с исходниками `GR_gi.pas`, `EC_CacheGAI.pas`, `GI_GAI.pas`,
`GI_Image.pas`, `SE_GAIEffect.pas`, `ab_Hit.pas`, `ab_WorldImage.pas`,
`ab_Global.pas`, `EC_Cache.pas`, с портом (`gi_decoder.cpp`, `package_reader.cpp`,
`gxm_renderer.cpp`, `srhd_vita_slice.cpp`) и с реальными файлами из
`DATA/arcade.pkg` / `DATA/mainmenu.pkg`.

---

## 0. Проверенные факты (не предположения)

### 0.1 Формат `.gai`

- Заголовок занимает `0x30` байт. В `GR_gi.pas:11-17` объявлены только
  `Bounds` (+0x08), `FrameCount` (+0x18), `Flags` (+0x1C),
  `SequenceTableOffset` (+0x20); `Version` (+0x04) и
  `SequenceTableSize` (+0x24) в PAS-записи не восстановлены, но реальные
  файлы их содержат и они согласованы с размером файла.
- `TGaiFrameEntry` — 8 байт: `DataOffset` (+0), `DataSize` (+4)
  (`GR_gi.pas:19-22`). `DataOffset` абсолютный от начала `.gai`-blob;
  `DataOffset == 0` означает отсутствующий кадр (`EC_CacheGAI.pas:200-205`).
- Кадр — либо сырой `.gi`, либо zlib-поток с маркером `word == $4C5A`
  (`'ZL'`) в начале (`EC_CacheGAI.pas:206-211`, `GR_gi.pas:164-168`).
- Sequence-таблица (`EC_CacheGAI.pas:227-289`):
  - `+0`: `int32 SequenceCount`;
  - `+4`: `SequenceCount × { int32 reserved, int32 blockRel }`;
  - блок по `table + blockRel`: `int32 FrameCount`, затем
    `FrameCount × { int32 SourceFrame, int32 DelayMs }`.
- `reserved` в directory-записи в реальных файлах всегда `12`, но оригинал
  его не использует; надёжным является только второй dword (`blockRel`).
  `TGaiSequenceDirectoryEntry` в `GR_gi.pas:28-31` описывает только первый
  dword и имеет размер 8 — второй dword не восстановлен.
- `SequenceTableOffset == 0` — таблицы нет (`EC_CacheGAI.pas:310`).
- `Flags == 0` — кадры независимы; `Flags != 0` — playback/compose
  (`GI_GAI.pas:1013-1048` против `:1050-1208`).

### 0.2 Реальные ассеты (проверено на `arcade.pkg` и `mainmenu.pkg`)

| Файл | Байт | Bounds | Кадров | Flags | Seq | Sequence 0 |
|---|---:|---|---:|---:|---|---|
| `DATA/AB/W01_F.GAI` | 6 933 | 20×20 | 7 | 0 | off 0x68, size 74 | 7 кадров, 30 мс |
| `DATA/AB/W01_S.GAI` | 2 665 | 10×10 | 7 | 0 | off 0x68, size 74 | 7 кадров, 30 мс |
| `DATA/AB/EXPL0_F.GAI` | 926 671 | 128×128 | 35 | 0 | off 0x148, size 298 | 35 кадров, 50 мс |
| `DATA/AB/EXPL0_S.GAI` | 222 025 | 64×64 | 35 | 0 | off 0x148, size 298 | 35 кадров, 50 мс |
| `DATA/AB/HIT00_F.GAI` | 76 266 | 50×50 | 13 | 0 | off 0x98, size 122 | 13 кадров, 50 мс |
| `DATA/AB/HIT00_S.GAI` | 20 278 | 26×25 (left=1) | 13 | 0 | off 0x98, size 122 | 13 кадров, 50 мс |
| `DATA/AB/W12A_F.GAI` | 13 926 | 30×30 | 16 | 0 | off 0xb0, size 146 | 16 кадров, 20 мс |
| `DATA/AB/2wall00.gai` | 448 060 | 32×32 | 320 | 0 | off 0xa30, size 2578 | 320 кадров, 50 мс |
| `DATA/ABItem/2_00.gai` | 122 364 | 64×64 | 30 | 0 | есть | 30 кадров |
| `DATA/FormMain3/2Ship1.gai` | 58 820 372 | 700×700 | 201 | 1 | off 0x678, size 1626 | 201 кадр, кадр 0 отсутствует |

- Во всех 119 проверенных `DATA/AB/*.gai`: **нет** `'ZL'`, **нет**
  `Flags != 0`, **нет** отсутствующих кадров. 3 файла без sequence-таблицы:
  `1BG00.GAI` (1 кадр), `2BG00.GAI` (1 кадр), `W16_S.gai` (29 кадров).
- `EXPL0_F.GAI` кадр 0 — пустой: `Bounds = (0,0,0,0)`, все плоскости
  отсутствуют. Такие кадры нельзя отдавать в `decode_gi`: он отвергает
  нулевые размеры (`gi_decoder.cpp:83-95`). Их нужно пропускать как пустые.
- Границы кадра могут быть меньше canvas и смещены: `W01_F` кадр 0 —
  `(1,2,19,18)`; `EXPL0_F` кадр 1 — `(63,73,69,81)`; `HIT00_S` кадр 0 —
  `(4,0,25,24)`. Поэтому origin кадра обязателен:
  `origin = frame.bounds.TopLeft - gai.bounds.TopLeft`
  (`EC_CacheGAI.pas:177-180`, `GI_GAI.pas:1011-1043`).
- `2Ship1.gai` — единственный проверенный `Flags == 1`; кадр 0 отсутствует,
  sequence 0 ссылается на кадры 0..200. Это playback/compose, а не
  независимые кадры; для A9b12 его не грузить.

### 0.3 Текущее состояние порта

- `decode_gi` уже есть (`gi_decoder.cpp:648-660`), но GAI-парсера и кэша нет.
- `PackageReader::read_file` читает запись целиком (`package_reader.cpp:297-327`);
  `read_range` отсутствует.
- `PackageReader` уже регистронезависим по ASCII (`package_reader.cpp:136-176`),
  поэтому `.GAI`/`.gai` не требует отдельного fallback.
- CPU `fill_rect` непрозрачный, alpha не смешивает (`compose.cpp:52-73`).
- GXM `draw` — axis-aligned quad без blend/tint/rotate
  (`gxm_renderer.cpp:750-833`); для A9b12 основной путь — CPU-композит.
- Срез сейчас рисует карту/маркеры в `screen_bases[2]`
  (`srhd_vita_slice.cpp:2583-2658`); спрайтов GAI нет глобально, `loop_world`
  живёт только внутри загрузочного `try` (`srhd_vita_slice.cpp:2563-2703`).

---

## 1. Точный формат и порядок декодирования

### 1.1 Заголовок `.gai` (little-endian)

| Смещение | Размер | Поле | Источник / примечание |
|---:|---:|---|---|
| 0x00 | 4 | `Magic = 'gai\0'` | `GR_gi.pas:11-12` (в PAS не восстановлен, в файлах подтверждён) |
| 0x04 | 4 | `Version` | в реальных файлах `1`; оригинал версию не проверяет |
| 0x08 | 16 | `Bounds { left, top, right, bottom }` | `GR_gi.pas:13`, реальные значения выше |
| 0x18 | 4 | `FrameCount` | `GR_gi.pas:14` |
| 0x1C | 4 | `Flags` | `GR_gi.pas:15` |
| 0x20 | 4 | `SequenceTableOffset` | `GR_gi.pas:16` |
| 0x24 | 4 | `SequenceTableSize` | `GR_gi.pas:10-17` не описывает; подтверждено реальными файлами |
| 0x28 | 8 | reserved | `GR_gi.pas:12`; в реальных файлах нули |

Инварианты:

- `bounds.right >= bounds.left`, `bounds.bottom >= bounds.top`;
- `canvas_w = right - left`, `canvas_h = bottom - top` — размер canvas для
  центрирования, но **не** размер кадра;
- `FrameCount <= 4096`, `SequenceCount <= 256` (защитные лимиты порта).

### 1.2 Каталог кадров

Сразу после заголовка, `FrameCount × 8` байт:

```text
struct GaiFrameEntry { uint32 data_offset; uint32 data_size; };
```

`entry[i]` читается по адресу `0x30 + i*8` (`EC_CacheGAI.pas:200-211`).
`data_offset == 0` — кадра нет; иначе `data_offset` абсолютный от начала
blob, `data_offset + data_size` не должен выходить за blob.

### 1.3 Sequence-таблица

Если `SequenceTableOffset != 0`:

```text
at table:
  int32 sequence_count;
  count × { int32 reserved; int32 block_rel; };

at table + block_rel:
  int32 frame_count;
  frame_count × { int32 source_frame; int32 delay_ms; };
```

Смещения `block_rel` — от начала таблицы, не от начала файла
(`EC_CacheGAI.pas:246-255`, `:262-271`). Прямые геттеры читают
`table + block_rel + 4 + index*8` и `+4+4` (`EC_CacheGAI.pas:275-289`).

Проверки:

- `sequence_count <= 256`;
- directory `4 + count*8 <= SequenceTableSize` (или `<= file_size - offset`,
  если `SequenceTableSize == 0`);
- `block_rel >= 0`, `block_rel + 4 <= table_size`;
- `frame_count <= 65536`;
- `block_rel + 4 + frame_count*8 <= table_size`;
- каждый `source_frame < FrameCount`;
- `delay_ms` хранить как `int32`; при выборе кадра применять
  `max(1, delay_ms)` (как `SetOneCycleDuration`, `GI_GAI.pas:726-737`).

`reserved` (наблюдаемое `12`) не использовать и не требовать равным 12:
его семантика не подтверждена.

### 1.4 Декод одного кадра

Предлагаемый порядок (со ссылками на оригинал):

1. `frame_index < catalog.frames.size()`, иначе `DecodeError`
   (`EC_CacheGAI.pas:199`).
2. `entry = catalog.frames[frame_index]`.
3. `entry.offset == 0` → вернуть пустой `GaiFrameImage` (не ошибка):
   оригинал отдаёт `nil` (`EC_CacheGAI.pas:201-205`), а `GetOrCreateFrameSurface`
   трактует нулевой размер как отсутствие текстуры
   (`EC_CacheGAI.pas:159-165`).
4. `entry.offset >= 0x30`, `entry.size >= 2`,
   `uint64_t(entry.offset) + entry.size <= blob_size` — иначе `DecodeError`.
5. `marker = read_u16(blob + offset)`.
6. `marker == 0x4C5A` (`'ZL'`):
   - оригинал передаёт указатель на маркер и полный `DataSize` в
     `OKGF_ZLib_UnCompress` (`GR_gi.pas:164-168`), поэтому маркер (и,
     возможно, `ZL02`-заголовок) нужно снять до zlib;
   - в A9b12 реализовать оба варианта:
     `bytes[2..3] == '02'` → пропустить 8 байт (`'ZL02'` + uint32
     распакованного размера), иначе пропустить 2 байта (`'ZL'`);
   - распаковывать потоковым `inflate()` с жёстким лимитом
     `kMaxDecompressedFrame = 64 MiB`; после распаковки вызвать `decode_gi`.
7. Иначе — сырой `.gi`: `decode_gi(blob + offset, entry.size)`
   (`EC_CacheGAI.pas:211`).
8. До вызова `decode_gi` прочитать GI-bounds по `raw + 0x08..0x14`
   (`gi_decoder.cpp:83-85`). Если `right <= left` или `bottom <= top` —
   вернуть пустой кадр, не вызывая `decode_gi` (это случай `EXPL0_F` кадр 0).
9. `origin_x = frame_bounds.left - catalog.header.bounds.left`,
   `origin_y = frame_bounds.top - catalog.header.bounds.top`
   (`EC_CacheGAI.pas:177-180`).
10. Обернуть `DecodeError` в сообщение с `frame_index`/`offset`, чтобы один
    битый кадр не ронял весь срез.

### 1.5 Выбор кадра sequence

```text
if catalog.sequences.empty():
    count = frame_count
    source(i) = i
    delay(i) = 50 ms
else:
    sequence = 0
    count = sequences[0].frames.size()
    source(i) = sequences[0].frames[i].source_frame
    delay(i) = max(1, sequences[0].frames[i].delay_ms)
```

Для анимации:

- `loop == true` — время по модулю суммы delay;
- `loop == false` — после последнего кадра эффект завершён (не зацикливать);
- пустой кадр (`EXPL0` кадр 0) всё равно занимает свой delay, но не рисуется.

Это совпадает с `TImageGI` (`GI_Image.pas:178-183`: `SequenceIndex := 0`,
`RestartPlayback`) и `SE_GAIEffect` (`SE_GAIEffect.pas:56-80`: sequence 0,
`SetOneCycleDuration`, `Advance` до последнего кадра).

---

## 2. Предлагаемый C++ API

### 2.1 `include/srhd/assets/gai_decoder.hpp` + `src/assets/gai_decoder.cpp`

Чистый парсер/декодер без зависимости от `PackageReader`.

```cpp
namespace srhd::assets {

struct GaiRect {
  std::int32_t left = 0;
  std::int32_t top = 0;
  std::int32_t right = 0;
  std::int32_t bottom = 0;
};

struct GaiHeader {
  std::uint32_t version = 0;
  GaiRect bounds;
  std::uint32_t frame_count = 0;
  std::uint32_t flags = 0;
  std::uint32_t sequence_offset = 0;
  std::uint32_t sequence_size = 0;
  std::array<std::uint8_t, 8> reserved{};
};

struct GaiFrameEntry {
  std::uint32_t offset = 0;
  std::uint32_t size = 0;
};

struct GaiSequenceFrame {
  std::uint32_t source_frame = 0;
  std::int32_t delay_ms = 0;
};

struct GaiSequence {
  std::vector<GaiSequenceFrame> frames;
};

struct GaiCatalog {
  GaiHeader header;
  std::vector<GaiFrameEntry> frames;
  std::vector<GaiSequence> sequences;
  bool has_sequence_table = false;
};

struct GaiFrameImage {
  slice::Image image;          // пустой image = кадр отсутствует/нулевой
  std::int32_t origin_x = 0;   // frame.bounds.left - gai.bounds.left
  std::int32_t origin_y = 0;
  bool present = false;        // offset != 0 и кадр не пустой
};

GaiCatalog parse_gai(const std::uint8_t* bytes, std::size_t size);
GaiCatalog parse_gai(const std::vector<std::uint8_t>& bytes);

GaiFrameImage decode_gai_frame(const GaiCatalog& catalog,
                               const std::uint8_t* blob,
                               std::size_t blob_size,
                               std::uint32_t frame_index);

std::uint32_t gai_sequence_count(const GaiCatalog& catalog);
std::uint32_t gai_sequence_frame_count(const GaiCatalog& catalog,
                                       std::uint32_t sequence);
std::uint32_t gai_sequence_frame(const GaiCatalog& catalog,
                                 std::uint32_t sequence,
                                 std::uint32_t index);
std::int32_t gai_sequence_delay(const GaiCatalog& catalog,
                                std::uint32_t sequence,
                                std::uint32_t index);

} // namespace srhd::assets
```

Замечания:

- `parse_gai` не декодирует кадры и не читает плоскости — только заголовок,
  каталог и sequence.
- `decode_gai_frame` не кэширует; кэш — слой выше.
- Для range-чтения можно добавить перегрузку
  `decode_gai_frame(const GaiCatalog&, std::uint64_t offset, std::uint64_t size, ...)`,
  но в A9b12 достаточно blob-перегрузки для AB-файлов.
- `GaiFrameImage::present == false` — вызывающий рисует fallback/ничего.

### 2.2 `include/srhd/assets/gai_cache.hpp` + `src/assets/gai_cache.cpp`

Ленивый кэш: `catalog` на ассет + LRU декодированных кадров.

```cpp
namespace srhd::assets {

struct GaiCacheConfig {
  std::size_t frame_budget_bytes = 12u * 1024u * 1024u; // 12 MiB
  std::size_t max_cached_frames = 64;
  std::size_t blob_cache_limit = 2u * 1024u * 1024u;     // 2 MiB
};

class FrameLease {
 public:
  FrameLease() = default;
  ~FrameLease();
  FrameLease(FrameLease&&) noexcept;
  FrameLease& operator=(FrameLease&&) noexcept;
  FrameLease(const FrameLease&) = delete;
  FrameLease& operator=(const FrameLease&) = delete;

  explicit operator bool() const noexcept;
  const GaiFrameImage* operator->() const noexcept;
  const GaiFrameImage& operator*() const noexcept;

 private:
  friend class GaiImageCache;
  GaiImageCache* owner_ = nullptr;
  std::uint64_t asset_id_ = 0;
  std::uint32_t frame_index_ = 0;
  const GaiFrameImage* frame_ = nullptr;
};

class GaiImageCache {
 public:
  struct Stats {
    std::uint64_t catalog_loads = 0;
    std::uint64_t frame_decodes = 0;
    std::uint64_t hits = 0;
    std::uint64_t misses = 0;
    std::uint64_t evictions = 0;
    std::uint64_t failures = 0;
    std::size_t resident_bytes = 0;
    std::size_t resident_frames = 0;
  };

  explicit GaiImageCache(std::string package_path,
                         GaiCacheConfig config = {});
  ~GaiImageCache();

  // Регистронезависимый поиск делает PackageReader; key — путь в пакете.
  const GaiCatalog* catalog(const std::string& asset_path);
  FrameLease acquire(const std::string& asset_path,
                     std::uint32_t frame_index);
  void prefetch(const std::string& asset_path,
                std::uint32_t frame_index);

  Stats stats() const noexcept; // без блокировок: A9b12 однопоточный
};

} // namespace srhd::assets
```

Внутренние структуры:

```cpp
struct AssetEntry {
  std::uint64_t id = 0;
  GaiCatalog catalog;
  std::vector<std::uint8_t> blob; // пусто, если blob не кэшируется
  bool blob_resident = false;
  bool failed = false;
};

struct FrameKey {
  std::uint64_t asset_id = 0;
  std::uint32_t frame_index = 0;
  bool operator==(const FrameKey&) const noexcept;
};

struct FrameEntry {
  GaiFrameImage frame;
  std::size_t bytes = 0;
  std::uint32_t pin_count = 0;
};
```

- `std::unordered_map<std::string, AssetEntry> assets_` — путь → каталог;
- `std::unordered_map<FrameKey, FrameEntry, FrameKeyHash> frames_`;
- `std::list<FrameKey> lru_` — front = MRU, back = LRU;
- `std::unordered_map<FrameKey, std::list<FrameKey>::iterator> lru_pos_`.

### 2.3 Ленивый LRU-алгоритм

`catalog(path)`:

1. Найти `assets_[path]`; если есть — вернуть.
2. `PackageReader::read_file(path)` (для AB-файлов ≤2 MiB).
3. `parse_gai(blob)`.
4. Если `blob.size() <= config.blob_cache_limit`, сохранить `blob` в
   `AssetEntry`; иначе очистить blob и использовать `read_range` при декоде.
5. При ошибке — `failed = true`, один лог, вернуть `nullptr`.

`acquire(path, frame)`:

1. `catalog(path)`; при ошибке/`frame >= frame_count` — пустой `FrameLease`.
2. Если `FrameKey` в `frames_`:
   - `++hits`, `pin_count++`, переместить ключ в `lru_.begin()`, вернуть lease.
3. Иначе `++misses`:
   - получить байты кадра: из `blob` (если resident) или
     `PackageReader::read_range(path, offset, size)` (если добавлен);
   - `decode_gai_frame` (включая `'ZL'`-распаковку);
   - вставить `FrameEntry` в `frames_`, `lru_.push_front`, `pin_count = 1`;
   - `resident_bytes += bytes`, `++frame_decodes`;
   - `trim_to_budget()`.
4. Вернуть lease; `FrameLease::~FrameLease()` делает `--pin_count`.

`trim_to_budget()`:

```text
while resident_bytes > budget:
    найти с конца lru_ первый frame с pin_count == 0
    если не найден: один лог "gai cache: all frames pinned, over budget"
                    и выйти
    стереть frame, --resident_frames, resident_bytes -= bytes, ++evictions
```

- Текущий кадр всегда `pin_count >= 1` на время `blit`, поэтому не
  вытесняется.
- `prefetch` вызывает `acquire` и сразу отпускает lease; prefetch не должен
  вытеснять уже запиненные кадры.
- Отрицательный кэш: `AssetEntry.failed`; повторный `catalog` не читает
  пакет, только один лог на путь.
- Пустые кадры (`EXPL0` кадр 0) кэшировать не нужно: `present == false`,
  `bytes == 0`.

### 2.4 Бюджет и память

- 12 MiB покрывает `EXPL0_F` (35 × 64 KiB ≈ 2.2 MiB) + `HIT00_F`
  (13 × 10 KiB) + все W01/W12-кадры.
- `2Ship1` (700×700 BGRA = 1.96 MiB/кадр, 201 кадр ≈ 394 MiB) в бюджет не
  помещается и не должен декодироваться целиком; для него нужен отдельный
  compose-путь, отложенный в A9b12.
- `blob_cache_limit = 2 MiB`: самый большой AB-файл из проверенных —
  `2wall00.gai` 448 KiB, `2BG00.GAI` 1.57 MiB, поэтому все AB-blob'ы
  помещаются. `2Ship1` (58.8 MiB) — не помещается и не кэшируется.

### 2.5 `PackageReader::read_range` (только если нужен большой `.gai`)

Добавить в `include/srhd/package_reader.hpp`:

```cpp
std::vector<std::uint8_t> read_range(const std::string& path,
                                     std::uint64_t offset,
                                     std::uint64_t size) const;
```

Реализация в `src/package_reader.cpp`:

- `find_entry(path)`, проверить `kind == 1` (raw) или `kind == 2` (ZL02);
- для `kind == 1`: `data_offset = target_offset + 4`;
  проверить `offset + size <= entry.data_size`;
  `seek_to(data_offset + offset)`, `read_exact(size)`;
- для `kind == 2`: либо прочитать/распаковать всю запись и вернуть срез
  (память O(файла)), либо явно `throw` — для A9b12 большие ZL02 `.gai` не
  встречаются;
- в A9b12 `read_range` нужен только как задел под `2Ship1`; AB-путь можно
  оставить на `read_file`.

---

## 3. Интеграция в срез (`port/cpp/tools/srhd_vita_slice.cpp`)

### 3.1 Явный каталог `graph key → package path`

Каталог держать в анонимном namespace среза, не в `srhd_game_arcade`:

```cpp
struct GaiSpriteKey {
  const char* key;       // graph key без "GAI,"
  const char* path;      // путь в arcade.pkg
};

constexpr GaiSpriteKey kArcadeGai[] = {
    {"Bm.AB.w01_f", "DATA/AB/W01_F.GAI"},
    {"Bm.AB.w01_s", "DATA/AB/W01_S.GAI"},
    {"Bm.AB.w02_f", "DATA/AB/W02_F.GAI"},
    {"Bm.AB.w02_s", "DATA/AB/W02_S.GAI"},
    {"Bm.AB.w05_f", "DATA/AB/W05_F.GAI"},
    {"Bm.AB.w05_s", "DATA/AB/W05_S.GAI"},
    {"Bm.AB.expl0_f", "DATA/AB/EXPL0_F.GAI"},
    {"Bm.AB.expl0_s", "DATA/AB/EXPL0_S.GAI"},
    {"Bm.AB.hit00_f", "DATA/AB/HIT00_F.GAI"},
    {"Bm.AB.hit00_s", "DATA/AB/HIT00_S.GAI"},
};
```

Для W06/W16/W18 и `Bm.Weapon.Expl` — отдельные записи после проверки
регистра/пути; не угадывать. `PackageReader` уже fold-ит ASCII, поэтому
`W01_F.GAI` и `W01_F.gai` эквивалентны.

### 3.2 Открытие пакета и кэша

- `PackageReader arcade_package(data_root + "/DATA/arcade.pkg")` уже
  открывается в `srhd_vita_slice.cpp:2391`. Оставить один экземпляр на блок.
- Создать `srhd::assets::GaiImageCache gai(arcade_pkg_path);` **лениво**:
  конструктор не должен читать файлы; первый `catalog()` — по требованию.
- Если `arcade.pkg` нет/битый — `GaiImageCache` помечает себя failed; срез
  продолжает рисовать маркеры/линии как сейчас
  (`srhd_vita_slice.cpp:2608-2658`).

### 3.3 Новый CPU-хелпер `blit_sprite`

`fill_rect` непрозрачный (`compose.cpp:52-73`), поэтому нужен отдельный
src-over blit. Предлагается:

```cpp
// include/srhd/render/sprite_blit.hpp
namespace srhd::render {
void blit_sprite(slice::Image& dst,
                 const slice::Image& src,
                 int dst_x, int dst_y,
                 int dst_w, int dst_h,
                 std::uint8_t alpha,
                 bool mirror_x);
}
```

- только BGRA8888; clip по `dst`; nearest-neighbor для детерминизма
  (можно добавить bilinear позже);
- `alpha == 0` — сразу выход; `alpha == 255` — быстрый путь без blend;
- straight alpha, формула:
  `sa = src.a * alpha / 255`;
  `out.rgb = (src.rgb * sa + dst.rgb * (255 - sa)) / 255`;
  `out.a = sa + dst.a * (255 - sa) / 255`;
- добавить в `srhd_ui_text` или отдельную `srhd_render_cpu` (CMake:
  `port/cpp/CMakeLists.txt:146-154`). Тесты — отдельный executable.

### 3.4 Порядок отрисовки

В `map_view = screen_bases[2]`:

1. фон/линии карты (как сейчас, `:2583-2608`);
2. GAI-снаряды (`wNN_f/s`) — под маркерами;
3. GAI-взрывы/хиты (`EXPL0_*`, `HIT00_*`) — под маркерами;
4. маркеры кораблей/health/offscreen (`:2610-2654`);
5. HUD/текст (`:2654`).

Динамику не запекать в `ArcadeMapCache.base`; каждый кадр — копия/очистка
`screen_bases[2]` или отдельный `map_view`.

### 3.5 Снаряды (weapon)

Для каждого `loop_world.projectiles()`:

```cpp
const auto& p = projectile;
double sx, sy;
if (!project_point(camera, p.state.longitude, p.state.polar, radius, sx, sy))
    continue;

bool front = is_before_sphere_horizon(camera, p.state.longitude,
                                      p.state.polar, radius);
const char* key = front ? wnn_front_key(p.kind) : wnn_back_key(p.kind);
const auto* cat = gai.catalog(path_for(key));
if (!cat) { fallback_marker(...); continue; }

int age_ms = static_cast<int>(anim_clock_ms - p.spawn_tick * tick_ms);
uint32_t frame = sequence_frame_at(*cat, /*loop=*/true, age_ms);
auto lease = gai.acquire(path_for(key), frame);
if (!lease || !lease->present) { fallback_marker(...); continue; }
draw_gai_frame(map_view, *lease, *cat, sx, sy, scale, alpha);
```

- `Projectile` не хранит тик рождения. Добавить
  `int spawn_tick = 0;` в `Projectile` (`world.hpp:36-52`) и выставить
  `spawn_tick = tick_` в `World::fire` (`world.cpp:217-229`). Это
  не ломает существующие тесты (агрегатная инициализация).
- `tick_ms` = 16/20 мс по таймеру среза; для оффлайн-демо можно
  `age_ms = (world.tick() - p.spawn_tick) * 16`.
- `scale` = желаемый экранный размер / `canvas_w` (canvas из
  `catalog.header.bounds`); `draw_gai_frame`:
  ```cpp
  int canvas_w = cat.header.bounds.right - cat.header.bounds.left;
  int canvas_h = cat.header.bounds.bottom - cat.header.bounds.top;
  int top_left_x = round(sx - canvas_w * scale / 2.0);
  int top_left_y = round(sy - canvas_h * scale / 2.0);
  int dx = top_left_x + round(lease.origin_x * scale);
  int dy = top_left_y + round(lease.origin_y * scale);
  blit_sprite(map_view, lease.image, dx, dy,
              round(lease.image.width * scale),
              round(lease.image.height * scale), alpha, false);
  ```
  Именно так оригинал центрирует canvas и смещает кадр на
  `Frame.Bounds.TopLeft - GAI.Bounds.TopLeft`
  (`GI_GAI.pas:1011-1043`).
- `loop=true` для летящих снарядов; после `expire_tick` снаряд исчезает
  из `projectiles_` (`world.cpp:671-708`).

### 3.6 Взрывы/попадания (explosion)

Нужен пул эффектов в срезе, а не декод всех кадров:

```cpp
struct ArcadeGaiEffect {
  const GaiSpriteKey* key = nullptr; // expl0_f/s или hit00_f/s
  SphericalState state;
  int start_tick = 0;
  int duration_ms = 0;
  bool loop = false;
  bool front = true;
  bool active = true;
};
```

- `loop = false`; `duration_ms` = сумма `max(1, delay)` sequence 0.
- Кадр: `frame = sequence_frame_at(cat, false, now_ms - start_ms)`;
  если `frame >= sequence_frame_count` — `active = false` (удалить).
- Спавн:
  - для A9b12-демо: при исчезновении/деактивации снаряда добавить эффект в
    точке последнего `state`; для этого либо добавить в `World` событие
    `ProjectileEnd { state, kind, hit }` (`take_projectile_ends()`), либо
    в срезе хранить `id` снаряда и сравнивать до/после `step()`
    (`world.cpp:671-708` стирает `!active` через `erase`).
  - при смерти корабля (`ship.alive == false`) — `EXPL0_*` в точке корабля.
- Front/back — по `is_before_sphere_horizon`:
  `expl0_f`/`hit00_f` для front, `_s` для back
  (`ab_Hit.pas:127-180`, `ab_WorldImage.pas:192-220`).
- Fallback: пока эффект жив, но `GaiCatalog`/кадр недоступен — рисовать
  текущий расширяющийся/затухающий прямоугольник:
  ```cpp
  int size = 4 + age_ms / 40;
  fill_rect(map_view, x - size/2, y - size/2, size, size, color);
  ```
  (для alpha-затухания использовать `blit_sprite` с 1×1 белой текстурой
  или добавить `fill_rect_alpha`).

### 3.7 Front/back и глубина

Текущий `project_point` возвращает только `x/y`
(`camera.hpp:17-19`, `camera.cpp:39-63`). Для выбора `_f/_s` добавить:

```cpp
// camera.hpp
bool is_before_sphere_horizon(const ArcadeCamera& camera,
                              double longitude, double polar,
                              double radius);
```

Реализация повторяет `ab_Global.pas:337-342`:

```text
point = radius * sph(longitude, polar)
c = sph(camera.longitude, camera.polar)
return dot(point, c) > radius * radius / camera.distance;
```

(эквивалент `ProjectedDepth < SphereHorizonDepth`; для `camera.distance =
radius + 1300` даёт видимую переднюю шапку сферы, а не просто полусферу).
Тесты: точка под камерой — front, противоположная — back, центр — front.

### 3.8 GXM

- A9b12: только CPU-композит в `screen_bases[2]`, затем существующий
  `renderer.upload`/`renderer.draw` (`srhd_vita_slice.cpp:2844-2853`).
- GXM `draw_quad` с alpha/rotate/tint и blend
  (`SCE_GXM_BLEND_FUNC(SRC_ALPHA, ONE_MINUS_SRC_ALPHA)`) — отдельный срез,
  не в A9b12. Если добавлять, расширять `slice::Renderer` и
  `gxm_renderer.cpp:750-833`, не ломая текущий UI-батчинг.
- При `kInvalidTexture` — только fallback-примитив, без серых квадратов.

### 3.9 Анимация в frame loop

Сейчас `loop_world`/`camera` — локальные в загрузочном `try`
(`srhd_vita_slice.cpp:2563-2703`), а frame loop рисует только `ui_texture`
(`:2844-2853`). Для реальной анимации A9b12:

- поднять `std::optional<ArcadeDemo>` (map/world/camera/effects/clock) в
  область, видимую frame loop;
- на каждом тике: `world.step()`, обновить эффекты, перестроить `map_view`,
  `renderer.upload` только если кадр изменился (не каждый 16 мс);
- если A9b12 остаётся smoke-тестом, достаточно одного вызова
  `render_arcade_gai_preview(...)` внутри текущего блока — но тогда
  анимация sequence проверяется только host-тестами.

---

## 4. Тесты и приёмка

### 4.1 `tests/assets/gai_decoder_tests.cpp`

Синтетические фикстуры (собрать GAI в `std::vector<uint8_t>`):

- raw-кадр: заголовок `gai\0`, `FrameCount=1`, каталог, один сырой `.gi`
  (можно переиспользовать идею `make_gi` из `gi_decoder_tests.cpp:62-127`);
  проверить `GaiFrameImage.image` 2×2, `origin_x/y`, `present == true`.
- `'ZL'`-кадр: `compress2` над сырым `.gi`, префикс `'ZL'`; отдельный тест
  с `'ZL02' + uint32 size`; оба должны дать тот же `Image`.
- `offset == 0` → `present == false`, без исключения.
- битый offset/size: `offset < 0x30`, `offset + size > blob_size`,
  `size == 0`, `size == 1` → `DecodeError`.
- `FrameCount > 4096`, `SequenceCount > 256`, переполнение
  `0x30 + FrameCount*8`, sequence `block_rel` за таблицей,
  `source_frame >= FrameCount` → `DecodeError`.
- пустой кадр `EXPL0`-типа: GI `Bounds` с `right == left` → `present == false`,
  `decode_gi` не вызывается.
- sequence:
  - 1 sequence, `{(2,40),(0,30)}` → getters возвращают 2/0 и 40/30;
  - нет таблицы (`sequence_offset == 0`) → `sequence_count == 1`,
    `frame(i) == i`, `delay == 50`;
  - `sequence_count == 0` → fallback;
  - delay 0/отрицательный → `max(1, delay)`.

### 4.2 `tests/assets/gai_cache_tests.cpp`

- повторный `acquire(path, frame)` → `stats().frame_decodes == 1`,
  второй раз `hits == 1`;
- LRU: бюджет = 2 кадра, три разных frame → после третьего
  `evictions == 1`, первый вытеснен;
- pinned: `acquire` первого, затем вставка двух других при бюджете 2 →
  первый не вытесняется, вытесняется второй;
- `prefetch` не падает при полном кэше и не вытесняет pinned;
- failed asset: битый путь/битый кадр → `failures == 1`, повторный вызов не
  читает пакет повторно;
- большой blob: временный пакет с записью > `blob_cache_limit` →
  `blob_resident == false`, `read_range`/per-frame чтение (если реализовано).

### 4.3 `tests/render/sprite_blit_tests.cpp`

- alpha 0 → пиксель не меняется;
- alpha 128 → ожидаемая mixed-формула;
- alpha 255 → точное копирование BGRA;
- clip: отрицательные `x/y`, выход за правый/нижний край — без записи за
  границы (ASan);
- scale 700→50 и 20→64;
- `mirror_x` — горизонтальное отражение;
- пустой `src` — no-op.

### 4.4 Smoke на реальных ассетах

В `gai_decoder_tests` / `gai_cache_tests` при `SRHD_GOG_ROOT`:

- открыть `DATA/arcade.pkg`, `read_file("DATA/AB/W01_F.GAI")`,
  `parse_gai` → `frame_count == 7`, `bounds == (0,0,20,20)`,
  `sequences.size() == 1`, 7 кадров, delay 30;
- `decode_gai_frame` кадров 0 и 6 → `width/height == 18/16` (или фактические
  bounds), `present == true`, повторный декод детерминирован;
- `EXPL0_S.GAI` → 35 кадров, кадр 0 `present == false`,
  кадр 1 `width/height` по bounds;
- `HIT00_F.GAI` → 13 кадров, `origin` не нулевой;
- `2Ship1.gai` **не** декодировать в A9b12; допускается тест, что
  `parse_gai` читает каталог 201×700×700 и `flags == 1`, без кадров.

### 4.5 Приёмка

```sh
cmake -S port/cpp -B /tmp/srhd-a9b12-build
cmake --build /tmp/srhd-a9b12-build
ctest --test-dir /tmp/srhd-a9b12-build \
  -R "gai|arcade|assets|blit|gi" --output-on-failure
```

Дополнительно:

```sh
cmake -S port/cpp -B /tmp/srhd-a9b12-asan \
  -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined"
cmake --build /tmp/srhd-a9b12-asan
ctest --test-dir /tmp/srhd-a9b12-asan -R "gai|assets|blit" --output-on-failure
```

Критерии:

- A5–A9b11 не сломаны; `-Wall -Wextra -Wpedantic` и ASan/UBSan чисто.
- Старт аркады не декодирует все кадры: `frame_decodes` растёт только при
  первом показе кадра; RSS стабилен в цикле.
- Визуально: `EXPL0`/`HIT00` не «прыгают» при повороте камеры (origin
  учитывается), alpha без чёрных квадратов; при отсутствии `arcade.pkg`/
  GAI/sequence — прежние маркеры и линии.
- Один лог на отсутствующий/битый ассет:
  `gai: pkg <p> key <k> frames <n> seq <n> bytes <n>`;
  `gai: frame <i>/<n> decode <us> cache <hit|miss|evict>`;
  `gai: fallback <key> <reason>`.

---

## 5. Порядок реализации

1. `gai_decoder.hpp/.cpp`: заголовок, каталог, sequence, raw/`'ZL'`-кадр,
   пустой кадр, валидация; host-тесты 4.1.
2. `sprite_blit.hpp/.cpp`: CPU src-over/clip/scale; тесты 4.3.
3. `gai_cache.hpp/.cpp`: catalog/blob/LRU/pin; тесты 4.2.
4. `camera`: `is_before_sphere_horizon`; тесты front/back.
5. `World`: `Projectile::spawn_tick` (и, при необходимости,
   `ProjectileEnd`/`take_projectile_ends`).
6. Срез: явный каталог ключей, `GaiImageCache`, `draw_gai_frame`,
   снаряды/эффекты, fallback, логи.
7. Приёмка 4.5 + визуальная проверка Vita3K.

---

## 6. Открытые вопросы

1. **`'ZL'`-формат.** В проверенных AB-файлах `'ZL'` нет. Нужно подтвердить,
   что `OKGF_ZLib_UnCompress` снимает ровно 2 байта (`'ZL'`), а не
   `'ZL02' + uint32` (`EC_OKGF.pas:25` описывает только `UnCompress2`).
   План поддерживает оба варианта, но эталонный тест нужен на реальном
   сжатом кадре (вне `DATA/AB`).
2. **`reserved` в sequence directory.** Наблюдаемое `12`; оригинал его не
   читает (`EC_CacheGAI.pas:239-289`). Можно ли всегда игнорировать?
3. **`Flags != 0` / `2Ship1.gai`.** Нужен ли compose в A9b12, или корабли
   остаются прямоугольниками/HSAI-задачей? Для оружия/эффектов flags=0.
4. **`read_range` сейчас или позже.** Все AB-файлы ≤1.6 MiB, поэтому A9b12
   может жить на `read_file`; `2Ship1` 58.8 MiB требует range/стриминга.
5. **Каталог ключей.** Подтвердить пути для `W06/W16/W18` (разный регистр
   `.gai/.GAI`) и что `Bm.Weapon.Expl` — это `EXPL0_*`, а не отдельный файл.
6. **Alpha.** GI-форматы 2/3 дают straight или premultiplied BGRA? Для CPU
   `src-over` выбрать straight и проверить на `EXPL0_F`/`HIT00_F`.
7. **GXM.** Делать `draw_quad` с blend/tint/rotate в A9b12 или оставить
   CPU-композит до следующего среза?
8. **Frame origin.** Для всех ли нужных AB-ассетов `frame.bounds` меньше
   canvas (подтверждено на W01/EXPL0/HIT00/W12A); нужно ли масштабировать
   origin при нецелом scale (round vs floor) — зафиксировать golden-тестом.
