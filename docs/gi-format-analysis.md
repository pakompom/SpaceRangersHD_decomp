# A2. Формат `.gi`: спецификация и handoff для B1/C1

Статус: read-only реверс, spec-only. Декодер не реализуется, распакованные игровые данные не сохраняются.

## 0. Метод и границы

- Авторитетный ref: `origin/build-2025-10-13` (`730bdf6`), чтение через `git show`/`git grep`. Все номера строк ниже — именно из этого ref'а.
- Реальные ресурсы: только чтение `$SRHD_GOG_ROOT/DATA/*.pkg`, где
  `SRHD_GOG_ROOT=/mnt/c/Program Files (x86)/GOG Galaxy/Games/Space Rangers HD A War Apart`.
- Чтение записей: собранный в `/tmp/srhd-a2-build` C++ reader A5 (`cmake -S port/cpp -B /tmp/srhd-a2-build && cmake --build /tmp/srhd-a2-build`).
  `srhd_pkg_inspect <pkg> <entry>` выдаёт размер и первые 16 байт; для разбора полей заголовка/плейнов/встроенных RLE-заголовков использована временная программа в `/tmp`, линкованная с `libsrhd_assets.a` через публичный `srhd::PackageReader`. Буферы декодируются только в памяти; на диск не сохранялись ни ресурсы, ни их части.
- `port/` и `source/` не изменялись. Карта okgf ниже проверена по зафиксированному каталогу `port/cpp/third_party/okgf/` (A6 завершён, commit `7f41bc64cc87a8d77afab69b5e7be91126390dd9`).

## 1. On-disk layout

Все поля little-endian, структуры `packed`. Базовый адрес blob'а `Data` — начало буфера `.gi` (не начало пакета). `TRect` — четыре `Integer` (Left, Top, Right, Bottom); `GetContentSize` считает `Right-Left`, `Bottom-Top`, т.е. Right/Bottom эксклюзивны (`source/graphics/GR_gi.pas:189-193`), тогда как clip-ветка `DrawToGraphBuf` делает `Right-1, Bottom-1` (`GR_gi.pas:285-286`).

### 1.1 `TgiHeaderGR` — 0x40 байт

Источник: `source/graphics/GR_gi.pas:43-57` (`TgiHeaderGR`), writer: `:533-590` (`TgiGR.CreateFromGraphBuf`) и `:594-620` (`TgiGR.CreateFormat2FromGraphBuf`).

| Смещение | Тип | Поле | Комментарий / источник |
|---|---|---|---|
| `0x00` | `array[0..3] of AnsiChar` | `Magic` | `'g','i',#0,#0`; пишется на `:569` и `:605`; при чтении **не проверяется** (`LoadRawGiBytes`, `:140-145`, `LoadRawGiFromBuffer`, `:148-156`) |
| `0x04` | `Integer` | `Version` | `1`; только запись (`:569`, `:605`), чтение не использует |
| `0x08` | `Integer` | `Bounds.Left` | `TRect` целиком `:08..0x14`; `:570`, `:606` |
| `0x0C` | `Integer` | `Bounds.Top` | |
| `0x10` | `Integer` | `Bounds.Right` | |
| `0x14` | `Integer` | `Bounds.Bottom` | |
| `0x18` | `Cardinal` | `RedMask` | `:579` (`$FF0000`) / `:585` (`$F800`) / `:608` (`$F800`) |
| `0x1C` | `Cardinal` | `GreenMask` | `:579` (`$FF00`) / `:585`,`:608` (`$7E0`) |
| `0x20` | `Cardinal` | `BlueMask` | `:579` (`$FF`) / `:585`,`:608` (`$1F`) |
| `0x24` | `Cardinal` | `AlphaMask` | `0` → 16-bit RGB565 payload; `$FF000000` → 32-bit BGRA (`GR_gi.pas:368-375`) |
| `0x28` | `Integer` | `Format` | `0..6`; чтение `GetFormat`, `:204-207`; ветвления `:258`, `:362`, `:378`, `:386`, `:400`, `:411`, `:418`, `:426` |
| `0x2C` | `Integer` | `PlaneCount` | `:571` (1), `:607` (3); таблица плейнов идёт сразу после заголовка |
| `0x30` | `Integer` | `ClipRectCount` | `GetClipRectCount`, `:218-221` |
| `0x34` | `Integer` | `ClipRectTableOffset` | используется только в `GetClipRect`, `:225-231` |
| `0x38..0x3F` | 8 байт | не интерпретируются | во всех 3522 проверенных ресурсах — нули |

