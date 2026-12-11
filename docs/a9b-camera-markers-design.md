# A9b — аркада: follow-камера и маркеры кораблей

Проектировочный документ (read-only исследование). `port/cpp`, существующие
документы и исходники не менялись; создан только этот файл. Задача — зафиксировать,
как нативная аркада строит камеру-слежение, проецирует точки сферы и ставит
маркеры кораблей/offscreen-стрелки, и предложить C++-API для среза A9b.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source/arcade`; ссылки на порт —
`port/cpp`. Углы — в градусах, если явно не сказано иное; тик — 20 мс
(`ab_MainForm.pas:590`). Близкие по теме документы:
`docs/a4-arcade-projection-design.md` (проекция/горизонт),
`docs/a9-arcade-hud-markers-design.md` (маркеры/HUD),
`docs/a9a-arcade-loop-slice-plan.md` и `docs/a9b-arcade-extensions-plan.md`
(план среза).

## 0. Краткий итог

| Элемент | Как в оригинале | Источник |
|---|---|---|
| Состояние камеры | `SphereViewState` (`lon/polar/bearing`) + `SphereCameraDistance` | `ab_Global.pas:80,95-101` |
| Инициализация | `view = player.state`, `bearing = 0`, `D = R + 20000` | `ab_MainForm.pas:2414-2417` |
| Follow | до `CameraFollowStep = 14` arc units за тик, по кратчайшей дуге | `ab_Global.pas:100`, `ab_MainForm.pas:2816-2825` |
| Базис | `c = Sph(lon_v,polar_v,1)`, `f = -c`, `r = cross(uh,f)`, `u = cross(f,r)` | `ab_Global.pas:165-175,421-438` |
| Roll | `bearing` — поворот view-space после LookAt: `P * Rz(bearing) * V` | `ab_MainForm.pas:2883-2884` |
| Проекция | `xv=dot(p,r)`, `yv=dot(p,u)`, `zv=D-dot(p,c)`, `k=Scale*cot(fov/2)` | `ab_Global.pas:405-418`, A4 §2.2 |
| Игрок в центре | при `view.lon/polar = player.lon/polar`: `(480,272)` | следствие формул; A4 §3.1 |
| Горизонт | `depth < horizon_depth`, при `R=1000,D=2300` → `0.5511760966` | `ab_Global.pas:309-341`, A4 §6.4 |
| Маркер корабля | GAI-спрайт `Visual`, размер `EffectOriginSpread`, depth 20/30 | `ab_Ship.pas:216-249,653-760` |
| Health bar | ширина `EffectOriginSpread`, высота 3, красный/синий + белый низ | `ab_MainForm.pas:3061-3148` |
| Offscreen | пеленг в экранных координатах, 8 секторов, отступ 30 px | `ab_Ship.pas:728-757` |
| Порт | `ArcadeCamera` + `project_point` + маркеры-прямоугольники | §4 |

Главный риск: **знак экранного Y**. Нативно `ScreenY = center + Round(Projected.Y)`
(`ab_Polygon.pas:226-229`), а текущий слайс использует `y = 272 - py`
(`srhd_vita_slice.cpp:2432`) — вертикальное зеркало. Подробности и рекомендация
— §2.4 и §6.1.

## 1. Состояние камеры и базис

### 1.1 Что хранится

Нативная камера — не отдельная структура, а глобальные переменные:

| Переменная | Смысл | Источник |
|---|---|---|
| `SphereViewState.LongitudeDegrees` | долгота камеры, `[0,360)` | `ab_Global.pas:80` |
| `SphereViewState.PolarAngleDegrees` | полярный угол камеры, `0..180` | `ab_Global.pas:80` |
| `SphereViewState.BearingDegrees` | roll/курс камеры в view-space | `ab_Global.pas:80` |
| `SphereCameraDistance` (`D`) | расстояние от центра сферы до камеры | `ab_Global.pas:96` |
| `SphereRadius` (`R`) | радиус сферы, по умолчанию 1000 | `ab_Global.pas:95` |
| `SphereFieldOfView` | `88` (°, параметр матрицы) | `ab_Global.pas:99` |
| `CameraFollowStep` | `14` arc units/тик | `ab_Global.pas:100` |
| `CameraLookAheadDistance` | `0` (в A9b не используется) | `ab_Global.pas:101` |
| `SphereProjectedRadius` | проекция `(R,0,0)`, не радиус силуэта | `ab_Global.pas:113,331-333` |
| `SphereHorizonDepth` | глубина горизонта | `ab_Global.pas:115,324` |

Каждый кадр строит `SphereViewMatrix`, `SpherePerspectiveMatrix`,
`SphereProjectionMatrix` (`ab_Global.pas:81-83`) и вызывается
`UpdateSphereProjectionMetrics` (`ab_MainForm.pas:2888`).

Соглашения сферы (`ab_Global.pas:29-35,165-175`):

```text
p = SphericalToVector3D(lon, polar, R)
  = ( R*sin(lon)*sin(polar),
      -R*cos(polar),
      -R*cos(lon)*sin(polar) )
```

`polar=0` — `-Y` («север»/верх в каноническом виде), `90` — экватор,
`180` — `+Y` («юг»/низ). `lon=0` смотрит в `-Z`, рост `lon` — к `+X`.

### 1.2 Инициализация и переходы `D`

`TfAB.EnterCurrentSpace` (`ab_MainForm.pas:2147-2425`) ставит:

```text
SphereViewState := PlayerArcadeShip.State;   // lon/polar игрока
SphereViewState.BearingDegrees := 0;         // roll сброшен
SphereCameraDistance := SphereRadius + SphereFarCameraOffset;  // R + 20000
TransitionSpeed := 500;
ArcadeViewMode := 3;                          // режим входа в бой
```

Источники: `ab_MainForm.pas:2414-2417`; константа `SphereFarCameraOffset=20000`
— `ab_Global.pas:98`.

Дальше `D` меняется по режимам:

**Режим 3 (вход в бой, `D` уменьшается; `ab_MainForm.pas:2698-2711`):**

```text
Step := Max(10, (D - (R + SphereNearCameraOffset)) / 20);
if Step > TransitionSpeed then Step := Min(Step, TransitionSpeed + 50)
else if Step < TransitionSpeed then Step := Max(Step, TransitionSpeed - 10);
TransitionSpeed := Step;
D := D - Step;
if D <= R + SphereNearCameraOffset then begin
  D := R + SphereNearCameraOffset;   // R + 1300 = 2300
  ResetBattleControls;               // ArcadeViewMode := 0 (ab_MainForm.pas:2050)
