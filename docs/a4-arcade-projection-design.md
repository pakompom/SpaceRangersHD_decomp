# A4 — аркада: камера, проекция и начальный вид

Проектный документ (read-only исследование; существующие файлы `port/cpp` и
другие документы не менялись). Задача — зафиксировать точные константы
`SphereProjectionMatrix`, соглашения координат, начальную камеру и формулу
проекции, чтобы C++-рендер 960×544 мог воспроизвести оригинальный обзор.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source`; ссылки на порт —
`port/cpp`. Все углы в исходнике — в градусах, если явно не сказано иное.

## 0. Константы и быстрый итог

| Величина | Значение | Источник |
|---|---:|---|
| `SphereRadius` (по умолчанию) | `1000` | `ab_Global.pas:95` |
| `SphereCameraDistance` (глобальный init) | `2300` | `ab_Global.pas:96` |
| `SphereNearCameraOffset` | `1300` | `ab_Global.pas:97` |
| `SphereFarCameraOffset` | `20000` | `ab_Global.pas:98` |
| `SphereFieldOfView` | `88` (°, параметр матрицы) | `ab_Global.pas:99` |
| `CameraFollowStep` | `14` | `ab_Global.pas:100` |
| `CameraLookAheadDistance` | `0` | `ab_Global.pas:101` |
| `SphereProjectedRadius` (init) | `1` | `ab_Global.pas:113` |
| `SphereHorizonDepth` (init) | `0` | `ab_Global.pas:115` |
| `near` | `D - R - 100` | `ab_MainForm.pas:2885`, `ab_Global.pas:318` |
| `far` | `D + R + 100` | `ab_MainForm.pas:2886`, `ab_Global.pas:319` |
| `ProjectionScale` | `Cardinal(GameScreenWidth)` | `ab_MainForm.pas:2886`, `ab_Global.pas:319` |
| `GameScreenWidth/Height` | из `VideoMode`, иначе desktop; минимум 1024×720 | `GR_Main.pas:305-306`, `GR_Main.pas:3084-3093`, `GR_Main.pas:3110-3114` |
| Центр экрана | `MapPanel.ClientSize div 2` | `ab_MainForm.pas:405-406` |

Главное: для `R=1000`, `D=2300`, `fov=88°`, `Scale=GameScreenWidth` силуэт
сферы по горизонтали почти точно равен `Scale/2`, то есть сфера занимает всю
ширину кадра и обрезается сверху/снизу (`ab_MainForm.pas:2885-2887`).

## 1. Соглашения координат

### 1.1 Матрицы

`TMatrix4D` хранится **по столбцам**: `Matrix[Column][Row]`
(`ab_Global.pas:26-27`). `MultiplyMatrix4D` даёт обычное произведение
`Left * Right` в математической записи «строка на столбец»
(`ab_Global.pas:557-567`). `ProjectPointByMatrix` умножает матрицу на
вектор-столбец `(x,y,z,1)`, затем делит на `W` (`ab_Global.pas:569-632`).

### 1.2 Сферические углы

`SphericalToVector3D(lon, polar, radius)` (`ab_Global.pas:165-175`):

```
vx = sin(polar) * radius
vy = -cos(polar) * radius
return ( sin(lon) * vx, vy, -cos(lon) * vx )
```

Ориентация (`ab_Global.pas:29-35`):

- полярный угол `0` — это `-Y`, `90` — экватор, `180` — `+Y`;
- долгота `0` смотрит в `-Z`, положительная долгота поворачивает к `+X`.

Перевод градусов в радианы — `HeadingDegreesToRadians`
(`core/aMyFunction.pas:392-396`): если `Angle > 180`, один раз вычитается
`360`, затем умножение на `pi/180`. Для нормализованных углов это эквивалентно
переходу в `(-180,180]`; для произвольных больших значений функция **не**
нормализует. `WrapHeadingDegrees` приводит к `[0,360)`
(`core/aMyFunction.pas:419-425`).

### 1.3 Оси мира и экрана

- Мир: `+X` вправо для канонической камеры, `+Y` — «юг»/вниз на экране,
  `+Z` — дальняя сторона сферы для канонической камеры.
- Экран: `X` вправо, `Y` вниз; позиция пикселя =
  `WorldCenter + Round(Projected.X/Y)` (`ab_Polygon.pas:226-229`).
- `Projected.X/Y` — это **смещения от центра**, а не абсолютные пиксели.
  Рисование добавляет `WorldCenterX/Y` (`ab_Polygon.pas:228-229`), а
  hit-testing использует `WorldPanel.ToLocalPoint`, который уже центрирован
  (`ab_MainForm.pas:1054`, `ab_MainForm.pas:1064`, `ab_MainForm.pas:1101-1104`).

Для канонической камеры `lon_v=0`, `polar_v=90`:
`c=(0,0,-1)`, камера в `(0,0,-D)`, игрок в `(0,0,-R)`; `+Z` — дальняя
сторона. Частая ошибка — считать, что камера в `+Z`: там её ставит только
вспомогательная `UpdateSphereProjectionMetrics` (`ab_Global.pas:314-317`).

## 2. Точная проекция

### 2.1 Матрицы источника

_PER-FRAME_ камера (`ab_MainForm.pas:2877-2888`):

```
CameraPos = SphericalToVector3D(lon_v, polar_v, D)
TargetPos = (0,0,0)
UpVector  = SphericalToVector3D(lon_v, polar_v + 90, D)

