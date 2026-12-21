# Changelog

## [1.1.0](https://github.com/myst1c77/aki-player/releases/tag/v1.1.0) · 2026-12-21

### Playback controls

- The timeline stays under the pointer while you drag. After you release it, the thumb and time display hold the selected position while the next frame loads.
- Repeated arrow presses now add up, even if the previous seek is still in progress. Press **→** three times to skip 15 seconds.
- Press **Space**, click the video or use the play button to see a brief play or pause symbol. Opening settings or seeking keeps the picture clear.

### Управление воспроизведением

- При перетаскивании ползунок следует за мышью. Когда отпускаешь его, ползунок и счётчик времени остаются на выбранной отметке, пока загружается кадр.
- Быстрые нажатия стрелок суммируются, даже если предыдущая перемотка ещё не закончилась. Три нажатия **→** перемотают видео на 15 секунд вперёд.
- При нажатии **Пробела**, щелчке по видео или кнопке на панели в центре ненадолго появляется значок паузы или воспроизведения. Перемотка и открытие настроек проходят без анимации.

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
