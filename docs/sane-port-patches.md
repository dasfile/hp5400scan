<!-- SPDX-License-Identifier: GPL-2.0-only -->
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

## Правила

- Не менять математику калибровки, регистры и тайминги без причины.
- Не удалять оригинальные copyright-заголовки SANE.
- Не удалять SANE linking exception.
- Любое изменение фиксировать здесь.
