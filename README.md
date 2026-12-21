# Aki Player

[Русский](README.ru.md) · [Watch the demo](https://github.com/myst1c77/aki-player/releases/download/v1.1.0/Aki-Player-demo-en.mp4) · [Download for Fedora](https://github.com/myst1c77/aki-player/releases/latest) · [Build on Linux](docs/build.md) · [NVIDIA setup](docs/nvidia.md)

A Linux video player for watching anime with real-time Anime4K upscaling and optional frame interpolation. Drop in a local episode, choose a profile, and press **Play**. The video file stays untouched.

**[New in 1.1](https://github.com/myst1c77/aki-player/releases/tag/v1.1.0)** · The timeline stays where you drop it. Press **Space** or click the video to see the new play and pause animations.

![Aki Player on Linux showing the open-file screen at sunset](docs/images/home-en.png)

### Try it on a slow camera pan

Start with **60 fps · 1440p · Auto**. Press **F1** to see the source, **F2** for upscaling alone, **F3** for frame interpolation alone, or **F4** for both. The player returns to the same point after switching. On held drawings or fast cuts you may prefer the original cadence.

| Before playback | During playback |
| --- | --- |
| ![Playback options with the optional NVIDIA module enabled](docs/images/options-en.png) | ![Autumn Lake playing at 60 fps with 1440p processing](docs/images/playback.png) |

### Install

**Fedora 44 · x86-64** — Download the RPM from [Releases](https://github.com/myst1c77/aki-player/releases/latest). Open a terminal in the download directory and run

```sh
sudo dnf install ./aki-player-1.1.0-1.fc44.x86_64.rpm
aki-player
```

**Other Linux distributions** — Follow the [build guide](docs/build.md) for a local build and a user-only installation. The core needs Qt 6.6+, libmpv 0.38+, FFmpeg and a working OpenGL driver. The launcher leaves existing file associations alone.

### Pick a profile

| Control | Options |
| --- | --- |
| Frame rate | Source, 48, 60 or 120 fps. A higher source rate is preserved. |
| Anime4K | Off, 1440p or 4K. The image is processed at the selected target and fitted to the window. |
| Blend | The included FFmpeg backend blends adjacent frames. Fast motion can show double edges. |
| RIFE | Optional RIFE v4.25 Lite motion estimation with TensorRT RTX and full-resolution CUDA warping. |
| Fast | Optional NVIDIA Optical Flow with bidirectional motion estimation. |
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
