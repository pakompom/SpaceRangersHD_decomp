# A9b29 — ship-asset loader: финальный план

Статус: только план (read-only). `port/cpp`, `source/`, тесты и другие
документы не менялись; создан только этот файл; коммитов нет. Основание:
`docs/a9b27-ship-asset-decode-plan.md`, `docs/a9b28-ship-asset-loader-plan.md`,
`package_reader.cpp`, `EC_CacheHSAI.pas`, `GR_Main.pas`
(`ExpandPaletteToBgra`), `GI_RotateImage5.pas`, `ab_Space.pas`
(`Ship.HS.1..5`, `IncrementWrapped`), `ab_MainForm.pas`, `world.hpp`,
`gai.hpp`/`gai_decode.cpp`/`gai_cache.hpp`/`gai_compose.hpp`.

Решения A9b29: `Ship.HS.1..5` → `HS1..5.hai` (HS0 не используется);
HSAI-кадр — отдельное состояние/анимация, поворот по heading — вне loader'а;
default-тир без compose остаётся `W01`/`FighterSwarm`.

## 1. API

Новые файлы:

- `include/srhd/game/arcade/hsai.hpp`
- `src/game/arcade/hsai_decode.cpp`
- `include/srhd/game/arcade/ship_asset_loader.hpp`
- `src/game/arcade/ship_asset_loader.cpp`
- `tests/game/arcade/hsai_tests.cpp`
- `tests/game/arcade/ship_asset_loader_tests.cpp`

CMake: `hsai_decode.cpp` и `ship_asset_loader.cpp` — в `srhd_game_arcade`
(уже линкует `srhd_assets`/ZLIB); тесты — `arcade_hsai_tests` и
`arcade_ship_asset_loader_tests`.

```cpp
// hsai.hpp — namespace srhd::game::arcade
struct HsaiHeader {                  // packed, 0x34
  std::uint32_t magic = 0;           // 0x00 = 0x04210420
  std::int32_t width = 0;            // 0x04
  std::int32_t height = 0;           // 0x08
  std::int32_t pitch_bytes = 0;      // 0x0c
  std::uint32_t frame_count = 0;     // 0x10
  std::uint32_t frame_stride = 0;    // 0x14
  std::uint32_t has_palette = 0;     // 0x18
  std::uint32_t bits_per_pixel = 0;  // 0x1c
  std::uint32_t red_mask = 0;        // 0x20
  std::uint32_t green_mask = 0;      // 0x24
  std::uint32_t blue_mask = 0;       // 0x28
  std::uint32_t alpha_mask = 0;      // 0x2c
  std::uint32_t palette_bytes = 0;   // 0x30
};
bool parse_hsai(const std::vector<std::uint8_t>& blob, HsaiHeader& out);
bool decode_hsai_frame(const std::vector<std::uint8_t>& blob,
                       const HsaiHeader& header, int index,
                       GaiFrameImage& out);
```

```cpp
// ship_asset_loader.hpp — namespace srhd::game::arcade
enum class ShipAssetFormat { kGai, kHsai };
enum class ShipVisualRole { kPlayer, kEnemy, kRuins, kDead, kHit };
enum class ShipAssetPlayback { kLoop, kOnce, kOverlay };

struct ShipAssetOptions {
  bool allow_mainmenu = false;       // opt-in; иначе mainmenu.pkg не открывается
  bool prefer_hsai = false;          // enemy/ruins: HS<visual_index>.hai
  std::size_t max_blob_bytes = 32u * 1024u * 1024u;
  std::function<void(const std::string&)> log;  // может быть пустым
};

struct ShipAssetRequest {
  ShipVisualRole role = ShipVisualRole::kEnemy;
  bool back = false;
  std::uint32_t visual_index = 1;    // 1..5; clamp
};

struct ShipAssetPlan {
  std::string asset_key;             // "" = нет ассета
  ShipAssetFormat format = ShipAssetFormat::kGai;
  ShipAssetPlayback playback = ShipAssetPlayback::kLoop;
  bool requires_compose = false;
  int first_frame = 0;               // 1 для mainmenu 2Ship*/2Gaal
};

struct ShipAssetInfo {
  ShipAssetFormat format = ShipAssetFormat::kGai;
  std::uint32_t frame_count = 0;
  std::uint32_t flags = 0;           // HSAI -> 0
  bool requires_compose = false;
  std::uint32_t width = 0, height = 0;
  std::uint32_t blob_bytes = 0;
};

class ShipAssetLoader {
 public:
  explicit ShipAssetLoader(std::string data_root,
                           ShipAssetOptions options = {});
  bool frame(const std::string& asset_key, int index, GaiFrameImage& out);
  bool info(const std::string& asset_key, ShipAssetInfo& out);
  const std::vector<std::uint8_t>* blob(const std::string& asset_key);
  const GaiFile* gai_file(const std::string& asset_key);
  const HsaiHeader* hsai_header(const std::string& asset_key);
  GaiFrameCache::Loader frame_loader();  // [this](key,index,frame){...}
};

ShipAssetPlan select_ship_asset(const ShipAssetRequest& request,
                                const ShipAssetOptions& options);
```