end;
```

**Режим 1 (выход на карту, `D` растёт; `ab_MainForm.pas:2712-2725`):**

```text
Step := 1000;
if Step > TransitionSpeed then Step := Min(Step, TransitionSpeed + 20)
else if Step < TransitionSpeed then Step := Max(Step, TransitionSpeed - 5);
TransitionSpeed := Step;
D := D + Step;
if D >= R + SphereFarCameraOffset then begin
  D := R + SphereFarCameraOffset;    // R + 20000 = 21000
  EnterMapView;                      // D := 1000 + NearOffset (ab_MainForm.pas:2116-2117)
end;
```

`BeginMapTransition` (`ab_MainForm.pas:2056-2070`) включает режим 1 и ставит
`TransitionSpeed := 10`; `EnterCurrentSpace` — режим 3 и `TransitionSpeed := 500`.
`near/far` **всегда** пересчитываются от текущего `D`:

```text
near = D - R - 100
far  = D + R + 100
```

(`ab_MainForm.pas:2885-2886`, `ab_Global.pas:318-319`). При `D=2300`,
`R=1000`: `near=1200`, `far=3400`; при `D=21000`: `near=19900`, `far=22100`.

Числа для проверки перехода (детерминированно, `R=1000`):

| Режим | Старт | Первые шаги `D` | Шагов до цели |
|---|---|---:|---:|
| 3 | `D=21000`, `TS=500` | `20450, 19850, 19200, 18500, ...` | 29 (до `2300`) |
| 1 | `D=2300`, `TS=10` | `2330, 2380, 2430, 2480, ...` | 43 (до `21000`) |

(`TS` — `TransitionSpeed`; шаги 3-го режима растут до ~772, затем падают по
мере приближения.)

### 1.3 `bearing`: roll камеры, а не направление follow

`bearing` — это **roll вокруг оси взгляда**, применяемый после LookAt:

```text
ViewMat  = Rz(bearing) * View
ProjMat  = Persp * ViewMat
```

(`ab_MainForm.pas:2883-2887`; `Rz` — `ab_Global.pas:391-402`). Он не меняет
позицию камеры и не влияет на глубину горизонта. В экранных координатах roll
даёт:

```text
b  = radians(bearing)
xr =  cos(b)*xv + sin(b)*yv
yr = -sin(b)*xv + cos(b)*yv
```

Поведение `bearing`:

- при входе в пространство сбрасывается в `0` (`ab_MainForm.pas:2415`);
- в режиме 0 (`ArcadeViewMode=0`) клавиши поворота добавляют `±0.3`/тик:
  `SphereViewState.BearingDegrees ±= 0.3` (`ab_MainForm.pas:2753-2761`);
- follow **не обновляет** `SphereViewState.BearingDegrees`: процедура
  `AdvanceSphericalBearingState` вызывается с локальной `BearingDegrees`, а
  результат в `SphereViewState.BearingDegrees` не записывается
  (`ab_MainForm.pas:2823-2825`);
- в режиме 4 (Keller) принудительно `SphereViewState.BearingDegrees := 0`
  (`ab_MainForm.pas:2842`).

Отсюда важное разделение: **долгота/полярность камеры** следуют за позицией
игрока, а **bearing** — отдельный roll. Курс самого игрока (`State.BearingDegrees`)
в базис камеры не копируется; он влияет на ориентацию спрайта
(`GetProjectedHeading`, `ab_Object.pas:163-179`) и на offscreen-пеленг (§3.3).

### 1.4 Точная формула follow-шага

Нативный код (`ab_MainForm.pas:2816-2825`), режимы 0 и 3:

```text
State := PlayerArcadeShip.State;
State := AdvanceSphericalStateOnCurrentSphere(State, CameraLookAheadDistance); // 0
Bearing := GetSphericalBearingAndDistance(SphereViewState, State);
if Bearing.Distance > CameraFollowStep then Bearing.Distance := CameraFollowStep;
BearingDegrees := WrapHeadingDegrees(SphereViewState.BearingDegrees +
                                     Bearing.BearingDeltaDegrees);
AdvanceSphericalBearingState(SphereViewState.LongitudeDegrees,
                             SphereViewState.PolarAngleDegrees,
                             BearingDegrees, SphereRadius, Bearing.Distance);
