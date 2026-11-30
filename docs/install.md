<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Установка на Windows 10/11 x64

## 1. Что понадобится

- HP ScanJet 5400C / 5470C / 5490C;
- Windows 10/11 x64;
- USB-кабель и питание сканера;
- Zadig (x64) — <https://zadig.akeo.ie/>;
- для GIMP-плагина — GIMP 2.10 x64 с Python-Fu.

> **Куда распаковывать:** в папку, куда у пользователя есть запись
> (Downloads, Documents). Не в `C:\Program Files` — программа пишет сканы и
> `hp5400gui.log` рядом с exe.

## 2. Подключить сканер

1. Подключить USB и питание.
2. Дождаться, пока Windows увидит устройство.
3. Убедиться, что сканер **не захвачен виртуалкой** (VirtualBox/VMware USB-фильтр).

В Диспетчере устройств он может отображаться как `HP Scanjet 5400C Series` с
жёлтым значком — это нормально до установки WinUSB.

## 3. Привязать WinUSB через Zadig

![Шаги Zadig](images/zadig-steps.svg)

1. Запустить **Zadig от администратора**.
2. `Options → List All Devices`.
3. Выбрать `HP Scanjet 5400C Series`.
4. Проверить USB ID: `03F0` `1105`.
5. Справа выбрать **WinUSB** (`WinUSB (v6.1.7600.16385)`).
6. Нажать **Install Driver** (если драйвер `(NONE)`), дождаться завершения.
7. При ошибке — удалить «битое» устройство в Диспетчере устройств, обновить
   конфигурацию и повторить.

> **Важно:** WinUSB заменяет HP-драйвер. После этого сканер не будет виден
> в WIA/TWAIN-программах. Это ожидаемо: с ним работают `hp5400scan.exe`,
> `hp5400gui.exe` и GIMP-плагин.

### Как откатить

Диспетчер устройств → `HP Scanjet 5400C Series` → `Удалить устройство` →
`Действие → Обновить конфигурацию оборудования`.

## 4. Проверка

Самый простой способ — двойной щелчок по `diagnose.bat`: он запускает
`hp5400scan.exe --doctor` и показывает состояние драйвера:

```powershell
.\hp5400scan.exe --doctor
```

Ожидается:

```text
doctor: scanner ready (WinUSB + libusb)
```

Если сканер привязан к другому драйверу, `--doctor` прямо напишет, к какому
(`usbscan` и т.п.) и что сделать. Ручная проверка прошивки:

```powershell
.\hp5400scan.exe --smoke
```

Ожидается:

```text
found 03F0:1105 ...
version: SilitekIBlizd C3 ScannerV0.84
smoke OK
```

`--smoke` не двигает каретку. Если он не проходит — проверить WinUSB, USB-порт
и что сканер не занят виртуалкой.

## 5. GUI

![GUI](images/gui.png)

```powershell
.\hp5400gui.exe
```

- `Smoke` — проверка без движения;
- `Preview 75 dpi` — полноразмерный preview;
- `Scan` — скан с выбранными DPI/mode/area;
- `Cancel` — безопасная отмена;
- `Open in GIMP` / `Open folder`.

По умолчанию результаты: `scans\scan_YYYYMMDD_HHMMSS.png` рядом с exe
(в dev-сборке — `build\scans\...`).

## 6. GIMP 2.10

![GIMP](images/gimp-menu.svg)

```powershell
.\tools\install_gimp_plugin.ps1
```

Установщик копирует плагин в профиль GIMP и записывает переменную окружения
`HP5400SCAN_EXE` (user scope) на найденный `hp5400scan.exe`. Перезапустить GIMP
и выбрать:

```text
Filters → HP5400 → Scan...
```

Если exe лежит в нестандартном месте, путь можно задать явно:

```powershell
.\tools\install_gimp_plugin.ps1 -ExePath "D:\tools\hp5400scan\hp5400scan.exe"
```

Без скрипта достаточно один раз выполнить:

```powershell
setx HP5400SCAN_EXE "D:\path\to\hp5400scan.exe"
```

## 7. Ограничения

- только flatbed; TPA/плёнка не поддерживается;
- 600+ dpi медленно (USB 1.1);
- 1200 dpi проверен; 2400 dpi — экспериментальный CLI-режим, в GUI не включён;
- 200 dpi не поддерживается по вертикали (прошивка идёт на 300 dpi и растягивает
  изображение по Y); для 200 dpi сканируйте на 300 и уменьшайте в редакторе;
- для 2400 возможна рассинхронизация цветовых каналов; `--color-offset` — диагностика;
- exe не подписаны, возможен SmartScreen;
- GIMP-плагин — Python `.py`, не TWAIN/DLL.