View      = BuildLookAtMatrix(CameraPos, TargetPos, UpVector)
Rotation  = BuildZAxisRotationMatrix(bearing)
ViewMat   = Rotation * View
PerspMat  = BuildPerspectiveProjectionMatrix(D-R-100, D+R+100, fov, Scale)
ProjMat   = PerspMat * ViewMat
```

`BuildLookAtMatrix` (`ab_Global.pas:420-438`) в математической записи
(строки):

```
Forward = normalize(Target - Camera)
Right   = normalize(cross(UpVector, Forward))
Up      = normalize(cross(Forward, Right))

V = [ Right.x   Right.y   Right.z   -dot(Right,Camera)
      Up.x      Up.y      Up.z      -dot(Up,Camera)
      Forward.x Forward.y Forward.z -dot(Forward,Camera)
      0         0         0         1 ]
```

`BuildPerspectiveProjectionMatrix` (`ab_Global.pas:404-418`):

```
Cf = cos(fov/2)
Sf = sin(fov/2)
Q  = Sf / (1 - near/far)

P = [ Cf*Scale  0        0   0
      0         Cf*Scale 0   0
      0         0        Q  -Q*near
      0         0        Sf  0 ]
```

`BuildZAxisRotationMatrix` (`ab_Global.pas:390-402`), применяется **после**
View, то есть как roll вокруг оси взгляда:

```
Cb = cos(bearing), Sb = sin(bearing)

Rz = [  Cb  Sb  0  0
       -Sb  Cb  0  0
        0   0   1  0
        0   0   0  1 ]
```

`ProjectPointByMatrix` (`ab_Global.pas:569-632`) для `p=(x,y,z,1)`:

```
raw   = M * p
X     = raw.x / raw.w
Y     = raw.y / raw.w
depth = raw.z / raw.w
```

Для видимых точек `W = Sf * zv > 0`. `W` не проверяется в оригинале
(`ab_Global.pas:571-572`), поэтому в C++ обязательна защита от `W≈0`.

### 2.2 Свёрнутая 2D-формула (без 4×4)

Камера задаётся `lon_v`, `polar_v`, `bearing`, `D`, `fov`, `Scale`:

```
c  = normalize(SphericalToVector3D(lon_v, polar_v, 1))
f  = -c
uh = normalize(SphericalToVector3D(lon_v, polar_v + 90, 1))
r  = normalize(cross(uh, f))
u  = normalize(cross(f, r))

xv = dot(p, r)
yv = dot(p, u)
zv = D - dot(p, c)            // == dot(p, f) + D; передний план zv>0

b  = radians(bearing)
xr =  cos(b)*xv + sin(b)*yv    // порядок P * Rz * V
yr = -sin(b)*xv + cos(b)*yv

near = D - R - 100
far  = D + R + 100
k    = Scale * cot(fov/2)      // == Scale * cos(fov/2) / sin(fov/2)

x = k * xr / zv
y = k * yr / zv