### 1.2 `TgiPlaneGR` — 0x20 байт

Источник: `source/graphics/GR_gi.pas:58-64`; адрес `Data + 0x40 + PlaneIndex*0x20` — `TgiGR.GetPlane`, `:211-214`.

| Смещение | Тип | Поле | Комментарий |
|---|---|---|---|
| `0x00` | `Integer` | `DataOffset` | от начала blob'а; `0` = plane absent (пропускается всеми декодерами) |
| `0x04` | `Integer` | `DataSize` | размер payload'а плейна |
| `0x08..0x17` | `TRect` | `Bounds` | координаты в системе координат header'а; смещение при отрисовке — `(Plane.Bounds.Left-Header.Bounds.Left)*Bpp + (Plane.Bounds.Top-Header.Bounds.Top)*Pitch` (`:384`, `:491`) |
| `0x18`, `0x1C` | 2 × `Cardinal` | не интерпретируются | во всех проверенных плейнах — нули |

Writer-доказательства: `CreateFromGraphBuf:573-575` (`DataOffset = 0x40+0x20`), `CreateFormat2FromGraphBuf:609-619` (три последовательных plane c `Offset += DataSize`).

### 1.3 `TgiClipRectDiskGR` — 8 байт

Источник: `source/graphics/GR_gi.pas:65-71`, чтение `GetClipRect:225-231`.

| Смещение | Тип | Поле |
|---|---|---|
| `0x00` | `Word` | `Left` |
| `0x02` | `Word` | `Top` |
| `0x04` | `Word` | `Bottom` — **до** `Right`, не наоборот |
| `0x06` | `Word` | `Right` |

Адрес в original: `Data + Header.ClipRectTableOffset + 1 + Index*8` (`:228`). Необъяснённый `+1` присутствует и здесь, и в других ref'ах. `DecodeToGraphBuf`/`DecodeToPixels` clip-rect таблицу **не используют вообще** — только accessor; во всех 3522 проверенных `.gi` `ClipRectCount=0`, `ClipRectTableOffset=0`, поэтому `+1` эмпирически не валидирован.

### 1.4 Цепочка загрузки (точные ссылки)

```
DATA/*.pkg → decoded buffer (уровень .pkg, ZL02; не часть .gi)
  LoadGiByPathIntoGraphBuf            source/graphics/GI_GI.pas:504-518 (decl :37)
    TCGiEC.LoadFromConfigBuffer       source/resources/EC_CacheGI.pas:196-201
      ApplyWideScreenLayoutFixups     source/resources/EC_CacheGI.pas:205-626 (может перезаписать буфер)
      TgiGR.LoadRawGiFromBuffer       source/graphics/GR_gi.pas:148-156
    Image.Image.DecodeToGraphBuf      source/graphics/GI_GI.pas:513
      TgiGR.DecodeToGraphBuf          source/graphics/GR_gi.pas:359-434
      TgiGR.DecodeToPixels            source/graphics/GR_gi.pas:469-529
  DrawToGraphBuf (другой путь, 16-bit) source/graphics/GR_gi.pas:255-355
  DecodeRawRegion (только format 0)   source/graphics/GR_gi.pas:438-465
```

`LoadCompressedGiBytes` (`GR_gi.pas:160-179`) использует zlib (`OKGF_ZLib_UnCompress`), но в standalone-цепочке не вызывается: `.gi` внутри пакета уже декодирован. `'ZL'`-кадры — уровень `.gai` (`EC_CacheGAI.pas:206,222,347`, `EC_OKGF.pas:25`), не `.gi`.

## 2. Таблица форматов