`blob()` нужен compose для `Flags!=0`; `gai_file()`/`hsai_header()` — для
инспекции и тестов. Короткие имена (`HS1.hai`, `W01_F.GAI`) запрещены.
Ключ канонизируется: `<pkg>:<path>`, `\`→`/`, ASCII lower-case; например
`ships.pkg:data/ship/hs1.hai`.

## 2. Выбор пакета

| Роль/состояние | Default | Opt-in |
|---|---|---|
| player alive, front | `arcade.pkg:DATA/AB/W01_F.GAI` | `mainmenu.pkg:DATA/FormMain3/2Ship2.gai` |
| player alive, back | `arcade.pkg:DATA/AB/W01_S.GAI` | `2Ship2` (нет `_s`) |
| enemy/ruins alive | `ships.pkg:DATA/Ship/FighterSwarm.gai` | `ships.pkg:DATA/Ship/HS1..5.hai` |
| enemy/ruins, `allow_mainmenu` | — | `mainmenu.pkg:DATA/FormMain3/2GaalShip.gai` |
| dead | `arcade.pkg:DATA/AB/EXPL0_F/S.GAI`, `kOnce` | — |
| hit | `arcade.pkg:DATA/AB/HIT00_F/S.GAI`, `kOverlay` | — |

- `player`: `role=kPlayer`, `back` выбирает `W01_F/S`; `allow_mainmenu` +
  `!prefer_hsai` → `2Ship2`, `first_frame=1`, `requires_compose=true`.
- `enemy`/`ruins`: `prefer_hsai` → `HS<clamp(visual_index,1,5)>.hai`,
  `first_frame=0`; иначе `FighterSwarm`; `allow_mainmenu` без `prefer_hsai`
  → `2GaalShip`, `first_frame=1`, `requires_compose=true`.
- `dead`/`hit`: `back` → `_S`, иначе `_F`; `requires_compose=false`.
- `mainmenu.pkg` не открывается, если `allow_mainmenu=false`: ключ
  `mainmenu.pkg:*` сразу помечается failed, без чтения файла.
- Один ленивый `std::map<std::string, std::unique_ptr<PackageReader>>`;
  конструктор `ShipAssetLoader` IO не делает.

## 3. HSAI parse/decode

Проверки `parse_hsai`, по порядку, без исключений:

1. `blob.size() >= 0x34`.
2. `magic == 0x04210420`.
3. `width > 0 && height > 0`.
4. `pitch_bytes >= width`.
5. `frame_count > 0 && frame_count <= 4096`.
6. `bits_per_pixel == 8`.
7. `palette_bytes >= 1024`; `has_palette != 0`.
8. `frame_stride >= uint64(pitch_bytes) * height + palette_bytes`.
9. `uint64(0x34) + uint64(frame_count) * frame_stride <= blob.size()`.

Декод кадра `i` (`0 <= i < frame_count`):

```
base = blob + 0x34 + i * frame_stride
pal  = base + pitch_bytes * height          // 1024 байта TColorRGBA
src  = base + y * width                     // pitch источника = width
dst  = out.image.pixels + y * width * 4
B = pal[src[x]*4 + 2]; G = pal[src[x]*4 + 1];
R = pal[src[x]*4 + 0]; A = pal[src[x]*4 + 3];
```

Выход `GaiFrameImage`: `image.width=width`, `image.height=height`,
`image.stride_bytes=width*4`, `pixels=width*height*4`, `origin_x/y=0`,
`present=true`. Пустой/битый кадр → `present=false`, `true` только если
структура кадра валидна; ошибки заголовка/индекса → `false`,
`present=false`. Повторный декод детерминирован; исключения наружу не
выходят.

Диспатч loader'а: `.gai` → `parse_gai` + `decode_gai_frame`; `.hai` →
`parse_hsai` + `decode_hsai_frame`. Для GAI `requires_compose =
gai_requires_compose(file)` (`flags != 0`); HSAI → `false`.

## 4. Загрузка, ключи, бюджет

- `AssetKey = "<pkg>:<path>"`; `FrameKey = AssetKey + "#" + index`
  (формирует `GaiFrameCache`). `ClipKey = AssetKey + "#seq" + N` — только GAI;
  HSAI пока без clip.
- Один blob и один разобранный header/file на asset; повторные `info`/`frame`
  не перечитывают пакет. `max_blob_bytes` проверяется по
  `PackageEntry::data_size` до `read_file`; превышение → failed + лог
  `limit`, без аллокации.
- Нет пакета/записи, parse error, `read_file` throw → asset failed, один лог,
  `false`; повторные вызовы не ретраятся. Ошибка декода кадра не кэшируется;
  `present=false` при успешном loader'е кэшируется.
- Один `GaiFrameCache(64, 16 MiB)` на цикл аркады; одинаковые ключи у разных
  кораблей делят кадры. Blob живёт до конца цикла.
- Разные пакеты с одинаковым basename не алиасятся (пакет в ключе).

## 5. Срез: точки правки

`port/cpp/tools/srhd_vita_slice.cpp`:

1. `10-24`: подключить `srhd/game/arcade/ship_asset_loader.hpp`.
2. После `loop_world.spawn_demo(...)`/`step()` (`2574-2577`) создать:
   `ShipAssetLoader ship_loader(data_root, opts)` и
   `GaiFrameCache ship_cache(64, 16u*1024u*1024u)`;
   `opts.log = [](const std::string& s){ log_printf("%s", s.c_str()); };`
   `ship_cache.set_loader(ship_loader.frame_loader());`
3. Маркеры кораблей (`2619-2646`): заменить `fill_rect`-спрайт на:
   - `request.role = ship.is_player ? kPlayer : (ship.team == 2 ? kRuins : kEnemy)`;
   - `request.back = false` (поля ракурса в `Ship` нет);
   - `request.visual_index = 1 + (i % 5)` при индексированном цикле;
   - `plan = select_ship_asset(request, opts)`;
   - если `plan.requires_compose` или `plan.asset_key` пуст → текущий
     `5×5` маркер + health bar;
   - иначе `ship_cache.get(plan.asset_key, plan.first_frame, frame)`; при
     `frame.present` → `ui::blit_sprite(screen_bases[2], frame.image,
     mx - frame.image.width/2, my - frame.image.height/2, 1.0, 1.0)`,
     иначе fallback-маркер.
4. Debug-блок `2826-2892` заменить на smoke через `ship_loader`:
   `info("ships.pkg:DATA/Ship/FighterSwarm.gai")`, `info`/`frame` для
   `HS1..5`, `EXPL0_S`; в конце — `arcade ship cache: ...` из
   `ship_cache.stats()`.
5. `dead`/`hit` сейчас не рисуются в map-проходе; `EXPL0`/`HIT00` подключать
   при появлении рендера погибших/попаданий, не в маркерном цикле.
6. Поворот HSAI по heading (эквивалент `TRotateImage5GI`, 256 шагов) и
   масштаб/пивот из `CreateShipVisual` — следующий срез, не A9b29.

## 6. Логи

Ровно один раз на ключ/причину, без per-frame спама:

```
arcade ship asset: <key> fmt <gai|hsai> frames <n> size <w>x<h> flags <n> bytes <n>
arcade ship asset: fallback <role> <key> reason <missing|package|parse|decode|compose|limit>
arcade ship asset: skip mainmenu (opt-in off)
arcade ship decode: <key> frame <i> <w>x<h> present <0|1> us <n>   // первый декод ключа
arcade ship cache: hits <n> misses <n> evict <n> bytes <n>          // раз в ~60 тиков
```

`role` — `player|enemy|ruins|dead|hit`. `arcade ship decode` в runtime только
для первого кадра ассета; detail-декод — host-smoke. При отсутствии
пакета/ассета — маркеры и health bar, без исключений наружу.

## 7. Тесты

`arcade_hsai_tests` (синтетика):

- 2 кадра, `width=2`, `height=2`, `pitch_bytes=4`, палитра 1024, корректные
  offset/stride; кадры 0/1 дают ожидаемые BGRA (R/B не перепутаны),
  `present=true`, `origin=0,0`.
- ошибки: size `<0x34`, magic, `frame_count=0/4097`, `width/height<=0`,
  `pitch<width`, bpp≠8, `palette_bytes<1024`, малый `frame_stride`,
  truncated, index `<0`/`>= count` → `false`/`present=false`.
- повторный декод того же кадра детерминирован.

`arcade_ship_asset_loader_tests`:

- точный выбор по таблице §2: роли, `back`, `visual_index` clamp,
  `prefer_hsai`, `allow_mainmenu`, `first_frame`, `playback`,
  `requires_compose`.
- временный `.pkg` (фикстура по образцу `package_reader_tests.cpp`);
  проверить dispatch `.gai`/`.hai`, канонизацию ключа, разные пакеты с
  одинаковым basename, `max_blob_bytes`.
- lazy/failed: конструктор не читает пакет; отсутствующий пакет/запись —
  один лог и `false`, повтор без лога; `mainmenu.pkg` не читается при
  `allow_mainmenu=false`.
- кэш: hit/miss/evict; `present=false` кэшируется, decode failure — нет;
  `bytes <= 16 MiB`.

Host-smoke (skip без `SRHD_GOG_ROOT`):

- `ships.pkg:HS1..5.hai` — header, `frame_count>0`, bpp 8, палитра 1024,
  кадры 0/последний `present=true`; `FighterSwarm.gai` — 300 кадров,
  `flags=0`, кадр 0 present.
- `W01_F/S` — 7 кадров, `flags=0`; `mainmenu` `2Ship2`/`2Gaal` — 201/200
  кадров, `flags=1`, кадр 0 absent, `requires_compose=true`, прямой кадр не
  считать финальным рендером.
- Срез/Vita3K: без пакетов — маркеры без падения; default не открывает
  `mainmenu.pkg`; opt-in логирует ассет один раз; cache stats ограничены.

Прогон:

```sh
cmake -S port/cpp -B /tmp/srhd-a9b29 && cmake --build /tmp/srhd-a9b29
ctest --test-dir /tmp/srhd-a9b29 \
      -R 'arcade_(hsai|ship_asset|gai|anim|world)' --output-on-failure
```

## 8. Порядок и открытые вопросы

Порядок: `hsai` + тесты → `ship_asset_loader` (пакеты, selection, failed) +
тесты → CMake/срез/логи/fallback → host-smoke, затем Vita3K.

1. `HS*.hai` — одно состояние на кадр или анимация; нужен ли `ClipKey` и
   выбор кадра по heading после поворота?
2. Руины/`Ship.X.*`/`Ship.Keller.*`/`Ship.People.Ranger`: подтвердить
   graph key → `.hai`; сейчас default `FighterSwarm`.
3. `mainmenu.pkg` 47–59 МБ: достаточно ли `read_file`/32 MiB на Vita или
   обязателен `read_range` до включения compose-opt-in?
4. Масштаб и пивот HSAI: `VisualDiameter` 50–80 из `CreateShipVisual` vs
   текущий `collision_radius`; калибровать по `2Ship*`/`FighterSwarm`.
5. `back` для игрока: вычислять по камере/heading или оставить `false` до
   появления ракурса?
