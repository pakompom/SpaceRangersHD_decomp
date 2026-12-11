# A9b28 — ship-asset loader: финальный план

Статус: только план (read-only). `port/cpp`, `source/`, тесты и другие
документы не менялись; создан только этот файл; коммитов нет. Основание:
`docs/a9b27-ship-asset-decode-plan.md`, `package_reader.cpp`,
`gai.hpp`/`gai_cache.hpp`, `EC_CacheHSAI.pas`, `GI_RotateImage5.pas`,
`ab_Space.pas` (`SE.Ship.HS.1..5`).

## 1. Файлы и API

Новые:

- `include/srhd/game/arcade/hsai.hpp`
- `src/game/arcade/hsai_decode.cpp`
- `include/srhd/game/arcade/ship_asset_loader.hpp`
- `src/game/arcade/ship_asset_loader.cpp`
- `tests/game/arcade/hsai_tests.cpp`
- `tests/game/arcade/ship_asset_loader_tests.cpp`

CMake: оба `.cpp` в `srhd_game_arcade` (уже линкует `srhd_assets`/ZLIB),
тесты — `arcade_hsai_tests` и `arcade_ship_asset_loader_tests`.

```cpp
// hsai.hpp (namespace srhd::game::arcade)
struct HsaiHeader {
  std::uint32_t magic = 0;
  std::int32_t width = 0, height = 0, pitch_bytes = 0;
  std::uint32_t frame_count = 0, frame_stride = 0;
  std::uint32_t has_palette = 0, bits_per_pixel = 0;
  std::uint32_t red_mask = 0, green_mask = 0, blue_mask = 0, alpha_mask = 0;
  std::uint32_t palette_bytes = 0;
};
bool parse_hsai(const std::vector<std::uint8_t>& blob, HsaiHeader& out);
bool decode_hsai_frame(const std::vector<std::uint8_t>& blob,
                       const HsaiHeader& header, int index,
                       GaiFrameImage& out);
```

```cpp
// ship_asset_loader.hpp (namespace srhd::game::arcade)
struct ShipAssetOptions {
  bool allow_mainmenu = false;   // compose/opt-in; default не открывает пакет
  bool prefer_hsai = false;      // HS*.hai вместо FighterSwarm
  std::size_t max_blob_bytes = 32u * 1024u * 1024u;
};
enum class ShipAssetFormat { kGai, kHsai };
struct ShipAssetPlan {
  std::string asset_key;         // "<pkg>:<path>" или пусто
  bool requires_compose = false;
  int first_frame = 0;           // 1 для 2Ship*/2Gaal
};
struct ShipAssetInfo {
  ShipAssetFormat format = ShipAssetFormat::kGai;
  std::uint32_t frame_count = 0;
  std::uint32_t flags = 0;       // HSAI -> 0
  bool requires_compose = false;
  std::uint32_t width = 0, height = 0;
};
enum class ShipVisualRole { kPlayer, kEnemy, kRuins, kDead, kHit };
struct ShipAssetRequest {
  ShipVisualRole role = ShipVisualRole::kEnemy;
  bool back = false;
  std::uint32_t visual_index = 1;  // 1..5 для HS*
};
class ShipAssetLoader {
 public:
  explicit ShipAssetLoader(std::string data_root,
                           ShipAssetOptions options = {});
  bool frame(const std::string& asset_key, int index, GaiFrameImage& out);
  bool info(const std::string& asset_key, ShipAssetInfo& out);
  const GaiFile* gai_file(const std::string& asset_key);
  const HsaiHeader* hsai_header(const std::string& asset_key);
  GaiFrameCache::Loader frame_loader();  // [this](key,index,frame){...}
};
ShipAssetPlan select_ship_asset(const ShipAssetRequest&, const ShipAssetOptions&);
```

`ShipAssetRequest`: `role` (`kPlayer/kEnemy/kRuins/kDead/kHit`), `back`,
`visual_index` (1..5). Правила выбора — таблица §2.

## 2. Выбор пакета

