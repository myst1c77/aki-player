"""Run the GUI suite against a disposable, two-language Matroska clip."""

from pathlib import Path
import os
import subprocess
import sys
import tempfile


def fixture(folder):
    sub = folder / "sidecar.srt"
    sub.write_text("1\n00:00:00,000 --> 00:00:04,000\nLast train\n", encoding="utf-8")
    clip = folder / "Серия 1 [24 fps].mkv"
    subprocess.run(
        [
            "ffmpeg",
            "-v",
            "error",
            "-nostdin",
            "-f",
            "lavfi",
            "-i",
            "testsrc2=s=640x360:r=24:d=7",
            "-f",
            "lavfi",
            "-i",
            "sine=frequency=440:duration=7",
            "-i",
            str(sub),
            "-map",
            "0:v",
            "-map",
            "1:a",
            "-map",
            "1:a",
            "-map",
            "2:s",
            "-metadata:s:a:0",
            "language=jpn",
            "-metadata:s:a:1",
            "language=rus",
            "-metadata:s:s:0",
            "language=rus",
            "-disposition:a:0",
            "default",
            "-disposition:a:1",
            "default",
            "-disposition:s:0",
            "default",
            "-c:v",
            "ffv1",
            "-c:a",
            "pcm_s16le",
            "-c:s",
            "srt",
            str(clip),
        ],
        check=True,
    )
    return clip, sub


def main():
    binary = Path(sys.argv[1]).resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="aki-test-") as tmp:
        folder = Path(tmp)
        media, sub = fixture(folder)
        bad = folder / "broken.mkv"
        bad.write_bytes(b"invalid matroska file")
        env = os.environ.copy()
        env.setdefault("QT_QPA_PLATFORM", "windows" if os.name == "nt" else "offscreen")
        env.update(
            QT_QUICK_BACKEND="rhi",
            QT_FORCE_STDERR_LOGGING="1",
            QT_LOGGING_TO_CONSOLE="1",
            QML_DISABLE_DISK_CACHE="1",
            AKI_TRACE="1",
            AKI_NULL_AUDIO="1",
            AKI_SUBTITLE=str(sub),
            AKI_SHOTS="",
            AKI_TEST_CONFIG=str(folder / "config"),
            AKI_EXPORT_TEST_DIR=str(folder),
            AKI_MOTION_DIR=str(folder / "empty"),
            XDG_DATA_HOME=str(folder / "data"),
            XDG_CACHE_HOME=str(folder / "cache"),
            XDG_CONFIG_HOME=str(folder / "config"),
        )

        failures = []

        def run(case, lang="en", fps=60, scale=0):
            print(f"Testing {case} ({lang}, {fps} fps, {scale}p)", flush=True)
            result = subprocess.run(
                [str(binary), "--lang", lang],
                env=dict(
                    env,
                    AKI_CASE=case,
                    AKI_INPUT=str(bad if case == "invalid" else media),
                    AKI_FPS=str(fps),
                    AKI_HEIGHT=str(scale),
                    AKI_ENGINE_TEST="auto",
                ),
                cwd=folder,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                timeout=75,
                text=True,
                errors="replace",
            )
            log = result.stdout
            errors = [
                "ReferenceError:",
                "TypeError:",
                "Cannot assign",
                "Binding loop",
                "Unsupported image format",
                "FAIL",
            ]
            if (
                result.returncode
                or "PASS" not in log
                or any(err in log for err in errors)
            ):
                print(f"{case} failed with status {result.returncode}\n{log}", flush=True)
                failures.append(case)
            elif case == "bench" and 'effective "blend"' not in log:
                print(log, flush=True)
                failures.append(case)

        run("invalid")
        run("open")
        run("home")
        run("resume", "ru", 120, 2160)
        run("manual", "ru")
        run("bench", "en", 48)
        run("scrub")
        run("idle")
        run("controls", "en", 60, 1440)
        run("multi", "ru", 60, 1440)
        run("clip", "ru", 0)
        run("exportcancel", "en", 0)
        if failures:
            raise RuntimeError("Failed scenarios: " + ", ".join(failures))
        print("All checks passed.")


if __name__ == "__main__":
    main()
