# Building Aki Player on Linux

[Home](../README.md) · [Русский](build.ru.md)

The core builds offline once dependencies are installed. Use C++20, CMake 3.22+, Qt 6.6+ with Qt Quick, Linguist and the SVG image plugin, and libmpv 0.38+ (client API 2.3+). Both `ffmpeg` and `ffprobe` must be on PATH. The GPU module is optional.

## Fedora 44


```sh
sudo dnf install gcc-c++ cmake ninja-build pkgconf-pkg-config \
  qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qttools-devel qt6-linguist \
  qt6-qtsvg mpv-devel /usr/bin/ffmpeg /usr/bin/ffprobe git python3
```

The RPM on the [release page](https://github.com/myst1c77/aki-player/releases/latest) already contains the compiled player. It uses system codecs. Your FFmpeg and libmpv packages determine which formats are playable.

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

## Run from the build directory


```sh
git clone https://github.com/myst1c77/aki-player.git
cd aki-player
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DAKI_TESTS=ON
cmake --build build --parallel 4
./build/bin/aki-player
```

The executable finds its assets relative to the `bin` directory. Keep `share/aki-player-linux` beside `bin` when moving a build. Start a file directly with `./build/bin/aki-player --lang en "/path/to/episode.mkv"`.

## Test and install for one user


```sh
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$HOME/.local"
"$HOME/.local/bin/aki-player"
```

The test suite creates temporary Matroska files with FFmpeg and uses an isolated profile. On a headless machine with Xvfb, use `QT_QPA_PLATFORM=xcb xvfb-run -a ctest --test-dir build --output-on-failure`. For a smaller build, leave out `-DAKI_TESTS=ON`.

For the application menu, put `~/.local/bin` on your desktop session’s PATH. The desktop entry has no MIME associations. For a system installation use a distribution package instead of installing over an existing package.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Missing icons or background | Install the Qt 6 SVG plug-in and check that the `share` directory moved with the executable. |
| Window fails to open | Run the executable in a terminal and check for missing QML modules. The player requires OpenGL. Check both X11 and Wayland if available. |
| Only Auto and Blend | This is the base installation. See [NVIDIA setup](nvidia.md) for additional methods. |
| Choppy playback | Press I to check drops. Try 60 fps, 1440p or F1. A slower CPU may struggle with large files. |
| No audio or subtitles | Press A or V to select a track. A separate subtitle file can be dropped on the video. |
| No prompt | Use Ctrl+Shift+O or disable **Start playback immediately** in Settings. |

For a diagnostic log use `AKI_TRACE=1 QT_FORCE_STDERR_LOGGING=1 aki-player` from a terminal. Remove usernames, media titles and local paths before posting logs. The shader and TensorRT caches live in `$XDG_CACHE_HOME/aki-player` or `~/.cache/aki-player`. The user profile is separate from the cache.
