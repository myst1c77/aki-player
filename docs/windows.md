# Aki Player for Windows x64

[Download](https://github.com/myst1c77/aki-player/releases/tag/v1.2.0) · [Инструкция на русском](../packaging/windows/guide.ru.txt) · [English guide](../packaging/windows/guide.en.txt) · [Component sources](../packaging/windows/sources.md)

The supported target is x86-64 Windows 10 version 1809 or later and Windows 11. Use the baseline x86_64 build of libmpv. No NVIDIA driver, AVX2-specific build, system codec pack or global FFmpeg installation is required for basic playback. The release includes the runtime DLLs, QML modules, FFmpeg and ffprobe. The portable ZIP uses the same user settings as the installer and makes no registry changes to file associations.

## Build a native executable

Use CMake 3.22+, Ninja, C++20, Qt 6.12.1 for MinGW x64 (including Quick, SVG, Linguist and windeployqt), Python 3.10+ and NSIS 3 with Unicode. Start in a Qt MinGW terminal with the tools on PATH. Extract dependencies separately. The paths in these PowerShell examples refer to the roots of the extracted archives.

| Dependency | Binary archive | SHA-256 |
| --- | --- | --- |
| libmpv SDK | [mpv-dev-x86_64, 20261210](https://github.com/shinchiro/mpv-winbuild-cmake/releases/download/20261210/mpv-dev-x86_64-20261210-git-afd386480c.7z) | `9f7cb0c52e4e1297aa5ab2e33fe59273b81646a8d93b9361042d8d4c875d3af5` |
| FFmpeg and ffprobe | [9.1 shared GPL build](https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/download/autobuild-2026-12-27-12-42/ffmpeg-n9.1-63-g97bfcd7fe3-win64-gpl-shared-9.1.zip) | `8739de8a099a29437e8acee65405875d01a0d5f7293790d735b01c4b028c550b` |
| Vulkan loader | [MSYS2 UCRT64 1.4.370](https://repo.msys2.org/mingw/ucrt64/mingw-w64-ucrt-x86_64-vulkan-loader-1~1.4.370.0-1-any.pkg.tar.zst) | `da83d84bfc81bc2399eb5e0b7f3db3a83a713f6cd079738dd2e2c3d14a771393` |

```powershell
$mpv = 'C:\deps\mpv'
$ff = 'C:\deps\ffmpeg-n9.1-63-g97bfcd7fe3-win64-gpl-shared-9.1'
$vk = 'C:\deps\vulkan\ucrt64'
$fonts = 'C:\deps\Inter'
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DAKI_MPV_DIR=$mpv" -DAKI_TESTS=ON
cmake --build build --parallel 4
$bin = (Resolve-Path .\build\bin).Path
windeployqt --release --no-translations --no-opengl-sw --compiler-runtime --qmldir .\qml "$bin\AkiPlayer.exe"
Copy-Item "$mpv\libmpv-2.dll","$vk\bin\vulkan-1.dll" $bin
New-Item -ItemType Directory -Force "$bin\tools","$bin\data\fonts"
Copy-Item "$ff\bin\*.dll","$ff\bin\ffmpeg.exe","$ff\bin\ffprobe.exe","$vk\bin\vulkan-1.dll" "$bin\tools"
Copy-Item "$fonts\Inter-Regular.ttf","$fonts\Inter-Medium.ttf","$fonts\Inter-SemiBold.ttf","$fonts\Inter-Bold.ttf" "$bin\data\fonts"
Copy-Item (Join-Path (Split-Path (Get-Command qmake.exe).Source) Qt6Test.dll) $bin
$env:PATH = "$bin\tools;$env:PATH"
ctest --test-dir build --output-on-failure
```

The libmpv SDK directory must contain `include/mpv/client.h`, `libmpv.dll.a` and `libmpv-2.dll`. The loader is needed by the supplied binaries even on a system without a Vulkan driver. Obtain static TrueType faces from [Inter](https://github.com/rsms/inter/releases/tag/v4.1). The GUI test takes control of its own window, so keep the desktop session active while it runs. The export tests generate video, audio and subtitles in a private temporary directory.

For cross-compilation set CMAKE_SYSTEM_NAME to Windows in a MinGW-w64 toolchain file. Set QT_HOST_PATH to a matching native Qt installation, point CMAKE_PREFIX_PATH at the Windows Qt tree and provide the host Linguist tools. Use the MinGW runtime libraries matching the compiler that linked Aki. This release uses Fedora 45 MinGW GCC 16.2.1, dynamically linked libgcc, libstdc++ and winpthreads, plus the official Qt MinGW binaries. Run deployment with the Windows windeployqt program and keep the output directory free of unrelated applications.

## Package the release

Prepare a notices directory containing the original FFmpeg license as `FFmpeg.txt`, mpv Copyright as `mpv.txt`, Inter OFL as `Inter.txt`, the Vulkan loader license as `Vulkan.txt`, and the Qt license texts and SPDX notices under `Qt/`, including `LGPL-3.0-only.txt`. Add the GCC runtime licenses and exception under `mingw64-gcc/` and the winpthreads notice under `mingw64-winpthreads/`. See [the complete source list](../packaging/windows/sources.md).

```powershell
python packaging/windows/package.py build/bin C:\deps\notices dist
```

The package script builds Setup and a portable ZIP from one staging folder. It excludes the test executables and generates a file-by-file uninstall manifest. Use `--zip-only` for the portable build alone. Use `--quick-test` to make a local installer test with faster compression.

## Behavior to check before release

1. Install in a disposable Windows user profile. Check Open with for MP4 and MKV, verify that the default app did not change, and test a path containing spaces, Cyrillic and an ampersand.
2. Launch from Explorer, drop a second file, switch audio, step frames, preview a range and export it. Compare the resulting frame count, duration and audio with ffprobe. Reopen it from Saved videos.
3. Run the same tests without a GPU using `AkiPlayer.exe --software`. Check cancellation and an existing destination file. Uninstall, confirm exports are still present and try a fresh portable extraction.
4. Verify the downloadable archives and publish checksums with the matching sources. Never package personal settings, test files or GPU driver binaries.

The optional Linux RIFE and Optical Flow module is Linux-only. Windows uses frame blending for 48/60/120 fps. Playback can use OpenGL and D3D11 video decoding. H.264 export probes NVENC, QSV and AMF by encoding two frames before it selects an encoder. If the driver cannot encode the requested video, Aki retries on the CPU. The exported video is checked with ffprobe before it appears at the destination.
