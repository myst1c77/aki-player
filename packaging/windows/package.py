"""Package a clean, deployed x64 Windows build. Run with Python 3.10+ and NSIS 3."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
VER = re.search(r"project\(AkiPlayer VERSION ([\d.]+)", (ROOT / "CMakeLists.txt").read_text())[1]
NAME = f"Aki-Player-{VER}-Windows-x64"
NEEDED = [
    "AkiPlayer.exe", "data/qml/Main.qml", "data/aki_ru.qm",
    "data/assets/shaders/profile-M.glsl", "data/fonts/Inter-Regular.ttf",
    "platforms/qwindows.dll", "Qt6Gui.dll", "Qt6Core.dll", "Qt6Quick.dll",
    "imageformats/qsvg.dll", "libmpv-2.dll", "vulkan-1.dll",
    "tools/ffmpeg.exe", "tools/ffprobe.exe", "tools/vulkan-1.dll",
    "licenses/FFmpeg.txt", "licenses/mpv.txt", "licenses/Inter.txt",
    "licenses/Vulkan.txt", "licenses/Qt/LGPL-3.0-only.txt",
]


def stage(runtime, notices, target, strip):
    # Keep tests, debugging plugins and machine-specific files out of the release.
    for src in runtime.rglob("*"):
        rel = src.relative_to(runtime)
        if not src.is_file() or rel.parts[0] in ("qmltooling", "licenses"):
            continue
        if src.name.lower() in ("qt6test.dll", "opengl32sw.dll", "qt.conf"):
            continue
        if src.suffix.lower() == ".exe" and rel.as_posix() not in NEEDED:
            continue
        if rel.parts[0] not in ("data", "qml") and src.suffix.lower() not in (".dll", ".exe"):
            continue
        if src.is_symlink() or src.suffix.lower() in (".pdb", ".ini", ".log", ".qmlc", ".jsc"):
            raise ValueError(f"Unexpected runtime file {rel}")
        (target / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, target / rel)
    if strip:
        for lib in ("libstdc++-6.dll", "libgcc_s_seh-1.dll", "libwinpthread-1.dll"):
            subprocess.run([strip, "--strip-unneeded", target / lib], check=True)
    (target / "qt.conf").write_text("[Paths]\nPrefix=.\nQmlImports=qml\nPlugins=.\n", encoding="ascii")
    dest = target / "licenses"
    shutil.copytree(notices, dest)
    shutil.copytree(ROOT / "LICENSES", dest / "assets")
    shutil.copyfile(ROOT / "LICENSE", dest / "GPL-3.0.txt")
    shutil.copyfile(ROOT / "THIRD_PARTY.md", dest / "THIRD_PARTY.md")
    shutil.copyfile(HERE / "sources.md", dest / "sources.md")
    for lang in ("ru", "en"):
        text = (HERE / f"guide.{lang}.txt").read_text(encoding="utf-8")
        (target / f"Readme-{lang}.txt").write_text(text, encoding="utf-8-sig", newline="\r\n")
    for path in NEEDED:
        if not (target / path).is_file():
            raise FileNotFoundError(path)


def build(stage_dir, output, nsis, quick):
    files = sorted(f for f in stage_dir.rglob("*") if f.is_file())
    dirs = sorted((d for d in stage_dir.rglob("*") if d.is_dir()), reverse=True)
    total = sum(f.stat().st_size for f in files)
    manifest = stage_dir.parent / "uninstall.nsh"
    with manifest.open("w", encoding="utf-8-sig") as src:
        for command, paths in (("Delete", files), ("RMDir", dirs)):
            for path in paths:
                name = str(path.relative_to(stage_dir)).replace("/", "\\").replace("$", "$$")
                if any(c in name for c in '*?"\n\r'):
                    raise ValueError(name)
                src.write(f'{command} "$INSTDIR\\{name}"\n')
    setup = output / f"{NAME}-Setup.exe"
    archive = output / f"{NAME}-Portable.zip"
    opts = [f"-DVER={VER}", f"-DOUT={setup}", f"-DSTAGE={stage_dir}",
            f"-DUNLIST={manifest}", f"-DKBYTES={(total+1023)//1024}"]
    if quick:
        opts += ["-DQUICK_TEST"]
    if nsis:
        if os.name == "nt":
            opts = ["/" + o[1:] for o in opts]
        subprocess.run([nsis, *opts, "setup.nsi"], cwd=HERE, check=True)
    if not quick or not nsis:
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
            for path in files:
                z.write(path, "Aki Player/" + path.relative_to(stage_dir).as_posix())
        with zipfile.ZipFile(archive) as z:
            error = z.testzip()
            if error:
                raise RuntimeError(f"Corrupt archive member {error}")
    for path in (setup, archive):
        if path.is_file():
            with path.open("rb") as f:
                digest = hashlib.sha256()
                for block in iter(lambda: f.read(1024 * 1024), b""):
                    digest.update(block)
            print(digest.hexdigest(), path.name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("notices", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--strip", help="Optional MinGW strip executable for GCC runtime libraries")
    parser.add_argument("--makensis", default="makensis")
    parser.add_argument("--zip-only", action="store_true")
    parser.add_argument("--quick-test", action="store_true", help="Fast setup build, no ZIP")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="aki-release-") as folder:
        folder = Path(folder).resolve() / "stage"
        stage(args.runtime.resolve(), args.notices.resolve(), folder, args.strip)
        build(folder, args.output.resolve(), None if args.zip_only else args.makensis, args.quick_test)


if __name__ == "__main__":
    main()
