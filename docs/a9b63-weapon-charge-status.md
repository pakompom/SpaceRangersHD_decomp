# A9b63 — аркада: заряд оружия

## Что сделано

- `Weapon::max_ammo` (800) и `weapon_charge(ammo, max_ammo)` =
  `Ammo/MaxAmmo` в [0,1], 0 при нулевом максимуме/патронах (как
  `ab_MainForm` charge для кнопок оружия).
- `weapon_charge_tests`: полный/половинный/пустой/отрицательный/overfull,
  нулевой максимум, дробное отношение.
- Демо: у оружия `ammo=max_ammo=10`, после выстрела 9/10 →
  `arcade weapon charge: 90% ammo 9/10`.

## Проверка

Vita3K **PASS**; VPK 1 239 953 B. Release и ASan — **80/80**.

## Отложено

- UI-кнопки оружия, перезарядка/реген патронов, энергия, палитры, zv.
