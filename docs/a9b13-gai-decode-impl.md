# A9b13 — GAI decode + EXPL0 integration: code-level plan

Статус: планировочный документ (read-only). `port/cpp`, исходники и прочие
документы не менялись; создан только этот файл. База —
`docs/a9b12-gai-loader-impl.md`, `docs/a9b11-gai-loader-impl-checklist.md`,
`docs/a9b10-assets-rewards-impl-checklist.md`.

Цель A9b13 — минимальный, но законченный вертикальный срез:

1. точный `parse_gai` и декод одного кадра (raw и `'ZL'` → zlib → `decode_gi`);
2. минимальный ленивый кэш кадров и CPU-blit с alpha/clip/scale;
3. интеграция в `srhd_vita_slice.cpp` ровно одного типа спрайта
   (`DATA/AB/EXPL0_F.GAI`) с детерминированным fallback;
4. синтетические тесты + smoke на реальном `DATA/arcade.pkg`.

A9b13 не делает: `Flags != 0`/playback-compose (`2Ship1.gai`), `2Ship1`-стриминг,
GXM-квады с blend/tint/rotate, полный каталог всех `Bm.AB.*`, front/back-horizon
для всех эффектов. Это осознанно отложено (см. §7).

Сверено с исходниками: `GR_gi.pas:9-31`, `EC_CacheGAI.pas:56-64,199-234,
249-300`, `EC_Buf.pas:882-899`, `GR_gi.pas:155-174`, `GI_GAI.pas:1011-1048`,
`EC_OKGF.pas:25`; и с портом: `src/assets/gi_decoder.cpp:648-660`,
`include/srhd/slice_contract.hpp:10-18`, `src/package_reader.cpp:297-327`,
`src/ui/text/compose.cpp:52-73`, `tools/srhd_vita_slice.cpp:2391,2563-2703,
2844-2853`.

---

## 0. Инварианты и что уже есть

- `srhd::assets::decode_gi(const uint8_t*, size_t)` уже декодирует `.gi` в
  `slice::Image` BGRA8888 (`gi_decoder.cpp:648-660`). Он **отвергает** пустые
  bounds (`right == left`/`bottom == top`, `gi_decoder.cpp:92-95`), поэтому
  пустые GAI-кадры (`EXPL0_F` кадр 0) нельзя отдавать в `decode_gi`.
- `PackageReader::read_file` читает запись целиком и fold-ит ASCII-регистр
  (`package_reader.cpp:297-327`, `:136-176`). `read_range` нет.
- `srhd_assets` уже линкует `ZLIB::ZLIB` (`port/cpp/CMakeLists.txt:23-30`),
  поэтому zlib-инфляция GAI-кадра доступна без новых зависимостей.
- CPU `fill_rect` пишет цвет без blend (`compose.cpp:52-73`); для спрайта нужен
  отдельный src-over.
- Срез сейчас строит карту/маркеры в `screen_bases[2]` и загружает
  `ui_texture` только при `ui_changed` (`srhd_vita_slice.cpp:2583-2658,
  2844-2855`).

Границы A9b13: все offsets little-endian; `int32` читать как `uint32` + `memcpy`
(как `read_i32` в `gi_decoder.cpp:36-41`); любые ошибки парсинга/декода —
`slice::DecodeError`, кэш ловит их и не роняет срез.

---

## 1. `parse_gai` и декод кадра

### 1.1 Файлы

- `port/cpp/include/srhd/assets/gai_decoder.hpp`
- `port/cpp/src/assets/gai_decoder.cpp`
- добавить `src/assets/gai_decoder.cpp` в target `srhd_assets`
  (`CMakeLists.txt:23-26`).

`gai_decoder.cpp` зависит только от `gi_decoder.hpp`, `<zlib.h>`,
`slice_contract.hpp`; `PackageReader` здесь не нужен.

### 1.2 Константы и структуры

```cpp
namespace srhd::assets {

constexpr std::size_t kGaiHeaderSize = 0x30;
constexpr std::size_t kGaiFrameEntrySize = 8;
constexpr std::uint32_t kGaiMaxFrames = 4096;
constexpr std::uint32_t kGaiMaxSequences = 256;
constexpr std::uint32_t kGaiMaxSequenceFrames = 65536;
constexpr std::uint64_t kGaiMaxFrameBytes = 64ull * 1024ull * 1024ull;

struct GaiRect {
  std::int32_t left = 0;
  std::int32_t top = 0;
  std::int32_t right = 0;
  std::int32_t bottom = 0;
};

struct GaiHeader {
  std::uint32_t magic = 0;              // bytes "gai\0" -> 0x00696167
  std::uint32_t version = 0;            // +0x04, в ресурсах 1
  GaiRect bounds;                       // +0x08..+0x17
  std::uint32_t frame_count = 0;        // +0x18
  std::uint32_t flags = 0;              // +0x1C
  std::uint32_t sequence_offset = 0;    // +0x20
  std::uint32_t sequence_size = 0;      // +0x24
};

struct GaiFrameEntry {
  std::uint32_t offset = 0;             // абсолютный от начала blob, 0 = нет кадра
  std::uint32_t size = 0;               // +4
};

struct GaiSequenceFrame {
  std::uint32_t source_frame = 0;       // +0
  std::int32_t delay_ms = 0;            // +4, хранить сырым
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
  srhd::slice::Image image;             // пусто = кадр отсутствует/нулевой
  std::int32_t origin_x = 0;            // frame.left - gai.bounds.left
  std::int32_t origin_y = 0;            // frame.top  - gai.bounds.top
  bool present = false;
};

GaiCatalog parse_gai(const std::uint8_t* bytes, std::size_t size);
GaiCatalog parse_gai(const std::vector<std::uint8_t>& bytes);

GaiFrameImage decode_gai_frame(const GaiCatalog& catalog,
                               const std::uint8_t* blob,
                               std::size_t blob_size,
                               std::uint32_t frame_index);

struct GaiSample {
  std::uint32_t frame_index = 0;
  std::int32_t delay_ms = 0;   // уже max(1, raw delay)
  bool done = false;           // non-loop: elapsed >= сумма delay
};

std::uint32_t gai_sequence_count(const GaiCatalog& catalog);
std::uint32_t gai_sequence_frame_count(const GaiCatalog& catalog,
                                       std::uint32_t sequence);
std::uint32_t gai_sequence_frame(const GaiCatalog& catalog,
                                 std::uint32_t sequence,
                                 std::uint32_t index);
std::int32_t gai_sequence_delay(const GaiCatalog& catalog,
                                std::uint32_t sequence,
                                std::uint32_t index);
GaiSample gai_sample(const GaiCatalog& catalog, std::uint32_t sequence,
                     std::int64_t elapsed_ms, bool loop);

} // namespace srhd::assets
```

