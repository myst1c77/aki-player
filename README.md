# Aki Player

[Русский](README.ru.md) · [All downloads](https://github.com/myst1c77/aki-player/releases/tag/v1.2.0) · [Build for Windows](docs/windows.md) · [Build on Linux](docs/build.md)

Watch local movies, cut scenes and save enhanced copies on Windows and Linux. Aki works offline and leaves your original files intact.

**[Download for Windows x64](https://github.com/myst1c77/aki-player/releases/download/v1.2.0/Aki-Player-1.2.0-Windows-x64-Setup.exe)** · [Portable ZIP](https://github.com/myst1c77/aki-player/releases/download/v1.2.0/Aki-Player-1.2.0-Windows-x64-Portable.zip) · [Quick start](packaging/windows/guide.en.txt)

For Windows 10 version 1809 or later and Windows 11 on x64. Setup adds Aki to the Start menu and Open with. It keeps your current default player. Use **RU** or **EN** on the home screen to switch languages. For the portable edition, extract the whole folder and run `AkiPlayer.exe`. Setup and the player are unsigned. SHA-256 checksums are included with the release.

![Aki Player](docs/images/home-en.png)

### Cut a scene

1. Drop a movie into Aki and choose **Clip** or press **C** during playback.
2. Set the start and end with **[** and **]**. Use comma and period to step through frames, or click a time to enter a value such as `01:12.500`.
3. Preview the range, then select **Save clip**. Choose MP4 with AAC for sharing or MOV with ProRes 422 and PCM for editing. Allow more space for MOV.

| Mark the range | Choose quality and destination |
| --- | --- |
| ![Clip controls in Aki for Windows](docs/images/clip-en.png) | ![Export options](docs/images/export-en.png) |

### Save an enhanced copy

Choose **Export** or press **Ctrl+E**. Try **Film** at the original frame rate for live action, or **Anime4K** for animation. Select resolution, soundtrack and destination. For a full movie, MKV keeps compatible embedded audio and subtitle tracks. External subtitles stay separate. HDR inputs are converted to SDR during export.

**Ctrl+J** opens recent exports. Play a copy or reveal it in its folder. Upscaling and sharpening cannot recover detail lost in the original.

H.264 export tries NVIDIA NVENC, Intel Quick Sync and AMD AMF before falling back to CPU encoding. ProRes uses the CPU. For basic video drivers, run **Aki Player (CPU)** in the Start menu or `AkiPlayer.exe --software`. In software mode upscaling is available on export. Anime4K export uses Vulkan when available and falls back to Lanczos with sharpening.

### Try it on a slow camera pan

Start with **60 fps · 1440p · Auto**. Press **F1** to see the source, **F2** for upscaling alone, **F3** for frame interpolation alone, or **F4** for both. The player returns to the same point after switching. On held drawings or fast cuts you may prefer the original cadence.

| Before playback | During playback |
| --- | --- |
| ![Playback options with the optional NVIDIA module enabled](docs/images/options-en.png) | ![Autumn Lake playing at 60 fps with 1440p processing](docs/images/playback.png) |

### Install on Linux

**Fedora 45 · x86-64** — Download the RPM from [Releases](https://github.com/myst1c77/aki-player/releases/latest). Open a terminal in the download directory and run

```sh
sudo dnf install ./aki-player-1.2.0-1.fc45.x86_64.rpm
aki-player
```

For the earlier Fedora 44 RPM and the original playback demo see [release 1.1.0](https://github.com/myst1c77/aki-player/releases/tag/v1.1.0).

**Other Linux distributions** — Follow the [build guide](docs/build.md) for a local build and a user-only installation. The core needs Qt 6.6+, libmpv 0.38+, FFmpeg and a working OpenGL driver. The launcher leaves existing file associations alone.

### Pick a profile

| Control | Options |
| --- | --- |
| Frame rate | Source, 48, 60 or 120 fps. A higher source rate is preserved. |
| Anime4K | Off, 1440p or 4K. The image is processed at the selected target and fitted to the window. |
| Blend | The included FFmpeg backend blends adjacent frames. Fast motion can show double edges. |
| RIFE (Linux) | Optional RIFE v4.25 Lite motion estimation with TensorRT RTX and full-resolution CUDA warping. |
| Fast (Linux) | Optional NVIDIA Optical Flow with bidirectional motion estimation. |
| Auto | Chooses a method based on installed modules and your playback target. |

The **standard package** offers Auto and Blend. With [the optional NVIDIA module](docs/nvidia.md), Auto selects RIFE for 48/60 fps on typical 1080p sources, or Optical Flow for 120 fps and sources wider than 2400 pixels. If only Optical Flow is installed, Auto uses it for all three rates. The screenshot above includes both optional methods.

4K describes the processing resolution for a 16∶9 picture. It does not change your display mode. To see all 120 updates per second you need a display running at 120 Hz or higher. Press **I** to inspect the active method, render rate, dropped frames and A/V sync. Actual performance depends on the source, display, driver and GPU.

### Watching a series

- **Remember these settings** preselects the same profile next time. Turn on **Start playback immediately** to skip the prompt. **Ctrl+Shift+O** forces it back for one file.
- **S** opens settings during playback. You can apply a profile to this episode or save it for the rest of the season.
- **A** opens the audio track menu. **V** lists subtitle tracks. You can also drop a subtitle file onto a playing video.
- The title bar inside the player, transport controls and pointer fade after 2.5 seconds of inactivity, even when paused. Move the pointer to bring them back.

![Playback with controls hidden](docs/images/clean.png)

| Key | Action |
| --- | --- |
| C / [ / ] | Clip controls / mark start / mark end |
| Ctrl+E / Ctrl+J | Export / saved videos |
| Ctrl+O / Ctrl+Shift+O | Open file / always show profile |
| Space / F / Esc | Play or pause / full screen / go back |
| ← → / ↑ ↓ / M | Seek five seconds / adjust volume / mute |
| A / V / S / I | Audio / subtitles / settings / statistics |
| F1 / F2 / F3 / F4 | Source / upscale / interpolate / both |
| F5 / Ctrl+/ | Cycle frame rates / shortcut help |

The interface follows your system language and supports English and Russian. Use `aki-player --lang ru` or `aki-player --lang en` to override it. The player uses its own profile in `~/.config/aki-player/player.ini` and does not load your mpv configuration.

### Project

[Build and tests](docs/build.md) · [GPU setup](docs/nvidia.md) · [Contributing](CONTRIBUTING.md) · [Release notes](CHANGELOG.md)

Aki Player is licensed under [GPL-3.0-only](LICENSE). See [third-party notices](THIRD_PARTY.md) for Anime4K, Lucide, NVIDIA headers and external dependencies. The release includes the player and shaders. No episodes, pretrained weights or proprietary GPU runtimes are bundled.
