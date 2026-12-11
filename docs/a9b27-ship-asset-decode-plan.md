# A9b27 — загрузка и декод ship-ассетов (HSAI/2Ship) — план

Статус: только план (read-only). `port/cpp`, `source/`, тесты и другие
документы не менялись; создан только этот файл; коммитов нет. Основание:
`docs/a9b24-ship-assets-plan.md`, `docs/a9b25-compose-pipeline-plan.md`,
`docs/a9b26-compose-code-plan.md`, `gai.hpp`/`gai_decode.cpp`/
`gai_cache.hpp`, `package_reader.hpp`, `EC_CacheHSAI.pas`.

Границы A9b27: декодеры и ленивая загрузка из пакетов + decode-smoke.
Полный рендер/анимация кораблей в world и включение `2Ship*` по умолчанию —
после compose и подтверждения key→asset.

## 1. Загрузка из пакетов

- `ships.pkg`: реальные корабли — HSAI `DATA/Ship/HS0..5.hai`; плюс
  `DATA/Ship/FighterSwarm.gai` (`Flags=0`, 300 кадров) как безопасный GAI.
- `mainmenu.pkg`: `DATA/FormMain3/2Ship1..3.gai` и `2GaalShip.gai` —
  `Flags=1`, только после compose; по умолчанию пакет не открывать.
- `arcade.pkg`: остаётся fallback (`W01_F/S`, `EXPL0`, `HIT00`).
- Один ленивый `PackageReader` на пакет; `ships.pkg` открывается только при
  выборе HSAI/FighterSwarm, `mainmenu.pkg` — только при opt-in. Short names
  запрещены.
- Загрузчик диспатчит по расширению: `.gai` → `parse_gai` +
  `decode_gai_frame`; `.hai` → `parse_hsai` + `decode_hsai_frame`.
  `PackageReader::read_file` пока единственный путь; `read_range` — только
  если размеры `HS*.hai`/`mainmenu .gai` этого потребуют.

### HSAI-декодер

- Новые `include/srhd/game/arcade/hsai.hpp` + `src/game/arcade/hsai_decode.cpp`
  в `srhd_game_arcade`; API повторяет GAI: `parse_hsai(blob, header)` и
  `decode_hsai_frame(blob, header, index, GaiFrameImage&)`.
- Заголовок `0x34`: magic `0x04210420`, `Width/Height/PitchBytes/FrameCount/
  FrameStride/HasPalette/BitsPerPixel/RGBA-masks/PaletteBytes`.
- Кадр `i`: `0x34 + i*FrameStride`; плоскость индексированная 8bpp, исходный
  pitch = `Width` (не `PitchBytes`, как `EC_CacheHSAI.pas`); палитра —
  `+ PitchBytes*Height`, 1024 байта `TColorRGBA`, конвертировать в BGRA.
- Ошибки (magic, truncated, index вне `FrameCount`, `PaletteBytes==0`,
  неподдерживаемый bpp) → `present=false`/`false`, без исключений наружу.
- HSAI отдаёт `GaiFrameImage` с `origin_x/y = 0`, чтобы переиспользовать
  `GaiFrameCache`.

## 2. Compose-требование

- `decode_gai_frame` валиден только для `Flags==0`. `Flags!=0`
  (`2Ship1..3`, `2GaalShip`) — слои/дельты поверх canvas: одиночный кадр не
  является финальным рендером.
- Guard `gai_requires_compose(file) = file.flags != 0`; такой ассет идёт
  только через `compose_gai_frame` (A9b25/A9b26) с base `.gi`.
- `2Ship*`/`2Gaal`: кадр 0 отсутствует → старт с позиции 1; нужен forward
  canvas и reset при loop/seek назад.
- До готовности compose `mainmenu.pkg` не грузить в default-тире; при
  отсутствии compose/base — `W01`/`FighterSwarm` или маркер.

## 3. Ключи кэша

- `AssetKey = "<pkg>:<path>"`, напр.
  `ships.pkg:DATA/Ship/HS0.hai`, `mainmenu.pkg:DATA/FormMain3/2Ship2.gai`.
- `ClipKey = AssetKey + "#seq" + N` — для GAI sequence.
- `FrameKey` в `GaiFrameCache` — `AssetKey` + `#` + source/index; разные
  пакеты с одинаковым basename не алиасятся.
- Один кэш на цикл аркады для GAI и HSAI; одинаковый asset у нескольких
  кораблей делит декодированные кадры, фазы анимации — по `start_tick`.
- `present=false` кэшируется; ошибки loader'а — нет (ретрай).

## 4. Decode smoke (host, skip без `SRHD_GOG_ROOT`)

- HSAI `ships.pkg:DATA/Ship/HS0..5.hai`: header parse, `FrameCount>0`,
  `Width/Height>0`, bpp 8, палитра 1024; кадры 0 и последний — `present=true`,
  размеры совпадают, повторный декод детерминирован.
- `ships.pkg:DATA/Ship/FighterSwarm.gai`: `Flags=0`, 300 кадров; кадр 0 —
  `present=true`; `W01_F/S` — 7 кадров, `Flags=0`.
- `mainmenu.pkg`: `2Ship2`/`2GaalShip` — 201/200 кадров, `Flags=1`,
  кадр 0 отсутствует, `gai_requires_compose==true`; прямой кадр не считать
  финальным рендером. Если compose уже есть — smoke canvas 700×700 / 662×643;
  иначе тест только каталога.
- `2Ship1/3` не должны проходить как одиночный кадр (ошибка/полный canvas →
  fallback).

## 5. Тесты

- Синтетический HSAI: 2 кадра, палитра, корректные offset/stride/pitch;
  битый magic, truncated, index вне диапазона, `PaletteBytes==0`,
  неподдерживаемый bpp → ошибка/`present=false`.
- Ключи: один asset у двух кораблей — один декод; одинаковое имя в разных
  пакетах не алиасится; `ClipKey != FrameKey`.
- Кэш: hit/miss/evict для HSAI и GAI; `present=false` кэшируется, ошибки —
  нет; бюджет не растёт без ограничений.
- Реальные пакеты (host-smoke) по §4; срез/Vita3K: без пакета — маркеры без
  падения, default не открывает `mainmenu.pkg`, opt-in логирует ассет один раз.
- Прогон:
  ```sh
  cmake -S port/cpp -B /tmp/srhd-a9b27 && cmake --build /tmp/srhd-a9b27
  ctest --test-dir /tmp/srhd-a9b27 -R 'arcade_(gai|ship|anim|world)' \
        --output-on-failure
  ```

## 6. Открытые вопросы

1. Маппинг `Ship.type_id`/hull → `HS0..5.hai`; где `Ruins.*` и нужен ли для
   них отдельный HSAI-путь?
2. Размеры `HS*.hai` и тип хранения `mainmenu .gai` (raw/ZL02): хватает ли
   `read_file` или нужен `read_range`/стриминг?
3. Семантика кадров HSAI: один кадр = одно состояние/ракурс, или номер кадра
   выбирается по heading? Палитра на кадр или общая?
4. Бюджет и владение кэшем: общий `GaiFrameCache` для GAI/HSAI или отдельный
   HSAI-кэш; сколько кадров пинить под корабли?
5. Когда включать `2Ship*`/`2Gaal` opt-in и что считать приоритетом: HSAI
   (`HS*`) или GAI `2Ship*` после compose?
