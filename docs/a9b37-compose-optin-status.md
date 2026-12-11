# A9b37 — аркада: opt-in compose

## Что сделано

- `compose_optin_enabled(data_root, env)`: env `SRHD_ARCADE_COMPOSE=1`
  (trim) или маркер `<data_root>/srhd-arcade-compose.txt` со строкой `1`;
  host и Vita3K используют один механизм.
- `compose_optin_tests`: env/trim/0/пусто/null, отсутствующий маркер,
  `0`, многострочный маркер, маркер при env `0`.
- Слайс: default-путь не меняется (verify стабилен). При включении —
  композит `2Ship1` из `mainmenu.pkg` и строка
  `arcade compose optin: 2Ship1 base 700 x 700 canvas 700 x 700 status 0`.
- Проверены оба прогона Vita3K: off (без строки, `PASS`) и on (строка есть).

## Проверка

Default Vita3K **PASS**; VPK 1 223 625 B. Release и ASan — **77/77**.

## Отложено

- Кэш base по ключу пакета, полный гейт загрузки mainmenu.pkg, z-buffer,
  HSAI-палитры, привязка состояний к миру.
