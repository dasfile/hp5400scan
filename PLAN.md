# PLAN.md — hp5400scan: user-space сканер HP ScanJet 5400c / 5470c для Windows 10 x64

> **Лицензия проекта:** GPL-2.0-or-later (GPLv2+).
> **Статус:** v0.1.0 release candidate: цвет = VM, GUI preview + область, GIMP, пакет и CI.
> **Дата обновления:** 2026-11-17.
> **Текущая точка:** Публикация v0.1.0.
> **Следующее действие:** проверить Release zip и GitHub Actions; добавить реальные скриншоты Zadig/GIMP.

---

## 0. Как пользоваться этим планом

Этот файл — единственная точка входа при возврате к разработке. Он должен позволять продолжить работу без восстановления контекста из чата.

Правила:

- В начале каждого нового исходного файла — SPDX-заголовок:
  ```c
  /* SPDX-License-Identifier: GPL-2.0-or-later
   * Copyright (C) 2026 <author>
   */
  ```
- Для портированных файлов SANE сохраняются **оригинальные copyright-заголовки** и текст исключения SANE; их нельзя удалять. Подробности — в разделе 6.
- Статусы задач:
  - `[ ]` — не начато;
  - `[~]` — в работе;
  - `[x]` — готово и проверено;
  - `[!]` — заблокировано (причина указана рядом).
- После каждой фазы есть **критерий готовности** и команда проверки.
- При возврате: открыть раздел «Текущий статус», найти первую незакрытую задачу и выполнять её.
- Не менять без необходимости математику калибровки, регистры чипсета, константы шагового двигателя и тайминги прогрева лампы из оригинального `hp5400_internal.c`.

### Текущий статус

```text
Phase 0 — окружение и лицензия      [x] готово
Phase 1 — USB smoke test            [x] готово, проверено на сканере
Phase 2 — транспорт и preview       [x] готово (PPM, 644×878)
Phase 3 — CLI и PNG                 [x] готово (progress минимальный)
Phase 4 — качество и валидация      [~] цвет и 150–600 dpi готовы
Phase 5 — GUI/GIMP/TWAIN            [~] GUI + GIMP готовы
```

**Следующая конкретная задача:** публикация `v0.1.0` — проверить Release zip, workflows и скриншоты.

---

## 1. Цель и границы

### 1.1 Цель

Создать консольную утилиту `hp5400scan.exe` на **C11** для Windows 10 x64, которая:

- находит сканер **HP ScanJet 5400c** (`VID 0x03F0`, `PID 0x1005`) или **5470c / 5490c** (`VID 0x03F0`, `PID 0x1105`);
- общается с ним напрямую через **WinUSB + libusb-1.0**;
- выполняет инициализацию, прогрев лампы, калибровку и скан;
- сохраняет изображение в **PPM (P6)** и **PNG**;
- не требует собственного kernel-mode драйвера, подписи драйвера и старых HP DLL.

### 1.2 Что входит в v0.1

- Только C (`*.c` / `*.h`), без C++.
- CLI-режимы:
  - `--smoke` — найти устройство, открыть интерфейс, прочитать версию прошивки, **не двигать механику**;
  - `--preview` — скан 75 dpi в `output.ppm`;
  - `--dpi`, `--mode`, `--area`, `--output`, `--verbose`, `--debug`.
- Первый рабочий диапазон: 75 / 150 / 300 dpi.
- 600 / 1200 / 2400 dpi — только после успешного прохода 300 dpi и проверки поддержки бэкендом.
- Сохранение PPM и PNG.
- Безопасная остановка по `Ctrl+C` с парковкой/остановкой скана.

### 1.3 Что НЕ входит в v0.1

- Собственный `.sys`-драйвер.
- WIA/TWAIN Data Source и интеграция с «Сканером Windows», NAPS2, Photoshop и т.п.
- GUI.
- Поддержка ADF / слайд-адаптера (если она не подтвердится существующим бэкендом).
- Полная замена SANE или поддержка других моделей сканеров.

---

## 2. Ключевые решения и почему они приняты

### 2.1 Почему старый HP-драйвер не заработает на Windows 10 x64

В `D:\install\drv\hp5470c_scanner` лежит пакет 2001 года:

- `hpgblsti.inf`: `DriverVer=07/15/2001`, `Class=Image`, `SubClass=StillImage`, `[Manufacturer] ... Models, NT.5.1`;
- **нет ни одной секции `NTamd64` / `amd64`**;
- USB-ветка использует `usbscan.sys` (штатный Microsoft-драйвер) и `hpgtpusd.dll` — **32-битный** user-mode STI/WIA USD;
- `hpgblt.dll`, `hpgtulbl.dll`, `hpsjvset.dll` — тоже x86;
- TWAIN DS `HP PrecisionScan Pro 3.1` — 32-битный и в пакете отсутствует;
- `stihp2k.sys` — 32-битный драйвер параллельного порта, к USB-ветке отношения не имеет.

На Windows 10 x64 `usbscan.sys` есть, подписан и работает (в системе найден `10.0.19041.1806`, x64). Не хватает **64-битного HP USD** и **64-битного TWAIN DS**, которых HP для этой модели не выпускала. Поэтому «починить INF» или «поставить драйвер в режиме совместимости» недостаточно.

### 2.2 Почему HP Universal Print Driver не помог

`hppscnd.inf` в пакете `pcl5-x64-6.1.0.20062` начинается с комментария `; Null inf file for Scan` и содержит только современные PID. PID `1005` и `1105` там отсутствуют. Это **принтерный** пакет PCL5, а не сканерный драйвер.

### 2.3 Почему «универсального TWAIN-драйвера» не существует

TWAIN стандартизует только интерфейс «приложение ↔ Data Source». Сам Data Source содержит device-specific команды и пишется производителем. «Универсальный TWAIN» был бы набором реализаций протоколов всех сканеров — именно таким набором является SANE. Для HP 5400c нужен бэкенд `hp5400`, а не универсальный TWAIN.

### 2.4 Почему WinUSB + libusb — правильный путь

Протокол `hp5400` использует только:

- vendor control transfers (`bmRequestType` = vendor, device, IN/OUT; запросы `0x04` / `0x0C`);
- bulk IN / bulk OUT.

Там **нет isochronous**, нет специальных kernel ioctl и нет необходимости в своём `.sys`. WinUSB — штатный подписанный драйвер Microsoft; libusb-1.0 работает поверх него. То есть правильно говорить: **«без собственного драйвера ядра»**, а не «вообще без драйвера».

### 2.5 Почему порт SANE, а не разработка с нуля

В `sane-backends` уже есть бэкенд `hp5400`:

- поддерживает `03f0:1005` и `03f0:1105`;
- содержит инициализацию, прогрев лампы, калибровку, скан и разбор изображения;
- имеет `STANDALONE`-режим: `PreviewScan()` делает скан 75 dpi и пишет `output.ppm`;
- статус бэкенда — `basic`, версия `1.0-2 (unmaintained)`, но код рабочий и находится в актуальном репозитории.

Писать протокол с нуля действительно нереально. Портировать существующий GPL-бэкенд — реально.

### 2.6 Почему C и WinLibs

Используется:

- `C:\mingw64\bin\gcc.exe` — **MinGW-W64 x86_64-ucrt-posix-seh, GCC 16.2.0**;
- `C:\mingw64\bin\cmake.exe` — CMake 4.4.3;
- `C:\mingw64\bin\mingw32-make.exe`, `ninja.exe`, `windres.exe`;
- MSYS2 (`C:\msys64\usr\bin\bash.exe`, `make.exe`) — **только** как POSIX-окружение для сборки libusb, не как WSL и не как замена WinLibs.

Компилятор — только C. C++ не используется.

libusb собирается из исходников **тем же WinLibs GCC**, чтобы не смешивать CRT (UCRT) и не ловить несовместимость статической библиотеки, собранной MSVC/MSVCRT.

---

## 3. Проверенные факты

### 3.1 Железо и драйверы