| Fmt | Плейны (что читает код) | Payload | Декод (Pascal) | okgf | В реальных `.gi` |
|---|---|---|---|---|---|
| 0 | 0 (иногда absent) | raw `Width*Height*2` RGB565 (`AlphaMask=0`) или `Width*Height*4` BGRA (`AlphaMask=$FF000000`) | `CopyMemory`/`Ex_OKGF_Convert565toBGRA` — `GR_gi.pas:362-377`, `:441-463`, `:472-486`; region: `:448-460` | `OKGF_Convert565toBGRA`, import `GR_Main.pas:228` | да, 473 ресурса |
| 1 | 0 | один RLE-плейн (TransBuf) | `Ex_OKGR_TransBuf_Draw_RGBA` — `GR_gi.pas:384`, `:491` | `OKGR_TransBuf_Draw_RGBA` | да, 8 ресурсов |
| 2 | 0 (необязательный), 1, 2 | TransBuf / TransAlphaBuf / AlphaBuf; композит **2 → 1 → 0** | `GR_gi.pas:386-399`, `:493-504`; writer `:594-620` | `AlphaBuf_Draw_RGBA`, `TransAlphaBuf_Draw_RGBA`, `TransBuf_Draw_RGBA` | да, 3018 ресурсов |
| 3 | 0, 1 | AlphaIndexed + alpha-палитра | `GR_gi.pas:400-410`, `:505-513` | `AlphaIndexed_Draw_RGBA`, `AlphaIndexed_AlphaDraw_RGBA` | да, 23 ресурса |
| 4 | 0 (индексы), 1 (палитра) | 8-bit indices, pitch = `Width`; палитра `TColorRGBA`, count = `DataSize div 4` | `ExpandPaletteToBgra` — `GR_Main.pas:4187-4203`, вызовы `GR_gi.pas:416`, `:517`; in-place cache `GR_gi.pas:235-251` | — (чистый Pascal) | **не найден** в `.gi` |
| 5 | 0 | F5 delta-поток, нужен заранее аллоцированный dest | `Ex_OKGR_F5_DrawRGBA` — `GR_gi.pas:423`, `:522`; проверка размера dest `:420` | `OKGR_F5_DrawRGBA` | **не найден** |
| 6 | 0 | F6 delta-поток, то же | `Ex_OKGR_F6_DrawRGBA` — `GR_gi.pas:431`, `:527`; проверка `:428` | `OKGR_F6_DrawRGBA` | **не найден** |

Дополнительно:

- `DrawToGraphBuf` для format 0 (`GR_gi.pas:259-274`) ожидает точную комбинацию масок `$FF0000/$FF00/$FF/$FF000000` для 16-bit alpha-пути; иначе идёт `CopyBuffer16Clipped`. Для format 5/6 он рисует в `GraphBuf` по `(X,Y)` без проверки размера (`GR_gi.pas:344-353`).
- Format 0 с `AlphaMask<>0` копирует `Width*4*Height` сплошным блоком, игнорируя `Plane.Bounds` (`GR_gi.pas:375`; в `DecodeToPixels` — `PitchBytes*Height`, `:484`).
- Format 4: `ExpandPaletteToBgra` читает `Source[X]` как индекс, `Palette` — `TColorRGBA` (`R,G,B,A` по 1 байту, `source/graphics/GR_GraphBuf.pas:40-44`). `BuildPalettedFormat4ColorCache` (`GR_gi.pas:235-251`) перезаписывает палитру in-place, упаковывая 4 байта → 2 байта RGB565; работает только при `not HardwareRenderingEnabled` и `Format=4`.
- Writer-нюанс: `CreateFromGraphBuf` (`GR_gi.pas:563-589`) для `StorageMode=0` ставит 32-bit маски, но allocates/copies `Width*Height*2`; для `StorageMode=2` выделяет 4 байта/пиксель, но ветка `case 2` не записывает payload. `Format` при этом остаётся 0 (FillChar на `:568`). См. open questions.

## 3. Проверка на реальных ресурсах

### 3.1 Два основных среза (обязательная проверка)

| Ресурс из `DATA/mainmenu.pkg` | Декодированный размер | Header |
|---|---|---|
| `DATA/FormMain3/MicroText.gi` | **4 737** байт (`0x1281`) | `67 69 00 00`, `Version=1`, Bounds `(0,0,40,704)`, masks `f800/7e0/1f/0`, `Format=2`, `PlaneCount=3`, `ClipRectCount=0`, `ClipRectTableOffset=0`, `+0x38..0x3F = 0` |
| `DATA/FormMain3/2bg.gi` | **13 440 096** байт | `67 69 00 00`, `Version=1`, Bounds `(0,0,4200,1600)`, masks `f800/7e0/1f/0`, `Format=0`, `PlaneCount=1`, `ClipRectCount=0`, `ClipRectTableOffset=0`, `+0x38..0x3F = 0` |

`MicroText.gi` plane table:

| Plane | DataOffset | DataSize | Bounds | Встроенный `OkgfRleHeader` |
|---|---|---|---|---|
| 0 | `0` (absent) | `0` | `(0,0,0,0)` | — |
| 1 | `160` (`0xA0` = `0x40+0x20`) | `2 579` | `(0,0,40,704)` | `stream_bytes=2 563`, `w=40`, `h=704`, `format_info=0` |
| 2 | `2 739` | `1 998` | `(0,0,40,704)` | `stream_bytes=1 982`, `w=40`, `h=704`, `format_info=0` |