```

Смысл шагов:

1. `State` — цель (позиция игрока; `CameraLookAheadDistance=0` ничего не двигает,
   при ненулевом — цель сдвигается вперёд по курсу игрока).
2. `GetSphericalBearingAndDistance(view, state)` (`ab_Global.pas:300-306`)
   возвращает `BearingDeltaDegrees` **относительно** `view.bearing` и
   `Distance` — длину дуги до цели.
3. Дуга клампится до `CameraFollowStep=14` (`ab_Global.pas:100`).
4. `BearingDegrees := view.bearing + delta` — это абсолютный travel-bearing
   камеры к цели (эквивалент `bearing_to(view, goal)` из `sph.hpp`).
5. `AdvanceSphericalBearingState` (`ab_Global.pas:188-227`) двигает `lon/polar`
   камеры вдоль этой дуги; локальная `BearingDegrees` обновляется, но
   `view.bearing` остаётся прежним.

Эквивалент на существующем `sph.hpp`/`sph.cpp`:

```cpp
void camera_follow_step(ArcadeCamera& camera,
                        const SphericalState& target,
                        double sphere_radius) {
  if (!camera.follow) return;
  SphericalState goal = target;
  if (camera.look_ahead != 0.0) {
    goal = advance_along_bearing(goal, goal.bearing, camera.look_ahead,
                                 sphere_radius);
  }
  const double distance = std::min(
      spherical_distance(camera.view, goal, sphere_radius),
      camera.follow_step);
  if (distance <= 0.0) return;
  const double travel = bearing_to(camera.view, goal);
  camera.view = advance_along_bearing(camera.view, travel, distance,
                                      sphere_radius);
  // advance_along_bearing сохраняет camera.view.bearing (roll).
}
```

(`spherical_distance` — `sph.cpp:52-63`, `bearing_to` — `sph.cpp:65-95`,
`advance_along_bearing` — `sph.cpp:133-141`; `advance_along_bearing` сохраняет
собственный `bearing` состояния, поэтому roll камеры не меняется.)

Режим 4 (Keller) отличается только клампом `CameraFollowStep * 2 = 28` и
сбросом `bearing := 0` (`ab_MainForm.pas:2836-2842`); в A9b его можно не
реализовывать.

**Следствие для «центрирования».** `CameraFollowStep=14` больше максимальной
скорости игрока в срезе (`max_speed=11`, A9a). Поскольку follow выполняется
после `Advance` кораблей (сначала `Obj.UpdateState/Advance`, затем блок 2816),
камера за один тик закрывает всё перемещение игрока (≤11 < 14) и игрок
оказывается точно в центре. Лаг остаётся только после телепорта/сброса, когда
исходная дистанция больше 14: тогда нужно `ceil(distance/14)` тиков.

### 1.5 Базис камеры

Позиция камеры и up-hint (`ab_MainForm.pas:2877-2882`):

```text
C  = D * c,                 c  = SphericalToVector3D(lon_v, polar_v, 1)
C  = D * SphericalToVector3D(lon_v, polar_v, 1)
Target = (0,0,0)
UpHint = SphericalToVector3D(lon_v, polar_v + 90, 1)
```

`BuildLookAtMatrix` (`ab_Global.pas:421-438`):

```text
Forward = normalize(Target - C) = -c
Right   = normalize(cross(UpHint, Forward))
Up      = normalize(cross(Forward, Right))
```

Так как `c` и `UpHint` ортонормированы, `|cross(UpHint, -c)| = 1`, поэтому
`Right` уже единичный (нормировку всё равно оставляем для численной
устойчивости). View-базис:

```text
r = Right
u = Up
f = Forward = -c
```

Матрица LookAt (строки, column-major хранение `TMatrix4D`):

```text
V = [ r.x  r.y  r.z  -dot(r,C)
      u.x  u.y  u.z  -dot(u,C)
      f.x  f.y  f.z  -dot(f,C)
      0    0    0    1 ]
```

(`ab_Global.pas:421-438`; хранение `Matrix[Column][Row]` — `ab_Global.pas:26-27`.)
Для канонической камеры `lon_v=0`, `polar_v=90`:

```text
c=(0,0,-1), f=(0,0,1), UpHint=(0,1,0), r=(1,0,0), u=(0,1,0)
```

то есть `xv=x`, `yv=y`, `zv=D+z`.

Итоговый view-basis с roll:

```text
xv = dot(p, r)
yv = dot(p, u)
zv = D - dot(p, c)          // == dot(p, f) + D
b  = radians(bearing)
xr =  cos(b)*xv + sin(b)*yv
yr = -sin(b)*xv + cos(b)*yv
```

## 2. Проекция точки сферы

### 2.1 Точная свёрнутая формула

Вход: `p = SphericalToVector3D(lon, polar, R)`; камера `(lon_v,polar_v,bearing_v,D)`;
`R`, `fov`, `Scale`, центр `(cx,cy)`.

```text
near = D - R - 100
far  = D + R + 100

c  = unit(Sph(lon_v, polar_v, 1))
f  = -c
uh = unit(Sph(lon_v, polar_v + 90, 1))
r  = unit(cross(uh, f))
u  = cross(f, r)                    // уже единичный

xv = dot(p, r)
yv = dot(p, u)
zv = D - dot(p, c)                  // > near для передней шапки

b  = radians(bearing_v)
xr =  cos(b)*xv + sin(b)*yv
yr = -sin(b)*xv + cos(b)*yv

Cf = cos(radians(fov)/2)
Sf = sin(radians(fov)/2)
k  = Scale * Cf / Sf                // == Scale * cot(fov/2)
Q  = Sf / (1 - near/far)

W     = Sf * zv                     // W > 0 для видимых точек
x_off = k * xr / zv
y_off = k * yr / zv
depth = Q * (zv - near) / W
      = (zv - near) / (zv * (1 - near/far))

sx = cx + x_off                     // нативно: +Y мира идёт вниз
sy = cy + y_off
```

Источники: `BuildLookAtMatrix` — `ab_Global.pas:421-438`;
`BuildPerspectiveProjectionMatrix` — `ab_Global.pas:404-418`;
`BuildZAxisRotationMatrix` — `ab_Global.pas:390-402`;
`ProjectPointByMatrix` — `ab_Global.pas:569-632`; `near/far` —
`ab_MainForm.pas:2885-2886`.

Для `R=1000`, `D=2300`, `fov=88`, `Scale=960`:

```text
near = 1200, far = 3400
k    = 960 / tan(44°) = 994.109101238947
horizon_depth = 0.551176096630642
```

### 2.2 Игрок в центре

Пусть `view.lon/polar = player.lon/polar`. Тогда `p = R*c`, и

```text
xv = dot(R*c, r) = 0
yv = dot(R*c, u) = 0
zv = D - dot(R*c, c) = D - R
depth = (D - R - near) / ((D - R) * (1 - near/far))
      = (1300 - 1200) / (1300 * (1 - 1200/3400))
      = 0.118881118881