| Факт | Значение |
|---|---|
| ScanJet 5400c | `USB\VID_03F0&PID_1005` |
| ScanJet 5470c / 5490c | `USB\VID_03F0&PID_1105` |
| Старый пакет | `D:\install\drv\hp5470c_scanner` |
| `hpgtpusd.dll` | x86, «HP ScanJet common STI USD» |
| `hpgblt.dll`, `hpgtulbl.dll`, `hpsjvset.dll` | x86 |
| `stihp2k.sys` | x86, «Parallel Port Scanner Driver(EP1284)» |
| `usbscan.sys` в Win10 x64 | x64, подписан Microsoft, `10.0.19041.1806` |
| HP UPD | принтерный, `hppscnd.inf` — null scan INF, PID 1005/1105 отсутствуют |
| Сканер (факт) | **HP ScanJet 5470c**, в системе отображается как `HP Scanjet 5400C Series`, `USB\VID_03F0&PID_1105\CN17H1H037BD` |
| Прошивка (факт) | `SilitekIBlizd C3 ScannerV0.84` |
| Драйвер (факт) | `WinUSB 6.1.7600.16385`, provider `libwdi`, INF `oem18.inf` |
| Endpoints (факт) | `0x81` bulk IN, `0x02` bulk OUT, `0x83` interrupt IN |
| `bcdUSB` (факт) | `0x0110` (USB 1.1 full speed) |

### 3.2 SANE hp5400

Снапшот для порта:

- репозиторий: `https://gitlab.com/sane-project/backends`;
- commit: `7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3` (2026-11-12);
- файлы:
  - `backend/hp5400_internal.c`
  - `backend/hp5400_internal.h`
  - `backend/hp5400_sanei.c`
  - `backend/hp5400_xfer.h`
  - `backend/hp5400.h`
  - `backend/hp5400_debug.c`
  - `backend/hp5400_debug.h`
  - `backend/hp5400_sane.c` — только для справки, в v0.1 не компилировать;
  - `backend/hp5400.c` — только обёртка включений, не компилировать.

Ключевые команды протокола:

```c
#define CMD_GETVERSION   0x1200
#define CMD_SCANREQUEST  0x2505
#define CMD_SCANREQUEST2 0x2500
#define CMD_SCANRESPONSE 0x3400
#define CMD_STARTSCAN    0x1B05
#define CMD_STOPSCAN     0x1B01
#define CMD_INITBULK1    0x0087
#define CMD_INITBULK2    0x0083
#define CMD_INITBULK3    0x0082
```

Транспорт в SANE:

- `sanei_usb_control_msg()` — vendor control;
- `sanei_usb_read_bulk()` / `sanei_usb_write_bulk()` — bulk;
- `sanei_usb_open()` / `sanei_usb_close()` / `sanei_usb_get_vendor_product()`.

### 3.3 Инструменты сборки

| Инструмент | Путь / версия |
|---|---|
| GCC | `C:\mingw64\bin\gcc.exe`, 16.2.0, `x86_64-w64-mingw32`, UCRT, POSIX, SEH |
| CMake | `C:\mingw64\bin\cmake.exe`, 4.4.3 |
| Make | `C:\mingw64\bin\mingw32-make.exe` |
| Ninja | `C:\mingw64\bin\ninja.exe` |
| MSYS2 bash | `C:\msys64\usr\bin\bash.exe` |
| MSYS2 make | `C:\msys64\usr\bin\make.exe` |
| libusb в WinLibs | отсутствует, нужно собрать/положить в `third_party/` |

---

## 4. Архитектура

```text
hp5400scan.exe  (C11, WinLibs GCC, x64)
│
├── main.c / cli.c          — разбор аргументов, режимы, Ctrl+C
├── usb_win32.c/.h          — libusb: open/close/control/bulk, endpoints
├── sane_compat.h            — SANE-типы, htons/htonl, Pause/Sleep, логи
├── include/sane/sanei_usb.h — shim sanei_usb_* поверх usb_win32
├── hp5400/                  — портированные файлы SANE hp5400
│   ├── hp5400_internal.c    — протокол, калибровка, скан, разбор
│   ├── hp5400_sanei.c       — транспорт (через shim)
│   ├── hp5400_debug.c/.h
│   ├── hp5400.h
│   ├── hp5400_internal.h
│   └── hp5400_xfer.h
├── image.c/.h               — PPM P6, PNG через stb_image_write
└── log.c/.h                 — уровни, libusb_error_name
        │
        ▼
   libusb-1.0.a  (собрана WinLibs GCC)
        │
        ▼
   WinUSB.sys    (Microsoft, подписан, привязан через Zadig)
        │
        ▼
   HP ScanJet 5400c / 5470c   (03f0:1005 / 03f0:1105)
```

Слои и ответственность:

| Слой | Что делает | Чего не делает |
|---|---|---|
| `main.c` / `cli.c` | аргументы, режимы, прогресс, Ctrl+C | не знает USB-деталей |
| `usb_win32.c` | libusb init/enumerate/open/claim, control, bulk | не знает команд HP |
| `sanei_usb` shim | совместимость с исходным `hp5400_sanei.c` | не содержит бизнес-логики |
| `hp5400/*` | протокол, калибровка, пиксели | не знает про Windows |
| `image.c` | PPM/PNG | не знает про сканер |

Поток данных:

1. `--smoke`: control IN `CMD_GETVERSION` → строка версии; механика не двигается.
2. `--preview`: `HP5400Open()` → `InitScanner()` → `Calibrate()` → `DoScan()` → PPM.
3. `--dpi/--area`: `TScanParams` (координаты в единицах 300 dpi) → `hp5400_scan()` → PPM → PNG.

---

## 5. Структура проекта

```text
hpscanjet/
├── PLAN.md
├── README.md
├── COPYING                      # полный текст GPLv2
├── LICENSES/
│   └── GPL-2.0-or-later.txt         # копия для REUSE-совместимости
├── CMakeLists.txt
├── cmake/
│   └── FindLibusbWin32.cmake    # или прямое указание путей
├── third_party/
│   ├── libusb/                  # результат make install
│   │   ├── include/libusb-1.0/libusb.h
│   │   └── lib/libusb-1.0.a
│   ├── libusb-1.0.30.tar.bz2    # исходники libusb
│   ├── libusb-1.0.30/           # распакованные исходники
│   ├── stb/
│   │   └── stb_image_write.h
│   └── sane-hp5400/             # снапшот SANE + SOURCE.md
├── src/
│   ├── main.c
│   ├── cli.c
│   ├── cli.h
│   ├── log.c
│   ├── log.h
│   ├── usb_win32.c
│   ├── usb_win32.h
│   ├── sane_compat.h
│   ├── include/
│   │   └── sane/
│   │       └── sanei_usb.h      # shim
│   ├── hp5400/
│   │   ├── hp5400.h
│   │   ├── hp5400_internal.h
│   │   ├── hp5400_internal.c
│   │   ├── hp5400_sanei.c
│   │   ├── hp5400_debug.h
│   │   ├── hp5400_debug.c
│   │   └── hp5400_xfer.h
│   ├── image.c
│   └── image.h
├── tests/
│   ├── smoke.ps1
│   └── preview.ps1
├── tools/
│   ├── build_libusb.ps1
│   └── fetch_sane_snapshot.ps1
├── docs/
│   ├── protocol-notes.md
│   ├── sane-port-patches.md
│   └── troubleshooting.md
└── build/                       # в .gitignore
```

Правила:

- `third_party/sane-hp5400/` — **pristine** снапшот исходников SANE, без правок.
- `src/hp5400/` — портированные файлы; каждое изменение отмечается комментарием `/* PORT: ... */`.
- `docs/sane-port-patches.md` — таблица «файл / строка / что изменено / зачем».
- `third_party/libusb-1.0.30*` и `third_party/libusb/` не коммитить в git (тяжёлые); в репозитории хранить только скрипт сборки и версию. Либо коммитить, если нужна полностью воспроизводимая сборка — решить в Phase 0.

---

## 6. Лицензия

### 6.1 Основная лицензия

**GPL-2.0-or-later** (GNU GPL v2 или новее).

- `LICENSE` и `COPYING` — полный текст GNU GPL v2.
- `LICENSES/GPL-2.0-or-later.txt` — копия для REUSE-совместимости.
- В каждом новом `.c` / `.h` / `.cmake` / `.ps1` — SPDX-заголовок:
  ```c
  /* SPDX-License-Identifier: GPL-2.0-or-later
   * Copyright (C) 2026 <author>
   */
  ```
- В `README.md` — раздел «License» со ссылкой на `LICENSE`/`COPYING` и указанием GPL-2.0-or-later.
- `THIRD_PARTY_NOTICES.md` — SANE, libusb, stb.
- При распространении бинарника — обязательно прикладывать исходники или письменное предложение их предоставить.

### 6.2 Портируемые файлы SANE

