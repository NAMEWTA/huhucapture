"""Read-only release audit and same-payload Windows ZIP compression trial."""
import argparse
from collections import defaultdict
import hashlib
import json
import os
from pathlib import Path
import runpy
import shutil
from statistics import median
import subprocess
import sys
import tempfile
import time
import zipfile


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def inventory(archive):
    result = {}
    for item in archive.infolist():
        if item.is_dir() or item.filename in result:
            raise ValueError(f"unexpected directory or repeated name {item.filename}")
        with archive.open(item) as entry:
            digest = hashlib.file_digest(entry, "sha256").hexdigest()
        result[item.filename] = (digest, item.file_size)
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("assets", type=Path)
    parser.add_argument("--seven-zip", type=Path)
    reader = parser.add_mutually_exclusive_group()
    reader.add_argument("--tar", type=Path, help="also extract and verify with an independent bsdtar reader")
    reader.add_argument("--powershell", type=Path, help="also extract and verify using .NET ZipFile")
    parser.add_argument("--output", type=Path, help="save the verified trial ZIP to a new file")
    parser.add_argument("--verify-runs", type=int, default=0, help="interleave one- and two-pass readback timings")
    args = parser.parse_args()
    if (args.tar or args.powershell or args.output) and not args.seven_zip:
        parser.error("a repack needs --seven-zip")
    here = Path(__file__).resolve().parent
    repo = Path(subprocess.check_output(["git", "-C", here, "rev-parse", "--show-toplevel"], text=True).strip())
    dev = repo / ".agents/skills-hub/dev"
    manifest = dev / "archive/changes/implemented/process_2026-12-01-release-reset/source/release-manifest.json"
    release = json.loads(manifest.read_bytes())
    out = repo / "temp/skills-hub/dev/2026-12-01-project-efficiency/packages"
    out.mkdir(parents=True, exist_ok=True)
    for asset in release["assets"]:
        path = args.assets / asset["name"]
        if path.stat().st_size != asset["size"] or sha(path) != asset["sha256"]:
            raise ValueError(f"package differs from the recorded release: {path}")
        print(asset["packageKind"], path.stat().st_size, asset["sha256"])
    portable = next(a for a in release["assets"] if a["packageKind"] == "portable-zip")
    with zipfile.ZipFile(args.assets / portable["name"]) as original:
        expected = inventory(original)
        sizes = defaultdict(list)
        for item in original.infolist():
            sizes[expected[item.filename]].append(item.compress_size)
        print("files", len(expected), "unpacked", sum(size for _, size in expected.values()),
              "duplicate_groups", sum(len(v) > 1 for v in sizes.values()),
              "duplicate_compressed_bytes", sum(sum(v[1:]) for v in sizes.values()))
        if args.verify_runs:
            scripts = repo / "scripts"
            sys.path.insert(0, str(scripts))
            verify = runpy.run_path(str(scripts / "package-qt.py"))["verify_zip"]
            path = args.assets / portable["name"]
            entries = [dict(path=name, sha256=digest, size=size) for name, (digest, size) in expected.items()]
            times = {1: [], 2: []}
            for run in range(args.verify_runs):
                for passes in ([2, 1] if run % 2 == 0 else [1, 2]):
                    start = time.perf_counter()
                    if passes == 2 and original.testzip() is not None:
                        raise ValueError("original CRC check failed")
                    verify(path, entries)
                    times[passes].append((time.perf_counter() - start) * 1000)
            for passes, samples in times.items():
                print("readback_passes", passes, "ms", samples, "median", median(samples))
        if not args.seven_zip:
            return
        with tempfile.TemporaryDirectory(dir=out) as scratch:
            root = Path(scratch)
            payload = root / "payload"
            original.extractall(payload)
            for item in original.infolist():
                stamp = time.mktime((*item.date_time, 0, 0, -1))
                os.utime(payload / item.filename, (stamp, stamp))
            members = root / "members.txt"
            members.write_text("\n".join(expected) + "\n", encoding="utf-8")
            compact = root / "compact.zip"
            subprocess.run([args.seven_zip.resolve(), "a", "-tzip", "-mm=Deflate", "-mx=9", "-mmt=2",
                            "-mtc=off", "-scsUTF-8", "-spd", compact, "@" + str(members)], cwd=payload, check=True)
            with zipfile.ZipFile(compact) as candidate:
                if inventory(candidate) != expected:
                    raise ValueError("repacked tree disagrees with release")
                methods = sorted({i.compress_type for i in candidate.infolist()})
                if not set(methods) <= {zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED}:
                    raise ValueError("unexpected ZIP method")
                if any(candidate.getinfo(i.filename).date_time != i.date_time for i in original.infolist()):
                    raise ValueError("ZIP member modification time changed")
                print("same_files", len(expected), "methods", methods, "trial_zip_bytes", compact.stat().st_size)
            if args.tar or args.powershell:
                unpacked = root / "reader"
                unpacked.mkdir()
                if args.tar:
                    subprocess.run([args.tar, "-xf", compact, "-C", unpacked], check=True)
                else:
                    command = ("$ErrorActionPreference='Stop'; Add-Type -AssemblyName System.IO.Compression.FileSystem; "
                               "[IO.Compression.ZipFile]::ExtractToDirectory($env:HUHU_TRIAL_ZIP,$env:HUHU_TRIAL_TREE)")
                    subprocess.run([args.powershell, "-NoProfile", "-NonInteractive", "-Command", command],
                                   env={**os.environ, "HUHU_TRIAL_ZIP": str(compact), "HUHU_TRIAL_TREE": str(unpacked)}, check=True)
                actual = {p.relative_to(unpacked).as_posix(): (sha(p), p.stat().st_size)
                          for p in unpacked.rglob("*") if p.is_file()}
                if actual != expected:
                    raise ValueError("independent extraction disagrees with release")
                print("independent_reader", args.tar or args.powershell, "verified", len(actual))
            if args.output:
                with compact.open("rb") as incoming, args.output.open("xb") as output:
                    shutil.copyfileobj(incoming, output)
                print("trial_output", args.output, sha(args.output))


if __name__ == "__main__":
    main()