sx = cx = 480
sy = cy = 272
```

Это верно при любом `bearing`: roll вращает `xv/yv` вокруг нуля и не сдвигает
центр. Если камера отстаёт (`view.lon/polar != player.lon/polar`), игрок
смещён от центра; максимальный лаг ограничен дугой 14 units, то есть
`14/R` рад ≈ `0.802°`. При `D=2300` это даёт порядка `~11 px` на 14 units
смещения (точное значение зависит от направления).

### 2.3 Горизонт, задняя полусфера и клип

Горизонт — касательная плоскость сферы:

```text
dot(p, c) = R^2 / D
zv_h      = D - R^2 / D
depth_h   = (zv_h - near) / (zv_h * (1 - near/far))
front     = depth < depth_h          // строгое <
```

(`ab_Global.pas:309-341`; A4 §2.4/§6.4). Для `R=1000`, `D=2300`:
`zv_h = 1865.217391304`, `depth_h = 0.551176096631`.

Видимость для маркеров/кораблей в срезе:

```text
valid = finite(zv) && finite(depth) && zv > near && zv <= far
on_screen = valid && front && 0 <= sx < viewport_width && 0 <= sy < viewport_height
```

Дополнительно:

- **Задняя полусфера для карты.** Текущий слайс отсекает карту по `wz >= 0`
  (`srhd_vita_slice.cpp:2422-2424`). В общем виде это `dot(p, c) <= 0`, то есть
  полушарие дальше 90° от камеры. Это **шире**, чем горизонт: горизонт
  отсекает уже при `dot(p,c) <= R^2/D` (угол `acos(R/D) ≈ 64.23°`).
- **Корабли за горизонтом.** Нативно они не отсекаются, а рисуются «задним»
  вариантом: alpha 128, размер вдвое меньше, `ShipBackDepth=30`
  (`ab_Ship.pas:681-705`). Срез A9a для простоты их **не рисует**
  (`front`-тест). Это осознанное упрощение; если нужен паритет — рисовать
  бледный уменьшенный маркер.
- **W.** `W = Sf*zv`; при `zv > near > 0` он положителен, но в C++ всё равно
  проверяем `abs(W) > 1e-12` и `finite`.
- **Пиксели.** Оригинал использует `WorldCenter + Round(Projected.X/Y)`
  (`ab_Polygon.pas:226-229`). `WorldCenterX/Y = MapPanel.ClientSize div 2`
  (`ab_MainForm.pas:405-406`), для 960×544 — `(480,272)`.

### 2.4 Численная таблица и знак Y

Каноническая камера `lon_v=0`, `polar_v=90`, `bearing=0`, `R=1000`, `D=2300`,
`fov=88`, `Scale=960`, центр `(480,272)`. Знак — **нативный** (`sy = cy + y_off`):

| Точка | `sx` | `sy` | `depth` | `front` |
|---|---:|---:|---:|---|
| игрок `Sph(0,90,R)` | `480.000000` | `272.000000` | `0.118881119` | да |
| восток `Sph(1,90,R)` | `493.344280` | `272.000000` | `0.119048233` | да |
| север `Sph(0,89,R)` | `480.000000` | `258.655720` | `0.119048233` | да |
| юг `Sph(0,91,R)` | `480.000000` | `285.344280` | `0.119048233` | да |
| восток 10° `Sph(10,90,R)` | `611.254753` | `272.000000` | `0.135359969` | да |
| север 10° `Sph(0,80,R)` | `480.000000` | `140.745247` | `0.135359969` | да |
| горизонт `Sph(64.2329,90,R)` | `~960.000` | `272.000000` | `0.551176097` | нет (строго) |
| `Sph(90,90,R)` | `912.221348` | `272.000000` | `0.739130435` | нет |
| дальний полюс `Sph(180,90,R)` | `480.000000` | `272.000000` | `0.983471074` | нет |

Проверка камеры не на экваторе: `lon_v=30`, `polar_v=60`, `bearing=0`,
`Scale=960` (сравните с A4 §6.3, где те же смещения при `Scale=1024`):

| Точка | `sx` | `sy` | `depth` | `front` |
|---|---:|---:|---:|---|
| `Sph(30,60,R)` | `480.000000` | `272.000000` | `0.118881119` | да |
| `Sph(35,55,R)` | `534.322977` | `204.497993` | `0.125983723` | да |
| `Sph(20,70,R)` | `357.809524` | `396.687248` | `0.148492062` | да |

**Знак Y — важное расхождение.** Нативно `sy = cy + y_off`
(`ab_Polygon.pas:226-229`; A4 §1.3/§2.2; A2 §4.2, где явно сказано, что `+`
не опечатка). Текущий слайс считает `y = lround(272.0 - py)` —
вертикальное зеркало (`srhd_vita_slice.cpp:2429-2432`). При этом A9 §5.1 H2
ожидает `y=272+133.955917*0.9375=397.58` для `Sph(20,80)`, то есть уже
использует зеркальный знак, а A4 §6.2 для той же точки даёт `y_off=-133.955917`
(нативный `sy=146.42`). Смешивать два соглашения нельзя: карта, маркеры,
health-бары и offscreen-стрелки должны использовать один знак. Для паритета с
оригиналом ниже принят нативный `+`; если срез сохраняет `−`, нужен явный
флаг `screen_y_up`/перевёрнутая карта и перебазирование golden-тестов.

## 3. Маркеры кораблей и offscreen

### 3.1 Маркер корабля (нативно)

`TabShip` хранит `Visual: TObjectSE`, `OffscreenMarker: TObjectSE`,
`OffscreenLabel: TObjectGI`, `VisualDiameter: Integer`
(`ab_Ship.pas:9-14`). Видимый «маркер» — это GAI-спрайт `Ship2`/`Ruins`:

- `CreateSpaceObjectByName('Ship2', GraphKey, ...)`;
- `VisualDiameter := Diameter`;
- `EffectOriginSpread := GiScalePixels(VisualDiameter)`;
- `CollisionRadius := Diameter / 2 * 1.1`;
- `GiScalePixels` в этой сборке — тождественная функция.

Источники: `ab_Ship.pas:216-249`; типичные диаметры: игрок —
`GetPlayer.Graphic.Size.X` (`ab_MainForm.pas:430-441`), ИИ —
`Round(RemapClamped(Hitpoints,150,900,50,80))` (`ab_Space.pas:235,317`).

Позиция и глубина (`ab_Ship.pas:653-727`):

```text
Position := GetWorldPosition;                       // ab_Object.pas:124-129
Position := ProjectPointByMatrix(SphereProjectionMatrix, Position);
Visual.SetPosition(MakePointF(Position.X, Position.Y));
```

Перед горизонтом (`IsDepthBeforeSphereHorizon` истинно):

- alpha `255 * invisibility * HorizonAlpha`;
- размер `EffectOriginSpread` (полный);
- `Visual.SetDepth(ShipFrontDepth=20)`, хвост `21`.

За горизонтом:

- alpha `128 * invisibility * HorizonAlpha`;
- размер `EffectOriginSpread div 2` (вдвое меньше);
- `Visual.SetDepth(ShipBackDepth=30)`, хвост `31`.

Источники: `ab_Ship.pas:665-705`; константы `ab_Global.pas:117-120`;
`IsDepthBeforeSphereHorizon` — `ab_Global.pas:337-341`.

`HorizonAlpha` — плавное затухание у горизонта (`ab_Ship.pas:665-671`):

```text
depth <= horizon && depth > far_horizon:
    (horizon - depth) / (horizon - far_horizon)