Плейн 1 заканчивается на `2739` = началу plane2; plane2 заканчивается на `4737` = размеру blob'а. `stream_bytes = DataSize-16` для обоих плейнов; `w/h` совпадают с размером `Plane.Bounds`. Это прямое подтверждение структуры `OkgfRleHeader` из A6 на реальном ресурсе.

`2bg.gi` plane table: plane 0 `DataOffset=96` (`0x40+0x20`), `DataSize=13 440 000`, Bounds `(0,0,4200,1600)`, tail `0/0`. Ровно `4200*1600*2 = 13 440 000`, `96 + 13 440 000 = 13 440 096` — полное совпадение с ожидаемым raw RGB565 payload'ом для `Format=0, AlphaMask=0`. `+0x18/+0x1C` плейна — нули.

### 3.2 Более широкая выборка

Просканированы все `.gi`-записи всех `DATA/*.pkg` (3522 ресурса; только in-memory разбор заголовков и таблиц):

| Пакет | `.gi` | Форматы |
|---|---|---|
| `mainmenu.pkg` | 16 | 0:8, 2:8 |
| `common.pkg` | 684 | 0:183, 1:1, 2:493, 3:7 |
| `forms.pkg` | 1819 | 0:205, 1:7, 2:1601, 3:6 |
| `items.pkg` | 723 | 2:723 |
| `locations.pkg` | 87 | 0:51, 2:28, 3:8 |
| `background.pkg` | 30 | 0:26, 2:4 |
| `english.pkg` / `russian.pkg` | 33 / 33 | 2:32/33, 3:1/0 |
| `ships.pkg` | 84 | 2:83, 3:1 |
| `arcade.pkg` / `WSE.pkg` | 10 / 3 | 2 |
| **Итого** | **3522** | **0:473, 1:8, 2:3018, 3:23** |

Инварианты выборки: `magic=67690000` и `Version=1` у всех 3522; `ClipRectCount=0` у всех; `+0x38..0x3F=0` у всех; `plane+0x18/+0x1C=0` у всех 9581 плейнов; маски только два набора: `f800/7e0/1f/0` (3455) и `ff0000/ff00/ff/ff000000` (67); выходов за границы blob'а (`DataOffset+DataSize > size`) нет; 14 плейнов имеют `DataOffset=0` (12 × plane 0 в format 2, по 2 × plane 1/2 в format 3).

Конкретные примеры дополнительных форматов:

- Format 1: `DATA/SI/2ld.gi` (`common.pkg`, 2 348 байт): Bounds `(0,1,11,99)`, plane 0 `off=96 size=2252`, RLE `stream=2236, w=11, h=98`.
- Format 1: `DATA/FormAchievements/BG_03.gi` (`forms.pkg`, 220 102 байт): Bounds `(0,0,831,135)`, plane 0 `off=96 size=220006`, RLE `w=830, h=132`.
- Format 3: `DATA/PanelSpace2/2RadarA.gi` (`common.pkg`, 23 273 байт): Bounds `(864,11,1013,160)`, plane 0 `off=128 size=465`, RLE `stream=447, w=149, h=149, info=1` (палитра `1*2=2` байта: `465-16-447=2`); plane 1 `off=593 size=22680`, RLE `stream=22648, w=149, h=149, info=4` (палитра `4*4=16` байт: `22680-16-22648=16`). Классическая структура format 3 подтверждена.
- Format 0 с 32-bit масками: `DATA/FormMain3/2GaalShip.gi` (1 697 544 байт), Bounds `(26,0,687,642)`, plane `off=96 size=1697448 = 661*642*4`.
- Format 2 с подмножествами: `DATA/FormMain3/2Planet.gi` (399 178 байт): header Bounds `(0,121,559,768)`, а plane 0 Bounds `(0,442,525,768)` и RLE `w=525,h=326`; plane 1/2 Bounds `(0,160,553,768)`, RLE `w=553,h=608`. Т.е. `Plane.Bounds` может быть подмножеством header bounds — это норма.

Форматы 4/5/6 в `.gi` не встречены; их описание ниже — source/okgf-only.

## 4. Карта «формат → okgf → исходный файл» (A6)

Каталог `port/cpp/third_party/okgf/` появился во время работы над A2. Карта ниже сверена с реальными файлами; хеш целевой DLL из `port/cpp/third_party/okgf/README.md:9` совпадает с брифом: `0ca91f482e1490bcf71da0672d1a72604a591f1b415dbc4c4f329f176eea5d55`.