Q     = sin(fov/2) / (1 - near/far)
depth = Q * (zv - near) / (sin(fov/2) * zv)
```

`depth` отображает `near -> 0`, `far -> 1` (`ab_Global.pas:404-418`;
комментарий к `BuildPerspectiveProjectionMatrix` в `ab_Global.pas:62`).
Большая глубина — дальше.

Для канонической камеры `lon_v=0`, `polar_v=90`:
`c=(0,0,-1)`, `r=(1,0,0)`, `u=(0,1,0)`, `xv=x`, `yv=y`, `zv=D+z`.
То есть `x = k*x/(D+z)`, `y = k*y/(D+z)`; игрок находится в `z=-R`, а
`z=+R` — дальний полюс.

**Важно про `bearing`.** В A2 §4.2 (`docs/a2-arcade-polygons-render-design.md:351-354`)
поворот применён к мировому `p` до View. Это совпадает с матрицей только при
`bearing=0` (и на симметричной канонической камере). В общем случае правильный
порядок — `P * Rz * V`, то есть roll в **view-space** после View, как в
формуле выше (`ab_MainForm.pas:2883-2884`).

### 2.3 Что означает `fov=88°`

`88°` — это не горизонтальный FOV экрана. Из-за матрицы `Cf*Scale` и `Sf` в
`W` фактический половинный угол кадра равен:

```
theta_h = atan( (W/2) / (Scale * cot(fov/2)) )   // горизонталь
theta_v = atan( (H/2) / (Scale * cot(fov/2)) )   // вертикаль
```

При `Scale=W` (`ab_MainForm.pas:2886`):

```
theta_h = atan(0.5 * tan(fov/2)) = atan(0.5*tan(44°)) ≈ 25.78°
```

То есть фактический горизонтальный FOV ≈ `51.56°`, а не `88°`. При
`R=1000`, `D=2300` угол касательного луча `asin(R/D) ≈ 25.77°` почти совпадает
с `theta_h`, поэтому силуэт сферы касается левого/правого края кадра.
При `960×544` вертикальный полуугол `≈ 15.30°`; сфера обрезается сверху и
снизу.

Нельзя подставлять `88°` в стандартную перспективную матрицу — получится
другой кадр. Нужна именно матрица §2.1 или формула §2.2.

### 2.4 Метрики горизонта и «радиуса»

`UpdateSphereProjectionMetrics` (`ab_Global.pas:308-335`) строит
вспомогательную камеру `(0,0,+D)`, `Target=0`, `Up=(0,1,0)`, и вычисляет:

```
horizon world z = sin(asin(R/D)) * R = R*R/D
Angle           = asin(R/D)                    // в градусах
SphereHorizonDepth     = depth(z = -R*R/D)     // для канонической +Z-камеры
SphereNearHorizonDepth = depth(z = -R*sin(Angle - 15°))
SphereFarHorizonDepth  = depth(z = -R*sin(Angle + 15°))
SphereProjectedRadius  = max(|X|,|Y|) для точки (R,0,0)
```

Числа `depth` и `horizon` инвариантны к `lon_v/polar_v/bearing`, поэтому
вспомогательная `+Z`-камера даёт те же глубины, что и реальная камера.
Для `R=1000`, `D=2300`, `near=1200`, `far=3400`:

| Точка | `zv` | `depth` |
|---|---:|---:|
| near plane | 1200 | `0.000000000` |
| игрок / ближний полюс | 1300 | `0.118881119` |
| горизонт (`D-R²/D`) | 1865.217391 | `0.551176097` |
| экватор (`zv=D`) | 2300 | `0.739130435` |
| дальний полюс | 3300 | `0.983471074` |
| far plane | 3400 | `1.000000000` |

`IsDepthBeforeSphereHorizon(depth)` — строгое `depth < SphereHorizonDepth`
(`ab_Global.pas:338-341`). Для сферы это ровно ближняя шапка с угловым
радиусом `acos(R/D) ≈ 64.23°` от направления на камеру.

`SphereProjectedRadius` — это **не** радиус силуэта. Это проекция точки
`(R,0,0)` при `zv=D`:

```
SphereProjectedRadius = Scale * cot(fov/2) * R / D
                      ≈ 0.4502 * Scale        // R=1000, D=2300, fov=88°
