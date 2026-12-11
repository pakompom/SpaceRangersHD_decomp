# U8 — навигация через `srhd_ui_input`

## Что сделано

Модуль `srhd_ui_menu`: `apply_menu_key(MenuState&, input::VirtualKey, row_count,
screen_count)` — Up/Down двигают выбор с заворотом, Left/Right меняют экран и
сбрасывают выбор. Слайс переводит кнопки геймпада в `VitaButton` →
`TranslateVitaButton` → `VirtualKey` и применяет меню; Return (`CROSS`) по-прежнему
покупает выбранное предложение магазина.

## Слайс

`UP/DOWN/LEFT/RIGHT` → `apply_menu_key`; `CROSS` → `buy_one_offer` (U6); `START`
— выход. Логи прежние (`ui layout`, `ui screens`).

## Тесты

`menu_tests`: Down/Up с заворотом, Right/Left переключают экран и сбрасывают
выбор, Left на первом экране — без изменений, Return не навигация. Release и
ASan — **52/52**.

## Слайс и проверка

Vita3K: **PASS**, 60 кадров, frame p50/p95 16 659/16 903 мкс, `heap_peak`
6 970 064 B; VPK 1 144 353 B.

## Дальше

- Раскладка из реальных UI-ассетов/CFG (в `CFG` только `Main.dat`/`Lang.dat`;
  блоки интерфейса не задокументированы — нужен разбор), мышь/колесо через
  `UiEvent`, действия на инвентаре/карте, `run_main_screen_state_loop`.
- Аркада (отдельная подсистема).