Файлы `hp5400*` из `sane-backends` лицензированы **GPL-2.0-or-later** и содержат SANE linking exception. При порте:

- **не удалять** оригинальные copyright-заголовки;
- **не удалять** текст SANE exception;
- добавить строку `/* Ported to Windows/libusb by ...; see docs/sane-port-patches.md */`;
- комбинированная работа распространяется под GPLv2 (выбор v2 из «or later»).

Весь проект распространяется под `GPL-2.0-or-later`; файлы SANE сохраняют свои оригинальные заголовки, GPL-2.0-or-later и linking exception.

### 6.3 Third-party

| Компонент | Лицензия | Что делаем |
|---|---|---|
| libusb-1.0.30 | LGPL-2.1-or-later | статически линкуем; сохраняем `COPYING` libusb в `third_party/libusb/`; при распространении бинарника — возможность замены библиотеки (для статической линковки это требует object files/исходников; проще использовать DLL, если планируется публикация) |
| `stb_image_write.h` | Public Domain / MIT | сохраняем заголовок файла |
| SANE hp5400 | GPL-2.0-or-later + exception | см. 6.2 |

**Важно:** если планируется публичное распространение бинарника, статическая линковка LGPL-libusb накладывает требования. Для личного использования это не проблема. Решение по DLL/static — в Phase 0.

---

## 7. Безопасность при работе с железом (КРИТИЧНО)

> Сканер — старая механика с шаговым двигателем и лампой. Ошибка в таймингах или повторный запуск скана может привести к упору каретки и треску. На первых запусках — рука на выключателе питания.

Обязательные правила:

1. **Первый запуск** — только `--smoke`: чтение версии, без движения каретки.
2. **Первый скан** — только `--preview` 75 dpi, желательно с небольшим окном сканирования (после того как preview пройдёт).
3. **Не менять** константы шагового двигателя, тайминги прогрева лампы, регистры инициализации чипсета и математику калибровки из оригинального `hp5400_internal.c` до получения первого успешного прохода.
4. **Не запускать два процесса** к сканеру одновременно; USB-устройство должен занимать только один владелец.
5. **Не держать сканер одновременно** в виртуалке и на хосте: перед тестами отключить USB-фильтр виртуалки.
6. При треске/упоре — **немедленно обесточить**, не ждать таймаута.
7. `Ctrl+C` должен вызывать `FinishScan()` / `SetLamp(0)` / `libusb_close()`; не убивать процесс через Task Manager во время движения.
8. Не оставлять скан без присмотра до стабилизации поведения.
9. После скана дать лампе остыть/выключиться; не запускать повторный скан сразу.

---

## 8. Сборка

### 8.1 Проверка инструментов

```powershell
C:\mingw64\bin\gcc.exe -dumpmachine
# x86_64-w64-mingw32

C:\mingw64\bin\gcc.exe --version
# gcc.exe (MinGW-W64 x86_64-ucrt-posix-seh, built by Brecht Sanders, r2) 16.2.0

C:\mingw64\bin\cmake.exe --version
# cmake version 4.4.3

C:\mingw64\bin\mingw32-make.exe --version
C:\mingw64\bin\ninja.exe --version
```

MSYS2 используется только для `bash`/`make` при сборке libusb:

```powershell
C:\msys64\usr\bin\bash.exe --version
C:\msys64\usr\bin\make.exe --version
```

### 8.2 Сборка libusb-1.0.30

Рекомендуемый путь — официальный release tarball (в нём есть `configure`) + WinLibs GCC.

```powershell
cd d:\work\training\wibe\hpscanjet
New-Item -ItemType Directory -Force third_party | Out-Null
Invoke-WebRequest -UseBasicParsing `
  -Uri 'https://github.com/libusb/libusb/releases/download/v1.0.30/libusb-1.0.30.tar.bz2' `
  -OutFile 'third_party\libusb-1.0.30.tar.bz2'
```

Дальше — в MSYS2 bash:

```bash
cd /d/work/training/wibe/hpscanjet/third_party
tar -xjf libusb-1.0.30.tar.bz2
cd libusb-1.0.30
export PATH=/c/mingw64/bin:$PATH
./configure \
  --host=x86_64-w64-mingw32 \
  --prefix=/d/work/training/wibe/hpscanjet/third_party/libusb \
  --disable-shared \
  --enable-static \
  CFLAGS="-O2 -Wall"
make -j"$(nproc)"
make install
```

Ожидаемый результат:

```text
third_party/libusb/include/libusb-1.0/libusb.h
third_party/libusb/lib/libusb-1.0.a
```

Если `configure` не видит WinLibs GCC — проверить `which gcc` внутри MSYS2 bash; должно быть `/c/mingw64/bin/gcc`. Если нет — явно `CC=/c/mingw64/bin/gcc`.

Fallback: официальный `libusb-1.0.30.7z` с Windows-бинарниками. Если статическая библиотека не линкуется с UCRT — вернуться к сборке из исходников.

### 8.3 Снапшот SANE hp5400

Скачать файлы из зафиксированного commit:

```text
https://gitlab.com/sane-project/backends/-/raw/7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3/backend/hp5400_internal.c
https://gitlab.com/sane-project/backends/-/raw/7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3/backend/hp5400_internal.h
https://gitlab.com/sane-project/backends/-/raw/7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3/backend/hp5400_sanei.c
https://gitlab.com/sane-project/backends/-/raw/7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3/backend/hp5400_xfer.h
https://gitlab.com/sane-project/backends/-/raw/7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3/backend/hp5400.h
https://gitlab.com/sane-project/backends/-/raw/7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3/backend/hp5400_debug.c
https://gitlab.com/sane-project/backends/-/raw/7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3/backend/hp5400_debug.h
```

Положить в `third_party/sane-hp5400/` и создать `SOURCE.md`:

```markdown
Source: https://gitlab.com/sane-project/backends
Commit: 7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3
Date: 2026-11-12
Files: hp5400*.c, hp5400*.h
License: GPL-2.0-or-later with SANE linking exception (see file headers)
```

### 8.4 stb_image_write

```powershell
Invoke-WebRequest -UseBasicParsing `
  -Uri 'https://raw.githubusercontent.com/nothings/stb/master/stb_image_write.h' `
  -OutFile 'third_party\stb\stb_image_write.h'
```

Зафиксировать commit/дату в `third_party/stb/SOURCE.md`.

### 8.5 CMake

```powershell
cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_C_COMPILER=C:/mingw64/bin/gcc.exe `
  -DCMAKE_MAKE_PROGRAM=C:/mingw64/bin/mingw32-make.exe `
  -DCMAKE_BUILD_TYPE=Debug

cmake --build build -j
```

Требования к `CMakeLists.txt`:

- `C_STANDARD 11`, `C_STANDARD_REQUIRED ON`, `C_EXTENSIONS OFF`;
- `-Wall -Wextra -Wpedantic`;
- include paths:
  - `src/`
  - `src/include/`
  - `third_party/libusb/include/libusb-1.0`
  - `third_party/stb`
- link:
  - `third_party/libusb/lib/libusb-1.0.a`
  - при необходимости `setupapi`, `cfgmgr32`, `ole32` (смотреть `Libs.private` в `libusb-1.0.pc`);
- output: `build/hp5400scan.exe`.

Если CMake не находит make:

```powershell
cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_MAKE_PROGRAM=C:/mingw64/bin/mingw32-make.exe `
  -DCMAKE_C_COMPILER=C:/mingw64/bin/gcc.exe
