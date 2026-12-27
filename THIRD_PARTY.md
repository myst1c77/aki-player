# Components and licenses

Aki Player’s own source is distributed under [GNU GPL version 3 only](LICENSE). Third-party files retain their original terms. Linux builds use system libraries. The [Windows component list and corresponding sources](packaging/windows/sources.md) cover the separately packaged DLLs, tools and fonts. The RPM contains no CUDA binaries, Python wheels, model weights or TensorRT engines.

## Files in this tree

| Component | Files | Notice |
| --- | --- | --- |
| [Anime4K v4.0.1](https://github.com/bloc97/Anime4K/releases/tag/v4.0.1) | `assets/shaders/profile-*.glsl` | [MIT, bloc97](LICENSES/Anime4K.txt) |
| [Lucide](https://github.com/lucide-icons/lucide) 1.94.0, including Feather-derived icons | `assets/icons/*.svg` | [ISC and MIT](LICENSES/Lucide.txt) |
| [NVIDIA Optical Flow SDK](https://github.com/NVIDIA/NVIDIAOpticalFlowSDK) | `engine/include/nvOpticalFlow*.h` | [NVIDIA three-clause notice](LICENSES/NVIDIA-OpticalFlow.txt) |

The S, M and L shader profiles combine Clamp Highlights, Restore CNN and Upscale CNN x2 from the corresponding Anime4K release. Each shader retains its license header. The Aki emblem and coastal illustration are in `assets/aki.svg` and `assets/coast.svg`.

## External dependencies

- [Qt 6](https://www.qt.io/licensing/open-source-lgpl-obligations), [libmpv](https://github.com/mpv-player/mpv/blob/master/Copyright) and [FFmpeg](https://ffmpeg.org/legal.html) come from the host distribution. Features and licensing depend on the package builds.
- The optional module uses [VapourSynth](https://github.com/vapoursynth/vapoursynth), the NVIDIA driver, [CUDA](https://docs.nvidia.com/cuda/eula/index.html) and, for neural interpolation, [TensorRT RTX](https://developer.nvidia.com/tensorrt-rtx). Review the terms included with each package before installation or redistribution.
- The optional model comes from [vs-mlrt external models](https://github.com/AmusementClub/vs-mlrt/releases/tag/external-models) and [Practical-RIFE](https://github.com/hzwer/Practical-RIFE). The installer verifies the SHA-256 digests of the upstream archive and ONNX file. The license of this player does not grant rights to the external weights.
- The motion build uses [NumPy](https://numpy.org/doc/stable/license.html) and [ONNX](https://github.com/onnx/onnx/blob/main/LICENSE). They are build dependencies only.
