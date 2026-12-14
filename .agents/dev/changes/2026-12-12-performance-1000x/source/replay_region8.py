"""Replay the interrupted region8 archive from the repository root (Python 3.11+)."""
import hashlib
from pathlib import Path
import runpy
import subprocess
from statistics import median
from tempfile import TemporaryDirectory
from zipfile import ZipFile

PREFIX = "temp/dev/2026-12-12-performance-1000x/"
CASES = ("startup copy-1080 copy-4k notes-1 notes-10 notes-50 editor-sparse editor-overlap "
         "scroll-save scroll-copy record-gif record-mp4 record-region history desktop").split()


def check(condition, label):
    if not condition:
        raise ValueError(label)


def manifest(data):
    lines = data.decode().splitlines()
    entries = {name: digest for digest, name in (line.split("  ", 1) for line in lines)}
    check(len(entries) == len(lines), "duplicate file")
    return entries


def verify(z):
    entries = manifest(z.read("SHA256SUMS"))
    check(len(entries) == 40 and sorted(z.namelist()) == sorted([*entries, "SHA256SUMS"]), "inventory")
    for name, digest in entries.items():
        check(hashlib.sha256(z.read(name)).hexdigest() == digest, name)
    frozen = manifest(z.read(PREFIX + "13-v8-frozen.sha256"))
    driver = manifest(z.read(PREFIX + "driver-v8.sha256"))
    check(driver.items() <= frozen.items(), "driver")
    binaries = {}
    for name, digest in frozen.items():
        if name.startswith("/"):
            leaf = name.split("/")[-1]
            if leaf in {"basev3", "region8", "valid.mp4"}:
                binaries[leaf] = digest
                continue
            data = z.read(PREFIX + leaf)
        else:
            data = subprocess.check_output(["git", "show", "7b11cf0:" + name]) if name.startswith("src/") else (
                Path(name).read_bytes().replace(b"\r\n", b"\n"))
        check(hashlib.sha256(data).hexdigest() == digest, name)
    print("40 files verified. Unavailable binaries and fixture:", *binaries)
    return binaries, driver["tests/qt/performance/compare.py"]


def replay(z, path):
    binaries, driver = verify(z)
    api = runpy.run_path("tests/qt/performance/compare.py")
    identity = None
    previous_end = 0
    for series, seed, count, candidate in (("aa", 2026122000, 5, "basev3"), ("full", 2026122100, 4, "region8")):
        totals = {"A": [], "B": []}
        for index in range(1, count + 1):
            name = f"13-v8-{series}-{index:02}.jsonl"
            path.write_bytes(z.read(PREFIX + "measures/" + name))
            meta, runtime, results = api["read_pairs"](path)
            check(meta["schema"] == 3 and meta["driver"] == driver and meta["cases"] == CASES, name)
            check(meta["seed"] == seed + index and meta["pairs"] == 2, name)
            check(meta["builds"] == {"A": binaries["basev3"], "B": binaries[candidate]}, name)
            current = (meta["host"], meta["machine"], meta["layer"], runtime)
            identity = identity or current
            check(current == identity, name)
            samples = [s for rounds in results.values() for row in rounds for s in row]
            check(min(s["process_start_ns"] for s in samples) >= previous_end, name)
            previous_end = max(s["process_start_ns"] + s["process_ns"] for s in samples)
            for role, rounds in results.items():
                totals[role].extend(api["total_ns"](row, CASES) / 1e9 for row in rounds)
        for role, values in totals.items():
            print(series, role, len(values), "min/median/max seconds", min(values), median(values), max(values))
    path.write_bytes(z.read(PREFIX + "measures/13-v8-full-05.jsonl"))
    try:
        api["read_pairs"](path)
    except ValueError as error:
        print("Excluded full-05:", error)
    else:
        raise ValueError("unexpected complete fifth batch")


if __name__ == "__main__":
    with ZipFile(Path(__file__).with_name("pause-20261214.zip")) as archive, TemporaryDirectory() as tmp:
        replay(archive, Path(tmp) / "batch.jsonl")