### 1.3 Заголовок и каталог: точные offsets

| Offset | Size | Что читаем |
|---:|---:|---|
| 0x00 | 4 | `magic`; требовать `bytes[0..3] == 'g','a','i',0` |
| 0x04 | 4 | `version`; не проверять (оригинал не проверяет) |
| 0x08 | 4 | `bounds.left` |
| 0x0C | 4 | `bounds.top` |
| 0x10 | 4 | `bounds.right` |
| 0x14 | 4 | `bounds.bottom` |
| 0x18 | 4 | `frame_count` |
| 0x1C | 4 | `flags` |
| 0x20 | 4 | `sequence_offset` |
| 0x24 | 4 | `sequence_size` |
| 0x28 | 8 | reserved; игнорировать |

`parse_gai` шаги (точный порядок):

1. `size >= kGaiHeaderSize`, иначе `DecodeError("gai header is truncated")`.
2. Прочитать `GaiHeader` по таблице выше. `magic` проверять; `version` — нет.
3. `frame_count <= kGaiMaxFrames`; иначе `DecodeError`.
4. `0x30 + uint64_t(frame_count)*8 <= size`; иначе `DecodeError`.
5. Для `i in [0, frame_count)`:
   `entry.offset = read_u32(bytes + 0x30 + i*8)`,
   `entry.size = read_u32(bytes + 0x30 + i*8 + 4)`.
   - `offset == 0` допустим (нет кадра).
   - `offset != 0` требует `offset >= 0x30`, `size >= 2`,
     `uint64_t(entry.offset) + entry.size <= size` (blob size); иначе
     `DecodeError` с `frame i`.
6. Sequence-таблица:
   - `sequence_offset == 0` → `has_sequence_table = false`, `sequences` пуст.
   - иначе `off = sequence_offset`; требовать `off >= 0x30 && off <= size`.
   - `table_size = sequence_size != 0 ? sequence_size : size - off`;
     требовать `table_size <= size - off` (иначе таблица выходит за blob).
   - `seq_count = read_u32(bytes + off)`; `seq_count <= kGaiMaxSequences`.
   - `4 + uint64_t(seq_count)*8 <= table_size`; иначе `DecodeError`.
   - Для `i in [0, seq_count)`:
     - `dir = off + 4 + i*8`; `reserved = read_u32(bytes + dir)`
       (игнорировать, в файлах 12);
     - `block_rel = read_u32(bytes + dir + 4)` (= `off + 8 + i*8`);
     - требовать `block_rel >= 0` и `block_rel + 4 <= table_size`;
     - `block = off + block_rel`;
       `frame_count = read_u32(bytes + block)`; `<= kGaiMaxSequenceFrames`;
     - требовать `block_rel + 4 + uint64_t(frame_count)*8 <= table_size`;
     - для `j`: `src = read_u32(bytes + block + 4 + j*8)`,
       `delay = read_i32(bytes + block + 8 + j*8)`;
       требовать `src < header.frame_count`;
       `sequences[i].frames.push_back({src, delay})`.
7. Вернуть `GaiCatalog`.

Важно: `block_rel` — от начала таблицы, не от начала файла; `reserved`
не должен проверяться на 12 (семантика не восстановлена).

### 1.4 Sequence-getters и выбор кадра

Fallback, когда таблицы нет (`sequences.empty()`):

```cpp
gai_sequence_count(c)        -> 1
gai_sequence_frame_count(c,0)-> c.header.frame_count
gai_sequence_frame(c,0,i)    -> i
gai_sequence_delay(c,0,i)    -> 50
```

Когда таблица есть:

```cpp
gai_sequence_count(c)        -> (uint32)c.sequences.size()
gai_sequence_frame_count(c,s)-> s < size ? s.frames.size() : 0
gai_sequence_frame(c,s,i)    -> s.frames[i].source_frame   (проверить индексы)
gai_sequence_delay(c,s,i)    -> max<std::int32_t>(1, s.frames[i].delay_ms)
```

`gai_sample`:

```text
n = gai_sequence_frame_count(c, seq)
if n == 0: return {0, 0, true}
total = sum(gai_sequence_delay(c, seq, i))   // int64, каждая >= 1
if !loop && elapsed >= total:
    return {gai_sequence_frame(c, seq, n-1), delay(n-1), true}
t = loop ? elapsed % total : elapsed
cum = 0
for i in [0, n):
    d = gai_sequence_delay(c, seq, i)
    if t < cum + d: return {frame(i), d, false}
    cum += d
return {frame(n-1), delay(n-1), false}   // защита от переполнения
```

