# NVIDIA motion interpolation

[Home](../README.md) · [Русский](nvidia.ru.md)

The base player and its FFmpeg Blend mode run without NVIDIA libraries. This optional module adds hardware Optical Flow and RIFE. It is built locally for the active system. The first tested setup was Fedora 44 x86-64, a GeForce RTX 4070 SUPER, driver 620.85.02, CPython 3.14 and VapourSynth R72. Other hardware and Python versions may need changes.

## Install

You need a working NVIDIA driver providing `libcuda.so.1` and `libnvidia-opticalflow.so.1`, libmpv built with VapourSynth, and matching VapourSynth bindings for the system Python. The commands below assume the player is already installed. Review [the script](../tools/setup-nvidia.sh) and the [dependency terms](../THIRD_PARTY.md) before running it. Run the script as your regular user.


```sh
sudo dnf install gcc-c++ pkgconf-pkg-config vapoursynth-devel python3-vapoursynth \
  python3-pip curl 7zip
git clone --branch v1.0.0 --depth 1 https://github.com/myst1c77/aki-player.git aki-gpu
cd aki-gpu
./tools/setup-nvidia.sh
```

If you have the source tree already, run the last command from its root. For Optical Flow only, run `./tools/setup-nvidia.sh --flow-only` instead. Pick one variant. Restart Aki Player and check the interpolation row. Press **I** while watching to see the active backend.

The installer fetches binary wheels from PyPI, compiles the VapourSynth filter and CUDA kernels, and runs a motion test at 48, 60 and 120 fps. Full setup additionally fetches the pinned RIFE v4.25 Lite archive, checks the archive and model hashes and builds a local TensorRT RTX engine. Playback needs no model download. Allow several seconds for the first RIFE start.

## Isolation and recovery

The default destination is `~/.local/share/aki-player-linux/nvidia`, relative to `XDG_DATA_HOME` if set. The installer refuses to overwrite an existing folder. To test another build, set `AKI_MOTION_DIR` to a new absolute directory for both setup and playback. Only load plugins you trust.

To disable acceleration for one launch, run `AKI_MOTION_DIR=off aki-player`. To switch back permanently, close the player and rename the module directory. If a Python or driver update breaks the plugin, keep that directory as a backup and run setup again.

## What the backend does

RIFE estimates motion and blending weights at 1024 × 640 using a half-precision TensorRT RTX engine. CUDA warps the original YUV planes at source resolution. The fast backend estimates forward and backward motion vectors using NVIDIA Optical Flow. The filter keeps identical frames and avoids interpolation across detected cuts. Detection can miss a cut or treat a flash as a cut. Anime4K runs after interpolation.

The **Auto** profile can switch from RIFE to Optical Flow if playback falls behind. Blend uses linear interpolation without motion estimation and can produce ghosting. The displayed FPS is a render counter, not a physical measurement of the monitor.
