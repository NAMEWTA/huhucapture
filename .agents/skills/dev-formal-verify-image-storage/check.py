"""Check production C++, mutate disposable copies, and rerun clean controls."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
FILES = ("core/HistoryStack.h", "core/MosaicPixels.h", "core/PixelBuffer.h", "core/ScrollStitch.h", "core/RecordingResult.h",
         "core/MediaClock.h", "core/MediaFrame.h", "core/MediaFrame.cpp", "capture/ScrollCaptureModel.h", "capture/ScrollCaptureModel.cpp")
MODEL_SOURCES = ("core/FrameQueue.cpp", "core/Annotation.h", "ui/qt/CapturePlacement.cpp",
                 "ui/qt/EditorWindow.cpp", "recording/VideoMp4.cpp",
                 "platform/rust/src/receive.rs", "services/transfer/ReceiveArchiveSink.cpp")


def replace_once(file, before, after):
    source = file.read_text(encoding="utf-8")
    if source.count(before) != 1:
        raise RuntimeError(f"source mapping changed: {file.name}: {before}")
    file.write_text(source.replace(before, after), encoding="utf-8")


def compile_check(folder, compiler, mode):
    exe = folder / (mode + ".exe")
    if mode == "scroll":
        sources = [ROOT / "tests/scroll_capture_model_tests.cpp", folder / "capture/ScrollCaptureModel.cpp"]
    elif mode == "planes":
        sources = [HERE / "planes.cpp", folder / "core/MediaFrame.cpp"]
    else:
        sources = [HERE / "exhaustive.cpp"]
    if Path(compiler).stem.lower() == "cl":
        args = ["/nologo", "/EHsc", "/std:c++20", "/O2", "/MD", "/utf-8", "/I" + str(folder), *sources, "/Fe:" + str(exe)]
    else:
        args = ["-std=c++20", "-O2", "-I", folder, *sources, "-o", exe]
    subprocess.run([compiler, *args], cwd=folder, check=True)
    return exe


def run(exe, mode, failure=None):
    cmd = [exe] if mode in {"scroll", "planes"} else [exe, mode]
    result = subprocess.run(cmd, text=True, capture_output=True)
    log = result.stdout + result.stderr
    print(f"{mode}: exit={result.returncode}\n{log.rstrip()}", flush=True)
    expected = 1 if failure else 0
    if result.returncode != expected or (failure and failure not in log):
        raise RuntimeError(f"{mode}: unexpected result")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", default="g++" if shutil.which("g++") else "cl")
    args = parser.parse_args()
    subprocess.run([sys.executable, HERE / "arithmetic.py"], check=True)
    out = ROOT / "temp/dev/2026-12-01-project-efficiency/proofs"
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        folder = Path(tmp)
        for name in FILES:
            target = folder / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / "src" / name, target)
            print(name, hashlib.sha256(target.read_bytes()).hexdigest())
        for name in MODEL_SOURCES:
            print(name, hashlib.sha256((ROOT / "src" / name).read_bytes()).hexdigest())
        # This changes only initial state in the private proof fixture.
        replace_once(folder / "core/HistoryStack.h", "nextId_{ 1 }", "nextId_{ UINT64_MAX - 1 }")
        cases = [
            ("mosaic", "core/MosaicPixels.h", "firstRow, blockBytes);", "firstRow, blockBytes - 1);", "mosaic mismatch"),
            ("matching", "core/ScrollStitch.h", "            return y;", "            return 0;", "match mismatch"),
            ("scroll", "capture/ScrollCaptureModel.cpp", "previousHeader_.assign(header.begin(), header.end())",
             "previousHeader_.assign(result_.begin(), result_.begin() + header.size())", "accepted header"),
            ("history", "core/HistoryStack.h", "!value || nextId_ == 0", "!value", "history exhaustion"),
            ("recording", "core/RecordingResult.h", "finalized && !firstError;", "finalized;", "recording result mismatch"),
            ("planes", "core/MediaFrame.cpp", "return distance <= plane.firstRow;", "return distance < plane.firstRow;",
             "frame plane mismatch"),
        ]
        for mode, name, before, after, diagnostic in cases:
            file = folder / name
            clean = file.read_bytes()
            run(compile_check(folder, args.compiler, mode), mode)
            replace_once(file, before, after)
            run(compile_check(folder, args.compiler, mode), mode, diagnostic)
            file.write_bytes(clean)
            run(compile_check(folder, args.compiler, mode), mode)


if __name__ == "__main__":
    main()