depth > horizon && depth < near_horizon:
    (horizon - depth) / (horizon - near_horizon)
иначе 1
```

Невидимость: `BonusTicks[abkInvisibility] > 0 && RevealTicks <= 0` →
alpha 0.2 (враг) / 0.5 (игрок); сам игрок исключён
(`ab_Ship.pas:672-680`, `ab_Global.pas:143-144`).

### 3.2 Health bar

`TfAB.DrawShipHealthBars` (`ab_MainForm.pas:3061-3148`) — единственный
health-индикатор в 3D-бою. Условия (`ab_MainForm.pas:3077-3079`):

```text
Ship.Visual <> nil
and Ship.Visual.IsAttachedToSpace
and Ship.Visual.GetDepth = ShipFrontDepth   // только перед горизонтом
and Ship.StateCC
and (not invisible or revealed or Ship = PlayerArcadeShip)
```

Геометрия (`ab_MainForm.pas:3081-3089`):

```text
CenterX    = Round(Visual.Position.X) + WorldCenterX
CenterY    = Round(Visual.Position.Y) + WorldCenterY
Width      = Ship.EffectOriginSpread          // = VisualDiameter, px
Height     = 3
FilledWidth= Round(Health / MaxHealth * Width)
x0         = CenterX - Width div 2
y0         = CenterY + EffectOriginSpread div 2
```

Заливка: заполненная часть — красный `$FFFF0000`, пустая — синий
`$FF0000FF`; нижние вершины треугольников — белые `$FFFFFFFF`
(`ab_MainForm.pas:3092-3145`). В BGRA-порту:
`Color{255,0,0,255}`, `{0,0,255,255}`, `{255,255,255,255}`.

Бар привязан к квадрату спрайта (`EffectOriginSpread`), а не к
`CollisionRadius`. Для среза в `Ship` нужен `visual_diameter` (по умолчанию 64
для игрока, 50–80 для ИИ) — см. §4.5.

### 3.3 Offscreen-маркер

Поля: `OffscreenMarker: TObjectSE`, `OffscreenLabel: TObjectGI`
(`ab_Ship.pas:12-13`). Позиционирование — `TabShip.UpdateVisuals`,
`ab_Ship.pas:728-757`, только при `PlayerArcadeShip <> nil` и
`OffscreenMarker <> nil`. В реконструкции есть только `Free`
(`ab_Ship.pas:184-193`) и позиционирование; **код создания маркера/подписи
отсутствует**, поэтому ассет, размер, цвет и условие «скрыть, когда корабль на
экране» неизвестны.

Алгоритм:

1. `Position := PlayerArcadeShip.GetWorldPosition`, затем
   `ProjectPointByMatrix` — проекция игрока (`ab_Ship.pas:730-732`).
2. `Bearing := PlayerArcadeShip.BearingAndDistanceTo(Self)`
   (`ab_Ship.pas:733`) — пеленг от игрока к цели с `BearingDeltaDegrees`
   относительно курса игрока (`ab_Object.pas:155-160`,
   `ab_Global.pas:259-282`).
3. `Δ := WrapHeadingDegrees(PlayerArcadeShip.GetProjectedHeading(Position) +
   Bearing.BearingDeltaDegrees)`; затем нормализация в `(-180,180]`
   (`ab_Ship.pas:734-735`). `GetProjectedHeading` — экранный пеленг от
   спроецированного игрока к точке в 10 units впереди по курсу игрока
   (`ab_Object.pas:163-179`); `PointBearingDegrees` — 0 вверх, по часовой
   (`aMyFunction.pas:399-404`).
4. `ViewSize := ArcadeBattleScreen.WorldPanel.ClientSize` — для 960×544 это
   `960×544` (`ab_Ship.pas:736`).
5. Позиция в локальных координатах `WorldPanel` (центр `(0,0)`) по таблице
   ниже; экран `= (480 + x, 272 + y)`.
6. `OffscreenLabel.SetPosition(TruncatePointF(OffscreenMarker.Position))`
   (`ab_Ship.pas:754`).
7. Угол стрелки: `HeadingDegreesToByte(WrapHeadingDegrees(
   PointBearingDegrees(marker, Visual) - Bearing.BearingDeltaDegrees))`; при
   совпадении позиций — `0` (`ab_Ship.pas:755-757`).

Кусочная карта (`mx = W/2 - 30 = 450`, `my = H/2 - 30 = 242`,
`ab_Ship.pas:737-753`):

| `Δ` (град.) | Локально `x` | Локально `y` | Строки |
|---|---:|---:|---|
| `[0,45]` | `mx * Δ/45` | `-my` | `737-740` |
| `[-45,0)` | `mx * Δ/45` | `-my` | `737-740` |
| `[135,180]` | `(180-Δ)/45 * mx` | `+my` | `741-742` |
| `[-180,-135]` | `-(180+Δ)/45 * mx` | `+my` | `743-744` |
| `(45,90]` | `+mx` | `my * (Δ-90)/45` | `745-748` |
| `(90,135]` | `+mx` | `my * (Δ-90)/45` | `745-748` |
| `[-90,-45)` | `-mx` | `(-Δ-90)/45 * my` | `749-750` |
| `[-135,-90)` | `-mx` | `(-Δ-90)/45 * my` | `751-752` |
| иначе | `100` | `100` | `753` |

Контрольные точки при 960×544 (`screen = (480+x, 272+y)`):

| `Δ` | Локально | Экран |
|---:|---|---|
| `0` | `(0,-242)` | `(480,30)` |
| `30` | `(300,-242)` | `(780,30)` |
| `45` | `(450,-242)` | `(930,30)` |
| `60` | `(450,-161.333)` | `(930,110.667)` |
| `90` | `(450,0)` | `(930,272)` |
| `135` | `(450,242)` | `(930,514)` |
| `180` | `(0,242)` | `(480,514)` |
| `-45` | `(-450,-242)` | `(30,30)` |
| `-90` | `(-450,0)` | `(30,272)` |
| `-135` | `(-450,242)` | `(30,514)` |
| `-180` | `(0,242)` | `(480,514)` |

Упрощение для среза: если камера стоит точно на игроке и `bearing_v=0`, то
`GetProjectedHeading ≈ player.bearing`, и

```text
Δ ≈ bearing_to(player, target) - bearing_v
```

то есть offscreen-стрелка направлена по абсолютному пеленгу на цель (с
поправкой на roll камеры). Для точного паритета лучше считать через
`projected_heading` (§4.4).

### 3.4 Предлагаемые маркеры в срезе

Спрайтов/GAI в срезе нет, поэтому — цветные прямоугольники/стрелки, как в A9a:

| Объект | Размер | Цвет (BGRA) | Условие |
|---|---|---|---|
| Игрок | 5×5 px | `{255,220,80,255}` | `valid && front` |
| ИИ/враг | 4×4 px | `{255,80,80,255}` | `valid && front` |
| Health bar | `width=clamp(round(visual_diameter),4,200)`, `h=3` | красный/синий + белая нижняя кромка | `valid && front` (при `health>0`; иначе визуал обычно уже отцеплен) |
| Offscreen враг | ромб/треугольник 5×5 | `{255,80,80,255}` | `!on_screen` |
| Offscreen союзник/цель | 5×5 | `{255,220,80,255}` | `!on_screen` |
| Подпись (опц.) | `draw_text` 1× | белый/жёлтый | рядом с offscreen-маркером |

Правила:

- маркеры рисуются **после** карты; health-бары — после маркеров; offscreen
  стрелки — после бар; HUD — последним;
- для `!valid` (за near/far/NaN) не рисуется ничего;
- для `valid && !front` (за горизонтом) в срезе A9a — ничего; offscreen-стрелка
  рисуется, если корабль не на экране (`!on_screen`), включая случай
  «за горизонтом»;
- размеры можно масштабировать по глубине
  `size = clamp(round(base * (D - R) / zv), 2, 8)` — это улучшение, не паритет:
  оригинальный спрайт имеет постоянный `VisualDiameter` в пикселях;
- health bar: `x = round(sx) - width/2`,
  `y = round(sy) + round(spread/2)`; `filled = round(health/max*width)`;
  красный `[x, x+filled)`, синий `[x+filled, x+width)`, белая нижняя строка
  `y+h-1`.

## 4. Предлагаемый C++ API

### 4.1 Где разместить

- Чистая математика камеры/проекции — в `srhd::game::arcade`
  (`port/cpp/include/srhd/game/arcade/camera.hpp` + `.cpp` или
  header-only `port/cpp/tools/arcade_camera.hpp`). Зависимостей от
  `srhd::ui`/`srhd::render` нет, поэтому её можно host-тестировать.
- Растеризация (`fill_rect`, `draw_text`, текстуры) — только в слайсе
  `port/cpp/tools/srhd_vita_slice.cpp` рядом с текущими `project`/`draw_line`
  (`srhd_vita_slice.cpp:2405-2459`).

Рекомендация: положить `ArcadeCamera`/`project_point` в
`include/srhd/game/arcade/camera.hpp`, чтобы тесты не зависели от `tools/`.
Ядро `World` при этом остаётся headless: камера читает `Ship::state`.

### 4.2 `ArcadeCamera`

```cpp
namespace srhd::game::arcade {

struct Vec3d { double x = 0.0, y = 0.0, z = 0.0; };

struct ArcadeCamera {
  SphericalState view;            // lon/polar — позиция, bearing — roll
  double sphere_radius = 1000.0;
  double camera_distance = 2300.0;   // R + near offset
  double fov_deg = 88.0;
  double projection_scale = 960.0;   // ширина viewport
  double viewport_width = 960.0;
  double viewport_height = 544.0;
  double follow_step = 14.0;         // CameraFollowStep
  double look_ahead = 0.0;           // CameraLookAheadDistance
  bool follow = true;

