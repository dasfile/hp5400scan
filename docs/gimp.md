<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# GIMP 2.10 Python-Fu plug-in

Плагин вызывает `hp5400scan.exe`, сканирует в PNG и открывает результат в GIMP.

## Установка

```powershell
.\tools\install_gimp_plugin.ps1
```

Опционально можно сразу указать exe и ICC-профиль:

```powershell
.\tools\install_gimp_plugin.ps1 `
  -ExePath "D:\Tools\hp5400scan\hp5400scan.exe" `
  -IccPath "D:\Tools\hp5400scan\ral-2026-11-19.icc"
```

Скрипт копирует `tools\gimp\hp5400scan.py` в:

```text
%APPDATA%\GIMP\2.10\plug-ins\hp5400scan.py
```

Перезапустить GIMP.

## Использование

Меню:

```text
Filters → HP5400 → Scan...
```

Параметры:

- **DPI** — 300 по умолчанию;
- **Mode** — color / gray / lineart;
- **Area** — `x,y,w,h` в мм, по умолчанию `0,0,216,297`;
- **ICC profile (optional)** — путь к `.icc`; пусто → встроенные curves.

После скана PNG загружается через `pdb.gimp_file_load` и открывается в GIMP.

## Путь к hp5400scan.exe

Плагин ищет exe в таком порядке:

1. переменная окружения `HP5400SCAN_EXE`;
2. рядом с плагином (`%APPDATA%\GIMP\2.10\plug-ins\hp5400scan.exe`);
3. на уровень/два выше папки плагина;
4. в `PATH`.

`install_gimp_plugin.ps1` сам находит exe рядом с собой или в `build\` и
записывает `HP5400SCAN_EXE` в user-scope. Переопределить вручную:

```powershell
setx HP5400SCAN_EXE "D:\path\to\hp5400scan.exe"
```

GIMP нужно перезапустить после изменения переменной.

## Цветовой профиль

- поле **ICC profile (optional)** в диалоге GIMP — приоритетнее всего;
- если поле пустое, используется `HP5400SCAN_ICC`;
- если и она не задана — встроенные curves;
- задать переменную при установке: `install_gimp_plugin.ps1 -IccPath ...`,
  либо вручную:
  ```powershell
  setx HP5400SCAN_ICC "D:\path\to\ral-2026-11-19.icc"
  ```
- raw-режима в плагине нет: для raw используй GUI/CLI (`--no-color`).

## Требования

- GIMP 2.10 x64 с Python-Fu (Python 2.7).
- `hp5400scan.exe` собран и работает (`--smoke`).