| Формат / плейн | Вызов в Pascal (`GR_gi.pas`) | Импорт / обёртка (`GR_Main.pas`) | Функция в vendor okgf | Файл vendor | Payload |
|---|---|---|---|---|---|
| 1, plane 0 | `:384`, `:491` | import `:361`; `Ex_` `:1447-1456` | `OKGR_TransBuf_Draw_RGBA` | `src/rle.c:360` (ядро `draw` `:290-313`) | RLE, RGB565-литералы (2 байта/пиксель) → BGRA, alpha=255 |
| 2, plane 0 | `:398`, `:502` | import `:361`; wrapper `:1447-1456` | `OKGR_TransBuf_Draw_RGBA` | `src/rle.c:360` | то же; рисуется последним (поверх) |
| 2, plane 1 | `:395`, `:500` | import `:352`; wrapper `:1414-1423` | `OKGR_TransAlphaBuf_Draw_RGBA` | `src/rle.c:363` | premultiplied RGB565 WORD; депремультипликация на `d[3]` (`rle.c:273-278`) |
| 2, plane 2 | `:392`, `:497` | import `:349`; wrapper `:1403-1412` | `OKGR_AlphaBuf_Draw_RGBA` | `src/rle.c:365` | 1 байт inverse-alpha на пиксель; `alpha=252-4*a` (`rle.c:258-260`); рисуется первым |
| 2 (writer) | `:598-600`, `:610-618` | — | `OKGR_TransBuf_BuildFromRGBA_16`, `OKGR_TransAlphaBuf_BuildFromRGBA_16`, `OKGR_AlphaBuf_BuildFromRGBA` | `src/rle.c:99-109` (ядро `build` `:19-94`) | собирает три плейна в порядке 0/1/2 |
| 3, plane 0 | `:406`, `:509` | import `:355`; wrapper `:1425-1434` | `OKGR_AlphaIndexed_Draw_RGBA` | `src/indexed.c:191` (ядро `draw` `:98-183`) | RLE-индексы (1 байт) + палитра RGB565 WORD; `count = header[12] or 256` |
| 3, plane 1 | `:409`, `:512` | import `:358`; wrapper `:1436-1445` | `OKGR_AlphaIndexed_AlphaDraw_RGBA` | `src/indexed.c:200` | палитра из `OkgfIndexedAlphaEntry` (premult RGB565 WORD + inverse alpha WORD, 4 байта/entry), затем команды |
| 5 | `:423`, `:522` | import `:578`; wrapper `:2222-2231` | `OKGR_F5_DrawRGBA` | `src/delta.c:16-56` | `OkgfF5Header` 16 байт + row-index таблица + commands; меняет готовый BGRA |
| 6 | `:431`, `:527` | import `:581`; wrapper `:2233-2241` | `OKGR_F6_DrawRGBA` | `src/delta.c:83-123` | `OkgfF6Header` 4 байта + битовый поток сегментов; меняет готовый BGRA |

Структуры и конвенции vendor:

- `OkgfRleHeader` (`include/okgf.h:152-155`, 16 байт): `int32 stream_bytes, width, height; uint32 format_info`. Команды начинаются на `header+16` (`src/rle.c:292`). `stream_bytes` — длина команд, **без** 16-байтового заголовка (и, для format 3, без палитры: `include/okgf.h:470-474`, `src/indexed.c:102-106`).
- Команды RLE (`src/rle.c:296-312`, `src/indexed.c:136-152`): `0` — перевод строки (`offset += pitch - width*bpp`), `128` — пустая строка, `<128` — пропуск `n` пикселей, `>=128` — `n=command&127` литералов. Литералы кодируются 2 байтами (RGB565) для `TransBuf`, 1 байтом для `TransAlphaBuf`/`AlphaBuf`, 1 байтом-индексом для format 3.
- Format 3 палитра: `count = header[12]` (0 → 256), `commands = header+16 + (premultiplied?4:2)*count` (`src/indexed.c:102-106`); записи `OkgfIndexedAlphaEntry` описаны в `include/okgf.h:475-478`.
- F5 (`include/okgf.h:502-507`): `row_index_count@8`, `channel_precision[2]@12`; поток начинается с `header+16+4*row_index_count` (`src/delta.c:18`). F6 (`include/okgf.h:508-511`): `channel_precision[2]@0`, `segment_count@2`; биты читаются LSB-first (`src/delta.c:63-81`). Оба потока меняют уже существующий BGRA, не клипуются и требуют достаточно памяти (`include/okgf.h:499-501`).
- Варианты `*_5658`, `*_5558`, `_15` из `include/okgf.h:559-576` — SR1/RGB555-пути; в SRHD `.gi` не маппируются.
- `OKGF_ReadStart_Buf`/`OKGF_ReadStartPal_Buf` (`GR_Main.pas:331-341`) — отдельный контейнер общих изображений (`oikIndexedBmp`), **не** `.gi format 4`; не путать.

