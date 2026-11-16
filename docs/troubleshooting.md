<!-- SPDX-License-Identifier: GPL-2.0-only -->
# Troubleshooting

## 1. Сканер не виден в libusb

Проверить PnP:

```powershell
Get-PnpDevice -PresentOnly |
  Where-Object { $_.InstanceId -match 'VID_03F0' } |
  Select-Object Status,Class,FriendlyName,InstanceId,Problem
```

Ожидается:

- `Status = OK`;
- `Problem = CM_PROB_NONE`;
- `Class = USBDevice`.

Проверить драйвер:

```powershell
Get-PnpDeviceProperty -InstanceId 'USB\VID_03F0&PID_1105\CN17H1H037BD' `
  -KeyName 'DEVPKEY_Device_Service'
```

Ожидается `WinUSB`.

Если `Service` пустой или `Problem = CM_PROB_FAILED_INSTALL`:

1. Запустить Zadig от администратора.
2. `Options → List All Devices`.
3. Выбрать `HP Scanjet 5400C Series`, USB ID `03F0 1105`.
4. Target — `WinUSB`.
5. Нажать `Install Driver` (или `Replace Driver`).
6. Проверить снова.

## 2. Как откатить WinUSB

Если сканер снова нужен виртуалке или старой системе:

1. Диспетчер устройств → `HP Scanjet 5400C Series`.
2. ПКМ → `Удалить устройство`.
3. При необходимости поставить галочку удаления драйвера.
4. `Действие → Обновить конфигурацию оборудования`.

Либо в Zadig заменить драйвер обратно, если он доступен в списке.

## 3. Ошибки libusb

| Код | Значение | Решение |
|---|---|---|
| `LIBUSB_ERROR_NOT_FOUND` | устройство не найдено | проверить USB, WinUSB, VID/PID |
| `LIBUSB_ERROR_ACCESS` | нет доступа | закрыть VM/другой процесс, запустить от администратора |
| `LIBUSB_ERROR_BUSY` | интерфейс занят | закрыть другой экземпляр программы |
| `LIBUSB_ERROR_PIPE` | stall endpoint | `libusb_clear_halt`, переподключить сканер |
| `LIBUSB_ERROR_TIMEOUT` | таймаут | увеличить timeout, проверить блок |
| `LIBUSB_ERROR_NO_DEVICE` | устройство отключилось | проверить кабель/питание |

## 4. Конфликт с виртуалкой

Сканер может быть захвачен USB-фильтром VirtualBox/VMware. Перед запуском
утилиты на хосте:

1. Выключить VM или открепить USB-устройство.
2. Убедиться, что сканер не «занят».
3. При необходимости переподключить кабель.

## 5. Сканер не двигается

Проверить лог `--verbose`:

- открылся ли интерфейс;
- прочиталась ли версия;
- прошёл ли `InitScanner`;
- нет ли ошибки `Calibrate`.

Не повторять запуск много раз подряд: сначала понять, на каком шаге ошибка.

## 6. Ошибки Windows

| Код | Значение |
|---|---|
| Code 28 | драйвер не установлен |
| Code 10 | устройство не может запуститься |
| Code 39/41 | драйвер не загрузился |
| Code 52 | не удалось проверить подпись |

Для нашей схемы Code 28 до установки WinUSB — нормальное состояние.