  double near_plane() const {
    return camera_distance - sphere_radius - 100.0;
  }
  double far_plane() const {
    return camera_distance + sphere_radius + 100.0;
  }
  double center_x() const {
    return static_cast<double>(static_cast<int>(viewport_width) / 2);
  }
  double center_y() const {
    return static_cast<double>(static_cast<int>(viewport_height) / 2);
  }
  double horizon_depth() const;
};

struct ArcadeProjected {
  bool valid = false;           // finite, near < zv <= far, W != 0
  bool front = false;           // depth < horizon_depth
  bool back_hemisphere = false; // dot(p,c) <= 0 (куллинг карты)
  double x = 0.0;               // экранный пиксель, центр уже включён
  double y = 0.0;
  double offset_x = 0.0;        // k*xr/zv
  double offset_y = 0.0;        // k*yr/zv
  double depth = 0.0;           // 0 near .. 1 far
  double view_z = 0.0;          // zv
};

ArcadeProjected project_point(const SphericalState& state, double radius,
                              const ArcadeCamera& camera);
ArcadeProjected project_vector(const Vec3d& p, const ArcadeCamera& camera);
double projected_heading_deg(const SphericalState& state,
                             const ArcadeCamera& camera);

} // namespace srhd::game::arcade
```

`view` переиспользует `SphericalState` из `sph.hpp:5-8` (поля
`longitude`, `polar`, `bearing`). `camera_distance` по умолчанию `R+1300`;
`near/far` — от текущего `D`.

### 4.3 `project_point` (точный псевдокод)

```text
near = cam.D - cam.R - 100
far  = cam.D + cam.R + 100

c  = spherical_to_vector(cam.view.longitude, cam.view.polar, 1)
f  = -c
uh = spherical_to_vector(cam.view.longitude, cam.view.polar + 90, 1)
r  = normalize(cross(uh, f))
u  = normalize(cross(f, r))

xv = dot(p, r)
yv = dot(p, u)
zv = cam.D - dot(p, c)

if !finite(zv) || zv <= near || zv > far: return invalid

b  = radians(cam.view.bearing)
xr =  cos(b)*xv + sin(b)*yv
yr = -sin(b)*xv + cos(b)*yv

Sf = sin(radians(cam.fov_deg) / 2)
Cf = cos(radians(cam.fov_deg) / 2)
W  = Sf * zv
if !finite(W) || abs(W) < 1e-12: return invalid

k     = cam.projection_scale * Cf / Sf
Q     = Sf / (1 - near / far)
depth = Q * (zv - near) / W
if !finite(depth) || depth < 0 || depth > 1: return invalid