## 5. Wide-screen fixups и рекомендация для C1

`TCGiEC.LoadFromConfigBuffer` (`EC_CacheGI.pas:196-201`) перед `LoadRawGiFromBuffer` вызывает `ApplyWideScreenLayoutFixups` (`:205-626`), который может заменить буфер через:

- `RenderGiBufferToGraphBuf` (`:217-225`) → `DecodeToGraphBuf`;
- `StoreGraphBufAsRawGiBuffer` (`:228-236`) → `CreateFromGraphBuf` (format 0, 16-bit);
- `StoreGraphBufAsGiBuffer` (`:239-247`) → `CreateFormat2FromGraphBuf` (format 2, 3 plane).

Явные ключи перекодирования: `Bm.PanelMain2.<suffix>BG` (`:264`), `Bm.FormMain2.2AnimMain` (`:280`), `Bm.FormGov2.<suffix>TWin/TWinB` (`:302`,`:324`), `Bm.FormInfo3.<suffix>BG` (`:341`), `Bm.FormShop2.2bg/2Fei/2Gaal/2Peleng/2People` (`:359`,`:388-390`), `Bm.FormOptions2.<suffix>Left/Right` (`:411-413`), `Bm.FormGameSet2.<suffix>Footer` (`:433`), `Bm.FormIntro2.PanelTop/PanelBottom`, `Bm.FormEnd2.PanelTop/PanelBottom` (`:453`,`:469`,`:487`), `Bm.FormPQuest2.2Panel` (`:503`), `Bm.FormRuins...` (`:547-549`,`:580-594`), `Bm.PlanetBG` (`:595-605`) и др. `GiResourceSuffix` всегда `'2'` (`GR_Main.pas:4478`).

**Важно:** fallback `:560-625` выполняется для всех остальных ключей; он делает `RescaleRGBA_HW(GameScreenWidth, GameScreenHeight, ...)` и перезаписывает буфер, если размеры изменились (`:616-621`). `Exit` без перезаписи есть только для `Bm.FormLoad2.Shutter` (`:606`). Поэтому в C1 нужно читать **on-disk байты напрямую** через `srhd::PackageReader` и передавать их в `TgiGR.LoadRawGiFromBuffer` (`GR_gi.pas:148-156`), минуя `TCGiEC`. `MicroText.gi` и `FormMain3/2bg.gi` не входят в явный список fixup-ключей, но при загрузке через кеш всё равно попадают в fallback — как evidence-ресурсы для specifications они безопасны, как runtime-эталон без перекодирования — нет. `2bg.gi` дополнительно содержит `'bg'` в имени, поэтому fallback ещё и включает соответствующие ветви-префиксы (`FindTextOffsetW(...,'bg')>0`, `:592-593`) при использовании ключа вида `Bm.FormMain3.2bg`.

## 6. Неподдержанные варианты и отсутствие валидации

- `Format` вне `0..6`: ни одна ветвь `DecodeToGraphBuf`/`DecodeToPixels`/`DrawToGraphBuf` не срабатывает; ошибки нет, получается пустой/неинициализированный dest.
- `Format 5/6`: декод в свежеаллоцированный `GraphBuf` неподдерживается — нужен заранее существующий буфер достаточного размера (`GR_gi.pas:418-432`); `DecodeToPixels` и `DrawToGraphBuf` вообще не проверяют размер.
- `Format 4`: нет ни одного реального `.gi`-образца; palette cache (`GR_gi.pas:235-251`) меняет `Data` даже при `UsesExternalData=True`; `PrepareRawGiColorCache` (`:624-631`) передаёт `ByteCount=1` — явно подозрительно.
- `ClipRectCount>0`: эмпирически не наблюдалось; accessor не проверяет индекс и смещение, а decoder таблицу не читает — набор clip-rect не влияет на декодирование.
- `DataOffset=0` для обязательного плейна (format 1/5/6) молча пропускается; `GetPlane` не проверяет `PlaneIndex` (`:211-214`), `GetClipRect` не проверяет `RectIndex` (`:225-231`).
- Нет проверки `magic`/`version`/размеров: `LoadRawGiBytes` (`:140-145`), `LoadRawGiFromBuffer` (`:148-156`), accessors `:84,91,93,97` в объявлениях класса.
- `LoadCompressedGiBytes` есть, но standalone `.gi` никогда не декомпрессируется на этом уровне; ZL02 — уровень `.pkg`, `'ZL'`-кадры — `.gai`.
- `16-bit alpha` path в `DrawToGraphBuf` format 0 требует точного набора масок `$FF0000/$FF00/$FF/$FF000000` (`:264`); другие значения масок не описаны.
- SR1/RGB555-функции okgf и `OKGF_ReadStartPal_Buf` — другие контейнеры/реleases, к SRHD `.gi format 4` не применяются.

