# Бриф A2. Исследовать формат `.gi`

- **Тип работы:** read-only reverse engineering; затем handoff для decoder (B1).
- **Владелец:** asset-format агент.
- **Выход:** `docs/gi-format-analysis.md`.
- **Зависимости:** A1 (ref и источник данных), A6 (исходники okgf для форматов 1/2/3/5/6).
- **Не делать:** не сохранять распакованные ресурсы в репозитории, не реализовывать декодер до фиксации спецификации.

## Входы

- Release ref `origin/build-2025-10-13` (`730bdf6`); читать через `git show origin/build-2025-10-13:<path>` / `git grep ... origin/build-2025-10-13 -- source`.
- `$SRHD_GOG_ROOT/DATA/*.pkg` — только чтение. Настоящие `.gi` находятся внутри пакетов и во внутреннем индексе `CFG/CacheData.dat`; в Pascal `.pkg`-чтение не реализовано, единственный read-only доступ — C++ reader из A5.
- `port/cpp/third_party/okgf/` (после A6) — C-реимплементация `okgf.dll`; целевой DLL из GOG имеет SHA-256 `0ca91f482e1490bcf71da0672d1a72604a591f1b415dbc4c4f329f176eea5d55` (совпадает с хешем в README okgf).

## Что уже установлено

**Цепочка загрузки standalone `.gi`:**

```
LoadGiByPathIntoGraphBuf                  source/graphics/GI_GI.pas:37 (decl), :505 (body)
  TCGiEC.LoadFromConfigBuffer             source/resources/EC_CacheGI.pas:196-201
    AcquireDataFromConfig → OpenDataBuffer → TDataEC.ReadBufferByPath
    ApplyWideScreenLayoutFixups           source/resources/EC_CacheGI.pas:205-626  (может перекодировать буфер)
    TgiGR.LoadRawGiFromBuffer             source/graphics/GR_gi.pas:148-156
  Image.Image.DecodeToGraphBuf            source/graphics/GR_gi.pas:359-434  ← фактический pixel decode
```

**On-disk структуры (`source/graphics/GR_gi.pas`):**