Для EXPL0: 35 кадров × 50 мс = 1750 мс; `loop=false` в эффекте среза.

### 1.5 `decode_gai_frame`: точный порядок и offsets

1. `frame_index >= catalog.frames.size()` → `DecodeError("gai frame ...")`.
2. `entry = catalog.frames[frame_index]`.
3. `entry.offset == 0` → вернуть `GaiFrameImage{}` (`present=false`), не ошибка.
4. Повторная валидация: `offset >= 0x30`, `size >= 2`,
   `uint64_t(offset) + size <= blob_size`; иначе `DecodeError` с
   `frame_index`/`offset`.
5. `marker = read_u16(blob + offset)`.
6. Если `marker == 0x4C5A` (`'ZL'`):
   - если `size >= 8 && blob[offset+2] == '0' && blob[offset+3] == '2'`:
     `declared = read_u32(blob + offset + 4)`,
     `zlib_ptr = blob + offset + 8`, `zlib_size = size - 8`;
   - иначе: `declared = 0`, `zlib_ptr = blob + offset + 2`,
     `zlib_size = size - 2`;
   - `raw = inflate_gai(zlib_ptr, zlib_size, declared)`;
   - `raw_ptr = raw.data()`, `raw_size = raw.size()`.
7. Иначе raw: `raw_ptr = blob + offset`, `raw_size = size`.
8. `raw_size >= 0x40`, иначе `DecodeError` (GI-заголовок).
9. Прочитать GI-bounds: `left = read_i32(raw+0x08)`, `top = +0x0C`,
   `right = +0x10`, `bottom = +0x14`.
   - `right <= left || bottom <= top` → вернуть пустой кадр
     (`present=false`) — это `EXPL0_F` кадр 0 и подобные;
   - `decode_gi` **не вызывать**.
10. `image = decode_gi(raw_ptr, raw_size)`; поймать `DecodeError&` и
    перебросить `DecodeError("gai frame N @ offset: " + what)`.
11. `origin_x = left - catalog.header.bounds.left`,
    `origin_y = top - catalog.header.bounds.top`.
12. Вернуть `{image, origin_x, origin_y, image.width > 0 && image.height > 0}`.

Причина origin: `EC_CacheGAI.pas:177-180` и `GI_GAI.pas:1011-1043` рисуют кадр
со сдвигом `Frame.Bounds.TopLeft - GAI.Bounds.TopLeft`; canvas — это
`header.bounds`.

### 1.6 zlib-инфляция кадра

Оригинал передаёт в `OKGF_ZLib_UnCompress` указатель на маркер и полный
`DataSize` (`GR_gi.pas:164-168`); порт должен снять `'ZL'`/`'ZL02'` сам, т.к.
`zlib::inflate` ожидает zlib-заголовок в начале.

```cpp
std::vector<std::uint8_t> inflate_gai(const std::uint8_t* src,
                                      std::size_t size,
                                      std::uint32_t declared) {
  if (size < 2 || (src[0] & 0x0f) != 8 || ((src[0] << 8) | src[1]) % 31 != 0) {
    throw DecodeError("gai 'ZL' payload is not a zlib stream");
  }
  z_stream stream{};
  if (inflateInit(&stream) != Z_OK) {
    throw DecodeError("gai inflateInit failed");
  }
  std::vector<std::uint8_t> out;
  if (declared != 0 && declared <= kGaiMaxFrameBytes) {
    out.reserve(declared);
  }
  std::array<std::uint8_t, 64 * 1024> chunk{};
  stream.next_in = const_cast<Bytef*>(src);
  stream.avail_in = static_cast<uInt>(size);  // size < UINT_MAX
  int status = Z_OK;
  while (status != Z_STREAM_END) {
    stream.next_out = chunk.data();
    stream.avail_out = static_cast<uInt>(chunk.size());
    status = inflate(&stream, Z_NO_FLUSH);
    if (status != Z_OK && status != Z_STREAM_END) {
      inflateEnd(&stream);
      throw DecodeError("gai 'ZL' inflate failed");
    }
    const std::size_t produced = chunk.size() - stream.avail_out;
    if (out.size() + produced > kGaiMaxFrameBytes) {
      inflateEnd(&stream);
      throw DecodeError("gai frame exceeds 64 MiB");
    }
    out.insert(out.end(), chunk.begin(), chunk.begin() + produced);
  }
  inflateEnd(&stream);
  if (out.empty()) {
    throw DecodeError("gai 'ZL' stream produced no bytes");
  }
  return out;
}
```

Перед `inflate` проверить `size <= std::numeric_limits<uInt>::max()`
(в 32-битном `uInt`); для AB-файлов это всегда так.

---

## 2. Минимальный кэш кадров

### 2.1 Файлы

- `port/cpp/include/srhd/assets/gai_cache.hpp`
- `port/cpp/src/assets/gai_cache.cpp`
- добавить `src/assets/gai_cache.cpp` в `srhd_assets`.

### 2.2 API

Простой ленивый кэш на один пакет; без `FrameLease`/pin_count (A9b12-вариант
избыточен для EXPL0). Владение кадром — `shared_ptr`, поэтому вытеснение
из LRU не инвалидирует кадр, который сейчас рисуется.

