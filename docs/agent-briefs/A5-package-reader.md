# Бриф A5. Укрепить существующий `.pkg` reader

- **Тип работы:** реализация и тестирование.
- **Владелец:** C++ assets агент.
- **Файлы владельца:** `port/cpp/include/srhd/package_reader.hpp`, `port/cpp/src/package_reader.cpp`, `port/cpp/tests/package_reader_tests.cpp`.
- **Зависимости:** A1 (корень данных).
- **Не делать:** не менять CMake, `.gi` decoder или GXM код; не сохранять игровые данные в проект.

## Входы

- Текущая реализация: `port/cpp/{include/srhd/package_reader.hpp,src/package_reader.cpp,tests/package_reader_tests.cpp,tools/pkg_inspect.cpp}`.
- Эталон формата — release ref `source/resources/EC_HsFile.pas`.
- Реальные пакеты: `$SRHD_GOG_ROOT/DATA/*.pkg` (19 файлов), `$SRHD_GOG_ROOT/Mods/Tweaks/**/*.pkg`. Только чтение.

## Что уже установлено

**Эталон (`EC_HsFile.pas`):**
- `TPackEntryEC` packed `@size 0x9E`: `StoredSize`@0x00, `DataSize`@0x04, `UpperName[0..62]`@0x08, `OriginalName[0..62]`@0x47, `Kind`@0x86 (2 = сжатые данные, 3 = папка), `KindCopy`@0x8A, `Flags`@0x8E, 4 неразрешённых байта @0x92, `TargetOffset`@0x96, `ChildFolder`@0x9A.
- `THsFolderEC`: `HeaderSize`@0x0C, `EntryCount`@0x10, `EntryRecordSize`@0x14; shipped packages держат `HeaderSize=170` даже при большом числе записей — границы таблицы идут от `EntryCount * EntryRecordSize`.
- `FindEntry` (`:43`) коротко UpperName и пропускает записи с ненулевым `Flags`.
- `TPackOpenSlotEC` `@0x1E`: `DataStartOffset`, `CurrentDataOffset`, `UsesChainedBlocks = (Kind = 2)`, `CurrentBlockIndex`; `PackCompressionBlockShift = 16`, `PackCompressionBlockSize = 65 536`, `PackCompressedBufferSize = 72 112` (`:177-179`).
- `GetChainedBlockStoredSizeAtIndex` (`:97`) и `ReadEntrySlot` (`:98`) — поведение цепочек; в оригинале нет проверки логического EOF и ошибок декомпрессии (`:98` @note).

**Текущий C++ reader:**
- Константы: `kRecordSize=0x9e`, `kCompressionBlockSize=1<<16`, `kCompressedBufferSize=72112`, `kMaxFolderDepth=64`; поля entry считываются с тех же смещений; `flags != 0` пропускаются при поиске; path режется по `/` и `\`, сравнение ASCII case-insensitive.
- `kind == 1` читается как несжатые данные по `target_offset + 4`, `kind == 2` — как ZL02-цепочка блоков, `kind == 3` — папка, остальные kinds — явная ошибка.
- Сужение типов/Overflow проверяются через `range_within`, `read_exact`, `seek_to`, `reserved` через `entries.reserve(entry_count)`.
- Host-тесты уже покрывают: uncompressed read, compressed multiblock read (65 536 + 123 байт), invalid record size. Ранее проверялись реальные `MicroText.gi` (4 737 байт) и `2bg.gi` (13 440 096 байт) из `DATA/mainmenu.pkg`.

**Вопросы для проверки (не догадки):**
- Откуда берётся `kind == 1`: в Pascal задокументированы только 2 и 3; нужно подтвердить на реальных пакетах, не менять поведение на основе предположения.
- `Kind` vs `KindCopy` (@0x8A): reader читает только `Kind`.
- `target_offset + 4` для обоих типов данных: подтвердить соответствие `DataStartOffset` в Pascal.
- Четыре байта @0x92 reader не интерпретирует — это нормально для read-only, но зафиксировать в handoff.
- 1024-слотовая hash table `THashEC` reader не использует; для read-only допустимо, если поиск по дереву работает.

## Шаги

1. Пройти по границам: `root_offset`, `header_size`, `entry_count`, `record_size`, `target_offset`, `stored_block_size`, `data_size`, `stored_size` — везде проверить 64-битные вычисления и приведение к `streamoff`/`vector::size`.
2. Добавить/host-покрыть случаи:
   - усечённый/пустой файл, `root_offset` вне файла;
   - `entry_count` с переполнением `count * 0x9E`, неверный `record_size`, `header_size < 12`;
   - циклическая ссылка папок, глубина > 64, повторный offset;
   - `flags != 0` — запись не находится (и не читается);
   - пустой файл (`data_size == 0`), `kind == 1/2/3`, неизвестный kind;
   - `stored_block_size < 8`, `> 72112`, выход за файл, неверный magic `ZL02`, `output_size == 0`, `> 65536`, `> remaining_size`;
   - обрыв цепочки блоков до `data_size`;
   - смешанные разделители, ведущие/повторные `/` и `\`, регистр имени, отсутствующий путь, путь в директорию;
   - настоящие многоблочные записи через `srhd_pkg_inspect` (без извлечения на диск).
3. Исправить только ошибки этой подсистемы. Сохранить публичный API совместимым, если нет причины менять (контракт согласуется с техлидом перед B).
4. Проверить reader на всех реальных пакетах; зафиксировать найденные расхождения с Pascal (kind 1, 4 байта @0x92, `target_offset + 4`) как open questions, а не как «исправлено на всякий случай».

## Команды проверки

```sh
cmake -S port/cpp -B /tmp/srhd-port-build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/srhd-port-build
ctest --test-dir /tmp/srhd-port-build --output-on-failure
SRHD_GOG_ROOT="/mnt/c/Program Files (x86)/GOG Galaxy/Games/Space Rangers HD A War Apart"
/tmp/srhd-port-build/srhd_pkg_inspect "$SRHD_GOG_ROOT/DATA/mainmenu.pkg"
/tmp/srhd-port-build/srhd_pkg_inspect "$SRHD_GOG_ROOT/DATA/mainmenu.pkg" "DATA/FormMain3/2bg.gi"
arm-vita-eabi-g++ -std=c++17 -Iport/cpp/include -c port/cpp/src/package_reader.cpp -o /tmp/opencode/package_reader.o
```

## Критерии готовности

Host-тесты покрывают валидные и повреждённые записи; reader проходит реальные GOG-пакеты без сохранения игровых данных в проекте; `arm-vita-eabi-g++` компилирует исходник reader'а.

## Ограничения и блокеры

- `port/cpp/CMakeLists.txt` зарезервирован за интегратором: новые target'ы/файлы тестов туда не добавлять (если нужны новые `.cpp`, отчитаться интегратору).
- Не трогать `.gi` decoder и GXM код.
- Тестовые fixtures — только синтетические, сгенерированные в тесте; реальные `.pkg` не коммитить.

## Handoff

Вернуть: список добавленных тестов, список исправленных дефектов с путями/строками, результаты host-тестов и Vita-компиляции, открытые вопросы по kind 1 / KindCopy / @0x92 / `target_offset + 4`, подтверждение прохода реальных пакетов без копирования данных.
