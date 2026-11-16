<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Окружение разработки

Зафиксировано: 2026-11-16.

## Хост

- Windows 10 Pro 19045, x64.
- Сканер подключён к USB-порту; устройство определяется как USB 1.1 full speed.

## Компилятор и инструменты

| Инструмент | Значение |
|---|---|
| GCC | `C:\mingw64\bin\gcc.exe`, 16.2.0, `x86_64-w64-mingw32`, UCRT, POSIX, SEH |
| CMake | `C:\mingw64\bin\cmake.exe`, 4.4.3 |
| Make | `C:\mingw64\bin\mingw32-make.exe` |
| Ninja | `C:\mingw64\bin\ninja.exe` |
| MSYS2 bash | `C:\msys64\usr\bin\bash.exe` |
| MSYS2 make | `C:\msys64\usr\bin\make.exe` |

C++ не используется; проект собирается как C11.

## Сканер

| Параметр | Значение |
|---|---|
| Имя | `HP Scanjet 5400C Series` |
| InstanceId | `USB\VID_03F0&PID_1105\CN17H1H037BD` |
| VID:PID | `03F0:1105` |
| bcdUSB | `0x0110` (USB 1.1) |
| bcdDevice | `0x0000` |
| Прошивка | `SilitekIBlizd C3 ScannerV0.84` |
| Interface 0 | class `0x10` (Still Image), subclass `0x01`, protocol `0x00` |
| EP 0x81 | BULK IN, max packet 64 |
| EP 0x02 | BULK OUT, max packet 64 |
| EP 0x83 | INTERRUPT IN, max packet 1, interval 10 |

## Драйвер

| Параметр | Значение |
|---|---|
| Service | `WinUSB` |
| Driver version | `6.1.7600.16385` |
| Provider | `libwdi` |
| INF | `oem18.inf` (`hp_scanjet_5400c_series.inf`) |
| DeviceInterfaceGUID | `{A6DBF18F-6930-487A-9327-AC81ABA99103}` |

WinUSB установлен через Zadig 2.9.788.

## Проверка протокола

Ручной smoke-тест через libusb (DLL из FreeCAD) подтвердил:

- `libusb_open` и `libusb_claim_interface(0)` — успешно;
- `CMD_GETVERSION` (`0xC0`, `0x04`, `0x1200`, 32 байта) — успешно;
- строка версии: `SilitekIBlizd C3 ScannerV0.84`.

## SANE

- Репозиторий: <https://gitlab.com/sane-project/backends>
- Commit: `7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3` (2026-11-12).
- Бэкенд: `hp5400`, статус `basic`, unmaintained.
