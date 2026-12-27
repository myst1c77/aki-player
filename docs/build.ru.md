# Сборка Aki Player на Linux

[Главная](../README.ru.md) · [English](build.md)

После установки зависимостей базовая версия собирается без интернета. Потребуются C++20, CMake 3.22+, Qt 6.6+ с Qt Quick, Linguist и модулем SVG, а также libmpv 0.38+ с клиентским API 2.3 или новее. Команды `ffmpeg` и `ffprobe` должны быть в PATH. Модуль NVIDIA подключается по желанию.

## Fedora 45


```sh
sudo dnf install gcc-c++ cmake ninja-build pkgconf-pkg-config \
  qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qttools-devel qt6-linguist \
  qt6-qtsvg mpv-devel /usr/bin/ffmpeg /usr/bin/ffprobe git python3
```

Если нужен готовый плеер, установи RPM со страницы [релизов](https://github.com/myst1c77/aki-player/releases/latest). Плеер использует системные кодеки. Поддержка форматов зависит от сборок FFmpeg и libmpv в системе.

## Debian 13


```sh
sudo apt update
sudo apt install git g++ cmake ninja-build pkg-config python3 ffmpeg libmpv-dev \
  qt6-base-dev qt6-declarative-dev qt6-tools-dev qt6-l10n-tools qt6-svg-plugins \
  qt6-wayland libxcb-cursor0 qml6-module-qtquick qml6-module-qtquick-controls \
  qml6-module-qtcore qml6-module-qt-labs-folderlistmodel qml6-module-qtquick-shapes \
  qml6-module-qtquick-dialogs qml6-module-qtquick-layouts qml6-module-qtquick-templates \
  qml6-module-qtquick-window qml6-module-qtqml-workerscript qml6-module-qtqml-models
```

## Запуск из каталога сборки


```sh
git clone https://github.com/myst1c77/aki-player.git
cd aki-player
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DAKI_TESTS=ON
cmake --build build --parallel 4
./build/bin/aki-player
```

При переносе сборки оставь папку `share/aki-player-linux` рядом с `bin`. Для запуска с конкретным видео и русским интерфейсом выполни `./build/bin/aki-player --lang ru "/путь/к/серии.mkv"`.

## Проверка и установка для одного пользователя


```sh
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$HOME/.local"
"$HOME/.local/bin/aki-player"
```

Тесты создают временные файлы Matroska через FFmpeg и изолированный профиль. Для машины без монитора с установленным Xvfb подойдёт команда `QT_QPA_PLATFORM=xcb xvfb-run -a ctest --test-dir build --output-on-failure`. Для сборки без тестов убери `-DAKI_TESTS=ON`.

Чтобы запускать плеер из меню, добавь `~/.local/bin` в PATH графического сеанса. Ярлык не назначает плеер для открытия видео по умолчанию. Для системной установки лучше использовать пакет дистрибутива.

## Если что-то пошло не так

| Проблема | Что проверить |
| --- | --- |
| Пропали значки или фон | Проверь модуль SVG для Qt 6 и расположение папки `share` относительно программы. |
| Окно не появляется | Запусти плеер из терминала и посмотри, каких модулей QML не хватает. Нужен рабочий OpenGL. По возможности проверь X11 и Wayland. |
| Есть только «Авто» и «Смешивание» | Это базовый комплект. Дополнительные режимы описаны в [инструкции для NVIDIA](nvidia.ru.md). |
| Пропуски кадров | Нажми I, проверь статистику. Попробуй 60 FPS, 1440p или F1. Декодирование тяжёлых файлов требует достаточно быстрого процессора. |
| Нет озвучки или субтитров | Нажми A или V для выбора дорожки. Файл субтитров можно перетащить в окно. |
| Профиль больше не спрашивают | Нажми Ctrl+Shift+O или отключи «Сразу начинать просмотр» в настройках. |

Для подробного журнала запусти `AKI_TRACE=1 QT_FORCE_STDERR_LOGGING=1 aki-player` из терминала. Перед публикацией журнала убери имена, названия файлов и личные пути. Кэш шейдеров и TensorRT хранится в `$XDG_CACHE_HOME/aki-player` или `~/.cache/aki-player`. Профиль пользователя хранится отдельно.
