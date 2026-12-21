# Changelog

## Unreleased

- The timeline holds the selected time during a seek. Repeated arrow presses build on the latest request.
- A brief play or pause symbol appears in the center of the video after a manual toggle.

При перемотке ползунок остаётся на выбранной отметке. Быстрые нажатия стрелок суммируются. При ручной паузе и продолжении просмотра в центре видео ненадолго появляется значок.

## 1.0.0

First public Linux release.

- Local playback through Qt Quick and libmpv with drag and drop, file previews and saved profiles.
- Anime4K processing at 1440p or 4K. Original, 48, 60 and 120 fps modes.
- FFmpeg frame blending in the standard build. Separate local setup for NVIDIA Optical Flow and RIFE.
- Audio tracks, embedded and external subtitles, chapters and live playback statistics.
- Controls and pointer hide after 2.5 seconds of inactivity during playback and pause.
- English and Russian interfaces, Linux build guides, automated GUI checks and Fedora packaging.

### Первый выпуск для Linux

Плеер открывает локальные файлы, сохраняет профиль и позволяет менять режим во время просмотра. В базовую сборку входят Anime4K и смешивание кадров через FFmpeg. Модуль NVIDIA с Optical Flow и RIFE собирается отдельно. Управление скрывается через 2,5 секунды, в том числе на паузе. Доступны русский и английский интерфейсы.