```

Для `Scale=1024` это `461.036`, для `Scale=960` — `432.221`
(`ab_Global.pas:331-333`). Оригинал использует эту величину для толщины стен
(`abWall.pas:173-177`). Радиус же видимого силуэта равен
`Scale * cot(fov/2) * R / sqrt(D²-R²) ≈ Scale/2`
(≈`511.958` при `Scale=1024`, ≈`479.960` при `Scale=960`).

## 3. Камера и начальный вид

### 3.1 Камера боя (settled view)

После перехода в бой камера смотрит в центр сферы из точки вдоль направления
игрока (`ab_MainForm.pas:2877-2882`):

```
CameraPos = c * D,  c = unit(SphericalToVector3D(lon_v, polar_v, 1))
Target    = (0,0,0)
Up        = unit(SphericalToVector3D(lon_v, polar_v + 90, 1))
D         = R + SphereNearCameraOffset = 1000 + 1300 = 2300   // R=1000
bearing   = 0
```

Следствия:

- игрок всегда проецируется в центр экрана `(0,0)`, независимо от `lon/polar`;
- видна только ближняя шапка сферы `acos(R/D) ≈ 64.23°`;
- силуэт сферы по ширине ≈ `Scale/2`, поэтому при `Scale=W` сфера занимает всю
  ширину и обрезается по высоте.

`D=2300` — это **устоявшийся** боевой вид, а не первый кадр загрузки.

### 3.2 Загрузка и переход

`TfAB.OnOpen` для обычного игрока (не jump-hole, не скриптовый бой) открывает
2D-карту: `EnterMapView` (`ab_MainForm.pas:580-588`). 3D-сфера включается в
`EnterCurrentSpace` (`ab_MainForm.pas:2146-2168`) и при выходе из боя.

`EnterMapView` жёстко ставит `D = 1000 + SphereNearCameraOffset` (литерал
`1000`, не `SphereRadius`) и вызывает `UpdateSphereProjectionMetrics`
(`ab_MainForm.pas:2116-2117`).

`EnterCurrentSpace`:

1. игроку назначается случайная позиция в зоне:
   `State := ab_Zone_RandomPosition(ab_Zone_RandomKind(1 или 0))`
   (`ab_MainForm.pas:2297-2303`);
2. `SphereViewState := PlayerArcadeShip.State`;
3. `SphereViewState.BearingDegrees := 0`;
4. `SphereCameraDistance := SphereRadius + SphereFarCameraOffset` = `21000`
   (при `R=1000`);
5. `ArcadeViewMode := 3`, затем каждый тик `D` уменьшается к
   `R + SphereNearCameraOffset = 2300` (`ab_MainForm.pas:2414-2417`,
   `ab_MainForm.pas:2698-2711`);
6. по достижении `2300` вызывается `ResetBattleControls`, который ставит
   `ArcadeViewMode := 0` (`ab_MainForm.pas:2050`).

Обратный переход (`ArcadeViewMode=1`) увеличивает `D` до
`R + SphereFarCameraOffset = 21000` и затем открывает 2D-карту
(`ab_MainForm.pas:2712-2725`).

`ab_Zone_RandomPosition` (`ab_Zone.pas:455-466`) двигает точку от центра зоны на
случайный bearing и расстояние `Random*Zone.Radius/2 + Zone.Radius/4`. Поэтому
у «начального обзора» **нет одной фиксированной** `lon_v/polar_v`: она зависит
от зоны и RNG. Для детерминированного golden-теста нужно либо воспроизвести
RNG/позицию зоны, либо зафиксировать каноническую камеру `lon_v=0`,
`polar_v=90` (ей соответствуют значения A2).

### 3.3 Переходные значения `D`

| Режим | `D` | `near` | `far` | силуэт @960 | `horizon_depth` | `depth` игрока |
|---|---:|---:|---:|---:|---:|---:|
| settled battle | 2300 | 1200 | 3400 | 479.96 px | `0.551176097` | `0.118881119` |
| load/exit transition | 21000 | 19900 | 22100 | 47.39 px | `0.504555785` | `0.050227273` |

`near/far` всегда пересчитываются от текущего `D`
(`ab_MainForm.pas:2885-2886`), а не фиксированы.

### 3.4 Центрирование 2D-карты (не путать со сферой)

В режиме `ArcadeViewMode=2` рисуется не сферическая проекция, а плоская карта
узлов:

- `ArcadeMapViewPosition := CurrentArcadeSpace.MapPosition` при старте
  (`ab_MainForm.pas:1929`, `ab_MainForm.pas:584`) или позиция игрока
  (`ab_MainForm.pas:2894`);
- смещение отрисовки: `WorldCenter - ArcadeMapViewPosition`
  (`ab_Space.pas:891-892`, `ab_Space.pas:976-977`), то есть текущий узел/игрок
  стоит в центре экрана;
- `ArcadeMapBounds` считается по всем `Space.MapPosition`
  (`ab_MainForm.pas:1992-2000`) и используется только для ограничения панорамы
  с `ArcadeMapPanMargin=200` (`ab_Global.pas:110`);
- масштаб карты фиксирован: шаг сетки `5 * ArcadeMapNodeRadius = 300 px`
  (`ArcadeMapNodeRadius=60`, `ab_Global.pas:109`,
  `ab_MainForm.pas:1853-1857`), `GiScalePixels` — тождественная функция
  (`GR_Main.pas:259`, `GR_Main.pas:4484`);
- подгонки под границы/зума нет; `ArcadeMapCenter` вычисляется как середина
  стартового и конечного узлов (`ab_MainForm.pas:1935`), но нигде не
  используется.

## 4. C++ API и псевдокод

Соглашение: `Vec3d` — `double`; все углы на входе — градусы. Функция
возвращает смещения от центра и глубину; пиксели и клиппинг — на стороне
вызывающего.

```cpp
namespace srhd::game::arcade {

struct Vec3d { double x = 0.0, y = 0.0, z = 0.0; };

struct ArcadeCamera {
  double longitude_deg = 0.0;
  double polar_deg = 90.0;
  double bearing_deg = 0.0;
  double sphere_radius = 1000.0;
  double camera_distance = 2300.0;   // R + near offset для settled battle
  double fov_deg = 88.0;
  double projection_scale = 960.0;   // = ширина viewport, НЕ высота
  double viewport_width = 960.0;
  double viewport_height = 544.0;

