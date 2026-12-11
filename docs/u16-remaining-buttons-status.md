# U16 — арт оставшихся кнопок

## Что сделано

- Возвращена host-утилита `srhd_pkg_extract`; упаковка извлекает из `forms.pkg`
  подкаталоги `DATA/FormLoadRobot|FormLoadAB|FormMods|FormLoadQuest` (74 GI) в ZIP.
- Слайс читает арт из `english.pkg`, а при отсутствии — из распакованных файлов
  через `sceIo` (`read_loose_file`), без падения на отсутствующих.
- Итог: **10 из 11** кнопок MainForm с реальным артом (`ui button art: 10`).

## Комплект

В ZIP добавлены извлечённые GI-подмножества `FormLoad*`/`FormMods` (производные
лицензионные файлы); обновлены README/скрипт/размеры/SHA VPK и ZIP.

## Тесты

Host `52/52`; Vita3K `PASS`. `layout_tests` покрывает `bm_to_package_path`/
`ImageNormal`. ASan — **52/52**.

## Дальше

- Одна кнопка всё ещё без арта (имя/каталог вне извлечённых) — при необходимости
  добавить каталог.
- Действия на карте, screen-loop-рендер; аркада (`CacheData`-карты).
