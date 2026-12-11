# U15 — реальный арт HUD-кнопок

## Что сделано

- `ui::bm_to_package_path("Bm.FormMain2.2ButNewN")` → `DATA/FormMain2/2ButNewN.gi`;
  `load_control_layout` сохраняет `ImageNormal` (без `GI,`) в `LayoutElement.image`.
- Слайс читает арт из упакованного `DATA/english.pkg` (786 КБ, добавлен в ZIP) через
  `PackageReader`, декодирует GI и рисует на прямоугольниках контролов: 7 из 11
  кнопок (`FormMain2/3`); недостающие (`FormLoadRobot/LoadAB/Mods`) лежат в других
  пакетах и пропускаются без ошибок.
- Отдельная host-утилита извлечения не нужна — читаем прямо из пакета.

## Комплект

`DATA/english.pkg` добавлен в `srhd-vita-test-data.zip` (шесть лицензионных
файлов); обновлены README/скрипт/размеры/SHA VPK и ZIP.

## Тесты

`layout_tests`: `bm_to_package_path`, сохранение `ImageNormal`. Release и ASan —
**52/52**.

## Слайс и проверка

`ui art: 700 x 700`, `ui button art: 7`. Vita3K: **PASS**, 60 кадров, frame
p50/p95 16 640/16 865 мкс, `heap_peak` 6 972 016 B; VPK 1 161 036 B.

## Дальше

- Догрузить арт оставшихся кнопок из `common.pkg`/`forms.pkg` (извлечением
  подмножества), действия на карте, screen-loop-рендер; аркада.
