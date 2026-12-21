#!/usr/bin/env bash
# Build the optional motion plugin for this machine. Never run this with sudo.
set -euo pipefail
umask 022
cd "$(dirname "$0")/.."
dest=${AKI_MOTION_DIR:-"${XDG_DATA_HOME:-$HOME/.local/share}/aki-player-linux/nvidia"}
case "${1:-}" in
    --flow-only) neural=0 ;;
    "") neural=1 ;;
    *) echo "Usage: tools/setup-nvidia.sh [--flow-only]" >&2; exit 2 ;;
esac
if [[ $dest != /* || $dest == *:* || -e "$dest" || -L "$dest" ]]; then
    echo "Choose a new absolute AKI_MOTION_DIR without ':' (current: $dest)." >&2
    exit 2
fi
if [[ $(uname -sm) != "Linux x86_64" ]]; then
    echo "The optional CUDA module requires x86-64 Linux." >&2
    exit 1
fi
command -v g++ >/dev/null
pkg-config --exists vapoursynth || { echo "Install the VapourSynth development package." >&2; exit 1; }
python3 -c 'import vapoursynth, ctypes; ctypes.CDLL("libcuda.so.1"); ctypes.CDLL("libnvidia-opticalflow.so.1")'
if (( neural )); then
    command -v 7z >/dev/null
    command -v curl >/dev/null
fi
mkdir -p "$(dirname "$dest")"
tmp=$(mktemp -d "$(dirname "$dest")/.aki-build.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
out="$tmp/module"
mkdir -p "$out/libs"
export PYTHONDONTWRITEBYTECODE=1
pip=(python3 -m pip --disable-pip-version-check install --only-binary=:all: --no-compile)
"${pip[@]}" --target "$tmp/build" --no-deps nvidia-cuda-runtime-cu12==12.9.79 nvidia-cuda-nvrtc-cu12==12.9.86
read -r -a vsflags <<<"$(pkg-config --cflags vapoursynth)"
g++ -std=c++20 -O3 -Wall -fPIC -shared "${vsflags[@]}" -Iengine/include \
    -I"$tmp/build/nvidia/cuda_runtime/include" engine/motion.cpp -o "$out/motion.so" \
    -l:libcuda.so.1 -l:libnvidia-opticalflow.so.1
cp engine/kernels.cu "$tmp/"
python3 tools/compile_ptx.py "$tmp/build/nvidia/cuda_nvrtc/lib/libnvrtc.so.12" "$tmp/kernels.cu"
cp "$tmp/kernels.ptx" engine/motion.vpy engine/aki_net.py "$out/"
build_deps=('numpy>=2,<3')
if (( neural )); then build_deps+=('onnx==1.24.0'); fi
"${pip[@]}" --target "$tmp/python" "${build_deps[@]}"
if (( neural )); then
    "${pip[@]}" --target "$out/libs" --no-deps \
        tensorrt-rtx-cu13-bindings==1.8.2.18 tensorrt-rtx-cu13-libs==1.8.2.18
    curl -fsSL --proto '=https' --proto-redir '=https' --retry 2 \
        'https://github.com/AmusementClub/vs-mlrt/releases/download/external-models/rife_v4.25_lite.7z' \
        -o "$tmp/rife.7z"
    (cd "$tmp"
     echo '7d53e29fff5e67345b19f4ce97dfd1e34b490eedc752df2236904fda1a13842c  rife.7z' | sha256sum -c -
     7z x -bd -y rife.7z rife/rife_v4.25_lite.onnx >/dev/null
     echo '026605086bd5782581cb3d846e16eec326d368af109f78cf8113883bff2e9e66  rife/rife_v4.25_lite.onnx' | sha256sum -c -)
    PYTHONPATH="$out/libs:$tmp/python" python3 tools/build_net.py \
        "$tmp/rife/rife_v4.25_lite.onnx" 1024 640 "$out/rife.engine"
fi
PYTHONPATH="$out:$out/libs:$tmp/python:${PYTHONPATH:-}" AKI_MOTION_DIR="$out" python3 tests/flow.py
mv -T -- "$out" "$dest"
echo "Installed to $dest. Restart Aki Player to select the new methods."
