# Contributing to Aki Player

[Build locally](docs/build.md) · [Сборка на русском](docs/build.ru.md)

Issues and pull requests in English or Russian are welcome.

## Report a playback problem

1. Note the Aki Player version, Windows version or Linux distribution and desktop session (X11 or Wayland), GPU, driver and display refresh rate.
2. Describe the source resolution, codec and frame rate. Press **I** to see the selected backend and dropped frames.
3. Compare **F1** and **F4** at the same moment. If only one method causes the problem, mention which one.
4. Redact personal paths and titles from logs. A reproducible synthetic clip is preferable to a copyrighted episode.

## Work on the code

- `app/` owns libmpv, the OpenGL render surface and the session idle request.
- `qml/` contains the home screen, profile selector and playback controls.
- `engine/` contains the optional motion filter and CUDA kernels. Keep the CPU-only build usable.
- `tests/` includes the GUI suite, real FFmpeg exports and an independent GPU interpolation test. See [Windows builds](docs/windows.md) to run tests on Windows.
- `i18n/aki_ru.ts` translates the English interface. Use `qsTr` in QML and `tr` in C++. Update the catalog with Qt 6 `lupdate app qml -locations none -no-obsolete -ts i18n/aki_ru.ts`.

Keep a change focused, run CTest and check both languages. Include the steps to reproduce any bug you fix. Do not commit generated models, system libraries, build directories or personal media. Contributions are licensed under GPL-3.0-only.

## По-русски

В описании ошибки укажи дистрибутив, X11 или Wayland, видеокарту, драйвер, частоту монитора и параметры исходника. Сравни F1 и F4 на одном фрагменте. Нажми I и запиши активный метод и число пропусков. Убери личные пути и названия из журнала.

Для изменения интерфейса проверь английскую и русскую версии. Перед отправкой запусти CTest по [инструкции](docs/build.ru.md). Веса, библиотеки, результаты сборки и личное видео в репозиторий не добавляй.