```cpp
namespace srhd::assets {

struct GaiCacheConfig {
  std::size_t max_cached_frames = 64;
  std::size_t max_blob_bytes = 2u * 1024u * 1024u;  // 2 MiB
};

class GaiFrameCache {
 public:
  explicit GaiFrameCache(std::string package_path,
                         GaiCacheConfig config = {});
  ~GaiFrameCache();
  GaiFrameCache(const GaiFrameCache&) = delete;
  GaiFrameCache& operator=(const GaiFrameCache&) = delete;

  // nullptr = ассет/пакет/парсинг недоступны. Указатель стабилен, пока жив кэш.
  const GaiCatalog* catalog(const std::string& asset_path);

  // nullptr = out-of-range/ошибка декода. Валидный пустой кадр возвращается
  // как объект с present == false.
  std::shared_ptr<const GaiFrameImage> frame(const std::string& asset_path,
                                             std::uint32_t frame_index);

  struct Stats {
    std::uint64_t assets_loaded = 0;
    std::uint64_t frame_decodes = 0;
    std::uint64_t hits = 0;
    std::uint64_t misses = 0;
    std::uint64_t evictions = 0;
    std::uint64_t failures = 0;
    std::size_t resident_frames = 0;
  };
  Stats stats() const noexcept { return stats_; }

 private:
  struct Asset {
    GaiCatalog catalog;
    std::vector<std::uint8_t> blob;  // пусто, если > max_blob_bytes
    bool failed = false;
  };
  struct FrameKey {
    std::string asset;
    std::uint32_t index = 0;
    bool operator==(const FrameKey& other) const noexcept {
      return index == other.index && asset == other.asset;
    }
  };
  struct FrameKeyHash {
    std::size_t operator()(const FrameKey& key) const noexcept;
  };
  struct FrameEntry {
    std::shared_ptr<const GaiFrameImage> image;
    std::size_t bytes = 0;
    std::list<FrameKey>::iterator lru_pos;
  };

  std::string package_path_;
  GaiCacheConfig config_;
  std::unique_ptr<srhd::PackageReader> package_;
  std::unordered_map<std::string, Asset> assets_;
  std::unordered_map<FrameKey, FrameEntry, FrameKeyHash> frames_;
  std::list<FrameKey> lru_;  // front = MRU, back = LRU
  Stats stats_;
};

} // namespace srhd::assets
```

`PackageReader` открывается лениво в `ensure_package()`; конструктор кэша не
бросает исключение, если `arcade.pkg` отсутствует.

### 2.3 Алгоритм

Нормализация ключа ассета:

```text
replace '\\' -> '/'
ASCII tolower
```

`catalog(path)`:

1. `key = normalize(path)`; если `assets_[key]` есть — вернуть
   `failed ? nullptr : &asset.catalog`.
2. `ensure_package()`; при ошибке пометить `failed`, `++failures`, лог один раз,
   вернуть `nullptr`.
3. `blob = package_->read_file(path)` (исключение → `failed`, лог, `nullptr`).
4. `catalog = parse_gai(blob)`; исключение → `failed`, лог, `nullptr`.
5. Если `flags != 0` — пометить `failed`, лог
   `gai: playback flags unsupported <path>`, `nullptr` (A9b13 не умеет compose).
6. Если `blob.size() <= config_.max_blob_bytes` — сохранить blob; иначе
   оставить пустым и считать ассет неподдерживаемым в A9b13 (для EXPL0 blob
   resident, 926 671 и 222 025 байт).
7. `++assets_loaded`; вернуть `&asset.catalog`.

`frame(path, index)`:

1. `cat = catalog(path)`; `cat == nullptr` → `nullptr` (`failures` уже учтён).
2. `index >= cat->frames.size()` → `++failures`, `nullptr`.
3. `key = {normalize(path), index}`; если в `frames_`:
   `++hits`, переместить `lru_pos` в `lru_.begin()`, вернуть `image`.
4. Иначе `++misses`; `blob` обязан быть resident (иначе `failures`, `nullptr`).
5. `GaiFrameImage decoded = decode_gai_frame(*cat, blob.data(), blob.size(), index)`;
   исключение → `++failures`, лог один раз, `nullptr`.
6. Если `!decoded.present`:
   вернуть `std::make_shared<const GaiFrameImage>(
       GaiFrameImage{})`; в LRU **не** класть.
7. Иначе `auto ptr = std::make_shared<const GaiFrameImage>(std::move(decoded));`
   `bytes = ptr->image.pixels.size() + sizeof(GaiFrameImage)`.
   Вставить `FrameEntry{ptr, bytes, lru_.push_front(key)}`;
   `++resident_frames`, `++frame_decodes`.
8. `trim()`: пока `resident_frames > max_cached_frames`:
   взять `lru_.back()`, стереть из `frames_`/`lru_`, `--resident_frames`,
   `++evictions`. `shared_ptr` у вызывающего сохраняет кадр живым.
9. Вернуть `ptr`.

Память: `EXPL0_F` кадр 128×128 BGRA = 65 536 байт; 35 кадров ≈ 2.2 MiB, что
покрывает и бюджет кадров, и Lua-строку. `EXPL0_S` — 64×64, ещё меньше.

Логи (один раз на ключ, через `log_printf` в срезе или `std::fprintf` в
host-сборке):

```text
gai: pkg <path> asset <path> frames <n> seq <n> bytes <n>
gai: frame <i>/<n> <hit|miss|evict> bytes <n>
gai: fallback <path> <reason>
```

---

## 3. CPU-blit: alpha / clip / scale

### 3.1 Файлы и API

- `port/cpp/include/srhd/render/sprite_blit.hpp`
- `port/cpp/src/render/sprite_blit.cpp`
- добавить `src/render/sprite_blit.cpp` в `srhd_ui_text`
  (`CMakeLists.txt:146-154`), чтобы срез и тесты линковались без нового target.

```cpp
namespace srhd::render {

// BGRA8888 src-over. dst_x/y — верхний левый угол результирующего
// прямоугольника (после scale), dst_w/h — его размер в пикселях dst.
// alpha — дополнительный множитель к src alpha (0..255).
void blit_sprite(srhd::slice::Image& dst, const srhd::slice::Image& src,
                 int dst_x, int dst_y, int dst_w, int dst_h,
                 std::uint8_t alpha, bool mirror_x);

} // namespace srhd::render
```

