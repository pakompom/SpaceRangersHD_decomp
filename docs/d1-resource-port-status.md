# Пакет D, шаг 1: ресурсы/конфиги и save-контракт

Дата: 2026-12-08. Первый домен миграции игровой логики по карте `docs/game-logic-port-map.md`.

## D1 — слой ресурсов и конфигураций

Файлы: `port/cpp/{include/srhd/resources,src/resources,tests/resources}`.

- `ByteBuffer` (`byte_buffer.hpp`) — LE `add_*/get_*`, строки, `read_length_prefixed_buffer`, `crc32`/`crc32_range` через `srhd::core`, `apply_dat_xor_cipher`, `compress_zlib`/`expand_zlib`, `from_file`/`save_to_file`.
- `ConfigTree` (`config_tree.hpp`) — дерево `TBlockParEC`: текстовый парсер с UTF-16LE BOM probe, 4-space indent, пути `. / \` и `:N`, `get_param*`, `get_block_by_path`, `write_text`, `load_from_encrypted_dat{,_file}`.
- `DataIndex` (`data_index.hpp`) — индекс `TDataEC` из `CFG/CacheData.dat`: outer/inner CRC, XOR-seed, `find_entry_by_path`, `read_by_path`, внешние `ChecksumRule`.
- `ResourceStore` (`resource_store.hpp`) — порядок монтирования `aPacket` (loose → mod-language → language → mod → base) и чтение через `srhd::PackageReader`.

**Проверка на реальных данных:** `resources_tests` с `$SRHD_GOG_ROOT` прочитал
`CFG/CacheData.dat` — **7268 записей, `checksum_ok=1`**, и `CFG/Main.dat` —
**7 записей, `checksum_ok=1`**. Файлы не копировались в репозиторий.

При интеграции найдено и исправлено: после XOR-расшифровки дат-файлов payload
имеет 8-байтовый заголовок `ZL01` + u32 размера, затем zlib-поток
(побайтно подтверждено на `CacheData.dat`: `5a 4c 30 31` и 510 036 байт).
`ByteBuffer::expand_zlib()` теперь пропускает 8-байтовый ZL-заголовок; добавлен
синтетический round-trip тест. Без этого реальные `.dat` не читались.

Не портировано: встроенная таблица из 1024 control-sum записей (игровые данные,
лицензионный вопрос), `UpdateEmbeddedCrc32`, ANSI/CP1251-конвертация,
`MergeFrom`/`ConcatenateValues`, запись в `EC_File`/создание loose-файлов,
`OpenDepth`-блокировки. Точная совместимость с `OKGF_ZLib_*` проверена только для
ZL01-фрейминга.

## D2 — бинарный контракт сохранений

Файлы: `port/cpp/{include/srhd/game,src/game,tests/game}`.

- Константы `kCurrentSaveVersion=167`, `kMinimumLoadableSaveVersion=44` (`aConst.pas:194-195`).
- `SaveEnvelope` и `read_envelope`/`write_envelope`: 8 NUL-terminated UTF-16 строк
  заголовка, два preview-блока, `TSaveStateEnvelope @0x0C` (CRC32, XOR seed,
  size), zlib+XOR payload, film block (`aSaveLoad.pas`, `fFilmFile.pas`).
- `parse_save`/`serialize_save`, `compress_save_payload`/`decode_save_payload`,
  `apply_save_xor`, `encode_film_block`/`decode_film_block`; crc32 из `srhd::core`.
- Тесты на синтетических буферах: точные смещения, byte-identical round-trip,
  CRC, film block, все типы усечений и повреждений (magic, версия, размеры,
  CRC, zlib, film).

Не портировано: `TSaver`/потоки, модели `Galaxy`/`Player`/VM, memory snapshot,
EditableSaveBlock, UI экранов, реальные `.sav` fixtures. Совместимость с
настоящими сохранениями отдельно не проверялась.

## Интеграция и проверки

- `port/cpp/CMakeLists.txt`: добавлены `srhd_resources` (core + assets + zlib)
  и `srhd_game` (core + zlib), тесты `resources_tests` и `save_load_tests`.
- Host: `cmake -S port/cpp -B /tmp/srhd-d-build`, `cmake --build`, `ctest` — **5/5**
  (`package_reader`, `gi_decoder`, `core`, `resources`, `save_load`).
- Vita: те же библиотеки компилируются `arm-vita-eabi-g++`; VPK пересобран.
- `git diff --check` чистый; коммит не создавался.

## Дальше по пакету D

Следующие домены по карте A4: базовые модели (`aItem`, `aShip`, `aPlanet`),
galaxy simulation/AI/combat, quests/events/dialogs, затем full save/load state и
UI. Для каждого нужны PC-reference сценарии без игровых ассетов.