- `TgiHeaderGR` (`:43-57`), packed, 0x40 байт: `Magic` `gi\0\0`@0x00 (записывается на `:569,605`, при чтении **не проверяется**), `Version` 1@0x04 (не читается), `Bounds: TRect`@0x08/0x0C/0x10/0x14, `RedMask`@0x18, `GreenMask`@0x1C, `BlueMask`@0x20, `AlphaMask`@0x24 (0 → 16-bit; `$FF000000` → 32-bit), `Format`@0x28 (0..6), `PlaneCount`@0x2C, `ClipRectCount`@0x30, `ClipRectTableOffset`@0x34, +0x38..0x3F не интерпретируются.
- `TgiPlaneGR` (`:58-64`), packed, 0x20 байт, таблица начинается сразу после header: `Data := Base + 0x40 + PlaneIndex*0x20` (`GetPlane`, `:211-214`). Поля: `DataOffset`@0x00 (от начало blob'а; 0 = plane absent), `DataSize`@0x04, `Bounds: TRect`@0x08..0x17, два dword @0x18/0x1C не разрешены.
- `TgiClipRectDiskGR` (`:65-71`), 8 байт: `Left:Word`@0, `Top:Word`@2, `Bottom:Word`@4, `Right:Word`@6 (именно такой порядок). Адрес `Data + ClipRectTableOffset + 1 + Index*8` (`:228`) — необъяснённый `+1` присутствует в обоих ref'ах.
- Запись заголовка/плейнов: `CreateFromGraphBuf` (`GR_gi.pas:533-590`) и `CreateFormat2FromGraphBuf` (`:594-620`) — авторитетный источник layout'а.

**Варианты `Header.Format`:**

| Format | Плейны |Payload | Декод |
|---|---|---|---|
| 0 | 0 | raw 16-bit (RGB565, `AlphaMask=0`) или raw 32-bit BGRA | Pascal `CopyMemory` + `OKGF_Convert565toBGRA` (`GR_gi.pas:362-377,441-463,472-486`) |
| 1 | 0 | TransBuf | `OKGR_TransBuf_Draw_RGBA` (`:384,491`) |
| 2 | 0,1,2 | TransBuf / TransAlphaBuf / AlphaBuf, композит 2→1→0 | `:386-399,493-504` |
| 3 | 0,1 | AlphaIndexed + alpha | `:400-410,505-513` |
| 4 | 0 (индексы), 1 (палитра) | 8-bit indices, pitch = width; палитра `TColorRGBA`, count = `DataSize div 4` | `ExpandPaletteToBgra` (`GR_Main.pas:4186-4203`) |
| 5 | 0 | F5-буфер, нужен предварительно аллоцированный dest | `OKGR_F5_DrawRGBA` (`:423,522`) |
| 6 | 0 | F6-буфер, то же | `OKGR_F6_DrawRGBA` (`:431,527`) |

Formats 1/2/3/5/6 полностью delegation в `okgf.dll`: в Pascal нет ни структур, ни RLE-описания, ни констант размеров. Импорты `GR_Main.pas:349-413,479-513,578-582`, обёртки `Ex_*` — `:1403-1456,2222-2241`.

**Сжатие:** standalone `.gi` **никогда** не decompression (всегда `LoadRawGiFromBuffer`); ZL02 — это уровень `.pkg`; `'ZL'`-фреймы (`ReadWordEC = $4C5A`) встречаются только в `.gai` (`EC_CacheGAI.pas:206,222,347`; `GR_gi.pas:160-178`; `EC_OKGF.pas:25`).

**Открытые вопросы из исходника:** +0x38..0x3F header; +0x18/+0x1C plane; clip-rect `+1`; `TGaiHeader` +0x00..0x07 и +0x24..0x2F в release ref; несоответствие struct declaration и accessor arithmetic для sequence table (`EC_CacheGAI.pas:236-287`); отсутствие валидации размеров и magic (`GR_gi.pas:84,91,93,97`); нюансы format 4 (16-bit palette cache создаётся только для `.gai`, `GR_gi.pas:235-251`); `TCGiEC.GetOrCreateSurface` использует неверный stride (`EC_CacheGI.pas:31,149`); `DecodeToGraphBuf` format 0 с alpha копирует `Width*4*Height`, игнорируя `Plane.Bounds` (`:375`).

**Разница release vs main:** `TgiHeaderGR`, `TgiPlaneGR`, `TgiClipRectDiskGR` байтово идентичны; `main` только документально добавляет поля `.gai`-заголовка (`Magic`, `Version`, `SequenceTableSize`) и исправляет struct declarations sequence table; логика декодирования и константы не менялись. Остальные 50 файлов `source/graphics` + `source/resources` отличаются аннотациями адресов, переименованиями и стилем, не семантикой формата.

## Шаги

1. Свери laying в таблице выше с исходниками release ref; выписать все точные `source`-ссылки.
2. С помощью C++ reader из A5 прочитать минимум два настоящих `.gi`-ресурса разных размеров из `$SRHD_GOG_ROOT/DATA/*.pkg` (например, `DATA/FormMain3/MicroText.gi` — 4 737 байт, и `DATA/FormMain3/2bg.gi` — 13 440 096 байт, многоблочный ZL02), не извлекая их на диск.
3. Проверить заголовки/плейны фактических файлов: magic, version, bounds, маски, format, plane count, смещения и размеры; зафиксировать, какие форматы реально встречаются.
4. По исходникам okgf (A6) описать layout/алгоритмы для форматов 1/2/3/5/6; при необходимости сверить с поведением оригинального `okgf.dll` на тех же ресурсах, не копируя DLL и не запуская игру.
5. Учесть `ApplyWideScreenLayoutFixups` и выбрать ресурс без in-memory перекодирования для вертикального среза C1.
6. Сформировать список безопасных тестовых свойств (границы заголовка, `DataOffset+DataSize <= blob size`, выравнивание pitch, палитра `DataSize % 4 == 0`, ожидаемые размеры) без committed fixtures.

## Команды проверки

```sh
git show origin/build-2025-10-13:source/graphics/GR_gi.pas
git grep -n "LoadGiByPathIntoGraphBuf\|LoadRawGiFromBuffer\|DecodeToGraphBuf" origin/build-2025-10-13 -- source
SRHD_GOG_ROOT="/mnt/c/Program Files (x86)/GOG Galaxy/Games/Space Rangers HD A War Apart"
# чтение записей только через srhd_pkg_inspect, без извлечения данных
```

## Критерии готовности

Документ содержит layout по смещениям/типам, ссылки на точные source units/functions, список неподдержанных вариантов, отображение форматов на функции okgf и набор безопасных тестовых свойств без копирования игровых данных.

## Ограничения и блокеры

- Не сохранять распакованные ресурсы в репозитории и не реализовывать собственный формат до фиксации спецификации.
- Форматы 1/2/3/5/6 невоспроизводимы из одного Pascal; зависимость от A6 (okgf) обязательна.
- `main` содержит дополнительные подсказки по `.gai`, но не является авторитетным ref.

## Handoff

Вернуть: таблицу форматов с исходными смещениями и ссылками, список реально встреченных форматов, карту «формат → функция okgf», рекомендованный ресурс для C1 и набор тестовых свойств для B1.