## 7. Безопасные тестовые свойства (без fixtures)

Тесты должны строить синтетические буферы in-memory или (если установка есть) читать `.pkg` через `srhd::PackageReader`, не сохраняя данные на диск. При отсутствии `$SRHD_GOG_ROOT` — skip, не fail.

**Уровень заголовка (все форматы):**

1. `blob.size() >= 0x40`; `magic == "gi\0\0"` и `version == 1` — проверять как **предупреждение/строгость теста**, но помнить, что original reader это не проверяет.
2. `Right >= Left`, `Bottom >= Top`; `width = Right-Left > 0`, `height = Bottom-Top > 0`; `width*height` не переполняет 32-bit.
3. Маски — один из двух наблюдаемых наборов (`f800/7e0/1f/0` или `ff0000/ff00/ff/ff000000`); для format 0: `AlphaMask==0 ⇔ payload 2 B/px`, `AlphaMask==$FF000000 ⇔ payload 4 B/px`.
4. `0 <= PlaneCount <= 32` (защита от чтения таблицы) и `0x40 + PlaneCount*0x20 <= blob.size()` **до** обращения к первому плейну.
5. Ожидаемое число плейнов по формату: 0→1 (иногда 0/absent), 1→1, 2→3, 3→2, 4→2, 5→1, 6→1; несоответствие — warning, не жёсткий reject (в данных есть absent-плейны).
6. `ClipRectCount >= 0` и `ClipRectTableOffset + 1 + ClipRectCount*8 <= blob.size()` (арифметика 64-bit); при `ClipRectCount==0` ожидать `ClipRectTableOffset==0` (наблюдалось всегда). Порядок полей `Left,Top,Bottom,Right`; не проверять пиксельное покрытие по clip-rect — decoder их не использует.

**Уровень плейнов:**

7. Для каждого `DataOffset != 0`: `DataOffset >= 0x40 + PlaneCount*0x20`, `DataSize > 0`, `DataOffset + DataSize <= blob.size()` (64-bit). `DataOffset==0` влечёт `DataSize==0` (наблюдалось для absent-плейнов).
8. `Plane.Bounds` должны лежать в границах header bounds; допускать подмножество (2Planet) и ненулевой origin (2katauri, 2sub). Исходная точка при цикле — `(Plane.Left-Header.Left, Plane.Top-Header.Top)`; ширина/высота RLE-заголовка = `Plane.Right-Plane.Left`, `Plane.Bottom-Plane.Top`.
9. Format 0, `AlphaMask=0`: `DataSize == (Right-Left)*(Bottom-Top)*2`; pitch = `headerWidth*2`, чётный. С `AlphaMask<>$0`: `DataSize == headerWidth*headerHeight*4`, pitch = `headerWidth*4`.
10. Format 2: каждый присутствующий плейн имеет 16-байтный `OkgfRleHeader`; `stream_bytes == DataSize-16`, `width/height` равны размеру `Plane.Bounds`; `format_info` низкий байт обычно 0. Команды не проверять целиком (это уже ответственность B1), но можно проверить, что байты команд лежат в `[offset+16, offset+DataSize)`.
11. Format 1: те же проверки RLE-заголовка для единственного плейна.
12. Format 3: `DataSize >= 16 + paletteCount*(premultiplied?4:2) + stream_bytes`, где `paletteCount = (format_info & 0xFF) or 256`; `paletteCount <= 256`; `stream_bytes` не включает палитру. Для plane 0 палитра — RGB565 WORD'ы, для plane 1 — `OkgfIndexedAlphaEntry` (4 байта). Пример из данных: `2RadarA.gi` даёт ровно 2 и 16 байт палитры.
13. Format 4 (spec-only): `PalettePlane.DataSize % 4 == 0`, `count = DataSize/4 >= 1`; `IndexPlane.DataSize >= headerWidth*headerHeight`; индексы `< count` (проверять только если тест уже читает payload).
14. Format 5/6 (spec-only): `16 + 4*row_index_count <= DataSize` для F5; для F6 `segment_count` и битовый поток укладываются в `DataSize`; dest заранее аллоцирован с `width >= headerWidth`, `height >= headerHeight`.

