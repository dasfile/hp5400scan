<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Патчи при портировании SANE hp5400

Оригинальные файлы: `third_party/sane-hp5400/` (pristine snapshot).
Портированные файлы: `src/hp5400/`.

Каждое изменение в `src/hp5400/` помечать комментарием:

```c
/* PORT: краткое описание */
```

## Таблица изменений

| Файл | Изменение | Причина |
|---|---|---|
| `hp5400_internal.h` | `#include "../include/_stdint.h"` → `#include <stdint.h>` | убрать зависимость от внутреннего заголовка SANE |
| `hp5400_internal.c` | `#include <netinet/in.h>` → `#include "sane_compat.h"` | `htons`/`htonl` на Windows |
| `hp5400_internal.c` | `usleep`/`sleep` → `SleepMs`/`Pause` | POSIX → Win32 |
| `hp5400_sanei.c` | `#include "../include/sane/sanei_usb.h"` → shim | заменить SANE USB на libusb |
| `hp5400_debug.c/.h` | `sanei_debug` → `log_debug` | совместимость с нашим логгером |
| `hp5400_internal.c` | `main()` под `#ifdef HP5400_STANDALONE_MAIN` | наш `main.c` — точка входа |
| при необходимости | `u_long` → `unsigned long` | MinGW |
| при необходимости | `strcasecmp` → `_stricmp` | MSVCRT/UCRT |

## Фактически внесённые патчи

| Файл | Изменение | Причина |
|---|---|---|
| `hp5400.h` | `#include "sane_compat.h"` | `SANE_Word`, `SANE_Byte` |
| `hp5400_xfer.h` | `#include "sane_compat.h"` | `HP5400_SANE_STATIC` до объявлений |
| `hp5400_internal.h` | через `src/include/_stdint.h` | замена SANE-заголовка |
| `hp5400_internal.c` | `winsock2.h`, `windows.h`, `NOMINMAX` | `Sleep`, `htons`/`htonl`, `u_long` |
| `hp5400_internal.c` | `sleep(1)` → `Sleep(1000)` | Win32 |
| `hp5400_internal.c` | `main()` под `STANDALONE && !HP5400_NO_MAIN` | наш `main.c` |
| `hp5400_internal.c` | `iColourOffset` = 0 | как в SANE `sane_start` |
| `hp5400_internal.c` | `WarmupLamp` перед `Calibrate` | холодный первый скан был тёмным |
| `hp5400_internal.c` | `65536` в `SetDefaultGamma` | исправлен typo 65336 |
| `image_transform.c` | per-channel tone curves | подогнаны по VM golden |
| `hp5400_sanei.c` | `#include <stdlib.h>` | `malloc`/`free` |
| `hp5400_sanei.c` | `sanei_usb_*` через shim | libusb |

## Правила

- Не менять математику калибровки, регистры и тайминги без причины.
- Не удалять оригинальные copyright-заголовки SANE.
- Не удалять SANE linking exception.
- Любое изменение фиксировать здесь.
