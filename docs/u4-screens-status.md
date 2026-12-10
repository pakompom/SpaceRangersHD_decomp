# U4 — экраны инвентарь/магазин/карта

## Что сделано

Модель экранов `srhd::ui::Screen` (`make_list_screen`, `step_selection`,
`draw_screen`) и интеграция в слайс: на кадре рисуются три экрана, построенные из
`ScriptFunState` — инвентарь корабля, остаток магазина планеты и список звёзд.
Переключение — `LEFT`/`RIGHT` в цикле кадров.

## Модуль

- `include/srhd/ui/screens/screens.hpp`, `src/ui/screens/screens.cpp`:
  `Screen{title, rows}`; `make_list_screen` (обрезка до 8 строк);
  `step_selection` (циклический сдвиг с заворотом); `draw_screen` (заголовок
  масштаб 2, строки масштаб 1, шаг 14 px).
- `srhd_ui_text` линкует `screens.cpp`; `ui_screens_tests` (host).

## Слайс

Строится `ui_state`: 3 звезды, планета (owner human, race 2, seed 424242,
`InventionLevels=3`), магазин (`generate_equipment_shop`), корабль с
`slot_counts` по умолчанию и деньги 100000, покупка
(`buy_equipment_at_planet`). Строки инвентаря/магазина — «TYPE WEIGHT Ccost»,
карты — «STAR id x,y». Каждый экран композитится в текстуру; лог
`ui screens: 3 inventory 8 shop 8 map 3` (хвост verify). `LEFT`/`RIGHT`
переключают текстуру, `START` завершает.

Vita3K: **PASS**, 60 кадров, frame p50/p95 16 667/17 008 мкс, `heap_peak`
6 970 064 B; VPK 1 130 973 B.

## Тесты

`ui_screens_tests`: обрезка строк до 8, порядок, `step_selection` вперёд/назад с
заворотом, пустой список → 0. Release и ASan — **50/50**.

## Дальше

- Выделение/скролл/действия по `srhd_ui_input`, загрузка раскладки из UI-конфига.
- Аркада (отдельная подсистема).
