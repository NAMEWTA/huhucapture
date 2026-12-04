"""Compare the two complete native Qt scroll journeys on one Windows desktop."""
import argparse
import hashlib
import json
from pathlib import Path
from statistics import median
import struct
import subprocess
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path, help="CMake build of the fixed original sources")
    parser.add_argument("candidate", type=Path, help="CMake build of the working tree")
    parser.add_argument("output", type=Path, help="new JSON evidence file")
    parser.add_argument("--runs", type=int, default=5)
    args = parser.parse_args()
    if args.runs < 1 or args.output.exists():
        parser.error("positive run count and a new output file are required")
    directories = {"baseline": args.baseline.resolve(), "candidate": args.candidate.resolve()}
    samples = []
    for run in range(1, args.runs + 1):
        for name in (("baseline", "candidate") if run % 2 else ("candidate", "baseline")):
            root = directories[name]
            image = root / "scroll-capture/RelWithDebInfo/scroll-complete.png"
            before = image.stat().st_mtime_ns if image.exists() else None
            start = time.perf_counter()
            result = subprocess.run(["ctest", "--test-dir", root, "-C", "RelWithDebInfo", "--no-tests=error",
                                     "--output-on-failure", "-R", "^scroll_capture_tests$"],
                                    capture_output=True, text=True, encoding="utf-8", errors="replace")
            elapsed = time.perf_counter() - start
            if result.returncode:
                diagnostics = [line for line in result.stdout.splitlines() if line.startswith("FAIL ")]
                sample = dict(run=run, version=name, seconds=elapsed, exit=result.returncode, errors=diagnostics)
                print(sample, flush=True)
                samples.append(sample)
                continue
            if image.stat().st_mtime_ns == before:
                raise RuntimeError("the native test did not write a fresh completed image")
            data = image.read_bytes()
            width, height = struct.unpack_from(">II", data, 16)
            sample = dict(run=run, version=name, seconds=elapsed, width=width, height=height,
                          png_sha256=hashlib.sha256(data).hexdigest())
            print(sample, flush=True)
            samples.append(sample)
    with args.output.open("x", encoding="utf-8") as stream:
        json.dump(samples, stream, indent=2)
    if any(s.get("exit") for s in samples):
        raise RuntimeError("at least one native journey failed; individual results were saved")
    if len({s["png_sha256"] for s in samples}) != 1:
        raise RuntimeError("completed PNGs differ across journeys; compare workloads before attributing speed")
    for name in directories:
        seconds = [s["seconds"] for s in samples if s["version"] == name]
        print(name, "median", median(seconds), "range", min(seconds), max(seconds))


if __name__ == "__main__":
    main()
