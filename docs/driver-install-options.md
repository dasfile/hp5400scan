<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Установка WinUSB-драйвера: Zadig и альтернативы

**Статус:** исследование, 2026-11-17.
**Решение:** пока оставляем Zadig вручную; автоматизацию не внедряем.
**Это внутренний документ** (как `publishing.md`/`environment.md`), в релизный
zip не входит.

## 1. Контекст

Сейчас пользователь привязывает сканер к WinUSB через Zadig по инструкции
`docs/install.md`. `hp5400scan.exe --doctor` и `diagnose.bat` уже показывают,
есть ли устройство и к какому драйверу оно привязано.

Вопрос: можно ли заменить Zadig скриптом/инсталлятором, чтобы пользователь
ничего не скачивал и не разбирался в меню.

## 2. Проверенные факты

| Факт | Источник |
|---|---|
| libwdi распространяется под **LGPL-3.0-or-later** | <https://github.com/pbatard/libwdi> (README, бейдж лицензии) |
| `wdi-simple.c` — **LGPL-3.0-or-later** (не GPLv3) | шапка <https://raw.githubusercontent.com/pbatard/libwdi/master/examples/wdi-simple.c> |
| В официальном релизе libwdi **нет** `wdi-simple.exe`; единственный ассет — `zadig-2.9.exe` (~5.3 МБ) | <https://api.github.com/repos/pbatard/libwdi/releases/latest> |
| libwdi: Windows 7–11, поддерживает MinGW-w64; для WinUSB-установки нужны **WDK 8 Redistributable Components**, кастомный embedder; MinGW-w64 по умолчанию собирает только 64-битную библиотеку (для 32-битных стабов — multilib) | <https://github.com/pbatard/libwdi/wiki/Install> |
| `wdi-simple`: `--type 0` = WinUSB; опции `-n/--name`, `-v/--vid`, `-p/--pid`, `-m/--manufacturer`, `-t/--type`, `-s/--silent`, `-c/--cert`, `--stealth-cert` | исходник `wdi-simple.c` |
| В Windows нет `inf2cat`/`MakeCat`; `pnputil /add-driver` требует подписанный пакет. Самоподписанный сертификат + каталог — это ровно то, что делает libwdi | документация Microsoft, практика Zadig/libwdi |

Вывод: «просто положить wdi-simple.exe в `tools/`» нельзя — бинарник нужно
собирать самому, а сборка libwdi — отдельный сборочный контур, а не 15 строк C.

## 3. Варианты

### A. Onboarding без сторонних бинарников

- `install_driver.bat`: открывает <https://zadig.akeo.ie/> и `docs/install.md`.
- В GUI уже есть диалог «scanner is not ready»; добавить кнопку `Driver setup`,
  которая открывает `docs/install.md` (частично уже реализовано).
- **Плюсы:** ноль юридических и AV-рисков, ноль зависимостей.
- **Минусы:** пользователь всё равно проходит Zadig руками.
- **Оценка:** 0.5 дня.

### B. Бандл официального `zadig-2.9.exe`

- Кладём в zip (или отдельным release-asset) `zadig-2.9.exe` с pinned SHA256,
  `install_driver.bat` запускает его.
- **Плюсы:** нет скачивания со стороннего сайта; проверенная утилита.
- **Минусы:** +5.3 МБ; пользователь всё равно кликает в Zadig; GPLv3-текст и
  ссылка на исходники; доверие/AV к чужому бинарнику.
- **Оценка:** 1 день.

### C. Свой `hp5400drv.exe` на libwdi

- Отдельный маленький exe с манифестом `requireAdministrator`, динамическая
  линковка с `libwdi.dll` (или static с выполнением LGPLv3-требований).
- CLI: `hp5400drv.exe --check`, `--install`; VID `0x03F0`, PID `0x1105`/`0x1005`;
  коды возврата и лог.
- GUI вызывает `ShellExecuteA(hwnd, "runas", "hp5400drv.exe", ...)`.
- **Плюсы:** лучший UX, одна кнопка; основной сканер остаётся без admin.
- **Минусы:** сборка libwdi (WDK 8 components, embedder, x64-only), LGPLv3
  (DLL/перелинковка), риск ложных срабатываний AV, тесты на Secure Boot.
- **Оценка:** 2–4 дня + проверки на чистых VM.

### D. Чистый PowerShell + `pnputil`

- **Отклонено:** нет `inf2cat`/`MakeCat`; генерация и подпись каталога вручную
  (~150 строк P/Invoke) хрупка и даёт тот же AV-паттерн, что libwdi, но без
  проверенной реализации.

## 4. Лицензии

- Проект — **GPL-2.0-or-later**, поэтому комбинирование с LGPLv3 допустимо
  только на условиях GPLv3.
- **Статическая** линковка LGPLv3 требует возможности перелинковки (объектные
  файлы/разделяемая библиотека). Предпочтительно: отдельный процесс или
  `libwdi.dll`.
- При бандле LGPL/GPL-бинарников: текст лицензии, ссылка на исходники,
  зафиксированная версия и SHA256.
- Не линковать libwdi в `hp5400scan.exe`/`hp5400gui.exe`: сканирование не
  должно требовать admin и содержать работу с хранилищем сертификатов.

## 5. Антивирус и Secure Boot

Риск ложных срабатываний реален (не гарантирован): работа с корневым
хранилищем сертификатов + установка драйвера + неподписанный exe + UAC —
типичный эвристический паттерн. Отдельный helper снижает blast radius: при
блокировке пострадает только установщик, а сканер и GIMP-плагин продолжат
работать; fallback — Zadig вручную.

Чек-лист проверки (для варианта C):

- чистая Windows 10 и Windows 11, Secure Boot **включён**;
- Microsoft Defender + один сторонний AV: установка, повторная установка,
  откат, отсутствие quarantine;
- VirusTotal для `hp5400drv.exe`;
- проверка на системе с HVCI/Memory Integrity;
- после установки: `hp5400scan.exe --doctor` → `scanner ready`;
- откат: Диспетчер устройств → удалить устройство → обновить конфигурацию
  (как в `docs/install.md`).

## 6. План прототипа C (если вернёмся)

1. Собрать libwdi 1.5.x под x64 (VS2022 + WDK 8 components или MinGW-w64 +
   необходимые компоненты WDK); проверить, что WinUSB-файлы встроены.
2. `hp5400drv.exe`: манифест `requireAdministrator`, разбор `--check/--install`,
   VID/PID, подробный лог, коды возврата.
3. Вызов из GUI только по кнопке; `hp5400scan.exe` не трогаем.
4. Упаковка: `libwdi.dll` + лицензии + pinned SHA256; либо отдельный
   release-asset «driver helper», чтобы не раздувать основной zip.
5. Прогнать чек-лист из §5; при провале — оставить Zadig.

## 7. Решение на 2026-11-17

Пока **оставляем Zadig как есть**. Документ фиксирует варианты и факты, чтобы
не повторять исследование. При возврате к вопросу порядок: A → прототип C
(timeboxed) → B как fallback; D не рассматривать.

## 8. Ссылки

- `docs/install.md` — текущая инструкция Zadig.
- `PLAN.md` §18, B-4 — статус решения.
- libwdi: <https://github.com/pbatard/libwdi>
- wdi-simple: <https://github.com/pbatard/libwdi/blob/master/examples/wdi-simple.c>
- Wiki Install: <https://github.com/pbatard/libwdi/wiki/Install>
- Zadig: <https://zadig.akeo.ie/>

