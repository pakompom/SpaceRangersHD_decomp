# Контракт вертикального среза (resource → decode → GXM → present)

Фиксирован техлидом перед реализацией B1/B2/B3. Единственный заголовок контракта —
`port/cpp/include/srhd/slice_contract.hpp`. Изменения API вносятся только туда и
обязательно отражаются в этом документе.

## Пиксельный буфер

- `srhd::slice::Image` — единственный тип обмена между декодером и рендером.
- Формат: `PixelFormat::kBgra8888`, 4 байта на пиксель, порядок в памяти B, G, R, A.
  Это соответствует `TColorBGRA` из `source/graphics/GR_GraphBuf.pas` и выходным
  буферам `OKGR_*_Draw_RGBA` из vendored okgf.
- `width`/`height` — в пикселях, origin — левый верхний угол, строки идут сверху
  вниз без переворота. `stride_bytes == width * 4` (без выравнирования в CPU-буфере).
- `pixels.size() == stride_bytes * height`. Пустое изображение имеет нулевые
  `width`, `height`, `stride_bytes` и пустой `pixels`.

## Владение и ошибки

- `Image` владеет `pixels` через `std::vector`; вызывающий получает изображение по
  значению (move semantics). Декодер не хранит указатели на входной буфер после
  возврата.
- Вход декодера — непрерывный буфер bytes + размер; загрузку из `.pkg` выполняет
  `srhd::PackageReader` вне декодера.
- Ошибки формата (неверный заголовок, размер, plane offsets, переполнение,
  неподдержанный вариант) — `srhd::slice::DecodeError` (наследник
  `std::runtime_error`) с диагностическим сообщением. Ошибки рендера и файлов —
  `std::runtime_error`.
- Декодер и рендер не зависят друг от друга: `assets/` не включает Vita/GXM
  заголовки, `render/` не включает `.gi`-заголовки.

## Интерфейс декодера (B1)

`srhd::assets::decode_gi(const std::uint8_t* bytes, std::size_t size)` и
`decode_gi(const std::vector<std::uint8_t>&)` возвращают `srhd::slice::Image`.
Реализация formats 1/2/3/5/6 вызывает функции vendored okgf; format 0 и 4 —
собственный C++ код по `docs/gi-format-analysis.md`. Никаких GXM-зависимостей.

## Интерфейс рендера (B2)

`srhd::slice::Renderer` — абстрактный интерфейс:

- `upload(const Image&)` → `TextureHandle` (0 = invalid); копирует данные в GPU/CPU
  texture memory, исходный `Image` после вызова не используется рендером.
- `begin_frame()` → начало кадра и clear.
- `draw(handle, x, y, width, height)` → экранные координаты в виртуальном
  пространстве 960×544; недействительный handle игнорируется с диагностикой.
- `end_frame()` → submit + present.
- `shutdown()` → освобождение GPU-ресурсов и контекста.

GXM-маппинг BGRA8888: `SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_BGRA` (память B,G,R,A;
константа проверена по `psp2/gxm.h`). Шейдеры и linker options — в
`docs/gxm-integration-audit.md`. Текстуры живут до `shutdown()`; отдельного
`release(handle)` в контракте нет, что достаточно для одного ресурса среза.

## Путь к данным

Путь к установке игры передаётся через переменную окружения `SRHD_GOG_ROOT`;
точка входа приложения сама открывает `<root>/DATA/<package>.pkg`, находит entry
и передаёт buffer в decoder. Игровые файлы не копируются в репозиторий, fixtures,
отчёты и VPK. Для host-тестов используются синтетические buffer'ы.

## Владение файлами до C1

| Задача | Каталог |
|---|---|
| B1 | `port/cpp/include/srhd/assets/`, `port/cpp/src/assets/`, `port/cpp/tests/assets/` |
| B2 | `port/cpp/include/srhd/render/`, `port/cpp/src/render/`, `port/cpp/shaders/` |
| B3 | `port/cpp/include/srhd/core/`, `port/cpp/src/core/`, `port/cpp/tests/core/` |
| C1 | `port/cpp/CMakeLists.txt`, `port/cpp/tools/`, общие точки входа |

Никто из B1/B2/B3 не меняет `slice_contract.hpp` и `CMakeLists.txt`. Интеграцию
выполняет C1.

## C1: результат интеграции (2026-12-08)

- Host: `cmake -S port/cpp -B /tmp/srhd-c1-build -DCMAKE_BUILD_TYPE=Release`,
  `cmake --build`, `ctest` — 3/3 тестов (`package_reader_tests`,
  `gi_decoder_tests`, `core_tests`).
- Host smoke: `srhd_slice_host` через `$SRHD_GOG_ROOT` читает
  `DATA/FormMain3/MicroText.gi` из `DATA/mainmenu.pkg` (4 737 B) и декодирует в
  40×704 BGRA8888, stride 160, 112 640 байт, FNV-1a `17281368086586660970`.
  Контрольный `2bg.gi` — 13 440 096 B → 4200×1600, 26 880 000 байт,
  FNV-1a `10195217368812352127`. Игровые данные не сохранялись.
- Vita: toolchain `$VITASDK/share/vita.toolchain.cmake`, `psp2cgc` через wine,
  сборка `srhd_vita_slice` → `srhd_vita_slice.self` → `srhd_vita_slice.vpk`
  (519 322 B). В VPK — `eboot.bin`, `sce_sys/param.sfo` и четыре
  `shaders/srhd_*.gxp`; игровых данных нет.
- Точка входа на Vita: `<root>/DATA/mainmenu.pkg`, entry
  `DATA/FormMain3/MicroText.gi`, по умолчанию `root = ux0:data/srhd` (можно
  переопределить через `SRHD_GOG_ROOT`). Выход по `START`. Лог —
  `ux0:data/srhd/srhd-slice.log`; диагностический дамп декодированного изображения —
  `ux0:data/srhd/srhd-slice-image.ppm` (в VPK и репозиторий не входит).
- Vita3K: VPK установлен и запущен в профиле с прошивкой 3.74; приложение
  прошло `reading package → decoding resource → decode checksum → entering frame
  loop → exited cleanly` (выход по удержанному `Return`, т.е. `START`), загрузило
  четыре `.gxp`, ошибок уровня `E` в журнале эмулятора нет. FNV-1a декодированных
  пикселей на ARM совпал с host (`4023632054_3519354986`), PPM визуально
  подтверждает корректный игровой UI-текст. Отчёт —
  [`docs/vita3k-slice-test.md`](vita3k-slice-test.md).
- Приёмка на физической Vita не выполнялась: осталась визуальная проверка самого
  кадра framebuffer-а (цвет BGRA → GXM swizzle, размер, present). Скриншот в этой
  WSLg-сессии получить не удалось; host-тесты и эмулятор этого не заменяют.