offset_x = k * xr / zv
offset_y = k * yr / zv
x = cam.center_x() + offset_x      // нативно; см. §2.4
y = cam.center_y() + offset_y
front = depth < cam.horizon_depth()
back_hemisphere = dot(p, c) <= 0
return { valid=true, front, back_hemisphere, x, y, offset_x, offset_y,
         depth, view_z=zv }
```

`horizon_depth`:

```text
zh = cam.D - cam.R*cam.R / cam.D
Sf = sin(radians(cam.fov_deg) / 2)
Q  = Sf / (1 - near/far)
return Q * (zh - near) / (Sf * zh)
```

`projected_heading_deg` (аналог `GetProjectedHeading`, 10 units вперёд):

```text
fwd = advance_along_bearing(state, state.bearing, 10, cam.R)
a   = project_point(state, cam.R, cam)
b   = project_point(fwd, cam.R, cam)
if !a.valid || !b.valid || (a.x==b.x && a.y==b.y): return 0
return wrap_heading(degrees(atan2(b.x-a.x, -(b.y-a.y))))
```

Для offscreen-пеленга:

```text
delta   = heading_difference(player.bearing,
                             bearing_to(player, target.state))
delta   = wrap_signed(projected_heading_deg(player, cam) + delta)
anchor  = offscreen_anchor(delta, {W, H, margin=30})
```

`wrap_signed` — нормализация в `(-180,180]` (ср. `aMyFunction.pas:427-435`).

### 4.4 `camera_follow_step`

См. §1.4. Сигнатура:

```cpp
void camera_follow_step(ArcadeCamera& camera, const SphericalState& target);
```

Использование в слайсе (порядок важен):

```text
world.step();                       // UpdateState + Advance
camera_follow_step(camera, world.ships()[player_index].state);
render_map(frame, map, camera);     // если map перепроецируется
draw_ship_markers(frame, world, camera);
draw_hud(frame, world, camera);
```

На каждом тике `camera.view.bearing` не трогаем (roll). Если нужен «ship-up»
вид, можно отдельно ставить `camera.view.bearing = player.state.bearing`; это
отклонение от оригинала (там 0 + `±0.3`/тик по клавишам).

### 4.5 Растеризация в слайсе

```cpp
using srhd::slice::Image;
using srhd::ui::Color;

void draw_marker(Image& img, const ArcadeProjected& p, int w, int h, Color c);
void draw_health_bar(Image& img, const ArcadeProjected& p, double spread,
                     double health, double max_health);
