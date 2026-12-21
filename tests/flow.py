"""Check the location of a translating rectangle in synthesized frames."""

import os
from pathlib import Path

import numpy as np
import vapoursynth as vs

root = Path(os.environ["AKI_MOTION_DIR"])
core = vs.core
core.num_threads = 3
core.std.LoadPlugin(path=str(root / "motion.so"))


def draw(n, f):
    result = f.copy()
    luma = np.asarray(result[0])
    x = 300 + 10 * n
    luma[370:690, x : x + 240] = 200
    luma[410:550, x + 40 : x + 90] = 90
    return result


blank = core.std.BlankClip(
    width=1920,
    height=1080,
    format=vs.YUV420P8,
    length=20,
    color=[16, 128, 128],
    fpsnum=24,
    fpsden=1,
)
src = core.std.ModifyFrame(blank, clips=[blank], selector=draw)
for neural in (False, True):
    if neural:
        if not (root / "rife.engine").is_file():
            break
        import aki_net

        aki_net.enable()

    for fps in (48, 60, 120):
        clip = core.aki.Motion(
            src, fps=fps, neural=int(neural), ptx=str(root / "kernels.ptx")
        )
        for n in range(10):
            frame = clip.get_frame(n)
            edge = np.flatnonzero(np.asarray(frame[0])[600] > 110)
            expected = 300 + 10 * n * 24 / fps
            duration = frame.props._DurationNum / frame.props._DurationDen
            if (
                len(edge) == 0
                or abs(edge[0] - expected) > 3
                or abs(duration - 1 / fps) > 1e-8
            ):
                raise RuntimeError(
                    f"Failed interpolation check at {fps} fps, frame {n}"
                )
        print("RIFE" if neural else "Optical Flow", fps, "fps OK")