  double near_plane() const { return camera_distance - sphere_radius - 100.0; }
  double far_plane()  const { return camera_distance + sphere_radius + 100.0; }
};

struct ArcadeProjected {
  bool valid = false;      // W/глубина в допустимых пределах
  bool front = false;      // depth < horizon_depth
  double x = 0.0;          // смещение от центра, px
  double y = 0.0;
  double depth = 0.0;      // 0 near .. 1 far
  double view_z = 0.0;     // zv
};

Vec3d arcade_spherical_to_vector(double lon_deg, double polar_deg, double radius);
ArcadeProjected arcade_project_point(const Vec3d& p, const ArcadeCamera& cam);
double arcade_horizon_depth(const ArcadeCamera& cam);

} // namespace srhd::game::arcade
```

Псевдокод `arcade_project_point`:

```
near = cam.camera_distance - cam.sphere_radius - 100
far  = cam.camera_distance + cam.sphere_radius + 100
D    = cam.camera_distance

c  = normalize(sph(lon_v, polar_v, 1))
f  = -c
uh = normalize(sph(lon_v, polar_v + 90, 1))
r  = normalize(cross(uh, f))
u  = normalize(cross(f, r))

xv = dot(p, r)
yv = dot(p, u)
zv = D - dot(p, c)
if !finite(zv) || zv <= near + 1e-9: return invalid

b  = rad(bearing)
xr =  cos(b)*xv + sin(b)*yv
yr = -sin(b)*xv + cos(b)*yv

Cf = cos(rad(fov)/2)
Sf = sin(rad(fov)/2)
W  = Sf * zv
if !finite(W) || abs(W) < 1e-12: return invalid

k     = cam.projection_scale * Cf / Sf       // Scale * cot(fov/2)
x     = k * xr / zv
y     = k * yr / zv
Q     = Sf / (1 - near/far)
depth = Q * (zv - near) / W
if !finite(depth) || depth < 0 || depth > 1: return invalid

return { valid=true,
         front = depth < arcade_horizon_depth(cam),
         x=x, y=y, depth=depth, view_z=zv }
