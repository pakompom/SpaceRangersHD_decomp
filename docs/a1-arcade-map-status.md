# A1 — аркада: парсер карты

## Что сделано

Модуль `srhd_game_arcade`: `parse_arcade_map` читает начало ABMap `.map`
(`TfAB.LoadMap` + `ab_StopLine_Load`): magic `0x6D776261`, версия, `SphereRadius`,
цвет-буфер, точки (`longitude/polar/radius`) и линии (`first/last/visible/
collidable/цвета`). Слайс грузит `DATA/ABMap/2Stars.map` из `DATA/arcade.pkg`,
логирует `arcade map: version 1 points 13097 lines 4844`.

## Комплект

`DATA/arcade.pkg` (28.7 МБ) добавлен в ZIP; обновлены README/скрипт/кит
(VPK 1 165 442 B, ZIP 242 996 451 B).

## Тесты

`arcade_map_tests` (host): синтетическая карта — magic/версия/радиус/цвет-буфер/
точки/линии/цвета, отказ на коротком вводе. Release и ASan — **53/53**.

## Отложено

- `ab_Zone_Load`/`ab_Polygon_Load`/`.opt` (видимость полигонов).
- Рендер карты (проекция сферы, линии/полигоны), физика/корабли/цели аркады,
  игровой цикл. Следующие срезы A2+.
