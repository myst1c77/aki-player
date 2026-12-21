# Invoked by the player's libmpv instance, never by global mpv settings.
import os
from fractions import Fraction
import vapoursynth as vs

folder = os.environ["AKI_ENGINE"]
vs.core.num_threads = 3
vs.core.max_cache_size = 192
vs.core.std.LoadPlugin(path=os.path.join(folder, "motion.so"))
data = user_data.decode() if isinstance(user_data, bytes) else str(user_data)
fps, mode, probed = data.split("-")
target = int(fps)
rate = float(container_fps or probed or 0)
if not (1 <= rate <= 500):
    rate = float(probed or 0)
if not (1 <= rate <= 500):
    raise ValueError("Unknown input frame rate")
src_rate = Fraction(str(rate)).limit_denominator(10000)
for num in (12000, 15000, 24000, 30000, 48000, 60000, 120000):
    if abs(rate - num / 1001) < 0.0006:
        src_rate = Fraction(num, 1001)
        break
if rate >= target - 0.01:
    video_in.set_output()
else:
    src = video_in
    fmt = src.format
    if (
        fmt.color_family != vs.YUV
        or fmt.subsampling_w != 1
        or fmt.subsampling_h != 1
        or fmt.sample_type != vs.INTEGER
    ):
        kwargs = {"matrix_s": "709"} if fmt.color_family == vs.RGB else {}
        src = vs.core.resize.Bicubic(
            src,
            width=(src.width + 1) & ~1,
            height=(src.height + 1) & ~1,
            format=vs.YUV420P10 if fmt.bits_per_sample > 8 else vs.YUV420P8,
            **kwargs,
        )
    # Set only nominal rate. Preserve input _Duration* frame props, including VFR.
    if mode == "rife":
        import aki_net

        aki_net.enable()
    vs.core.aki.Motion(
        src,
        fps=target,
        neural=int(mode == "rife"),
        snum=src_rate.numerator,
        sden=src_rate.denominator,
        ptx=os.path.join(folder, "kernels.ptx"),
    ).set_output()
