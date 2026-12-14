"""Run and compare paired desktop measurements. See docs/performance.md."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import random
from statistics import median
import subprocess
import time

SCHEMA = 3


def total_ns(samples, cases):
    """Elapsed application wait for one complete round."""
    if not cases or len(set(cases)) != len(cases) or [s.get("case") for s in samples] != cases:
        raise ValueError("Missing, duplicated or out-of-order case")
    for sample in samples:
        if (sample.get("ok") is not True or type(sample.get("wait_ns")) is not int
                or sample["wait_ns"] <= 0):
            raise ValueError(f"Incomplete or invalid sample: {sample['case']}")
        end = duration = 0
        for interval in sample.get("intervals", []):
            start, stop = interval.get("start"), interval.get("end")
            if (type(start) is not int or type(stop) is not int or start < end
                    or stop <= start or not interval.get("name")):
                raise ValueError("Missing, overlapping or nonpositive interval")
            duration += stop - start
            end = stop
        if not sample.get("metrics", {}).get("result") or duration != sample["wait_ns"]:
            raise ValueError("Missing output or inconsistent elapsed time")
    return sum(sample["wait_ns"] for sample in samples)


def check_receipt(sample, key, start, end):
    receipt = sample["metrics"].get(key, {})
    read = receipt.get("read") if isinstance(receipt, dict) else None
    if type(read) is not int or not start <= read <= end:
        raise ValueError(f"Missing or stale receipt for {sample['case']}")


def image_size(fields):
    size = fields.get("width"), fields.get("height")
    if not all(type(d) is int and d > 0 for d in size):
        raise ValueError("Missing or invalid image dimensions")
    return size


def check_image(receipt, size, pixels):
    if (image_size(receipt) != size or not pixels or
            receipt.get("pixels") != pixels or not receipt.get("sha256") or
            type(receipt.get("bytes")) is not int or receipt["bytes"] <= 0):
        raise ValueError("Incomplete or mismatched received PNG")


def check_path(receipt, archive, suffix):
    if not isinstance(archive, str) or not archive.endswith(suffix) or receipt.get("path") != archive:
        raise ValueError("Missing or incorrect archived path")


def check_trace(sample, schema):
    """Check the workload independently of the duration supplied by the probe."""
    case = sample["case"]
    times, m = sample["intervals"], sample["metrics"]
    names = [t["name"] for t in times]
    linux = sample["platform"] == "xcb"
    if case == "startup":
        expected = ["launch"] if linux else []
        if schema >= 2:
            expected.append("runtime")
            if len(times) < 3 or times[-2]["start"] - times[-3]["end"] != m.get("fixture_ns"):
                raise ValueError("Inconsistent setup duration")
        expected += ["startup", "select"]
    elif case == "desktop":
        expected = ["capture", "select", "pin", "move-close", "capture", "select", "qr", "exit"]
        if linux:
            expected.append("teardown")
        if schema >= 2 and len(times) >= 7:
            check_receipt(sample, "receiver", times[6]["start"], times[6]["end"])
            if schema >= 3:
                text = m["receiver"].get("text")
                if not isinstance(text, str) or not text or hashlib.sha256(text.encode()).hexdigest() != m["result"]:
                    raise ValueError("Missing or different QR content")
    elif case in ("copy-1080", "copy-4k"):
        expected = ["selection-copy", "archive-publish-read"]
    elif case in ("scroll-save", "scroll-copy"):
        expected = ["scroll", "output"]
        wheels = m.get("wheels", [])
        if (len(wheels) != (2 if case == "scroll-save" else 6) or sorted(set(wheels)) != wheels or
                not times[0]["start"] <= wheels[0] < wheels[-1] <= times[0]["end"]):
            raise ValueError("Wrong number or timing of scroll events")
    elif case in ("editor-small", "editor-sparse", "editor-overlap"):
        count = 10 if case == "editor-small" else 1000
        expected = ["hover"] * 24 + ["drag"] * 20 + ["undo"] * min(100, count) + ["redo"] * min(100, count) + ["output"]
        if m.get("shapes") != count or m.get("hover_moves", 0) < 120:
            raise ValueError("Missing editor input")
    elif case in ("notes-1", "notes-10", "notes-50"):
        count = int(case.split("-")[1])
        expected = []
        for i in range(count):
            expected.append("region")
            if i % 3 != 1:
                expected.append("note")
        expected += ["drag", "select-note", "note", "undo", "redo", "output"]
        if m.get("notes") != count:
            raise ValueError("Wrong note count")
    elif case in ("history-empty", "history-small", "history", "history-10k"):
        count = {"history-empty": 0, "history-small": 10, "history": 1000, "history-10k": 10000}[case]
        expected = ["first-page"]
        if count > 20:
            expected += ["next-page", "return"]
        if count:
            expected += ["copy-png", "copy-video"]
            if schema >= 2 and len(times) >= 2:
                for key, step in zip(("png_receiver", "file_receiver"), times[-2:]):
                    check_receipt(sample, key, step["start"], step["end"])
                if schema >= 3:
                    check_image(m["png_receiver"], (160, 90), m.get("png_pixels"))
                    check_path(m["file_receiver"], m.get("archive"), ".mp4")
        if schema >= 3 and m.get("covers") != (60 if count > 20 else count):
            raise ValueError("Incomplete history previews")
        if m.get("count") != count:
            raise ValueError("Wrong history size")
    elif case.startswith("record-"):
        duration = (3 if case.endswith("-short") else 60) * 1_000_000_000
        content = m.get("content_ns", 0)
        if m.get("frames", 0) < 3 or content < duration:
            raise ValueError("Insufficient frames or time for static, scrolled and recolored content")
        if schema >= 2 and m.get("source_ticks") != duration // 50_000_000:
            raise ValueError("Incomplete scheduled input")
        expected = ["recorder-ready"]
        if content > duration:
            expected.append("source-overrun")
        stop = len(expected)
        if len(times) <= stop or times[stop]["start"] - times[0]["end"] != content:
            raise ValueError("Inconsistent content time")
        if stop > 1 and (times[1]["start"] != times[0]["end"] + duration or
                         times[1]["end"] != times[stop]["start"]):
            raise ValueError("Unaccounted recording delay")
        name = case.removesuffix("-short")
        hidden = m["result"].endswith("-save-history")
        if schema >= 3:
            size = (640, 360) if name == "record-region" else (3840, 2160)
            if (image_size(m) != size or m.get("bytes", 0) <= 0 or
                    m["result"] != name + ("-save-history" if hidden else "-copy")):
                raise ValueError("Invalid recording output")
        if hidden:
            expected += ["stop-save", "history-copy"]
            stop += 1
        else:
            expected.append("stop-copy")
            if names[-1] == "read":
                expected.append("read")
        if len(times) > stop:
            check_receipt(sample, "receiver", times[stop]["start"], times[-1]["end"])
            if schema >= 3:
                check_path(m["receiver"], m.get("archive"), ".gif" if name == "record-gif" else ".mp4")
    elif case == "loopback":
        expected = ["empty"] * 100 + ["loopback"] * 2
    else:
        raise ValueError(f"Unknown workload: {case}")
    if names != expected:
        raise ValueError(f"Incomplete or out-of-order phases for {case}")
    if schema >= 3:
        fixed = {"copy-1080": (1920, 1080), "copy-4k": (3840, 2160),
                 "scroll-save": (220, 228), "scroll-copy": (1280, 864)}
        expected_size = (3840, 2160) if case.startswith("editor-") else fixed.get(case)
        if expected_size and image_size(m) != expected_size:
            raise ValueError(f"Unexpected output size for {case}")
    if case.startswith("copy-") or case == "scroll-copy" or (schema >= 2 and case.startswith("notes-")):
        check_receipt(sample, "receiver", times[-1]["start"], times[-1]["end"])
        receipt = m["receiver"]
        if receipt.get("pixels") != m["result"] or receipt.get("bytes") != m.get("bytes"):
            raise ValueError("Clipboard result does not match the archived image")
        if schema >= 3:
            check_image(receipt, image_size(m), m["result"])
            if receipt["sha256"] != m.get("sha256"):
                raise ValueError("Different encoded clipboard bytes")
    if case.startswith(("copy-", "scroll-")):
        if not times[-1]["start"] <= m.get("published", 0) <= times[-1]["end"]:
            raise ValueError("Publication outside the output interval")


def runtime_identity(sample):
    key = sample.get("platform"), sample.get("qt"), sample.get("desktop")
    if not all(key) or key[0] not in ("xcb", "windows"):
        raise ValueError("Missing or unsupported desktop runtime")
    return key


def measure(executable, case, timeout):
    started = time.monotonic_ns()
    process = None
    try:
        process = subprocess.run([executable, "--isolated", case], capture_output=True,
                                 text=True, encoding="utf-8", errors="replace", timeout=timeout)
        ended = time.monotonic_ns()
        result = json.loads(process.stdout)
        if not isinstance(result, dict):
            raise ValueError("Expected a sample object")
        if process.stderr:
            result["diagnostic"] = process.stderr
        if process.returncode or result.get("case") != case:
            raise ValueError(f"Scenario failed ({process.returncode})")
        runtime_identity(result)
        total_ns([result], [case])
        # On Linux Python and libstdc++ base these timestamps on CLOCK_MONOTONIC.
        # Include executable loading and process exit in their respective jobs.
        if result.get("platform") == "xcb" and platform.system() == "Linux":
            intervals = result["intervals"]
            if not started <= intervals[0]["start"] < intervals[-1]["end"] <= ended:
                raise ValueError("Sample outside process lifetime")
            if case == "startup":
                entry = intervals[0]["start"]
                intervals.insert(0, dict(name="launch", start=started, end=entry))
                result["wait_ns"] += entry - started
            if case == "desktop":
                exited = intervals[-1]["end"]
                intervals.append(dict(name="teardown", start=exited, end=ended))
                result["wait_ns"] += ended - exited
            total_ns([result], [case])
        check_trace(result, SCHEMA)
    except (OSError, ValueError, TypeError, LookupError, AttributeError, subprocess.TimeoutExpired) as error:
        # Keep the original probe text even if its JSON structure prevents
        # normalizing the sample. run() writes this record before stopping.
        result = dict(case=case, ok=False, error=str(error))
        if process is not None:
            result.update(stdout=process.stdout, stderr=process.stderr, returncode=process.returncode)
        elif isinstance(error, subprocess.TimeoutExpired):
            # The final Windows pipe read can return text. Interrupted reads
            # on POSIX can still be bytes, including an incomplete UTF-8 tail.
            def partial_text(data):
                return data.decode("utf-8", "replace") if isinstance(data, bytes) else data or ""

            result.update(stdout=partial_text(error.stdout), stderr=partial_text(error.stderr))
    result["process_start_ns"] = started
    result["process_ns"] = time.monotonic_ns() - started
    return result


def orders(pairs, seed):
    order = (["AB", "BA"] * ((pairs + 1) // 2))[:pairs]
    random.Random(seed).shuffle(order)
    return order


def binary_hash(path):
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def run(args):
    bins = {"A": args.a.resolve(), "B": (args.b or args.a).resolve()}
    meta = dict(schema=SCHEMA, builds={k: binary_hash(p) for k, p in bins.items()},
                driver=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                host=platform.platform(), machine=platform.machine(), cases=args.cases,
                started=time.time_ns(), seed=args.seed, pairs=args.pairs, layer=args.layer)
    with args.output.open("x", encoding="utf-8") as log:
        print(json.dumps(meta), file=log, flush=True)
        for pair, order in enumerate(orders(args.pairs, args.seed)):
            for role in order:
                for case in args.cases:
                    load = os.getloadavg() if hasattr(os, "getloadavg") else None
                    sample = measure(bins[role], case, args.timeout)
                    print(json.dumps(dict(pair=pair, role=role, load=load, sample=sample)), file=log, flush=True)
                    if not sample["ok"]:
                        raise SystemExit(sample)
            print(f"pair {pair + 1}/{args.pairs} {order}", flush=True)


def percentile95(items):
    return sorted(items)[math.ceil(len(items) * 0.95) - 1]


def paired_interval(a, b, seed):
    """Central 95% interval and one-sided lower 95% bound, assuming independent pairs."""
    rng = random.Random(seed)
    ratios = []
    for _ in range(10000):
        indices = rng.choices(range(len(a)), k=len(a))
        ratios.append(median(a[i] for i in indices) / median(b[i] for i in indices))
    ratios.sort()
    return ratios[249], ratios[9749], ratios[499]


def read_pairs(path):
    with path.open(encoding="utf-8") as log:
        meta = json.loads(next(log, "{}"))
        cases = meta.get("cases")
        if not cases or type(meta.get("pairs")) is not int or meta["pairs"] < 1:
            raise ValueError("Missing or empty run manifest")
        schema = meta.get("schema", 1)
        if schema not in (1, 2, SCHEMA):
            raise ValueError("Unsupported measurement protocol")
        environment = None
        previous_end = previous_process_end = 0
        results = {"A": [], "B": []}
        for pair, order in enumerate(orders(meta["pairs"], meta["seed"])):
            for role in order:
                samples = []
                for case in cases:
                    item = json.loads(next(log, "{}"))
                    if item.get("pair") != pair or item.get("role") != role:
                        raise ValueError("Missing or out-of-order pair")
                    sample = item.get("sample", {})
                    if sample.get("ok") is not True or type(sample.get("process_ns")) is not int:
                        raise ValueError(f"Incomplete sample in pair {pair}: {case}")
                    key = runtime_identity(sample)
                    if sample["process_ns"] < sample.get("wait_ns", 0):
                        raise ValueError("Impossible process duration")
                    if environment is None:
                        environment = key
                    if key != environment:
                        raise ValueError("Mismatched desktop or runtime")
                    samples.append(sample)
                total_ns(samples, cases)
                for sample in samples:
                    start = sample["intervals"][0]["start"]
                    end = sample["intervals"][-1]["end"]
                    if start < previous_end or end - start > sample["process_ns"]:
                        raise ValueError("Overlapping, reused or out-of-process sample")
                    if schema >= 2:
                        launched = sample.get("process_start_ns")
                        if type(launched) is not int or launched < previous_process_end:
                            raise ValueError("Overlapping or reused process")
                        previous_process_end = launched + sample["process_ns"]
                        if sample["platform"] == "xcb" and not launched <= start < end <= previous_process_end:
                            raise ValueError("Wait outside process lifetime")
                    check_trace(sample, schema)
                    previous_end = end
                results[role].append(samples)
            # The row-wise pixel digest does not describe the canvas shape.
            # Annotations can grow the canvas, but both versions must agree.
            keys = ("result", "width", "height") if schema >= 3 else ("result",)
            for a, b in zip(results["A"][-1], results["B"][-1]):
                if any(a["metrics"].get(k) != b["metrics"].get(k) for k in keys):
                    raise ValueError(f"Unequal output in pair {pair}: {a['case']}")
        if next(log, None) is not None:
            raise ValueError("Unexpected additional sample")

    return meta, environment, results


def report(path):
    meta, environment, results = read_pairs(path)
    cases = meta["cases"]
    print(meta["layer"], environment, "A/A" if meta["builds"]["A"] == meta["builds"]["B"] else "A/B")
    if any(case.startswith("record-") for case in cases):
        print("Screening only. Full decoding does not establish capture cadence or A/V quality.")
    if meta.get("schema", 1) < SCHEMA:
        print("Legacy screening log. Some receipt, dimension or process details cannot be checked.")
    print("case: A ms (min/median/p95/max), B ms (min/median/p95/max), median ratio A/B, p95 |B/A-1|")
    for index, name in enumerate([*cases, "round"]):
        a, b = [[(r[index]["wait_ns"] if index < len(cases) else total_ns(r, cases)) / 1e6
                 for r in results[role]] for role in ("A", "B")]
        stats = [" / ".join(f"{v:.3f}" for v in (min(s), median(s), percentile95(s), max(s))) for s in (a, b)]
        noise = percentile95([abs(y / x - 1) for x, y in zip(a, b)])
        print(name, *stats, f"{median(a)/median(b):.4f}x", f"{noise:.2%}")
        if len(a) >= 5:
            lo, hi, lower = paired_interval(a, b, meta["seed"])
            print(f"  paired bootstrap if independent: 95% [{lo:.4f}, {hi:.4f}], one-sided lower {lower:.4f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--isolated", action="store_true", help="Allow desktop input and clipboard replacement")
    parser.add_argument("--a", type=Path, help="Baseline desktop_performance executable")
    parser.add_argument("--b", type=Path, help="Candidate executable (defaults to A for calibration)")
    parser.add_argument("--cases", nargs="+", default=["scroll-save", "scroll-copy"])
    parser.add_argument("--pairs", type=int, default=10)
    parser.add_argument("--seed", type=int, default=20261212)
    parser.add_argument("--layer", default="fresh-process")
    parser.add_argument("--timeout", type=int, default=300)
    args = parser.parse_args()
    if args.a:
        if not args.isolated or args.pairs < 1 or args.timeout < 1 or len(set(args.cases)) != len(args.cases):
            parser.error("Use --isolated on a dedicated desktop, positive pairs and unique cases")
        run(args)
    report(args.output)