### 3.2 Реализация

```text
if (alpha == 0 || dst_w <= 0 || dst_h <= 0) return;
if (src.width == 0 || src.height == 0) return;
if (dst.format != kBgra8888 || src.format != kBgra8888) return;
if (src.stride_bytes < src.width * 4) return;   // защита от битого Image

for (int y = 0; y < dst_h; ++y) {
  const int py = dst_y + y;
  if (py < 0 || py >= (int)dst.height) continue;
  const std::uint32_t sy =
      (std::uint64_t)y * src.height / (std::uint32_t)dst_h;  // nearest
  for (int x = 0; x < dst_w; ++x) {
    const int px = dst_x + x;
    if (px < 0 || px >= (int)dst.width) continue;
    const std::uint32_t ux = (std::uint64_t)x * src.width / dst_w;
    const std::uint32_t sx = mirror_x ? (src.width - 1 - ux) : ux;
    const std::uint8_t* s =
        src.pixels.data() + (std::size_t)sy * src.stride_bytes + (std::size_t)sx * 4;
    std::uint8_t* d =
        dst.pixels.data() + (std::size_t)py * dst.stride_bytes + (std::size_t)px * 4;
    const std::uint32_t sa = (std::uint32_t)s[3] * alpha / 255;
    if (sa == 0) continue;
    if (sa == 255) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = 255; continue; }
    const std::uint32_t inv = 255 - sa;
    d[0] = (std::uint8_t)((s[0] * sa + d[0] * inv) / 255);  // B
    d[1] = (std::uint8_t)((s[1] * sa + d[1] * inv) / 255);  // G
    d[2] = (std::uint8_t)((s[2] * sa + d[2] * inv) / 255);  // R
    d[3] = (std::uint8_t)(sa + d[3] * inv / 255);            // A
  }
}
```

Свойства:

- clip — по `dst` до записи; отрицательные/выходящие за край пиксели
  пропускаются (без записи за границы; проверить ASan).
- scale — nearest-neighbor через целочисленное `uint64`; детерминированно.
- `sa == 255` — быстрый путь без blend; `sa == 0` — пропуск.
- straight alpha (не premultiplied). Для EXPL0 проверить визуально; см. §7.

### 3.3 Размещение кадра (canvas + origin)

```cpp
struct GaiDrawParams {
  double center_x = 0.0;
  double center_y = 0.0;
  double scale = 1.0;
  std::uint8_t alpha = 255;
  bool mirror_x = false;
};

void draw_gai_frame(srhd::slice::Image& dst, const srhd::assets::GaiCatalog& cat,
                    const srhd::assets::GaiFrameImage& frame,
                    const GaiDrawParams& p) {
  if (!frame.present || p.scale <= 0.0) return;
  const int canvas_w = cat.header.bounds.right - cat.header.bounds.left;
  const int canvas_h = cat.header.bounds.bottom - cat.header.bounds.top;
  if (canvas_w <= 0 || canvas_h <= 0) return;
  const int base_x = (int)std::lround(p.center_x - canvas_w * p.scale * 0.5);
  const int base_y = (int)std::lround(p.center_y - canvas_h * p.scale * 0.5);
  const int dx = base_x + (int)std::lround(frame.origin_x * p.scale);
  const int dy = base_y + (int)std::lround(frame.origin_y * p.scale);
  const int w = (int)std::lround(frame.image.width * p.scale);
  const int h = (int)std::lround(frame.image.height * p.scale);
  srhd::render::blit_sprite(dst, frame.image, dx, dy, w, h,
                            p.alpha, p.mirror_x);
}
```

Это повторяет оригинал: canvas центрируется в точке `(sx, sy)`, кадр
смещается на `origin = Frame.Bounds.TopLeft - GAI.Bounds.TopLeft`.

Для EXPL0: `canvas_w = canvas_h = 128`, `scale = 0.5` → кадр ~64 px.

---

## 4. Интеграция в срез: только `EXPL0`

### 4.1 Что добавляется в `tools/srhd_vita_slice.cpp`

Include:

```cpp
#include "srhd/assets/gai_cache.hpp"
#include "srhd/render/sprite_blit.hpp"
#include <optional>
```

В анонимном namespace (рядом с `read_loose_file`, `srhd_vita_slice.cpp:50`):

```cpp
constexpr const char* kExplosionFront = "DATA/AB/EXPL0_F.GAI";
constexpr const char* kExplosionBack  = "DATA/AB/EXPL0_S.GAI";
constexpr int kExplosionDemoMs = 1750;   // 35 * 50, fallback до чтения sequence
constexpr double kExplosionScale = 0.5;

struct ArcadeGaiEffect {
  const char* path = kExplosionFront;
  srhd::game::arcade::SphericalState state;
  int start_ms = 0;
  int duration_ms = kExplosionDemoMs;
  bool loop = false;
  bool active = true;
};

struct ArcadeGaiRuntime {
  srhd::assets::GaiFrameCache cache;
  std::vector<ArcadeGaiEffect> effects;
  srhd::slice::Image static_map;
  srhd::game::arcade::ArcadeCamera camera;
  double radius = 1000.0;
  int clock_ms = 0;
  bool fallback_logged = false;

  explicit ArcadeGaiRuntime(std::string package_path)
      : cache(std::move(package_path)) {}

  void spawn_explosion(const srhd::game::arcade::SphericalState& state,
                       int now_ms);
  bool tick(int delta_ms, srhd::slice::Image& out);
};
```