```

`arcade_horizon_depth`:

```
zv_h = D - R*R/D
Q    = sin(fov/2) / (1 - near/far)
return Q * (zv_h - near) / (sin(fov/2) * zv_h)
```

Пиксели и округление:

```
px = WorldCenterX + Round(proj.x)
py = WorldCenterY + Round(proj.y)
WorldCenterX = viewport_width  / 2   // целочисленное div
WorldCenterY = viewport_height / 2
```

Delphi `Round` использует FPU round-to-nearest-even. В C++ для пиксель-в-пиксель
лучше `std::nearbyint` с `FE_TONEAREST`, а не `std::lround`, либо допускать
±1 px на границах `.5`.

Клиппинг оригинала:

- `ProjectPointByMatrix` сам не клиппит, только предполагает `W != 0`
  (`ab_Global.pas:569-632`);
- ближняя/дальняя полусфера отсекается по `depth < SphereHorizonDepth`
  (`ab_Global.pas:338-341`, `ab_Ship.pas:681`, `ab_Item.pas:149`,
  `ab_WorldImage.pas:192`, `ab_WorldLine.pas:144`);
- линии/спрайты при «за горизонтом» либо скрываются целиком, либо рисуются
  back-вариантом, без геометрического клипа по горизонту
  (`ab_WorldLine.pas:142-166`);
- полигоны глубину/горизонт не проверяют, а рисуются по `.opt`-ячейкам и
  порядку (`ab_Polygon.pas:276-301`).

Если нужен полный 4×4-паритет, используйте §2.1; свёрнутая формула §2.2 даёт те
же `x/y/depth` с точностью до операций double (проверено численно).

## 5. Ортографический/equirect fallback (A3) и когда что выбирать

### 5.1 Equirect (уже используется в A3)

`port/cpp/tools/srhd_vita_slice.cpp:2400-2411`:

```
u = longitude / 360
v = polar_angle / 180
x = int(u * 959)     // W-1
y = int(v * 543)     // H-1
```

Показывает всю карту, включая обратную сторону, без камеры, глубины и
горизонта. Годится для:

- валидации парсера и просмотра всей `.map`;
- A3-регрессии и отладочных PNG;
- быстрого обзора, где важна топология, а не перспектива.

Не годится для матчинга оригинала: сильные искажения у полюсов, нет
перспективы, горизонта и глубины.

### 5.2 Ортография (A2 §4.3)

Тот же базис `c, f, r, u`, что в §2.2:

```
if dot(c, p) <= 0: skip          // дальняя полусфера
sx = cx + S * dot(p, r)
sy = cy + S * dot(p, u)
S  = (0.5 * min(W, H) - margin) / R
```

Для `960×544`, `R=1000`, `margin=8`: `S ≈ 0.264`, радиус силуэта ≈264 px.
Показывает полную ближнюю полусферу (`90°` от камеры), а не шапку `64.23°`,
как перспектива. Дешёвая, устойчивая, без делений.

### 5.3 Когда что

| Задача | Рекомендация |
|---|---|
| Пиксель-в-пиксель с оригинальным боем, горизонт/альфа, зум `21000→2300` | перспектива §2.1/§2.2 |
| CPU-обзор всей карты/глобуса, отладка, golden-картинка | ортография §5.2 |
| Просмотр сырых `lon/polar`, A3-регрессия, проверка парсера | equirect §5.1 |
| Полный кадр 960×544 без вылетов и делений | ортография или equirect |
| Проверка точных констант/глубин | перспектива §2.2 + таблицы §2.4/§6 |

## 6. План тестов (известные точки)

### 6.1 `SphericalToVector3D` (`R=1000`)

| `lon`, `polar` | Ожидаемый `(x,y,z)` |
|---|---|
| `0, 0` | `(0, -1000, 0)` |
| `0, 90` | `(0, 0, -1000)` |
| `0, 180` | `(0, 1000, 0)` |
| `90, 90` | `(1000, 0, 0)` |
| `180, 90` | `(0, 0, 1000)` |
| `270, 90` | `(-1000, 0, 0)` |

### 6.2 Каноническая камера

`lon_v=0`, `polar_v=90`, `bearing=0`, `R=1000`, `D=2300`, `fov=88`,
`near=1200`, `far=3400`, `horizon_depth=0.551176097`.

Смещения даны для `Scale=1024`; для `Scale=960` умножьте `x,y` на `0.9375`
(глубина не меняется). Центр: `(512, H/2)` для 1024 и `(480,272)` для 960×544.

| Точка | `x` | `y` | `depth` | `front` |
|---|---:|---:|---:|---|
| игрок `Sph(0,90,R)` | `0.000000` | `0.000000` | `0.118881119` | да |
| `+X` `(R,0,0)` | `461.036105` | `0.000000` | `0.739130435` | нет |
| `+Y` `(0,R,0)` | `0.000000` | `461.036105` | `0.739130435` | нет |
| горизонт `(r_h,0,-R²/D)` | `511.957757` | `0.000000` | `0.551176097` | нет (строго) |
| дальний полюс `(0,0,+R)` | `0.000000` | `0.000000` | `0.983471074` | нет |
| `Sph(20,80,R)` | `259.833304` | `-133.955917` | `0.196285462` | да |
| центр `(0,0,0)` | `0.000000` | `0.000000` | `0.739130435` | нет |

`r_h = R*sqrt(D²-R²)/D = 900.5354425`;
горизонтная точка `z = -R²/D = -434.7826087`.

Проверки:

- `Scale=1024`: радиус силуэта `≈511.958` (`≈Scale/2`);
- `Scale=960`: радиус силуэта `≈479.960` (`≈Scale/2`);
- `SphereProjectedRadius` для `(R,0,0)` = `461.036` / `432.221`;
- вертикальный экстент при `Scale=960`, центр `(480,272)`:
  `y ∈ [-208, 752]` — верх/низ обрезаны, как в оригинале.

### 6.3 Камера не на экваторе и `bearing`

`lon_v=30`, `polar_v=60`, `Scale=960`, `R=1000`, `D=2300`:

| Точка | `bearing=0` | `bearing=20°` | `depth` |
|---|---|---|---|
| игрок `Sph(30,60,R)` | `(0.000000, 0.000000)` | `(0.000000, 0.000000)` | `0.118881119` |
| `Sph(35,55,R)` | `(54.322977, -67.502007)` | `(27.959855, -82.010690)` | `0.125983723` |
| `Sph(20,70,R)` | `(-122.190476, 124.687248)` | `(-72.175938, 158.959291)` | `0.148492062` |
| `+X` `(1000,0,0)` | `(461.129937, 133.116747)` | — | `0.552118674` (не front) |

Этот тест ловит ошибку A2 §4.2: мировой поворот при `bearing≠0` на камере
`(30°,60°)` даёт другой результат, чем матрица; правильный — view-space roll
(§2.2).

### 6.4 Глубина и горизонт

- Точка на `near`-плоскости: `p = c*(D-near) = c*(R+100)`; `depth=0`.
- Точка на `far`-плоскости: `p = -c*(R+100)`; `depth=1`.
- `arcade_horizon_depth` = `0.551176097` при `R=1000`, `D=2300`.
- `front` — строгое `<`; на самой границе горизонта `front=false`.

### 6.5 Сборка и регрессия

1. Сравнить полную матрицу §2.1 и свёрнутую формулу §2.2 на 10 000 случайных
   точек: `max|Δx|, max|Δy| < 1e-9`.
2. Отрисовать `2Stars.map` (R=1000) канонической камерой в 960×544 BGRA:
   проверить отсутствие записей за границы под ASan, число линий, хэш кадра.
3. Отрисовать с реальной позицией зоны: игрок в центре, ближайшие объекты
   попадают в шапку `64.23°`.
4. A3-регрессия: equirect-кадр не изменился.
5. Проверить `D=21000` (переход): силуэт ≈47 px, near/far = 19900/22100.
6. Производительность: базис камеры считать один раз на кадр; 13k точек +
   4.8k линий `2Stars` должны укладываться в бюджет 60 fps.

## 7. Риски и неоднозначности

1. **Нет одной начальной `lon/polar`.** `EnterCurrentSpace` ставит игрока в
   случайную зону (`ab_MainForm.pas:2297-2303`, `ab_Zone.pas:455-466`), затем
   копирует состояние в камеру. Для воспроизводимости нужно повторить RNG или
   зафиксировать каноническую камеру.
2. **`D=2300` — не первый кадр.** На входе в бой `D=21000`, затем анимация к
   `2300` (`ab_MainForm.pas:2416`, `ab_MainForm.pas:2698-2711`). `D=2300` —
   устоявшийся вид. `EnterMapView` вообще хардкодит `1000+near`
   (`ab_MainForm.pas:2116`), а не `R+near`.
3. **`fov=88°` — не FOV экрана.** Фактический горизонтальный FOV при
   `Scale=W` ≈`51.56°`; нельзя использовать стандартную перспективу с `88°`.
4. **`bearing` в A2 §4.2 неверен для общей камеры.** Нужен roll в view-space
   (`P*Rz*V`), а не поворот мирового `p` до View.
5. **`Scale` — ширина, не высота.** Оригинал: `Scale=GameScreenWidth`
   (`ab_MainForm.pas:2886`). `Scale=W` даёт оригинальное кадрирование
   (сфера на всю ширину, обрезка по высоте). `Scale=H` (≈544) вписывает сферу
   целиком. Смешение `W/H` меняет кадр.
6. **Аспект.** Оригинальная база — 1024×768 (`GR_Main.pas:3214-3215`), минимум
   1024×720 (`GR_Main.pas:3110-3114`). 960×544 — примерно 16:9, поэтому
   вертикальная композиция отличается от 4:3; пиксель-в-пиксель требует
   одинакового аспекта/разрешения.
7. **`near/far` зависят от `D`.** При `D=2300` это 1200/3400, при `D=21000` —
   19900/22100 (`ab_MainForm.pas:2885-2886`). Нельзя фиксировать.
8. **Метрики горизонта считаются вспомогательной `+Z`-камерой**
   (`ab_Global.pas:314-317`). Глубины инвариантны, но не путайте её с реальной
   камерой в `-c*D`.
9. **Имена `SphereNearHorizonDepth`/`SphereFarHorizonDepth` инвертированы по
   числу.** `SphereNearHorizonDepth` соответствует `theta_h+15°` (дальше,
   больше `depth`), `SphereFarHorizonDepth` — `theta_h-15°` (ближе, меньше
   `depth`). Это важно, если воспроизводить alpha у горизонта
   (`ab_Ship.pas:667-670`).
10. **Полигоны не имеют z-buffer/горизонт-клипа.** Оригинал полагается на
    `.opt`-ячейки и порядок рисования (`ab_Polygon.pas:276-301`). Добавление
    z-buffer — улучшение, но не паритет.
11. **`Round`.** Delphi округляет к nearest-even; C++ `lround` — away-from-zero.
    На границах `.5` возможен ±1 px.
12. **`HeadingDegreesToRadians` не нормализует произвольные углы.** Она
    вычитает 360 только один раз при `>180` (`aMyFunction.pas:392-396`);
    подавайте нормализованные `[0,360)`/`[0,180]`.
13. **`SphereRadius` может отличаться от 1000.** Формула силуэта `Scale/2`
    справедлива только для `R=1000`, `D=2300`, `fov=88`. Если `R` другой,
    силуэт уже не касается краёв; `D` всё равно задаётся через offset.
14. **Режим 2 — плоская карта, не сфера.** `SphereProjectionMatrix` в нём
    вычисляется, но для отрисовки карты не используется
    (`ab_MainForm.pas:2877-2888`, `ab_Space.pas:891-892`).
15. **Знаки.** Для канонической камеры `+Z` — дальняя сторона, игрок в `-Z`;
    `+Y` мира — вниз на экране. Перепутанный знак `z` делает игрока дальней
    точкой.

## 8. Открытые вопросы

1. Какой именно вид должен матчить A4: устоявшийся бой `D=2300`, переход
   `D=21000` или 2D-карту режима 2?
2. Нужен пиксель-в-пиксель с оригиналом (тогда важно разрешение/аспект) или
   достаточно нормализованного кадрирования при `Scale=W`?
3. Воспроизводить ли RNG/позицию зоны для начального `lon/polar`, или для
   golden-тестов фиксировать каноническую камеру `lon=0`, `polar=90`?
4. Использовать полную матрицу 4×4 (проще паритет) или свёрнутую 2D-формулу
   (быстрее, меньше кода)?
5. Рисовать полигоны в original painter/`.opt`-порядке или вводить z-buffer?
6. Нужны ли сразу horizon-alpha (±15°) и обратная полусфера, или на первом
   этапе достаточно ближней шапки и `front`-теста?
7. Все ли поставляемые `.map` имеют `SphereRadius=1000`? Если нет — нужен ли
   пересчёт `fov`/`D`, чтобы сохранить кадрирование?
8. Эмулировать ли Delphi `Round` (nearest-even) и x87-порядок операций для
   точного совпадения пикселей?
