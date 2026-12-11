# A9b1 — аркада: follow-камера, маркеры, HUD

## Что сделано

- `arcade::ArcadeCamera` + `project_point` — базис `c=Sph(lon,polar)`, `f=-c`,
  `up_hint=Sph(lon,polar+90)`, `r=norm(cross(up,f))`, `u=cross(f,r)`;
  `zv=D−p·c`, `sx=cx+k·(p·r)/zv`, `sy=cy+k·(p·u)/zv` (нативная `+Y`),
  бэк-полушарие отсекается. `k=scale·cot(fov/2)`.
- Слайс: камера из состояния игрока (`D=R+1300`), маркеры кораблей (5×5,
  белый игрок / красные ИИ) на MAP-кадре, HUD-текст; лог
  `arcade markers: ships 4 visible 1`.
- `camera_tests`: центр→(480,272), восток→вправо, север→вверх, бэк-полушарие
  отсекается.

## Спеки (параллельно)

- `docs/a9b-camera-markers-design.md` — follow (`CameraFollowStep=14`), `D`
  переходы, depth, маркеры/health bars/offscreen, расхождение `+Y`/`−Y`.
- `docs/a9b-navigation-maneuvers-design.md` — маршруты зон, сенсоры 8 направлений
  (раз в 4 тика, пороги), пять манёвров, фазы A9b2/A9b3.

## Проверка

`arcade markers: ships 4 visible 1`; Vita3K **PASS**; VPK 1 179 483 B.
Release и ASan — **58/58**.

## Отложено

- Перепроекция карты под follow-камеру (сейчас карта A4 с фиксированной камерой),
  health bars/offscreen, навигация/манёвры, полное оружие, `repel_overlaps`.
