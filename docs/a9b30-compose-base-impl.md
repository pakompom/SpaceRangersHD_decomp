# A9b30 — compose: base `.gi` + reset — финальный план

Статус: только план (read-only). `port/cpp`, `source/`, тесты и другие
документы не менялись; создан только этот файл; коммитов нет. Основание:
`docs/a9b29-compose-base-plan.md`, `gai_compose.*`, `gai_decode.cpp`,
`gi_decoder.cpp`, `package_reader.*`, `srhd_vita_slice.cpp`.

Решения A9b30: canvas всегда по `gai.bounds`; base клипается по своему
origin, даже если его bounds больше/меньше GAI. `mainmenu.pkg` и
`SRHD_ARCADE_COMPOSE` — только opt-in; default-тир не меняется.

## 1. Base: загрузка и ключи

Новый helper в `gai_compose.hpp/.cpp`:

```cpp
bool decode_gi_base(const std::vector<std::uint8_t>& gi, const GaiFile& gai,
                    GaiFrameImage& out, int* format = nullptr);
```

- Проверить `gi.size() >= 0x18`; читать LE `i32` bounds из `0x08..0x14`.
  `right <= left` или `bottom <= top` → `false`, `out.present = false`.
- `out.image = srhd::assets::decode_gi(gi)`; исключения ловить → `false`.
- `origin = (gi.left - gai.left, gi.top - gai.top)`; канонический
  `gi.bounds == gai.bounds` даёт `(0,0)`. `format` — `i32` из `0x28`.
- Формат не ограничивать нулём: `decode_gi` уже поддерживает 0..6; format 0 —
  ожидаемый, остальное только логировать.

Выбор пары для `DATA/FormMain3/<stem>.gai` в `mainmenu.pkg`:

1. `<stem>.gi`;
2. если stem оканчивается на `A` — `<stem без A>.gi`;
3. если stem соответствует `(.*)A([0-9]+)$` — `<prefix><digits>.gi`.

Кандидаты нормализуют пробелы; проверка только через
`PackageReader::find_entry`, чтение — только после попадания. Так покрываются
`2Ship1.gai` → `2Ship1.gi`, `2ShipA1` → `2Ship1.gi`,
`AnimGaalShip01A`/`AnimGaalShip01 A` → `AnimGaalShip01.gi`.

- `asset_key = "mainmenu.pkg:" + <gai path>`.
- `base_key = "mainmenu.pkg:" + <gi path> + "#" + <entry.data_size>`;
  отсутствие записи/битый base → `base_key.clear()`, compose без base.
- `mainmenu.pkg` открывать только при `SRHD_ARCADE_COMPOSE` и
  `gai_requires_compose(file)`; отсутствие base не является исключением.

## 2. Reset и API

`GaiComposeState` дополнить:

```cpp
const GaiFile* file = nullptr;
std::string asset_key;
std::string base_key;
const GaiFrameImage* base = nullptr;
int sequence = -1;
int last_position = -1;
bool any_frame = false;
int decode_errors = 0;
```

`compose_gai_frame` расширить обратносовместимо: после `provider` добавить
`const GaiFrameImage* base = nullptr, const std::string& asset_key = {},
const std::string& base_key = {}`. Старые вызовы и тесты компилируются без
изменений. `GaiAnimClip` в compose не вводить: source frame уже берётся из
`file.sequences[sequence_index]`; слайс использует clip только для выбора
`last_position`.

Reset при любом из условий:

- `state.file != &file`, `asset_key`, `base_key` или `base` изменились;
- `sequence != sequence_index`;
- размер canvas не `W×H`, где `W=gai.right-gai.left`, `H=gai.bottom-gai.top`;
- первый вызов (`last_position < 0`) или `position < last_position`
  (назад/loop wrap).

Действия reset:

- переиспользовать canvas при совпадении размера/формата, иначе выделить;
  `pixels.fill(0)`; `any_frame = false`; `last_position = -1`;
- `decode_errors = 0` только при смене file/asset/base/sequence, не при
  backward/size;
- если `base && base->present` — ровно один `blit_over` в origin,
  `any_frame = true`; base в delta-цикл не входит.

Delta-цикл: `last_position + 1 .. position`. `source_frame < 0`, absent
(`data_offset == 0 || data_size == 0`) — пропустить; `source_frame` вне
каталога или `false` от provider — `decode_errors++`, canvas сохранить.
`position == last_position` — no-op. `last_position = position` ставить и для
пустого результата. `out = state.canvas`; вернуть `kReady` при `any_frame`,
иначе `kEmpty`.

`blit_over` — локальная static-функция: straight-alpha source-over,
`dst.a = sa + da*(1-sa)` (не принудительно 255), RGB по той же формуле; при
`out_a == 0` пиксель не менять. Это сохраняет прозрачный canvas и не
накапливает полупрозрачные патчи.

Следствия: `pos=0` с base и absent source 0 → `kReady`, `canvas == base`,
provider не зван; без base → `kEmpty`. Forward-проход и полная пересборка
`0..pos` дают побайтово одинаковый canvas.

## 3. Правки слайса

`port/cpp/tools/srhd_vita_slice.cpp`:

