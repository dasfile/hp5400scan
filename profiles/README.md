# Пример входного ICC-профиля

`caparol1.icc` — входной профиль сканера (`input`), построенный по
отсканированным плашкам Caparol 3D System PLUS.

## Для чего он тут лежит

Как **пример** того, что даёт `hp5400profile build`, и как отправная точка для
своего профиля. Это не «универсальный профиль HP 5400».

## Привязка к железу

- сканер: **HP ScanJet 5470c**, конкретный экземпляр;
- лампа: состояние на дату сборки (CCFL стареет, спектр меняется);
- плашки: 19 штук Caparol (L 30…94, C 0…80, H 15…330), сняты 40×20 мм на
  300 dpi, режим `No correction (raw)`, без sharpen;
- драйвер: WinUSB + libusb (см. `docs/install.md`).

На другом сканере, другой лампе или после её замены профиль применять не
следует — постройте свой (`docs/profiling.md`, справочник — `docs/hp5400profile.md`).

## Что показала проверка

Профиль строился на 15 плашках, 4 отложены для контроля:

```
build:  dE00 mean 4.59  p95 8.09  max 12.23 (worst: CAPAROL Verona 130)
check:  dE00 mean 6.72  p95 7.53  max  7.96 (worst: CAPAROL Verona 140)
```

То есть точность «грубая»: нейтрали и умеренные цвета ближе, насыщенные
синий/красный под CCFL — хуже (метамеризм). Профиль **колориметрический**:
в нём нет «подъёма кривых» и сатурации, которые добавляет родной HP-софт.
Вкусовую обработку делайте отдельно (GIMP / скрипты / look-профиль).

## Как применить

- GUI сканера: `Color` → `...` → выбрать `caparol1.icc`;
- CLI: `hp5400scan.exe --scan --icc profiles\caparol1.icc --output scan.png`;
- GIMP: поле `ICC profile (optional)` в `Filters → HP5400 → Scan...`
  или переменная `HP5400SCAN_ICC`.

## Как пересобрать

```powershell
cd D:\Scans\caparol
..\..\build\hp5400profile.exe stats . --lint
..\..\build\hp5400profile.exe build . --out caparol-2026-11-20.icc --holdout Lachs_100,Viola_110
..\..\build\hp5400profile.exe check . --holdout Lachs_100,Viola_110
```
