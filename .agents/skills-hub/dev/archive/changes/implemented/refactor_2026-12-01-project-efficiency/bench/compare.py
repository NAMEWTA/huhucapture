"""Build the same driver with the original and current production sources."""
import argparse
import json
from pathlib import Path
import shutil
from statistics import median
import subprocess
import sys


BASE = "b66f3a450b15c22ae030a0a207b420609406d2a7"
HERE = Path(__file__).resolve().parent
ROOT = Path(subprocess.check_output(["git", "-C", HERE, "rev-parse", "--show-toplevel"], text=True).strip())
OUT = ROOT / "temp/skills-hub/dev/2026-12-01-project-efficiency/pixels"
SOURCES = ["core/MosaicPixels.h", "core/PixelBuffer.h", "core/ScrollStitch.h",
           "capture/ScrollCaptureModel.cpp", "capture/ScrollCaptureModel.h"]


def build(name, source, compiler):
    folder = OUT / name
    folder.mkdir(parents=True, exist_ok=True)
    exe = folder / "pixels.exe"
    files = [str(HERE / "pixels.cpp"), str(source / "capture/ScrollCaptureModel.cpp")]
    if Path(compiler).stem.lower() == "cl":
        args = ["/nologo", "/EHsc", "/std:c++20", "/O2", "/DNDEBUG", "/MD", "/utf-8",
                "/I" + str(source), *files, "/Fe:" + str(exe), "psapi.lib"]
    else:
        args = ["-std=c++20", "-O2", "-DNDEBUG", "-I", str(source), *files, "-o", str(exe)]
        if sys.platform == "win32":
            args.append("-lpsapi")
    subprocess.run([compiler, *args], cwd=folder, check=True)
    return exe


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", default="cl" if shutil.which("cl") else "g++")
    parser.add_argument("--runs", default=7, type=int)
    parser.add_argument("--label", default="comparison")
    args = parser.parse_args()
    if args.runs < 1:
        parser.error("at least one run is required")
    old = OUT / "original"
    for name in SOURCES:
        path = old / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(subprocess.check_output(["git", "show", f"{BASE}:src/{name}"], cwd=ROOT))
    binaries = {key: build(key, src, args.compiler) for key, src in [("base", old), ("candidate", ROOT / "src")]}
    rows = []
    for case in ["mosaic", "scroll", "scroll-fuzzy"]:
        for run in range(args.runs):
            for key in (["base", "candidate"] if run % 2 == 0 else ["candidate", "base"]):
                raw = subprocess.check_output([binaries[key], case], text=True).split()
                ms, initial, peak, ws, size, digest = raw
                rows.append(dict(case=case, version=key, run=run + 1, ms=float(ms), initial=int(initial),
                                 peak=int(peak), process_peak=int(ws), size=int(size), fnv64=digest))
        selected = [row for row in rows if row["case"] == case]
        if len({(row["size"], row["fnv64"]) for row in selected}) != 1:
            raise RuntimeError("different baseline and candidate output")
        for key in binaries:
            data = [row for row in selected if row["version"] == key]
            print(case, key, {k: (min(vals), median(vals), max(vals)) for k in
                  ("ms", "initial", "peak", "process_peak") if (vals := [r[k] for r in data])})
    result = OUT / (args.label + ".json")
    result.write_text(json.dumps(rows, indent=2) + "\n", encoding="utf-8")
    print(result)


if __name__ == "__main__":
    main()