- Около текущего GAI-блока (`:2831`) оставить `EXPL0_F` без изменений;
  добавить `const bool compose_smoke = std::getenv("SRHD_ARCADE_COMPOSE") != nullptr;`.
- Только внутри `compose_smoke`: открыть `data_root + "/DATA/mainmenu.pkg"`,
  прочитать `DATA/FormMain3/2Ship2.gai` (и при наличии `2Ship1/3.gai`,
  `2GaalShip.gai`), вызвать `parse_gai`.
- Разрешить base по §1, вызвать `decode_gi_base`; при `present` собрать
  `GaiAnimClip` из `sequences[0]`, вызвать compose для `pos=1` и последней
  позиции, затем опционально `last -> 1 -> last` для проверки reset.
- `GaiFrameCache` использовать с полным ключом `<pkg>:<path>`; существующий
  вызов `EXPL0_F.GAI` перевести на `arcade.pkg:DATA/AB/EXPL0_F.GAI`.
- 700×700 canvas не блитить поверх `screen_bases[2]`: smoke пишет hash/размер;
  блит допустим только для маленького `EXPL0_F`.
- Любая ошибка пакета/записи/parse/decode/base → один `fallback`-лог и
  текущий маркер; исключения наружу не выходят. Без env `mainmenu.pkg` не
  открывается и поведение не меняется.

## 4. Логи

Один раз на ассет/base, без per-tick спама:

```
arcade compose: asset <asset_key> base <base_key|none> flags 1
arcade compose: base <base_key> format <n> bounds <l,t,r,b> origin <x>,<y> size <w>x<h>
arcade compose: reset reason <file|asset|base|seq|size|backward|initial>
arcade compose: pos <n> status <ready|empty|error> canvas <w>x<h> errors <n>
arcade compose: fallback <missing|parse|decode|bounds> <asset_key>
arcade compose: verify <asset_key> pos <n> hash <hex>
arcade compose: cache hits <n> misses <n> evict <n>
```

`pos`-лог — только при смене позиции/статуса/ошибок; cache stats — раз в
~60 тиков или в конце smoke.

## 5. Тесты

`tests/game/arcade/gai_compose_tests.cpp` (старые проверки сохранить):

1. Base-only + absent source 0: `pos=0` → `kReady`, все пиксели равны base,
   провайдер не вызван; без base → `kEmpty`, canvas прозрачный.
2. Ненулевой origin base и клиппинг base за границы canvas.
3. Reset по `file`, `asset_key`, `base_key`, `base`, `sequence`, размеру и
   backward; same pos — no-op; forward побайтово равен полной пересборке.
4. Alpha: полупрозрачный патч поверх base не ставит `dst.a=255`; прозрачный
   canvas и base смешиваются по source-over.
5. Absent в середине пропускается; битый патч даёт `decode_errors++` и
   сохраняет накопленный canvas; `Flags=1` включает compose.
6. `decode_gi_base`: минимальный format-0 `.gi` (фикстура из
   `gi_decoder_tests.cpp`) — размер/origin/format; пустые/инвертированные
   bounds, truncated и битый GI → `false` без исключений.

Host-smoke (skip без `SRHD_GOG_ROOT`):

- `mainmenu.pkg`: `DATA/FormMain3/2Ship1.gai` (Flags=1, 700×700, кадр 0
  absent), base `2Ship1.gi`; проверить bounds/origin/format.
- `2Ship2/3`, `2GaalShip.gai` и `AnimGaalShip01..03` — только если записи
  реально есть; `pos=1` и последняя позиция → `kReady`, hash forward ==
  rebuild; `2Gaal` — ожидаемый 662×643.
- Слайс/Vita3K: без env — старое поведение; с `SRHD_ARCADE_COMPOSE=1` —
  один `asset/base/verify` лог, без падения при отсутствии пакета.

Прогон:

```sh
cmake -S port/cpp -B /tmp/srhd-a9b30 && cmake --build /tmp/srhd-a9b30
ctest --test-dir /tmp/srhd-a9b30 -R 'arcade_gai|arcade_anim' --output-on-failure
```

Затем та же сборка с `-fsanitize=address,undefined` и Vita3K smoke с
`SRHD_ARCADE_COMPOSE=1`.

## 6. Открытые вопросы

1. Фактические имена в `mainmenu.pkg`: docs дают `2Ship1.gai` + `2Ship1.gi`,
   оригинал — `2ShipA1`; нужно подтвердить пары `2Ship1..3`,
   `2GaalShip`/`AnimGaalShipNN` через pkg-inspect.
2. Совпадают ли bounds base и GAI; если base больше — принято клипать по GAI
   canvas, но визуальную потерю надо проверить на реальном ассете.
3. У `2Ship1` и `2Ship3` общий base или отдельные `.gi`; есть ли `.gi` для
   всех `AnimGaalShipNN`.
4. `decode_errors`: считать ли `GaiFrameCache::get == false` для
   `present=false` ошибкой или отдельным счётчиком empty.
5. Нужен ли в A9b30 blit 700×700 в `screen_bases[2]` или достаточно
   hash/verify до подключения кораблей в `world`.