```

### 8.6 Запуск

```powershell
.\build\hp5400scan.exe --smoke
.\build\hp5400scan.exe --preview
.\build\hp5400scan.exe --dpi 300 --mode color --area 0,0,100,100 --output scan.png
```

### 8.7 Типовые проблемы сборки

| Симптом | Причина | Решение |
|---|---|---|
| `undefined reference to __imp_...` | смешаны MSVCRT/UCRT или MSVC-библиотека | пересобрать libusb WinLibs GCC |
| `libusb.h not found` | неверный include path | `third_party/libusb/include/libusb-1.0` |
| `cannot find -lusb-1.0` | библиотека не собрана/не установлена | проверить `third_party/libusb/lib/libusb-1.0.a` |
| CMake не видит `mingw32-make` | генератор не нашёл make | `-DCMAKE_MAKE_PROGRAM=...` |
| `configure: error: ...` в MSYS2 | PATH указывает на MSYS gcc | `export PATH=/c/mingw64/bin:$PATH` |

---

## 9. Поэтапный план

### Phase 0 — окружение, лицензия, каркас

**Цель:** репозиторий готов к разработке; лицензия и происхождение компонентов зафиксированы; libusb и SANE-снапшот на месте.

- [x] **0.1** Создать каркас и инициализировать git:
  - `git init` (репозиторий пока не создан);
  - `README.md` (цель, статус, сборка, лицензия);
  - `COPYING` — полный текст GPLv2;
  - `LICENSES/GPL-2.0-or-later.txt` — копия;
  - `.gitignore` (`build/`, `third_party/libusb/`, `third_party/libusb-1.0.30*`, `*.ppm`, `*.png`, `*.dll`, `*.a`, `*.o`);
  - пустые каталоги `src/`, `src/hp5400/`, `src/include/sane/`, `tests/`, `tools/`, `docs/`.
- [x] **0.2** Добавить SPDX-заголовки в `README.md` и все созданные `.c/.h` (пока пустые). Для Markdown — раздел License.
- [x] **0.3** Скачать и собрать libusb-1.0.30 по разделу 8.2; проверить наличие `third_party/libusb/lib/libusb-1.0.a` и `include/libusb-1.0/libusb.h`.
- [x] **0.4** Скачать `stb_image_write.h` в `third_party/stb/`, создать `SOURCE.md`.
- [x] **0.5** Скачать снапшот SANE hp5400 в `third_party/sane-hp5400/`, создать `SOURCE.md` с commit `7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3`.
- [x] **0.6** Создать `docs/environment.md` и записать:
  - версии GCC/CMake/Make/Ninja;
  - версию libusb;
  - commit SANE;
  - дату;
  - путь к сканеру/VID/PID.
- [x] **0.7** Подключить сканер, включить питание, убедиться, что он **не захвачен виртуалкой**.
- [x] **0.8** Проверить PnP:
  ```powershell
  Get-PnpDevice -PresentOnly | Where-Object { $_.InstanceId -match 'VID_03F0' }
  ```
  Записать InstanceId и текущий драйвер.
- [x] **0.9** Привязать WinUSB через Zadig:
  1. `Options → List All Devices`;
  2. выбрать `HP ScanJet 5400c` / `HP ScanJet 5470c`;
  3. проверить `03F0` / `1005` или `1105`;
  4. выбрать `WinUSB`;
  5. `Install Driver` (когда текущий драйвер — `(NONE)`).
- [x] **0.10** Создать `docs/troubleshooting.md` с разделом «как откатить WinUSB» (Device Manager → Uninstall device → Delete driver; или Zadig → заменить драйвер; для VM — отключить USB-фильтр).
- [x] **0.11** Создать `tools/build_libusb.ps1` и `tools/fetch_sane_snapshot.ps1` (идемпотентные).
  - Фактически: `03F0:1105`, WinUSB `6.1.7600.16385`, INF `oem18.inf`; прошивка `V0.84`.

**Done when:**

- `third_party/libusb/lib/libusb-1.0.a` существует;
- `third_party/sane-hp5400/` содержит 9 файлов + `SOURCE.md`;
- `COPYING` и SPDX на месте;
- сканер виден в Диспетчере устройств как WinUSB-устройство без ошибок;
- `docs/environment.md` заполнен.

**Если прервано:** проверить наличие файлов из Done when; продолжить с первой незакрытой задачи.

---

### Phase 1 — USB smoke test (без движения механики)

**Цель:** доказать, что WinUSB + libusb + протокол работают: найти сканер, открыть интерфейс, прочитать строку версии. **Каретка не двигается.**

- [x] **1.1** Создать `CMakeLists.txt`:
  - C11, `-Wall -Wextra -Wpedantic`;
  - include `third_party/libusb/include/libusb-1.0`;
  - link `third_party/libusb/lib/libusb-1.0.a` + системные библиотеки по необходимости;
  - target `hp5400scan`.
- [x] **1.2** Создать `src/main.c`:
  - `libusb_init()`;
  - вывод версии libusb;
  - `--help`.
- [x] **1.3** Создать `src/usb_win32.c/.h`:
  - `usb_open_scanner()`, `usb_close_scanner()`;
  - `usb_control_in()`, `usb_control_out()`;
  - `print_descriptors()` — config, interface, endpoints;
  - `libusb_claim_interface(0)`.
- [x] **1.4** Реализовать `--smoke`:
  - найти `03f0:1105`; если нет — `03f0:1005`;
  - открыть, claim interface 0;
  - вывести descriptor dump;
  - выполнить control IN:
    - `bmRequestType = 0xC0` (vendor, device, IN);
    - `bRequest = 0x04`;
    - `wValue = 0x1200` (`CMD_GETVERSION`);
    - `wIndex = 0`;
    - длина 32 байта;
  - вывести строку (hex + ASCII).
- [x] **1.5** Сверить версию с ожидаемой:
  - `SilitekIBlizd C3 ScannerV0.84` или `V0.86`;
  - если строка другая — **не отключать проверку вслепую**, записать в лог и вернуться к анализу.
- [x] **1.6** Коды возврата:
  - `0` — успех;
  - `2` — устройство не найдено;
  - `3` — не удалось открыть/claim;
  - `4` — ошибка control transfer;
  - `5` — неизвестная версия.
- [x] **1.7** Логирование:
  - `--verbose` — основные шаги;
  - `--debug` — `libusb_set_option(..., LIBUSB_OPTION_LOG_LEVEL, LIBUSB_LOG_LEVEL_DEBUG)` и hex-дампы.
- [x] **1.8** Добавить `tests/smoke.ps1`, который запускает `--smoke` и проверяет exit code.

**Done when:**

```powershell
.\build\hp5400scan.exe --smoke
# exit code 0
# version string: SilitekIBlizd C3 ScannerV0.84 (или V0.86)
# descriptor dump: bulk IN и bulk OUT найдены
```

**Если прервано:** скорее всего, проблема в привязке WinUSB или в claim interface. Смотреть `docs/troubleshooting.md`, раздел «LIBUSB_ERROR_*».

---

### Phase 2 — слой совместимости, транспорт и первый preview

**Цель:** получить первый валидный `output.ppm` на 75 dpi. Это главный технический рубеж.

- [x] **2.1** Скопировать `third_party/sane-hp5400/*` в `src/hp5400/` и создать `docs/sane-port-patches.md`.
- [x] **2.2** Создать `src/sane_compat.h`:
  - `SANE_Byte` = `uint8_t`;
  - `SANE_Word` = `int32_t`;
  - `SANE_Int` = `int32_t`;
  - `SANE_Bool` = `int`;
  - `SANE_Status` (GOOD, IO_ERROR, INVAL, ACCESS, NO_MEM, UNSUPPORTED, CANCELLED);
  - `SANE_TRUE` / `SANE_FALSE`;
  - `HP5400_SANE_STATIC` (пусто);
  - `htons` / `htonl` — переносимые макросы/функции;
  - `SleepMs()` / `Pause()` вместо `usleep`/`sleep`.
- [x] **2.3** Создать `src/include/sane/sanei_usb.h` — shim с прототипами, совпадающими с upstream:
  - `sanei_usb_open`;
  - `sanei_usb_close`;
  - `sanei_usb_get_vendor_product`;
  - `sanei_usb_control_msg`;
  - `sanei_usb_read_bulk`;
  - `sanei_usb_write_bulk`.
- [x] **2.4** Реализовать shim в `src/usb_win32.c`:
  - `sanei_usb_open` игнорирует имя SANE и открывает первое устройство `03f0:1005`/`1105`;
  - `sanei_usb_close`;
  - `sanei_usb_get_vendor_product` возвращает сохранённые VID/PID;
  - `sanei_usb_control_msg` → `libusb_control_transfer(..., timeout=5000 ms)`;
  - `sanei_usb_read_bulk` → `libusb_bulk_transfer` с найденным bulk IN endpoint;
  - `sanei_usb_write_bulk` → bulk OUT;
  - логирование всех ошибок через `libusb_error_name`.
- [x] **2.5** Патчи исходников SANE (минимальные, фиксировать в `docs/sane-port-patches.md`):
  - `hp5400_internal.h`: `#include "../include/_stdint.h"` → `#include <stdint.h>`;
  - `hp5400_internal.c`: `#include <netinet/in.h>` → `#include "sane_compat.h"`; `usleep`/`sleep` → `SleepMs`/`Pause`;
  - `hp5400_sanei.c`: `#include "../include/sane/sanei_usb.h"` → наш shim;
  - `hp5400_debug.c/.h`: `sanei_debug` → `log_debug` (или совместимый макрос);
  - `hp5400_internal.c`: upstream `main()` обернуть в `#ifdef HP5400_STANDALONE_MAIN`, чтобы наш `main.c` был точкой входа;
  - при необходимости: `u_long` → `unsigned long`, `strcasecmp` → `_stricmp`.
- [x] **2.6** Добавить `--preview`:
  - `HP5400Open(&params, NULL)`;
  - проверка версии;
  - `PreviewScan(handle)` → `output.ppm`;
  - корректный `HP5400Close`.
- [x] **2.7** Проверить, что `PreviewScan` пишет P6 PPM и изображение открывается.
- [x] **2.8** Добавить в лог этапы: open → version → lamp warmup → calibrate → scan → finish.

**Done when:**

```powershell
.\build\hp5400scan.exe --preview
# создан output.ppm
# изображение открывается, геометрия похожа на страницу
# каретка вернулась/остановилась, лампа выключилась
```

**Факт (2026-11-16):** `output.ppm` — 644×878 P6, 1 696 296 байт; изображение видно после инверсии (0 = white). Контраст пока низкий — улучшение в Phase 4.

**Если прервано:** проверить, на каком этапе лог оборвался; первые подозреваемые — неверный endpoint, таймаут bulk, несовпадение версии, ошибка `claim_interface`.

---

### Phase 3 — CLI, PNG, безопасная остановка

**Цель:** удобная утилита для повседневного сканирования.

- [x] **3.1** Реализовать CLI:
  - `--smoke`;
  - `--preview`;
  - `--dpi <75|150|300|600|1200|2400>`;
  - `--mode <color|gray|lineart>`;
  - `--area <x,y,w,h>` в миллиметрах (перевод в единицы 300 dpi: `units = mm * 300 / 25.4`);
  - `--output <file.ppm|file.png>`;
  - `--verbose`, `--debug`;
  - `--help`.
- [x] **3.2** Валидация аргументов:
  - dpi > 0 и поддерживается;
  - area в пределах страницы;
  - output имеет поддерживаемое расширение.
- [x] **3.3** `src/image.c/.h`:
  - PPM P6 writer (если бэкенд уже пишет PPM — использовать его);
  - PNG через `stbi_write_png`;
  - проверка размеров и переполнений.
- [x] **3.4** `Ctrl+C`:
  - `SetConsoleCtrlHandler` выставляет `volatile sig_atomic_t g_cancel`;
  - цикл скана проверяет флаг;
  - при отмене: `FinishScan`, `SetLamp(0)`, `libusb_close`;
  - повторный Ctrl+C — аварийный выход с кодом 130.
- [~] **3.5** Прогресс:
  - строки/проценты в `--verbose`;
  - не спамить в обычном режиме.
- [x] **3.6** Коды возврата и сообщения об ошибках:
  - человекопонятная строка + `libusb_error_name`;
  - подсказка из `docs/troubleshooting.md`.
- [x] **3.7** `tests/preview.ps1`:
  - запуск `--preview`;
  - проверка наличия `output.ppm` и магической строки `P6`.

**Done when:**

```powershell
.\build\hp5400scan.exe --dpi 300 --mode color --area 0,0,100,100 --output scan.png
# scan.png создан и открывается
# Ctrl+C во время скана останавливает скан и выключает лампу
```

**Факт (2026-11-16):** `--scan --dpi 150 --mode color --area 0,0,40,40 --output test.png` → 242×236 PNG; `--scan --dpi 75 --mode gray --area 0,0,20,20 --output test_gray.png` → 65×59 L PNG. Ctrl+C handler добавлен; физическая проверка отмены ещё нужна.

**Если прервано:** CLI можно тестировать без железа на `--help`; для PNG — на заранее сохранённом PPM.

---

### Phase 4 — качество, валидация, документация

**Цель:** стабильные и предсказуемые сканы; понятная диагностика.

- [x] **4.1** Получить эталонный скан в Win2000 VM или Linux+SANE (если доступно) и сравнить:
  - геометрию (положение краёв, масштаб);
  - порядок цветов (RGB vs BGR);
  - уровни чёрного/белого;
  - ориентацию.
- [x] **4.2** Проверить режимы (75/150/300/600 проверены):
  - 75 dpi — preview;
  - 150 dpi;
  - 300 dpi;
  - 600 dpi (если поддерживается);
  - 1200/2400 dpi — только после успешных меньших.
- [x] **4.3** Проверить `--mode` (color, gray, lineart проверены):
  - color;
  - gray;
  - lineart (если бэкенд поддерживает).
- [~] **4.4** Проверить `--area` (маленькое окно и полный preview проверены):
  - маленькое окно;
  - половина страницы;
  - полная страница.
- [x] **4.5** Замерить время скана и размер файлов; записать в `docs/performance.md`.
- [ ] **4.6** Проверить повторные запуски: 5–10 сканов подряд без перезагрузки сканера.
- [ ] **4.7** Проверить поведение при ошибках:
  - выдернуть USB во время скана;
  - занятое устройство;
  - неверный `--dpi`;
  - отмена Ctrl+C.
- [ ] **4.8** Заполнить `docs/troubleshooting.md` реальными кодами ошибок и решениями.
- [ ] **4.9** Обновить `README.md`: сборка с нуля, запуск, ограничения, лицензия.
- [ ] **4.10** Проверить сборку «с чистого листа»:
  ```powershell
  Remove-Item -Recurse -Force build
  cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_C_COMPILER=C:/mingw64/bin/gcc.exe
  cmake --build build -j
  ```

**Факт (2026-11-16):** цвет исправлен по golden-сканам VM. Инверсия убрана, `iColourOffset=0`, лампа прогревается. Вместо gamma 2.2 — per-channel tone curves, подобранные по VM.

| DPI | utility mean RGB | VM mean RGB |
|---|---|---|
| 150 | `192.8 / 163.5 / 132.1` | `192.5 / 164.0 / 132.0` |
| 300 | `192.5 / 163.2 / 132.0` | `192.6 / 164.1 / 132.5` |
| 600 | `193.5 / 164.0 / 133.6` | `193.2 / 164.4 / 133.3` |

`--raw` отключает tone curves; `--invert`, `--gamma`, `--swap-rb` — диагностические. `--sharpen N` — опциональный unsharp mask, по умолчанию выключен.

**Done when:**

- 300 dpi color PNG стабильно получается;
- повторные сканы не ломают устройство;
- ошибки не вешают процесс;
- документация позволяет собрать проект без чата.

---

### Phase 5 — GUI, GIMP, TWAIN

- [ ] **5A.1** Вынести сканирование в `scan_api.c` (GUI v1 пока запускает CLI через `CreateProcess`; рефакторинг позже):
  - `scan_preview()`, `scan_image()`;
  - callbacks логов/прогресса;
  - CLI и GUI используют один код.
- [x] **5A.2** Сделать `hp5400gui.exe` на чистом WinAPI C:
  - `WinMain`, `CreateWindowEx`, `BUTTON`, `COMBOBOX`, `EDIT`, `STATIC`;
  - без C++, Qt, GTK, Python/Tk;
  - worker thread + `PostMessage`, отмена через named event;
  - `GetSaveFileName`, `ShellExecute` (GIMP/папка);
  - GUI v1 запускает `hp5400scan.exe`, лог через файл;
  - preview-панель 75 dpi + выбор области мышью → `Area mm`;
  - `Full page` / `Clear`, `Sharpen` checkbox.
- [x] **5B.1** GIMP Python-Fu plug-in:
  - `%APPDATA%\GIMP\2.10\plug-ins\hp5400scan.py`;
  - Python 2.7 (GIMP 2.10);
  - меню `Filters → HP5400 → Scan...`;
  - вызов `hp5400scan.exe`, `pdb.gimp_file_load`, `gimp_display_new`.
- [ ] **5C.1** TWAIN DS (64-bit, опционально) для `File → Create → Scanner/Camera` и NAPS2. Отдельный проект.
- [ ] **5D.1** WIA-виртуальный драйвер — не планируется.
- [ ] **5E.1** Поддержка других моделей hp54xx — по запросу.

**TPA/плёнка:** вне scope. SANE `hp5400` — flatbed-only; 5470c TPA не поддерживается. Плёнку сканировать в Win2000 VM родным HP-софтом, если это вообще нужно.

---

## 10. Технические заметки по порту

### 10.1 Таблица соответствия SANE → libusb

| SANE | libusb / реализация |
|---|---|
| `sanei_usb_open(devname, &fd)` | найти `03f0:1005` или `03f0:1105`, `libusb_open`, `libusb_claim_interface(0)` |
| `sanei_usb_close(fd)` | `libusb_release_interface`, `libusb_close` |
| `sanei_usb_get_vendor_product(fd, &vid, &pid)` | вернуть сохранённые значения из descriptor |
| `sanei_usb_control_msg(fd, reqtype, req, value, index, len, data)` | `libusb_control_transfer(handle, reqtype, req, value, index, data, len, 5000)` |
| `sanei_usb_read_bulk(fd, buf, &size)` | `libusb_bulk_transfer(handle, ep_in, buf, size, &transferred, timeout)` |
| `sanei_usb_write_bulk(fd, buf, &size)` | `libusb_bulk_transfer(handle, ep_out, buf, size, &transferred, timeout)` |

### 10.2 Endpoints

- Фактически у сканера: bulk IN `0x81`, bulk OUT `0x02`, interrupt IN `0x83`.
- Найти в config descriptor interface 0:
  - bulk IN endpoint (обычно `0x81` или `0x82`);
  - bulk OUT endpoint (обычно `0x01` или `0x02`).
- Не хардкодить адреса: выбирать по `bmAttributes & LIBUSB_TRANSFER_TYPE_MASK == LIBUSB_TRANSFER_TYPE_BULK`.
- Если bulk endpoint не найден — вывести полный descriptor dump и остановиться.
- `wMaxPacketSize` использовать для контроля размера блока, но не уменьшать блоки без причины.

### 10.3 Таймауты

- control transfer: `5000 ms`;
- bulk read: `60000 ms` (большие блоки на USB 1.1 могут идти долго);
- bulk write: `30000 ms`;
- таймауты сделать константами в `usb_win32.h`, чтобы менять в одном месте.

### 10.4 Порядок байт и изображение

- SANE-код активно использует `htons`/`htonl` для сетевого порядка; на Windows заменить на переносимые функции.
- `DoScan()` пишет PPM P6; проверить, что порядок каналов RGB, а не BGR.
- Если цвета инвертированы/перепутаны — сначала сравнить с эталоном, потом менять код; не «подкручивать» вслепую.
- При необходимости сохранять RAW (`output.dat`) для отладки — только по флагу `--debug`.

### 10.5 Ошибки libusb

Логировать всегда:

```c
log_error("libusb_bulk_transfer failed: %s (%d)", libusb_error_name(rc), rc);
```

Типовые коды:

| Код | Значение | Что делать |
|---|---|---|
| `LIBUSB_ERROR_NOT_FOUND` | устройство не найдено | проверить WinUSB, VID/PID, VM |
| `LIBUSB_ERROR_ACCESS` | нет доступа | закрыть VM/другой процесс |
| `LIBUSB_ERROR_BUSY` | интерфейс занят | release/close, перезапуск |
| `LIBUSB_ERROR_PIPE` | stall endpoint | `libusb_clear_halt`, power cycle |
| `LIBUSB_ERROR_TIMEOUT` | таймаут | увеличить timeout, проверить блок |
| `LIBUSB_ERROR_NO_DEVICE` | устройство отключилось | проверить кабель/питание |

### 10.6 Ctrl+C

- `SetConsoleCtrlHandler` — Windows-аналог `SIGINT`.
- Флаг `volatile LONG g_cancel`.
- В цикле скана проверять флаг между блоками.
- При отмене: `FinishScan`, `SetLamp(0)`, `libusb_release_interface`, `libusb_close`.
- Не вызывать `libusb` из обработчика сигнала — только выставлять флаг.

---

## 11. Отладка

### 11.1 Режимы запуска

```powershell
.\build\hp5400scan.exe --smoke --verbose
.\build\hp5400scan.exe --smoke --debug
.\build\hp5400scan.exe --preview --verbose
```

### 11.2 Проверка привязки WinUSB

```powershell
Get-PnpDevice -PresentOnly |
  Where-Object { $_.InstanceId -match 'VID_03F0' } |
  Select-Object Status,Class,FriendlyName,InstanceId,Problem
```

Ожидается: устройство в категории USB/WinUSB, без `Problem`.

Если устройство не видно:

- сканер выключен/не подключён;
- USB-фильтр виртуалки захватил устройство;
- Zadig ещё не applied;
- кабель/порт.

### 11.3 USB descriptor dump

`--smoke` должен печатать:

- `idVendor`, `idProduct`;
- `bNumConfigurations`;
- `bNumInterfaces`;
- для interface 0: `bInterfaceClass`, `bInterfaceSubClass`, `bInterfaceProtocol`;
- все endpoints: `bEndpointAddress`, `bmAttributes`, `wMaxPacketSize`, `bInterval`.

Если endpoint не тот — сравнить с ожидаемым bulk IN/OUT; не хардкодить.

### 11.4 Конфликт с виртуалкой

Перед запуском на хосте:

- выключить Win2000 VM;
- убрать USB-фильтр / открепить устройство;
- проверить, что сканер не «занят»;
- при необходимости переподключить кабель.

Для возврата в VM — снова включить USB-фильтр и attach.

### 11.5 Эталон

Если есть возможность, сохранить скан из Win2000 VM или Linux+SANE:

- 75 dpi, цветной, полная страница;
- 300 dpi, небольшой фрагмент.

Это поможет отличить ошибку протокола от ошибки цветопередачи.

### 11.6 Логи

Рекомендуемый формат:

```text
[2026-11-16 12:34:56.123] [INFO ] usb: found 03f0:1005 bus=1 addr=5
[2026-11-16 12:34:56.124] [INFO ] usb: interface 0 claimed
[2026-11-16 12:34:56.200] [DEBUG] control IN  req=0x04 value=0x1200 len=32
[2026-11-16 12:34:56.210] [INFO ] version: SilitekIBlizd C3 ScannerV0.84
[2026-11-16 12:34:56.300] [ERROR] libusb_bulk_transfer: LIBUSB_ERROR_TIMEOUT (-7)
```

Не логировать в обычном режиме каждый блок — только в `--debug`.

---

## 12. Тесты и критерии приёмки

### 12.1 Обязательные проверки v0.1

- [ ] `--smoke` находит сканер и читает версию.
- [ ] `--smoke` не двигает каретку.
- [ ] `--preview` создаёт валидный P6 PPM.
- [ ] `--dpi 300 --mode color --output out.png` создаёт PNG.
- [ ] `Ctrl+C` останавливает скан и выключает лампу.
- [ ] Повторный запуск после Ctrl+C работает.
- [ ] Ошибка «устройство не найдено» возвращает код 2 и понятное сообщение.
- [ ] Ошибка «устройство занято» возвращает код 3 и понятное сообщение.
- [ ] Сборка с чистого листа проходит по `README.md`.
- [ ] Все новые файлы имеют SPDX `GPL-2.0-or-later`.
- [ ] Оригинальные SANE-заголовки сохранены.

### 12.2 Команды приёмки

```powershell
# 1. Сборка
cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_C_COMPILER=C:/mingw64/bin/gcc.exe
cmake --build build -j

# 2. Smoke
.\build\hp5400scan.exe --smoke --verbose
if ($LASTEXITCODE -ne 0) { throw "smoke failed" }

# 3. Preview
.\build\hp5400scan.exe --preview --verbose
if (!(Test-Path output.ppm)) { throw "no output.ppm" }

# 4. PNG
.\build\hp5400scan.exe --dpi 300 --mode color --area 0,0,100,100 --output scan.png
if (!(Test-Path scan.png)) { throw "no scan.png" }
```

### 12.3 Definition of Done для v0.1

- Утилита стабильно сканирует 300 dpi color в PNG на Windows 10 x64.
- Есть README с инструкцией сборки и запуска.
- Есть troubleshooting.
- Лицензия GPLv2 и SPDX на месте.
- Известные ограничения задокументированы.

---

## 13. Риски

| Риск | Вероятность | Влияние | mitigation |
|---|---|---|---|
| Бэкенд `hp5400` имеет баги цвета/калибровки | средняя | среднее | сравнить с эталоном; при необходимости править только после первого успешного скана |
| Неизвестная версия прошивки | низкая | высокое | `--smoke` покажет строку; не отключать проверку вслепую |
| libusb не собирается WinLibs UCRT | низкая | среднее | fallback: официальные бинарники; или MSYS2 UCRT-пакет libusb |
| WinUSB-привязка конфликтует с VM | высокая | низкое | документированная процедура attach/detach |
| Механика/safety | низкая | высокое | preview 75 dpi, рука на питании, не менять константы |
| LGPL libusb при распространении | средняя | юридическое | решить static vs DLL в Phase 0; для личного использования не блокер |
| SANE-код GPLv2+ | низкая | юридическое | сохранять заголовки; проект GPLv2 |
| USB 1.1 медленный | высокая | низкое | таймауты, прогресс, не сканировать 2400 dpi без нужды |
| Старый сканер может отказать | средняя | высокое | сначала проверить в Win2000 VM; не оставлять без присмотра |

---

## 14. Открытые вопросы

1. ~~Точная модель~~ Ответ: **5470c**; в системе `03F0:1105`, `HP Scanjet 5400C Series`.
2. ~~Версия прошивки~~ Ответ: `SilitekIBlizd C3 ScannerV0.84`.
3. Нужны ли 600/1200/2400 dpi или достаточно 300?
4. Нужен ли режим `lineart`/`gray`?
5. Нужен ли слайд-адаптер/ADF?
6. Единицы `--area`: миллиметры (текущее решение) или пиксели?
7. Планируется ли публичное распространение бинарника? (влияет на static vs DLL libusb)
8. Нужен ли в будущем TWAIN DS, или CLI достаточно?

Ответы фиксировать здесь, чтобы не терять контекст.

---

## 15. Журнал изменений

### 2026-11-16

- Проведён анализ старого драйвера `hp5470c_scanner`: 32-bit WIA/STI, 2001, без x64 USD/TWAIN.
- Проверен HP UPD: принтерный, `hppscnd.inf` — null scan INF.
- Проверено наличие `usbscan.sys` x64 в Win10.
- Изучен SANE backend `hp5400`: control+bulk, STANDALONE, commit `7bf6abe2`.
- Выбран вариант B: WinUSB + libusb + порт SANE hp5400.
- Зафиксированы GPLv2, C11, WinLibs GCC, отказ от WSL.
- План переписан в формате, пригодном для возврата.
- Сканер подключён: `03F0:1105`, `HP Scanjet 5400C Series`, WinUSB установлен.
- Прочитана версия: `SilitekIBlizd C3 ScannerV0.84`.
- Phase 0 завершена: каркас, лицензия, libusb 1.0.30, SANE snapshot, stb.
- Phase 1 реализована: `--smoke` на C/libusb, exit code 0.
- Phase 2: портирован SANE hp5400, `--preview` прошёл, `output.ppm` 644×878.
- Обнаружена инверсия 8-bit данных (0 = white), добавлена инверсия в `DoScan`.
- Контраст preview низкий — вынести в Phase 4.
- Phase 3: добавлены `--scan`, `--dpi`, `--mode`, `--area`, `--output`.
- Добавлен `src/image.c`: PPM P6 → PNG, gray, lineart.
- Проверены PNG color 150 dpi (242×236), gray 75 dpi (65×59) и lineart 75 dpi (65×59).
- Добавлен Ctrl+C handler; физическая проверка отмены ещё нужна.
- Добавлена gamma 2.2 после инверсии; preview стал контрастным (позже отменено).
- Проверен 300 dpi color: 30×30 мм → 360×354 PNG.
- Получены golden-сканы VM: `golden/papyrus_vm_150/300/600.dpi.png`.
- Установлено: сканер отдаёт положительные данные; инверсия была ошибкой.
- Инверсия/gamma убраны; `iColourOffset=0`; добавлен `WarmupLamp`.
- Добавлены per-channel tone curves по VM golden; 150/300/600 mean RGB совпадают.
- Добавлены `--raw`, `--invert`, `--gamma`, `--swap-rb`.
- Tone curves пересчитаны по raw→VM: 150/300/600 mean RGB совпадает с golden.
- Добавлен опциональный `--sharpen` (unsharp mask), по умолчанию off.
- GUI: preview-панель 75 dpi, выбор области мышью, Full page/Clear, Sharpen checkbox.
- GUI screenshot обновлён под новый layout.
- TPA/плёнка признана бесперспективной и вынесена из scope.
- Добавлен `hp5400gui.exe` на чистом WinAPI C (CLI через `CreateProcess`).
- Добавлен named event `Local\hp5400scan_cancel` для отмены из GUI.
- Добавлен GIMP 2.10 Python-Fu plug-in: `Filters → HP5400 → Scan...`.
- GIMP plug-in установлен в профиль и зарегистрирован в `pluginrc`.
- GUI: live-лог каждые 500 мс, профили A4/Photo/Preview, Smoke, timestamp-output.
- GUI Cancel проверен: named event доходит до CLI, скан отменяется.
- Добавлен `scan_api` — общий слой сканирования для CLI и будущего GUI.
- `--no-color` вместо `--raw`; JPEG, `--brightness`, `--contrast`.
- GUI: No color correction, sharpen amount, format selector, Reset.
- Preview: page aspect и вертикальная ориентация исправлены.
- Preview: RGB→BGR для 24-bit DIB; цвета в GUI исправлены.
- Preview: исправлен `preview_dest` — right/bottom теперь абсолютные координаты, X больше не поджат.
- GUI: resizable layout, линейки mm/cm/in/px, Units selector.
- Preview: double buffering + dirty-rect selection — без мигания при растягивании рамки.
- CLI: `--area-unit mm|cm|in`; `--color-offset` для диагностики 2400.
- 2400 dpi остаётся экспериментальным CLI-режимом: цветовые каналы могут «троить».

---

## 16. Быстрый возврат к разработке

1. Открыть этот файл.
2. Прочитать раздел «Текущий статус».
3. Найти первую задачу `[ ]` или `[~]`.
4. Проверить окружение:
   ```powershell
   C:\mingw64\bin\gcc.exe --version
   Test-Path third_party\libusb\lib\libusb-1.0.a
   Test-Path third_party\sane-hp5400\hp5400_internal.c
   ```
5. Подключить сканер, убедиться, что он не в VM.
6. Выполнить следующую задачу.
7. После выполнения — поставить `[x]` и обновить «Текущий статус».

**Текущая следующая задача:** публикация `v0.1.0` — проверить Release zip, workflows и скриншоты.

**Бэклог после v0.1.0:** §18 — параметрическая рамка в preview, цвет/ICC, TWAIN.

---

## 17. Публикация v0.1.0

- [x] `LICENSE`, `COPYING`, `LICENSES/GPL-2.0-or-later.txt`.
- [x] `THIRD_PARTY_NOTICES.md`, `AUTHORS`, `CHANGELOG.md`.
- [x] README quick start + ссылка на `docs/install.md`.
- [x] `docs/install.md` с Zadig, GUI, GIMP.
- [x] `docs/images/gui.png`, `zadig-steps.svg`, `gimp-menu.svg`.
- [x] `scan_preview.bat`, `scan_document.bat`, `scan_photo.bat`.
- [x] `tools/package_release.ps1` → `dist/hp5400scan-v0.1.0-win64.zip`.
- [x] GitHub Actions: `.github/workflows/build.yml`, `release.yml`.
- [x] Release zip собран: `dist/hp5400scan-v0.1.0-win64.zip` (~413 KB).
- [x] `hp5400scan.exe --smoke` из распакованного release работает.
- [ ] Заменить SVG-схемы Zadig/GIMP на реальные скриншоты (если есть).
- [ ] Проверить Release zip на чистой Windows 10/11 x64.
- [ ] Создать GitHub repo, topics, tag `v0.1.0`, Release notes.

### Release assets

Актуальный состав формируется по `packaging/release-files.txt` (единый список
для `tools/package_release.ps1` и CI).

```text
hp5400scan-v0.1.0-win64.zip
  hp5400scan.exe
  hp5400gui.exe
  scan_preview.bat, scan_document.bat, scan_photo.bat, diagnose.bat
  START-HERE.txt
  tools/gimp/hp5400scan.py
  tools/install_gimp_plugin.ps1
  docs/*.md (кроме publishing.md и environment.md) + docs/images/*
  README.md, CHANGELOG.md, LICENSE, COPYING, AUTHORS,
  THIRD_PARTY_NOTICES.md
  LICENSES/GPL-2.0-or-later.txt
  SHA256SUMS.txt
```

Размер текущего zip — около 360 KB.

---

## 18. Бэклог идей (после v0.1.0)

Статусы: `[ ]` не начато, `[~]` в работе, `[x]` готово.
Здесь фиксируется всё, что сознательно вынесено за пределы v0.1.0.
После публикации публичный трекер — GitHub Issues, этот раздел остаётся
офлайн-контекстом (обоснования, критерии приёмки).

### B-1. Параметрическая рамка выделения в preview

Зачем: воспроизводимо выбирать одинаковые области (плашки RAL/NCS, кропы),
не подгоняя мышью. Сейчас рамка живёт только как «потянул-отпустил», а единицы
влияют лишь на линейки.

Что нужно:
- [x] Каноническое состояние выделения — в мм (`sel_mm{x,y,w,h}`), экранные
      координаты и текст поля — производные.
- [x] Кнопка `Apply` (и Enter в поле `Area`) — применить точные значения из
      поля к рамке.
- [x] Чекбокс `Lock size`: перетаскивание внутри рамки двигает её с сохранением
      размера; без lock края/углы тянутся «резинкой», внутри — перемещение.
- [x] Клавиатура: стрелки — сдвиг на 1 единицу, Shift+стрелки — на 10,
      Home — в `0,0`, Esc — снять выделение.
- [x] Пресеты размера: `20×20`, `50×50`, `100×150` мм, A4.
- [x] Кнопка `Next patch` — сдвиг на `W + 5 мм` с переносом на новую строку и
      заворотом по достижении края страницы.
- [x] В статусе показывать `x,y,w,h` в текущих единицах, мм и px при текущем DPI.
- [x] Минимальный размер рамки — 1 preview-пиксель (≈0.34 мм); меньше —
      клампится. При 1200/2400 dpi точнее preview мышью не поставить — это
      ожидаемо, числовой ввод всё равно принимается.

Единицы (`Area` ↔ `Units`) — зафиксированный контракт:
- [x] GUI передаёт выбранную единицу в CLI как есть: `--area-unit mm|cm|in|px`.
- [x] Числа в поле при смене Units **не переинтерпретируются**; физическая
      область меняется, поэтому вычисленный размер всегда виден в статусе.
- [x] `px` = пиксели итогового скана при текущем DPI (`мм = px * 25.4 / dpi`).
- [x] CLI: добавить `--area-unit px`; сейчас поддерживаются только mm/cm/in,
      а GUI вообще не передаёт `--area-unit`, из-за чего Units влиял только на
      линейки, а числа всегда уходили как мм.
- [x] `preview_update_area()` сейчас всегда пишет мм и жёстко зашивает 216×297 —
      вынести в константы страницы и писать в текущих единицах.
- [x] `apply_profile()` / `Reset` / `Full page` задают область в мм — при
      отображении конвертировать в текущие единицы.

Критерии приёмки:
- при `Lock size` размер не меняется при перетаскивании; поля и CLI получают
  одинаковые значения и единицу;
- ввод `10,10,20,20` и `Apply` ставит рамку точно по линейкам в текущих единицах;
- `--area 20,20,20,20 --area-unit px --dpi 600` даёт область ≈0.85×0.85 мм;
- смена Units mm→cm→mm не меняет числа, но меняет физическую область — статус
  это показывает;
- мышь/клавиатура не конфликтуют, перерисовка без мерцания (dirty-rect есть).

Реализовано 2026-11-17 (коммиты «Area/Units contract» и «parametric frame»).

### B-1.1. Доработки Area/preview по фидбеку (2026-11-17)

Реализовано:
- [x] Поля `X` и `Y` рядом с `Area` в текущих единицах; Enter двигает рамку,
      сохраняя W/H; синхронизированы с drag/preset/Units/DPI.
- [x] `Ctrl+A` в `Area`/`X`/`Y` (и обработка `WM_CHAR 0x01`).
- [x] `Custom` переводит фокус в `Area` и выделяет текст; ручная правка
      `Area`/`X`/`Y` переключает пресет обратно в `Custom`.
- [x] `Next patch` пишет в лог `[PATCH] x=..., y=... mm`; зазор 5 мм.
- [x] Описано поведение при смене Units: числа не конвертируются, область
      может клампиться по странице.

### B-2. Цвет: input ICC → sRGB

Согласованный план (детали — в обсуждении, восстановить при возврате):
- [x] lcms2 2.16 (MIT) статически в сборке; `HP5400_WITH_LCMS2` (опционально:
      без lcms2 работают `Built-in curves` и `No correction`).
- [x] Явные режимы цвета в GUI: `Built-in curves`, `No correction (raw)`,
      `ICC: <file>`; чекбокс `No color correction` убран.
- [x] `--icc FILE`, `--icc-intent`, `--no-srgb-tag`; `--icc` подразумевает
      curves off.
- [ ] Переменная `HP5400SCAN_ICC` как дополнительный источник профиля.
- [x] `--export-icc FILE` — выгрузка встроенных curves в matrix-shaper `.icc`.
- [x] Выбор режима/пути запоминается в `hp5400gui.ini`; при пропаже файла —
      откат на `Built-in curves` с сообщением в лог.
- [x] При ICC встроенные tone-curves выключаются: профиль описывает всю цепочку.
- [x] Порядок: сенсор → ICC input → sRGB → brightness/contrast → sharpen → запись.
- [x] Встраивание sRGB-тега: PNG `sRGB`+`gAMA`+`cHRM`, JPEG `APP2`.
- [x] `hp5400profile build/check` v1 (реализовано, см. src/profile/):
      - файлы `patches\RAL_1003.png`, повторы `_1/_2` усредняются по коду;
      - CSV `code;L;a;b` или `code;R;G;B`; разделитель `;`/`,`; десятичная
        точка/запятая; `# illuminant=D65|D50`, `# observer=2|10`,
        `# source=...`; строки без файлов и файлы без строк — в отчёт;
      - без CSV — fallback из имени `..._R-G-B.png` (sRGB/D65);
      - среднее по центральным 60%, матрица 3×3 + TRC, отчёт ΔE00,
        контроль клиппинга, `--selftest`;
      - ROI — 60% по каждой стороне (`--trim 0.20`), минимальный 16×16;
        устойчивое среднее (median ± 3·MAD), отчёт σ/MAD/процентили/clipping;
      - temporal-шум по повторам `_1/_2/_3` (σ средних и per-pixel median);
        ΔE00 между повторами — TODO; предупреждения: clip >0.5%, σ >2 кодов;
- [x] HLC-парсер RAL Design (`RAL_250_60_40`) и Caparol (`..._L84_C52_H85`):
      Lab = L, C·cosH, C·sinH (D65), без CSV.
- [x] `hp5400profile stats --patches DIR` — средние RGB/σ/MAD/clip для быстрой
      проверки каналов (красный/зелёный/бирюзовый/белый).
- [x] Профиль именуется с датой (`ral-YYYY-MM-DD.icc`); профиль привязан
      к экземпляру/лампе.
- [x] `hp5400profile template --codes ...` — скелет CSV без значений.
- [ ] `tools/profile/scan_patches.ps1` — только для съёмки листа/по координатам
      (для покадровой съёмки рамкой GUI не нужен).
- [x] `docs/color.md`: цепочка, методика профилирования, ожидания по ΔE,
      лицензии RAL/NCS/Pantone (таблицы только локально, в git не коммитить).
- [ ] Позже: `--model clut` (3D-LUT), 16-битный захват/вывод (libpng),
      совместимость с ArgyllCMS.

### B-3. Прочее

- [ ] TWAIN Data Source (сейчас CLI, GUI и GIMP Python-Fu).
- [ ] Автоподбор области по краю документа (после B-1).
- [ ] Публичный трекер: перенести B-1/B-2 в GitHub Issues после релиза.

### B-4. Установка WinUSB без Zadig

Решение 2026-11-17: пока оставляем Zadig вручную; исследование и варианты —
`docs/driver-install-options.md` (внутренний документ, в zip не входит).

- [x] Исследованы варианты: onboarding (A), бандл Zadig (B), свой helper на
      libwdi (C), чистый PowerShell (D — отклонён).
- [ ] При возврате к вопросу: A (bat + кнопка `Driver setup`) → timeboxed
      прототип C (отдельный `hp5400drv.exe`, libwdi, LGPLv3, тесты Secure
      Boot/AV) → B как fallback.
- [ ] Не линковать libwdi в `hp5400scan.exe`/`hp5400gui.exe`.
