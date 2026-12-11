# A9b33 — аркада: HSAI-декодер

## Формат (проверен на `ships.pkg:DATA/Ship/x0.hai`)

- Header `0x34`: magic `0x04210420`, width `0x04`, height `0x08`,
  frame_count `0x10`, frame_size `0x14`.
- Кадр = 1024 B палитры BGRA + `width*height` 8bpp индексов; `x0.hai` —
  64 кадра по 17408 B (128×128), файл 1 114 164 B.

## Что сделано

- `parse_hsai` (magic/размеры/границы/полнота), `decode_hsai_frame`
  (индексы → BGRA, альфа из палитры), `hsai_tests` (декод, BGRA/альфа,
  bad magic, малый frame_size, обрезка, плохой индекс).
- Слайс читает `DATA/Ship/x0.hai` (raw, fallback ships.pkg), кадр 1,
  блит и `arcade hsai: frames 64 frame 128 x 128`.
- Пакет: `package-vita-test.sh` извлекает один HSAI из `ships.pkg`
  (полный pkg 175 MB не бандлится).

## Проверка

Vita3K **PASS**; VPK 1 210 949 B. Release и ASan — **73/73**.

## Отложено

- HSAI-анимации/кэш, ship-палитры из отдельных `.pal`, painter-сортировка,
  opt-in compose.
