# A9b36 — аркада: opt-in compose + swap `2Ship*`

Статус: только план (read-only). `port/cpp`, тесты, другие документы и коммиты
не менялись; создан только этот файл. Основание:
`docs/a9b30-compose-base-impl.md`, `docs/a9b32-compose-base-status.md`,
`port/cpp/tools/srhd_vita_slice.cpp:2979-3008`, `docs/c2-performance-baseline.md:85`.

## 1. Семантика и plumbing

- Default (env нет / маркера нет): текущий путь `2GaalShip.gai`+`.gi` и его
  лог не меняются — это контракт `verify_vita_run.py`.
- `SRHD_ARCADE_COMPOSE=1` — opt-in: сначала пробуем `2Ship*`, при любой
  неудаче fallback на `2GaalShip`.
- Host: `std::getenv("SRHD_ARCADE_COMPOSE") == "1"`.
- Vita3K: env в гостевой процесс не проходит (c2): читать маркер
  `<data_root>/srhd-arcade-compose.txt` со значением `1`; отсутствие/`0` — off.
  (`data_root` = `SRHD_GOG_ROOT` или `ux0:data/srhd`.)
- Флаг читать один раз при старте до GAI-блока; маркер рядом с логом, не в
  VPK/Git.

## 2. Выбор ассета и base

- Кандидаты: `2Ship1..3.gai`, затем оригинальные `2ShipA1..3.gai`; проверка
  только через `PackageReader::find_entry`, не через исключения.
- Base-цепочка: `<stem>.gi`; если stem на `A` — без `A`; `(.*)A([0-9]+)$` →
  `<prefix><digits>.gi`.
- Compose только при `gai_requires_compose(file)`; если кандидат отсутствует,
  не парсится, не требует compose или base битый — следующий кандидат; в конце
  `2GaalShip`.
- `mainmenu.pkg` не открывать лишний раз: один reader на весь блок.

## 3. Кэш base

- Не кэшировать `GaiComposeBase` целиком: `origin` зависит от bounds GAI.
- Ключ `<pkg>:<gi path>#<entry.data_size>` → `{decoded image, gi bounds}`;
  `origin = (gi.left/gi.top) - (gai.left/gai.top)` вычислять при использовании.
- Кэш ограничить по count/bytes; miss/parse/decode/bounds → fallback, без
  исключений наружу. Общий base для `2Ship*` декодируется один раз.

## 4. Логи

- Default: ровно текущая строка
  `arcade compose base: required 1 base 661 x 642 canvas 661 x 642 status 0`;
  новых строк нет.
- Enabled: стандартная строка для выбранной пары + отдельный префикс:
  `arcade compose optin: asset <key> base <key|none>`,
  `arcade compose optin: fallback <missing|parse|decode|bounds> <key>`,
  `arcade compose optin: cache hits <n> misses <n>`,
  `arcade compose optin: verify <key> hash <hex>`.
- Один раз на ассет/base, без per-tick спама. Default-лог побайтно стабилен.

## 5. Verify

- `port/cpp/tools/verify_vita_run.py`: `EXPECTED_TAIL` не менять — default
  прогон обязан остаться зелёным.
- Opt-in строки в default tail не добавлять. Для enabled — отдельный
  режим/фильтр по префиксу `arcade compose optin:` (не обязательный CI).
- Учесть append-лог: прогоны сверять с чистого `srhd-slice.log`.

## 6. Тесты

- Unit (`arcade_gai_compose_tests` или новый resolver): порядок fallback
  `2Ship*` → `2GaalShip`; base-цепочка; ключ path+size+bounds; общий base при
  разных bounds даёт правильный origin; reset при смене base; битый base.
- Host-smoke (`SRHD_GOG_ROOT`, skip без него): реальные пары, `pos=1` и
  последняя позиция `kReady`, hash forward == rebuild; default-строка
  неизменна; opt-in выбирает `2Ship*`, при удалённом кандидате — `2GaalShip`.
- Vita3K: без маркера — старый `verify_vita_run.py` PASS; с маркером — новые
  `optin`-строки, падений нет; Release и ASan/UBSan.

## 7. Открытые вопросы

1. Реальные имена (`2Ship1..3` или `2ShipA1..3`) и общий ли `.gi` у `2Ship*`.
2. Opt-in только меняет ассет, или позже полностью гейтит открытие
   `mainmenu.pkg` (первоначальный замысел A9b30)?
3. Маркер: включать по наличию файла или строго по содержимому `1`?
4. Нужен ли enabled-прогон в обязательном CI или достаточно ручного smoke?