`ArcadeGaiRuntime::spawn_explosion` (A9b13: только `_F`; `_S` зарезервирован):

```cpp
void ArcadeGaiRuntime::spawn_explosion(
    const srhd::game::arcade::SphericalState& state, int now_ms) {
  ArcadeGaiEffect e;
  e.path = kExplosionFront;
  e.state = state;
  e.start_ms = now_ms;
  e.duration_ms = kExplosionDemoMs;
  effects.push_back(e);
}
```

`ArcadeGaiRuntime::tick`:

```cpp
bool ArcadeGaiRuntime::tick(int delta_ms, srhd::slice::Image& out) {
  clock_ms += std::max(0, delta_ms);
  bool any_active = false;
  for (const auto& e : effects) any_active = any_active || e.active;
  if (!any_active) return false;

  out = static_map;  // стереть предыдущий кадр взрыва
  for (auto& e : effects) {
    if (!e.active) continue;
    double sx = 0.0, sy = 0.0;
    if (!srhd::game::arcade::project_point(camera, e.state.longitude,
                                           e.state.polar, radius, sx, sy)) {
      e.active = false;
      continue;
    }
    const auto* cat = cache.catalog(e.path);
    if (cat != nullptr) {
      if (e.duration_ms <= 0) {
        e.duration_ms = 0;
        for (std::uint32_t i = 0; i < srhd::assets::gai_sequence_frame_count(*cat, 0); ++i)
          e.duration_ms += srhd::assets::gai_sequence_delay(*cat, 0, i);
      }
      const auto sample = srhd::assets::gai_sample(
          *cat, 0, clock_ms - e.start_ms, e.loop);
      auto image = cache.frame(e.path, sample.frame_index);
      if (image && image->present) {
        draw_gai_frame(out, *cat, *image,
                       {sx, sy, kExplosionScale, 255, false});
        if (sample.done) e.active = false;
        continue;
      }
    }
    if (!fallback_logged) {
      log_printf("gai: fallback %s %s", e.path,
                 cat == nullptr ? "no catalog" : "frame unavailable");
      fallback_logged = true;
    }
    draw_explosion_fallback(out, sx, sy, clock_ms - e.start_ms,
                            e.duration_ms);
    if (!e.loop && clock_ms - e.start_ms >= e.duration_ms) e.active = false;
  }
  return true;
}
```

`draw_explosion_fallback` (в анонимном namespace):

```cpp
void draw_explosion_fallback(srhd::slice::Image& dst, double sx, double sy,
                             int elapsed_ms, int duration_ms) {
  const int age = std::max(0, std::min(elapsed_ms, duration_ms));
  const int radius = 4 + age * 52 / std::max(1, duration_ms);
  const int cx = (int)std::lround(sx);
  const int cy = (int)std::lround(sy);
  srhd::ui::fill_rect(dst, cx - radius, cy - radius, radius * 2, radius * 2,
                      srhd::ui::Color{255, 120, 40, 255});
  srhd::ui::fill_rect(dst, cx - radius / 2, cy - radius / 2, radius, radius,
                      srhd::ui::Color{255, 230, 160, 255});
}
```

Fallback непрозрачный, потому что `fill_rect` не смешивает. Это допустимо:
главное — не исчезать и не падать при отсутствии пакета/GAI/кадра.

### 4.2 Загрузочный блок

`std::optional<ArcadeGaiRuntime> arcade_gai;` объявить **до** блока
`// A1: load and parse an arcade map` (`srhd_vita_slice.cpp:2389`), чтобы
runtime был виден в frame loop.

Внутри блока, после отрисовки маркеров/HUD (`:2610-2658`) и после
`loop_world.kill_ship(1)` (`:2699`):

```cpp
arcade_gai.emplace(std::string(data_root) + "/DATA/arcade.pkg");
arcade_gai->camera = camera;
arcade_gai->radius = world_config.sphere_radius;
arcade_gai->static_map = screen_bases[2];  // карта + маркеры + HUD
// Демо: игрок гарантированно на экране (камера следит за ним).
arcade_gai->spawn_explosion(loop_world.ships()[0].state, 0);
arcade_gai->tick(0, screen_bases[2]);
```

`ArcadeGaiRuntime` ctor не открывает пакет, поэтому `emplace` не бросает даже
при отсутствии `arcade.pkg`; первый `catalog()` внутри `tick` вернёт `nullptr`
и сработает fallback.

Если `loop_world.ships()` пуст — пропустить spawn (защита от пустого демо).

### 4.3 Frame loop

Перед `while (true)` (`srhd_vita_slice.cpp:2718`) добавить
`std::uint64_t last_gai_us = 0;`.

В начале итерации, после `frame_start_us` (`:2729`), но до
`if (ui_changed) { ui_texture = render_screen(...); }` (`:2849`):

```cpp
if (arcade_gai.has_value()) {
  int delta_ms = last_gai_us == 0
                     ? 0
                     : static_cast<int>((frame_start_us - last_gai_us) / 1000);
  last_gai_us = frame_start_us;
  delta_ms = std::max(0, std::min(delta_ms, 100));  // защита от пауз
  if (arcade_gai->tick(delta_ms, screen_bases[2]) && ui_screen == 2) {
    ui_changed = true;
  }
}
```

`render_screen` копирует `screen_bases[2]` и делает `renderer.upload`; поэтому
обновление текстуры происходит только когда карта активна и кадр взрыва
сменился (примерно раз в 50 мс, максимум 35 раз).

### 4.4 CMake