**Свойства декодера (когда B1 будет готов):**

15. Детерминизм: одинаковый blob + одинаковый `PitchBytes` → побайтово одинаковый BGRA-результат.
16. Отсутствие записи за границы dest: защитные байты вокруг буфера; особенно format 0 alpha-путь, 5/6 и `DrawToGraphBuf`.
17. `DataOffset==0` ⇒ плейн не влияет на результат (проверять на синтетическом blob'е).
18. Сравнение с original okgf — опционально, только если доступна целевая DLL с хешем из `okgf/README.md:9`; копировать DLL и запускать игру запрещено.

## 8. Открытые вопросы

1. `TgiHeaderGR +0x38..0x3F` и `TgiPlaneGR +0x18/+0x1C`: во всех 3522/9581 случаях нули; семантика неизвестна. Кандидаты — CRC/флаги/выравнивание, подтверждения нет.
2. Clip-rect `+1` в `GetClipRect` (`GR_gi.pas:228`): нет ни одного ресурса с `ClipRectCount>0`; непонятно, это баг или смещение к таблице, начинающейся на `offset+1`. Плюс decoder не использует таблицу — непонятно, для чего она вообще нужна в `.gi`.
3. Writer-рассинхрон в `CreateFromGraphBuf`: `StorageMode=0` ставит ARGB-маски, но пишет `2 B/px`; `StorageMode=2` выделяет `4 B/px`, но ветки записи нет; `Format` остаётся 0 (`GR_gi.pas:563-589`).
4. `Format 2` writer всегда делает 3 плейна (`GR_gi.pas:607`), но в данных встречается absent plane 0 (MicroText, Circle) — кто/что создаёт такие файлы, неизвестно.
5. `Format 3` plane 1 иногда имеет `DataSize` больше, чем `16 + palette + stream_bytes` (например `FormAB/2Left.gi`: `2499`, `stream=1595`, `info=0xFFFF1E`): хвостовые байты не объяснены.
6. `Format 4`: в реальных `.gi` не найден; назначение 16-bit in-place palette cache и `ByteCount=1` в `PrepareRawGiColorCache` (`GR_gi.pas:624-631`) непонятны.
7. `TGaiHeader +0x00..0x07`, `+0x24..0x2F` и расхождение declaration/арифметики sequence table (`GR_gi.pas:11-41`, `EC_CacheGAI.pas:236-287`) — остаются за пределами A2, но влияют на границу `.gi`/`.gai`.
8. Полной проверки magic/version/size нет: как должен вести себя decoder на битом заголовке — не определено.
9. `TCGiEC.GetOrCreateSurface` (`EC_CacheGI.pas:31,113-192`) использует неверный stride для неквадратных tile-сеток — может повлиять на C1 при рендере, но не на сам формат.
10. `ApplyWideScreenLayoutFixups`: точное соответствие `ResourceKey` (путь файла vs `Bm.FormMain3.*`) для каждого ресурса не проверено; fallback перекодирует почти всё при несовпадении размеров экрана.
11. Карта из раздела 4 сверена с зафиксированным vendored okgf; сравнение с original DLL (без её копирования) опционально и пока не проводилось.

## 9. Блокеры и handoff

- **Блокеры A2 нет**: спецификация зафиксирована, два обязательных ресурса проверены, форматы 0/1/2/3 подтверждены данными.
- Форматы 4/5/6 остаются source/okgf-only: нет образца в `.gi`, требуется либо ресурс из `CFG/CacheData.dat`, либо синтетический blob для B1.
- A6 завершён (commit `7f41bc64cc87a8d77afab69b5e7be91126390dd9`, host/Vita static-сборки проходят); карта «формат → okgf → файл» актуальна для этого commit'а.
- Для C1: брать `DATA/FormMain3/MicroText.gi` (4 737 байт, format 2) как маленький ресурс с RLE-плейнами и `DATA/FormMain3/2bg.gi` (13 440 096 байт, format 0) как контроль raw RGB565/pitch; читать напрямую из пакета, не через `TCGiEC`.
- Для B1: приоритет — format 0 и 2 (покрывают 99%+ ресурсов), затем 1 и 3; 5/6 только после появления образцов. Все проверки — property-based, без committed fixtures.
