# U10 — раскладка из реального `Main.dat`

## Что сделано

В `CFG/Main.dat` найдены реальные UI-формы (`ML.MainForm.Panel`,
`ML.EquipmentShop.Panel`, `ML.GameMenu`). Добавлен `load_control_layout`: читает
control-блоки (`Pos = x,y[,depth]`, `Size = w,h`, `Name`), фильтрует по имени
блока (`GraphButton`) и масштабирует из 1024×768 в 960×544; при отсутствии `Size`
берётся коробка 32×32 (кнопки размера из стиля/картинки). `Main.dat` теперь
входит в комплект данных.

## Слайс и проверка

Слайс грузит `CFG/Main.dat`, строит раскладку `ML.MainForm.Panel` и рисует 11
GraphButton поверх кадра; лог `ui main controls: 11`. Найденные кнопки: New,
Score, Achievements, Load, Settings и др. Vita3K: **PASS**, 60 кадров, frame
p50/p95 16 612/21 807 мкс, `heap_peak` 6 971 264 B; VPK 1 149 474 B.

## Комплект

`CFG/Main.dat` добавлен в `srhd-vita-test-data.zip` (теперь четыре лицензионных
файла); обновлены README скрипта, размеры/SHA VPK и ZIP.

## Тесты

`layout_tests`: control-раскладка (позиция/масштаб, дефолтная коробка для кнопки
без `Size`, фильтр `GraphButton`). Release и ASan — **52/52**.

## Дальше

- Стили/картинки контролов (graph/style) и реальные размеры кнопок из изображений.
- Мышь/колесо от устройства, действия на карте, screen-loop-рендер.
- Аркада (отдельная подсистема).