```cmake
# srhd_assets: + gai_decoder.cpp, gai_cache.cpp
# srhd_ui_text: + src/render/sprite_blit.cpp
# новые тесты:
add_executable(gai_decoder_tests tests/assets/gai_decoder_tests.cpp)
target_link_libraries(gai_decoder_tests PRIVATE srhd_assets)
target_compile_options(gai_decoder_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME gai_decoder_tests COMMAND gai_decoder_tests)

add_executable(gai_cache_tests tests/assets/gai_cache_tests.cpp)
target_link_libraries(gai_cache_tests PRIVATE srhd_assets)
target_compile_options(gai_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME gai_cache_tests COMMAND gai_cache_tests)

add_executable(sprite_blit_tests tests/ui/sprite_blit_tests.cpp)
target_link_libraries(sprite_blit_tests PRIVATE srhd_ui_text)
target_compile_options(sprite_blit_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME sprite_blit_tests COMMAND sprite_blit_tests)
```

---

## 5. Тесты и приёмка

### 5.1 `tests/assets/gai_decoder_tests.cpp` (синтетика)

Хелперы (можно переиспользовать идею `make_gi` из
`tests/assets/gi_decoder_tests.cpp:62-127`, но без импорта чужого .cpp):

- `make_gi_2x2()` — формат 0, BGRA, bounds `(1,2,3,4)`, 2×2;
- `make_gai(frames, sequence)` — собрать `0x30`-заголовок, каталог
  `0x30 + i*8`, payload'ы, опциональную sequence-таблицу.

Кейсы:

1. `parse_gai` raw: `frame_count == 1`, `bounds == (0,0,10,10)`, один entry,
   `has_sequence_table == false`.
2. `decode_gai_frame` raw: `present == true`, `image 2×2`, `origin == (1,2)`
   (при `gai.bounds = (0,0,10,10)`).
3. `'ZL'`: `compress2` над тем же `.gi`, префикс `{'Z','L'}` → image идентичен
   raw (побайтово).
4. `'ZL02'`: `{'Z','L','0','2'} + u32(raw_size) + zlib` → image идентичен raw.
5. `offset == 0` → `present == false`, без исключения.
6. Пустой кадр: GI bounds `right == left` → `present == false`;
   проверить, что `decode_gi` не вызывается (например, payload заведомо короче
   `0x40`, но bounds читаются из первых `0x40` — тест на отсутствие throw).
7. Битые кадры: `offset < 0x30`, `offset + size > blob_size`, `size == 0`,
   `size == 1` → `DecodeError`.
8. Битый `'ZL'`: мусор после маркера, обрезанный zlib, zlib-бомба > 64 MiB
   (собрать `compress2` над 65 MiB нулей) → `DecodeError`.
9. Лимиты: `frame_count > 4096`, `seq_count > 256`,
   `0x30 + frame_count*8 > size`, `block_rel` за таблицей,
   `source_frame >= frame_count` → `DecodeError`.
10. Sequence-getters: sequence `{(2,40),(0,30)}` → frame/delay; отсутствие
    таблицы → `count==1`, `frame(i)==i`, `delay==50`; пустая таблица
    (`seq_count==0`) → fallback; delay `0`/отрицательный → `max(1)`.
11. `gai_sample`: loop `true/false` на границах `0,39,40,69,70`; `done` для
    non-loop после 70; `loop=true` после 70 → кадр 0.

### 5.2 `tests/assets/gai_cache_tests.cpp`

Нужен временный пакет с GAI-записью. Чтобы не дублировать ~100 строк, вынести
`EntrySpec`/`make_custom_package`/`TempPackage` из
`tests/package_reader_tests.cpp:78-218` в
`tests/support/package_fixture.hpp` и подключить в обоих тестах. Если рефактор
нежелателен — скопировать минимальный `make_uncompressed_package(path, bytes)`.

Кейсы:

- повторный `frame(path, 1)` → `stats.frame_decodes == 1`, второй раз
  `stats.hits == 1`;
- `max_cached_frames = 2`, запросить 3 разных кадра (отпуская `shared_ptr`) →
  `evictions == 1`, `resident_frames == 2`;
- удерживаемый `shared_ptr` первого кадра не ломается после вытеснения
  (данные всё ещё читаемы);
- пустой кадр (`offset == 0`) → non-null `present == false`,
  `frame_decodes` не растёт;
- отсутствующий ассет → `catalog == nullptr`, `failures == 1`, второй вызов не
  добавляет `failures` и не читает пакет повторно;
- out-of-range frame → `frame == nullptr`, `failures++`;
- `flags != 0` (синтетический GAI) → `catalog == nullptr`, лог один раз;
- путь в другом регистре (`data/ab/expl0_f.gai`) → тот же ассет, без второго
  `assets_loaded`.

### 5.3 `tests/ui/sprite_blit_tests.cpp`

- alpha 0 → dst не меняется;
- alpha 255 → точное копирование BGRA;
- alpha 128 → ожидаемая формула по каналам;
- clip: отрицательные `dst_x/y`, выход за правый/нижний край — без записи за
  границы (ASan);
- scale вверх (2×2 → 4×4) и вниз (4×4 → 2×2) — ожидаемые nearest-пиксели;
- `mirror_x` — горизонтальное отражение;
- пустой `src`/`dst_w==0`/`dst_h==0` → no-op;
- `dst` не BGRA → no-op.

### 5.4 Smoke на реальном `DATA/arcade.pkg`

Гейт по `SRHD_GOG_ROOT` (как `gi_decoder_tests.cpp:424-431`):
`std::getenv("SRHD_GOG_ROOT")`, пропуск, если нет пакета.

Для `DATA/AB/EXPL0_F.GAI`:

- `read_file` → `parse_gai`: `frame_count == 35`,
  `bounds == (0,0,128,128)`, `sequence_offset == 0x148`,
  `sequence_size == 298`, `sequences.size() == 1`, 35 кадров, `delay == 50`;
