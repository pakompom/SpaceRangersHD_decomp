# A9b47 — аркада: поворот в системе камеры

## Что сделано

- `relative_sprite_angle(travel, reference)` = `wrap_heading(travel − reference)`
  — перевод мирового курса в экранную систему камеры.
- `ship_animation_tests`: нулевой референс, −90°, обёртка 350−10, совпадение.
- Слайс: screen-up = `bearing_to(камера → точка на 1° к полюсу)`, поворот
  спрайта = `relative_sprite_angle(travel, screen_up)`:
  `arcade sprite rotation: 6`, `arcade sprite screen up: 0`.

## Проверка

Vita3K **PASS**; VPK 1 228 867 B. Release и ASan — **78/78**.

## Отложено

- Уточнение screen-up по полному forward/up камеры, метрики из данных,
  HSAI-палитры, нормализация zv.
