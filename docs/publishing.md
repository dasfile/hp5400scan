<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Публикация на GitHub

## 1. Репозиторий

Создать репозиторий на GitHub один раз: **New repository → Public**, без
готовых README, .gitignore и лицензии — они уже есть в проекте.
В поле лицензии выбрать **GNU General Public License v2.0**.

```powershell
git branch -M main
git add -A
git add --renormalize .
git commit -m "Initial public release: HP ScanJet 5400C/5470C/5490C on Windows x64"
git remote add origin https://github.com/<user>/hp5400scan.git
git push -u origin main
```

`<user>` — твой GitHub-логин. Аутентификация выполняется через Git Credential
Manager или Personal Access Token; учётные данные в репозитории не хранятся.

Suggested GitHub topics:

```text
scanner hp-scanjet sane winusb libusb windows twain gimp
```

## 2. Release

Собрать zip:

```powershell
.\tools\package_release.ps1 -Version 0.1.0
```

Результат:

```text
dist\hp5400scan-v0.1.0-win64.zip
```

Скрипт собирает проект в `build-release-pkg\`, складывает файлы в staging-каталог
`dist\hp5400scan-vX.Y.Z-win64\` и после успешной упаковки оставляет в `dist\`
только zip (флаг `-KeepStage` сохраняет staging и каталог сборки). Оба каталога
в `.gitignore` и в релиз не попадают.

Проверить:

- `hp5400scan.exe --smoke` из распакованного zip;
- `hp5400gui.exe`;
- `Filters → HP5400 → Scan...` в GIMP;
- содержимое zip и `SHA256SUMS.txt`.

## 3. Тег и GitHub Actions

Перед тегом убедиться, что workflow `build` на `main` зелёный: тег `v*`
запускает `release.yml`, и релиз не должен собираться из сломанного коммита.

```powershell
git tag v0.1.0
git push origin v0.1.0
```

Тег `v*` запускает `.github/workflows/release.yml`, который собирает
Windows-артефакты и прикладывает zip к Release. Текст страницы релиза берётся
из `docs/release-notes.md` (`body_path` в workflow) — правьте его перед тегом.

Если Actions недоступны — приложить `dist\hp5400scan-v0.1.0-win64.zip`
к Release вручную.

## 4. Release notes

Кратко:

- native Windows 10/11 x64;
- WinUSB + libusb, без своего kernel-драйвера;
- SANE `hp5400` backend;
- CLI + WinAPI GUI + GIMP Python-Fu;
- flatbed only, TPA/film не поддерживается;
- GIMP 2.10 x64 with Python-Fu.

## 5. Скриншоты

В `docs/images/`:

- `gui.png` — реальный скриншот GUI;
- `zadig-steps.svg` — схема шагов Zadig;
- `gimp-menu.svg` — схема меню GIMP.

Для публикации желательно заменить SVG-схемы на реальные скриншоты Zadig и
GIMP, если они есть.
