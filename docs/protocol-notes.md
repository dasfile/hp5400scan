<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Заметки по протоколу HP ScanJet 5400C

Источник: SANE `hp5400` (commit `7bf6abe2bd1b1cb916aa87b6a377a7ee70313eb3`).

## Устройство

```text
VID:PID       03F0:1105
bcdUSB        0x0110  (USB 1.1 full speed)
bcdDevice     0x0000
device class  00/00/00 (vendor-specific)
interface 0   class 0x10 (Still Image), subclass 0x01, protocol 0x00
EP 0x81       BULK IN,  max packet 64
EP 0x02       BULK OUT, max packet 64
EP 0x83       INTERRUPT IN, max packet 1, interval 10
```

## Управляющие команды

Запись:

```text
bmRequestType = 0x40  (vendor, device, OUT)
bRequest      = 0x04  (если длина > 1), иначе 0x0C
wValue        = команда
wIndex        = 0
data          = payload
```

Чтение:

```text
bmRequestType = 0xC0  (vendor, device, IN)
bRequest      = 0x04  (если длина > 1), иначе 0x0C
wValue        = команда
wIndex        = 0
length        = ожидаемая длина
```

Проверка команды: чтение `CMD_GETCMDID` (`0xC500`, 2 байта) и сравнение
старшего байта с командой.

## Основные команды

| Команда | Значение | Назначение |
|---|---|---|
| `0x1200` | `CMD_GETVERSION` | версия прошивки, 32 байта |
| `0xC500` | `CMD_GETCMDID` | проверка последней команды |
| `0x2505` | `CMD_SCANREQUEST` | preview-скан |
| `0x2500` | `CMD_SCANREQUEST2` | обычный скан |
| `0x3400` | `CMD_SCANRESPONSE` | параметры результата |
| `0x2000` | `CMD_GETSENSORS` | датчики |
| `0x2100` | `CMD_READPANEL` | панель |
| `0x2200` | `CMD_WRITEPANEL` | панель |
| `0x1B05` | `CMD_STARTSCAN` | старт |
| `0x1B01` | `CMD_STOPSCAN` | стоп |

Bulk-инициализация:

| Команда | Данные |
|---|---|
| `0x0087` (`CMD_INITBULK1`) | `0x14` |
| `0x0083` (`CMD_INITBULK2`) | `0x24` |
| `0x0082` (`CMD_INITBULK3`) | длина блока |

## Версия прошивки

Проверенный экземпляр возвращает:

```text
0x00 'SilitekIBlizd C3 ScannerV0.84' 0x09 0x60
```

SANE ожидает строки:

```text
SilitekIBlizd C3 ScannerV0.84
SilitekIBlizd C3 ScannerV0.86
```

## Изображение

- `DoScan()` пишет PPM P6.
- Строки читаются через bulk IN (`0x81`).
- 8-bit samples приходят **положительными** (0 = black); инверсия не нужна.
- Сырой сигнал тёмный; per-channel tone curves подобраны по VM golden
  (`golden/papyrus_vm_150.dpi.png`).
- Управляющие таблицы/калибровка пишутся через bulk OUT (`0x02`)
  и vendor control.
- Порядок каналов и гамму проверять сравнением с эталоном.