- `decode_gai_frame(0)` → `present == false`;
- `decode_gai_frame(1)` → `present == true`, image `6×8`
  (`bounds = (63,73,69,81)`), `origin == (63,73)`;
- два декода кадра 1 детерминированы (пиксели равны);
- `decode_gai_frame(34)` → `present == true`.

Для `DATA/AB/EXPL0_S.GAI`:

- `frame_count == 35`, `bounds == (0,0,64,64)`, кадр 0 `present == false`.

Для `GaiFrameCache` на реальном пакете:

- `frame("DATA/AB/EXPL0_F.GAI", 1)` дважды → `frame_decodes == 1`,
  `hits == 1`;
- `catalog("data/ab/expl0_f.gai")` (нижний регистр) не создаёт второй ассет.

`2Ship1.gai` в A9b13 не декодировать; допускается только
`parse_gai` без кадров (201 кадр, `flags == 1`).

### 5.5 Приёмка

```sh
cmake -S port/cpp -B /tmp/srhd-a9b13-build
cmake --build /tmp/srhd-a9b13-build -j
ctest --test-dir /tmp/srhd-a9b13-build \
  -R "gai|blit|gi|assets|arcade" --output-on-failure

# реальный пакет:
SRHD_GOG_ROOT=/path/to/SpaceRangersHD \
  ctest --test-dir /tmp/srhd-a9b13-build -R "gai" --output-on-failure
```

ASan/UBSan:

```sh
cmake -S port/cpp -B /tmp/srhd-a9b13-asan \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build /tmp/srhd-a9b13-asan -j
ctest --test-dir /tmp/srhd-a9b13-asan -R "gai|blit" --output-on-failure
```

Критерии:

- все синтетические тесты зелёные; `-Wall -Wextra -Wpedantic` и ASan/UBSan
  чисто;
- реальный smoke (при `SRHD_GOG_ROOT`) даёт фактические цифры из §5.4;
- `EXPL0` кадр 0 не декодируется и не роняет срез; кадр 1 рисуется с
  правильным origin;
- при отсутствии `arcade.pkg`/`EXPL0_F`/кадра — один лог
  `gai: fallback ...` и расширяющийся прямоугольник, без исключения и без
  «серых квадратов»;
- кэш не декодирует все 35 кадров на старте: `frame_decodes` растёт примерно
  на 1 за 50 мс, `resident_frames` ограничен `max_cached_frames`;
- визуально (Vita3K/host): взрыв не «прыгает» при движении камеры (origin
  учтён), alpha без чёрных прямоугольников; после 1750 мс эффект исчезает и
  карта возвращается к `static_map`.

---

## 6. Порядок реализации

1. `gai_decoder.hpp/.cpp`: header/catalog/sequence/raw-кадр, пустой кадр,
   `decode_gai_frame`; синтетические тесты §5.1 (без `'ZL'`).
2. `inflate_gai` + `'ZL'`/`'ZL02'` тесты §5.1.3-4; лимит 64 MiB.
3. `gai_cache.hpp/.cpp`: ленивый `PackageReader`, blob, LRU на
   `shared_ptr`, stats; тесты §5.2.
4. `sprite_blit.hpp/.cpp`: alpha/clip/scale/mirror; тесты §5.3.
5. `srhd_vita_slice.cpp`: `ArcadeGaiRuntime`, spawn/tick, fallback, frame loop,
   CMake; визуальная проверка.
6. Реальный smoke §5.4 + приёмка §5.5; при возможности — короткий запуск
   Vita3K.

---

## 7. Открытые вопросы

1. **`'ZL'` формат.** В проверенных `DATA/AB/*.gai` маркера `'ZL'` нет.
   Подтвердить на реальном сжатом GAI (вне `DATA/AB`), снимает ли оригинал
   ровно 2 байта (`'ZL'`) или 8 (`'ZL02' + u32`). План поддерживает оба
   варианта, но нужен эталонный файл.
2. **Alpha convention.** `EXPL0_F` использует форматы 1/2/3; отдают ли они
   straight или premultiplied BGRA? Текущий `blit_sprite` — straight; при
   premultiplied формула должна быть `out = src + dst*(1-sa)`. Проверить
   визуально на кадре 1/10.
3. **Front/back.** A9b13 всегда берёт `EXPL0_F`. Нужен ли
   `is_before_sphere_horizon` (a9b12 §3.7) в этом срезе, или `_S` остаётся
   зарезервированным до A9b14?
4. **События эффектов.** `World` не отдаёт `ProjectileEnd`/смерть наружу;
   A9b13 спавнит взрыв на позиции игрока в загрузочном демо. Для боевых
   взрывов нужен `take_projectile_ends()`/событие смерти (a9b12 §3.6).
5. **Ключи/регистр.** `PackageReader` fold-ит ASCII, но кэш нормализует путь
   сам; подтвердить, что `DATA/AB/EXPL0_F.GAI` — единственный нужный путь, и
   что `Bm.Weapon.Expl` не отдельный файл.
6. **`read_range`.** Для `EXPL0` blob resident (≤2 MiB), range не нужен. Когда
   подключать `read_range`/стриминг для `2Ship1` (58.8 MiB) — отдельный срез.
7. **`sequence_count == 0` при существующей таблице.** Считать это
   «нет sequence» (fallback 1×frame_count) или ошибкой? План: fallback, но
   зафиксировать тестом.
8. **Масштабирование origin.** Для нецелого `scale` используется `lround`;
   нужен golden-тест на `EXPL0`/`HIT00` при `scale` 0.5/0.75, чтобы
   зафиксировать `round` vs `floor`.