void draw_edge_marker(Image& img, double x, double y, Color c);
```

- `draw_marker`: `fill_rect(img, lround(p.x) - w/2, lround(p.y) - h/2, w, h, c)`
  (ср. `srhd_vita_slice.cpp:2254`); вызывать только при `p.valid && p.front`.
- `draw_health_bar`: `width = clamp(lround(spread), 4, 200)`, `h=3`,
  `x = lround(p.x) - width/2`,
  `y = lround(p.y) + lround(spread/2)`,
  `filled = lround(health/max_health*width)`;
  `fill_rect` красный/синий, затем белая нижняя строка `y+h-1`.
- `draw_edge_marker`: экран `(lround(x), lround(y))`, ромб/треугольник 5×5;
  цвет по команде (`team`/`is_player`). Подпись — `draw_text`
  (`port/cpp/include/srhd/ui/text/font.hpp:28`), например `"!"` или
  `Ship::ScriptLabel`, если он появится.
- HUD: `draw_text(frame, "HP ...", ...)` (`srhd_vita_slice.cpp:2232`) и
  `fill_rect` для полосы (`:2254`); кэшировать в маленький `Image` и
  перерисовывать только при изменении `health`/`hostiles`/`objective`.
- Порядок: карта → корабли (по `depth` от дальних к ближним, либо слои 20/30)
  → health bars → offscreen → HUD. Клиппинг — на стороне `fill_rect`/`draw_text`.
- Для `Ship` добавить `double visual_diameter = 64.0;` (игрок 64, ИИ 50–80);
  width health-бара брать из него. Это поле — только рендер, `World` его не
  использует.

## 5. Детерминированный тест-план

Все тесты — host, без GPU. Камера по умолчанию: `R=1000`, `D=2300`,
`fov=88`, `Scale=960`, `viewport 960×544`, центр `(480,272)`, `bearing=0`,
`lon_v=0`, `polar_v=90`. Допуск для double — `1e-6`; для пикселей — `±1`.

| # | Сценарий | Вход | Ожидание |
|---|---|---|---|
| C1 | Игрок в центре | `view=(0,90,0)`, точка `Sph(0,90,R)` | `(480,272)`, `depth=0.118881118881`, `front=true` |
| C2 | Восточное смещение | точка `Sph(1,90,R)` | `(493.344280, 272)`, `depth=0.119048233181`, `front=true`, `offset_x=+13.344280` |
| C3 | Северное смещение | точка `Sph(0,89,R)` | `(480, 258.655720)`, `depth=0.119048233181`, `front=true`, `offset_y=-13.344280` |
| C4 | Roll камеры | `bearing=30`, точка `Sph(1,90,R)` | `(491.556485, 265.327860)` |
| C5 | За горизонтом | точка `Sph(90,90,R)` и `Sph(180,90,R)` | `front=false`; `depth=0.739130435` / `0.983471074`; маркер не рисуется |
| C6 | Near/far | точка на `near` и за `far` | `valid=false` |
| C7 | Follow-шаг | `view=(0,80,0)`, target `(0,90,0)` | за 1 тик дистанция `174.532926→160.532926`; за 13 тиков `view=(0,90,0)`, `bearing` не изменился; шаг ≤14 |
| C8 | Follow без лага | `view=target=(0,90,0)`, target сдвинут на 11 units по bearing 0 | после шага `view=target` (11 < 14), игрок в `(480,272)` |
| C9 | `D` вход | `D=21000`, `TS=500`, режим 3 | шаги `550,600,650,...`; за 29 тиков `D=2300`, без перелёта |
| C10 | `D` выход | `D=2300`, `TS=10`, режим 1 | шаги `30,50,70,...`; за 43 тика `D=21000`, без перелёта |
| C11 | Offscreen anchor | `Δ=0,30,45,60,90,135,180,-45,-90,-135,-180` | таблица §3.3; `Δ=0→(480,30)`, `Δ=90→(930,272)`, `Δ=180→(480,514)` |
| C12 | Offscreen-пеленг | камера `view=player`, `bearing=0`, цель на востоке `Sph(90,90,R)` | `Δ≈90`, anchor `(930,272)` |
| C13 | Health bar | `p=(480,272)`, `spread=64`, `health=32/64` | `x=448..512`, `y=304..306`, `filled=32`, красный `[448,480)`, синий `[480,512)` |
| C14 | 10 000 тиков | случайное движение/повороты | нет NaN/Inf, `valid`/`front` стабильны, камера не уходит за `near/far` |

Дополнительно:

- C1–C4 сравнить с полной 4×4-матрицей (`LookAt * Rz * Persp`) на тех же
  входах: `max|Δ| < 1e-9`.
- C5 проверить на точке ровно на горизонте
  (`Sph(64.2329,90,R)`): `depth≈0.551176097`, `front=false` (строгое `<`).
- C11 проверить, что для всех `Δ` результат лежит на границе с отступом 30 px
  (`x=±450` или `y=±242`) и что `fallback` не срабатывает.
- C1–C4 — при `bearing=0`; C4 отдельно фиксирует знак roll.
- Если срез сохраняет `y = 272 - py`, тесты C3/C4 должны ожидать зеркальные
  значения (`285.344280`, `278.672140` для C3/C4 при `Scale=960`); это
  временный compatibility-путь, не паритет. Рекомендуется перейти на нативный
  `+` и обновить A9 H2.

## 6. Риски и открытые вопросы

1. **Знак Y (главный).** Нативно `sy = cy + y_off` (`ab_Polygon.pas:226-229`,
   A4 §1.3, A2 §4.2), текущий слайс — `272 - py`
   (`srhd_vita_slice.cpp:2429-2432`), а A9 H2 уже использует зеркальный знак.
   Нужно выбрать один вариант и применить его к карте, маркерам, health-барам
   и offscreen-стрелкам; иначе корабли будут с противоположной стороны
   относительно карты.
2. **Задняя полусфера/горизонт.** Оригинал рисует корабли за горизонтом
   «задним» вариантом (alpha 128, half size, depth 30), а срез A9a их
   отсекает. Если нужен визуальный паритет — рисовать back-вариант; если
   важна простота/производительность — оставить `front`-cull и подсветить это
   в acceptance.
3. **Offscreen-маркер не восстановлен.** Нет кода создания `OffscreenMarker`/
   `OffscreenLabel` (`ab_Ship.pas:184-193` — только `Free`); неизвестны ассет,
   размер, цвет и условие «скрыть на экране». Таблица §3.3 — единственный
   проверенный факт (позиция/угол); остальное — предложение среза.
4. **Семантика `bearing`.** В оригинале `bearing` — roll камеры, а не курс
   игрока: он сбрасывается в 0, меняется на `±0.3`/тик клавишами поворота и не
   обновляется follow-шагом. Если срез поставит `camera.bearing =
   player.bearing`, корабль будет «смотреть вверх», но это отклонение от
   оригинала; offscreen-пеленг тоже изменится.
5. **`CameraFollowStep` и скорость.** `14 > max_speed=11`, поэтому в
   установившемся бою камера догоняет игрока за один тик. Если в A9b появятся
   бонусы/ускорения >14 units/тик, игрок начнёт отставать; тест C7/C8 должен
   это ловить.
6. **`D`-переходы.** Шаги зависят от `TransitionSpeed`, который инициализируется
   по-разному (`500` в `EnterCurrentSpace`, `10` в `BeginMapTransition`).
   Числа §1.2 верны только для этих стартов; при смене режима/скорости нужно
   пересчитать. `near/far` нельзя фиксировать.
7. **Размер маркера.** Оригинальный `VisualDiameter` — постоянный размер в
   пикселях; масштабирование `base*(D-R)/zv` — улучшение среза, а не паритет.
   Для health-бара ширина должна быть `visual_diameter`, а не `collision_radius`.
8. **`R` может быть не 1000.** Формулы работают для любого `R`,
   но численные константы (`horizon_depth=0.5511760966`, `k=994.1091`) — только
   для `R=1000,D=2300,fov=88`. `sphere_radius` брать из `ArcadeMap`/
   `WorldConfig` (`world.hpp:11`), `D` — `R+1300`.
9. **Округление.** Delphi `Round` — nearest-even; C++ `lround` — away-from-zero.
   На границах `.5` возможен `±1 px`; для golden-тестов использовать
   `nearbyint`/`FE_TONEAREST` или допуск `±1`.
10. **Где живёт камера.** A9a предлагает держать `ArcadeCamera` в слайсе; A9b
    для host-тестов удобнее вынести чистую математику в
    `srhd::game::arcade` без `ui`/`render`. Это не влияет на `World` API.
11. **`W` и near/far.** `ProjectPointByMatrix` не проверяет `W`; в C++ обязательна
    защита `abs(W) > 1e-12` и `finite`, иначе возможны `inf/NaN` на полюсах.
12. **HUD-кольца целей.** `UpdateShipStatusIcons` (`ab_MainForm.pas:3192-3438`)
    — это экранный список до 8 врагов/союзников (64×64, `RingWidth`), а не
    3D-маркеры; в A9b его можно не смешивать с offscreen-стрелками.

### Открытые вопросы

1. Какой знак Y фиксируем для A9b: нативный `+` (паритет, но нужно поправить
   слайс и A9 H2) или текущий `−` (совместимость с уже снятыми кадрами)?
2. Рисовать ли back-вариант кораблей за горизонтом (alpha 128/half size) или
   оставить cull, как в A9a?
3. Нужен ли `camera.bearing = player.bearing` для «ship-up» вида, или
   сохраняем нативный `0 + ±0.3`/тик?
4. Где размещаем `ArcadeCamera`: `tools/arcade_camera.hpp` (слайс) или
   `include/srhd/game/arcade/camera.hpp` (ядро, host-тесты)?
5. Нужны ли offscreen-подписи (`OffscreenLabel`) в A9b, или достаточно стрелок?
6. Масштабировать ли маркеры по глубине или оставить фиксированные 5×5/4×4?
7. Считать ли `visual_diameter` в `World`/`Ship` или передавать его из слайса
   как параметр рендера?