| Роль/состояние | Default | Opt-in |
|---|---|---|
| player alive | `arcade.pkg:DATA/AB/W01_F.GAI` (back: `W01_S`) | `mainmenu.pkg:DATA/FormMain3/2Ship2.gai` |
| enemy/ruins alive | `ships.pkg:DATA/Ship/FighterSwarm.gai` | `ships.pkg:DATA/Ship/HS1..5.hai` либо `mainmenu.pkg:...2GaalShip.gai` |
| dead | `arcade.pkg:DATA/AB/EXPL0_F/S.GAI`, `kOnce` | — |
| hit | `arcade.pkg:DATA/AB/HIT00_F/S.GAI`, overlay | — |

- `ShipAssetLoader` держит `std::map<std::string, std::unique_ptr<PackageReader>>`;
  конструктор пакеты не открывает.
- `arcade.pkg` — первый default-ассет; `ships.pkg` — только `FighterSwarm`/`HS*`;
  `mainmenu.pkg` — только `allow_mainmenu` (иначе ключ `mainmenu.pkg:*` сразу
  `false`, пакет не читается).
- Нет пакета/записи → пакет/ассет помечается failed, один лог, `false`;
  повторные вызовы не перечитывают файл. Ошибка декода кадра не кэшируется.
- Только полные ключи; короткие имена (`W01_F.GAI`, `HS1.hai`) запрещены.
  Путь нормализуется: `\` → `/`, ASCII lower-case (PackageReader уже fold-ит
  регистр, ключ — канонический).

## 3. HSAI parse/decode

- `blob.size() >= 0x34`, magic `0x04210420`; `FrameCount > 0 && <= 4096`.
- `Width/Height > 0`, `PitchBytes >= Width`, `BitsPerPixel == 8`,
  `PaletteBytes >= 1024` (0/меньше → unsupported).
- `FrameStride >= PitchBytes*Height + PaletteBytes`; проверка
  `0x34 + FrameCount*FrameStride <= blob.size()` в `uint64`.
- Кадр `i`: `base = blob + 0x34 + i*FrameStride`; пиксели читать с pitch
  `Width` (не `PitchBytes`); палитра — `base + PitchBytes*Height` (первые 1024
  байта `TColorRGBA`).
- Выход `GaiFrameImage`: `width/height`, `stride_bytes = Width*4`, BGRA:
  `B=pal[idx*4+2], G=+1, R=+0, A=+3`; `origin_x/y = 0`, `present = true`.
- Ошибки (magic, truncated, index вне `FrameCount`, bpp, palette/stride) →
  `false`, `present=false`, без исключений наружу.
- GAI: `.gai` → `parse_gai` + `decode_gai_frame`; `.hai` → `parse_hsai` +
  `decode_hsai_frame`. Для `Flags != 0` loader всё равно отдаёт патчи, но
  `ShipAssetPlan.requires_compose=true`; прямой рендер запрещён.

## 4. Ключи кэша и бюджет

- `AssetKey = "<pkg>:<path>"` (lower-case), напр.
  `ships.pkg:data/ship/hs1.hai`.
- `FrameKey = AssetKey + "#" + index`; его формирует `GaiFrameCache`
  (`gai_cache.cpp:8-10`). `ClipKey = AssetKey + "#seq" + N` для GAI sequence;
  HSAI пока без clip (выбор кадра — открытый вопрос).
- Разные пакеты с одинаковым basename не алиасятся (ключ содержит пакет).
- Один `GaiFrameCache` на цикл аркады: `capacity=64`, `max_bytes=16 MiB`;
  `present=false` кэшируется (loader вернул `true`), `false`/decode-error — нет.
- HSAI `origin=(0,0)` позволяет переиспользовать `GaiFrameCache` без второго
  кэша; одинаковый asset у нескольких кораблей делит декодированные кадры.
- Blob ассета хранится в loader до конца цикла; `max_blob_bytes` превышен →
  failed + лог `blob-too-large` (следующий шаг — `read_range`, не в A9b28).

## 5. Срез: интеграция и логи

- В `srhd_vita_slice.cpp` один `ShipAssetLoader` + один `GaiFrameCache` после
  загрузки карты; `cache.set_loader(ship_loader.frame_loader())`.
- Per ship: `select_ship_asset(...)`; если `requires_compose` — не рисовать
  одиночный кадр (fallback/маркер), пока compose не готов; иначе
  `cache.get(plan.asset_key, frame, out)`.
- Логи ровно один раз на ключ, без per-frame спама:
  - `arcade ship asset: <key> fmt <gai|hsai> frames <n> size <w>x<h> flags <n> bytes <n>`
  - `arcade ship asset: fallback <role> <key> reason <missing|parse|decode|compose>`
  - `arcade ship asset: skip mainmenu (opt-in off)` (один раз на цикл)
  - `arcade ship decode: <key> frame <i> <w>x<h> present <0|1> us <n>`
  - `arcade ship cache: hits <n> misses <n> evict <n> bytes <n>` — раз в ~60 тиков
- При отсутствии пакета/ассета — текущие 5×5/4×4 маркеры и health bar, без
  исключений наружу. Default-тир `mainmenu.pkg` не открывает.

## 6. Тесты

- `arcade_hsai_tests` (синтетика): 2 кадра, палитра, корректные `stride/pitch`;
  frame 0/1 дают ожидаемые BGRA (R/B не перепутаны); битый magic, truncated,
  index вне диапазона, `PaletteBytes==0/<1024`, bpp≠8, малый `FrameStride` →
  `false`; повторный декод детерминирован.
- `arcade_ship_asset_loader_tests`: `.gai`/`.hai` dispatch; один asset у двух
  кораблей — один frames-ключ; одинаковый basename в `arcade.pkg`/`ships.pkg`
  не алиасится; `ClipKey != FrameKey`; `Flags=1` → `requires_compose`; loader
  не открывает `mainmenu.pkg` при `allow_mainmenu=false`.
- Кэш: hit/miss/evict для GAI и HSAI; `present=false` кэшируется, decode
  failure — нет; `max_bytes` не превышается.
- Host-smoke (skip без `SRHD_GOG_ROOT`): `ships.pkg` `HS1..5.hai` — header,
  `FrameCount>0`, bpp 8, палитра 1024, кадры 0/последний `present=true`;
  `FighterSwarm.gai` — 300 кадров, frame 0 present, детерминирован; `W01_F/S`
  — 7 кадров, `Flags=0`; `mainmenu.pkg` `2Ship2`/`2Gaal` — 201/200 кадров,
  `Flags=1`, frame 0 absent, `requires_compose=true`.
- Срез/Vita3K: без пакетов — маркеры без падения; default не открывает
  `mainmenu`; opt-in логирует ассет один раз; cache stats не растут бесконечно.
- Прогон:
  ```sh
  cmake -S port/cpp -B /tmp/srhd-a9b28 && cmake --build /tmp/srhd-a9b28
  ctest --test-dir /tmp/srhd-a9b28 \
        -R 'arcade_(hsai|ship|gai|anim|world)' --output-on-failure
  ```

## 7. Порядок

1. `hsai.hpp`/`hsai_decode.cpp` + синтетические тесты.
2. `ship_asset_loader` (пакеты, dispatch, ключи, failed-логи) + тесты.
3. CMake, срез, логи, fallback.
4. Host-smoke на `ships.pkg`/`arcade.pkg`, затем Vita3K.

## 8. Открытые вопросы

1. `Ship.HS.1..5` → `HS1..5.hai` или `HS0..5.hai`: что такое `HS0`, и где
   `Ruins.*`?
2. Семантика HSAI-кадров: одно состояние/ракурс или выбор по heading; нужна
   ли отдельная `ClipKey` для HSAI?
3. Размеры `HS*.hai` и тип хранения `mainmenu .gai` (raw/ZL02): хватает ли
   `read_file`/32 MiB или нужен `read_range`/стриминг?
4. Бюджет: 16 MiB общего `GaiFrameCache` достаточно для 5 HSAI + FighterSwarm
   на Vita, или нужен отдельный HSAI-кэш/пиннинг?
5. Приоритет после compose: HSAI `HS*` или `mainmenu 2Ship*`; когда включать
   opt-in по умолчанию?
