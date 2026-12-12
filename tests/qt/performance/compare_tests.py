"""Unit tests for the acceptance boundary of the desktop measurement driver."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from compare import check_trace, paired_interval, read_pairs, total_ns


class ReportTests(unittest.TestCase):
    def test_complete_round_in_order(self):
        cases = ["scroll-save", "scroll-copy"]
        first = dict(case=cases[0], wait_ns=8, ok=True, metrics={"result": "output"},
                     intervals=[dict(start=100, end=108, name="scroll")])
        last = dict(case=cases[1], wait_ns=11, ok=True, metrics={"result": "output"},
                    intervals=[dict(start=130, end=139, name="scroll"), dict(start=140, end=142, name="copy")])
        self.assertEqual(total_ns([first, last], cases), 19)
        for malformed in ([first], [last, first], [first, first], [first, last, last],
                          [first, dict(last, ok=False)], [first, dict(last, wait_ns=-1)],
                          [first, dict(last, wait_ns=10)], [first, dict(last, metrics={})],
                          [first, dict(last, intervals=[dict(start=10, end=19, name="scroll"),
                                                       dict(start=18, end=20, name="copy")])]):
            with self.subTest(samples=malformed), self.assertRaises(ValueError):
                total_ns(malformed, cases)


    def test_pairs_are_complete_and_comparable(self):
        header = dict(cases=["copy-4k"], pairs=1, seed=3, builds={"A": "first", "B": "second"})

        def copy(start):
            receipt = dict(read=start + 8, pixels="same", bytes=300, sha256="hash")
            return dict(case="copy-4k", platform="xcb", qt="6", desktop=[3840, 2160, 1],
                        metrics=dict(result="same", receiver=receipt, bytes=300, published=start + 9),
                        wait_ns=9, process_ns=20, ok=True,
                        intervals=[dict(start=start, end=start + 2, name="selection-copy"),
                                   dict(start=start + 2, end=start + 9, name="archive-publish-read")])

        sample = copy(1)
        later = copy(30)
        a = dict(pair=0, role="A", sample=sample)
        b = dict(pair=0, role="B", sample=later)
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "runs.jsonl"

            def parse(*rows):
                path.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")
                return read_pairs(path)

            self.assertEqual(parse(header, a, b)[2]["A"], [[sample]])
            for rows in ((header, a), (header, a, a), (header, a, b, b),
                         (dict(header, pairs=0),), (header, b, a),
                         (header, a, dict(b, sample=sample)),
                         (header, a, dict(b, sample=dict(later, process_ns=7))),
                         (header, a, dict(b, sample=dict(later, platform="windows"))),
                         (header, a, dict(b, sample=dict(later, metrics={"result": "other"}))),
                         (header, a, dict(b, sample=dict(later, ok=False))),
                         (header, a, dict(b, sample=dict(later, wait_ns=7, intervals=later["intervals"][1:]))),
                         (header, a, dict(b, sample=dict(later, metrics=dict(later["metrics"],
                                                                           receiver=sample["metrics"]["receiver"]))))):
                with self.subTest(rows=rows), self.assertRaises(ValueError):
                    parse(*rows)

    def test_workload_receipts(self):
        startup = dict(case="startup", platform="xcb", metrics=dict(result="pixels", fixture_ns=3),
                       intervals=[dict(name=name, start=start, end=end) for name, start, end in
                                  (("launch", 1, 4), ("runtime", 4, 7), ("startup", 10, 30), ("select", 30, 40))])
        check_trace(startup, 2)
        with self.assertRaises(ValueError):
            check_trace(dict(startup, metrics=dict(startup["metrics"], fixture_ns=20)), 2)
        with self.assertRaises(ValueError):
            check_trace(dict(case="editor-overlap", platform="xcb", metrics=dict(shapes=1000, hover_moves=120),
                             intervals=[dict(name="output", start=10, end=30)]), 2)
        with self.assertRaises(ValueError):
            check_trace(dict(case="record-gif", platform="xcb", metrics=dict(result="record-gif-copy", frames=2,
                             content_ns=60_000_000_000, source_ticks=1200), intervals=[]), 2)

    def test_receipt_contents(self):
        def sample(case, names, **metrics):
            return dict(case=case, platform="xcb", metrics=metrics, intervals=[
                dict(name=name, start=10 * i, end=10 * i + 10) for i, name in enumerate(names)])

        png = dict(read=18, pixels="a" * 64, sha256="b" * 64, bytes=300, width=3840, height=2160)
        copy = sample("copy-4k", ["selection-copy", "archive-publish-read"],
                      result=png["pixels"], sha256=png["sha256"], bytes=300, width=3840, height=2160,
                      published=20, receiver=png)
        qr = sample("desktop", ["capture", "select", "pin", "move-close", "capture", "select",
                                "qr", "exit", "teardown"], result="ba7816bf8f01cfea414140de5dae2223"
                                "b00361a396177a9cb410ff61f20015ad", receiver=dict(text="abc", read=69))
        history = sample("history-small", ["first-page", "copy-png", "copy-video"],
                         count=10, covers=10, archive="/tmp/item.mp4", png_pixels=png["pixels"],
                         png_receiver=dict(png, width=160, height=90),
                         file_receiver=dict(read=28, path="/tmp/item.mp4"))
        length = 3_000_000_000
        recording = sample("record-region-short", ["recorder-ready", "stop-copy"],
                           result="record-region-copy", frames=90, content_ns=length, source_ticks=60,
                           width=640, height=360, bytes=300, archive="/tmp/video.mp4",
                           receiver=dict(read=length + 18, path="/tmp/video.mp4"))
        recording["intervals"][1].update(start=length + 10, end=length + 20)
        for item in (copy, qr, history, recording):
            check_trace(item, 3)
        for item, key, data in (
                (copy, "receiver", dict(png, width=2160, height=3840)),
                (copy, "receiver", dict(png, sha256="f" * 64)),
                (copy, "receiver", dict(png, width=None)),
                (qr, "receiver", dict(read=69)),
                (qr, "receiver", dict(read=69, text="old")),
                (history, "png_receiver", dict(read=18)),
                (history, "file_receiver", dict(read=28)),
                (history, "covers", 9),
                (recording, "receiver", dict(read=length + 18)),
                (recording, "receiver", dict(read=length + 18, path="/tmp/different.mp4")),
                (recording, "width", 320)):
            metrics = dict(item["metrics"], **{key: data})
            with self.subTest(case=item["case"], key=key, value=data), self.assertRaises(ValueError):
                check_trace(dict(item, metrics=metrics), 3)

    def test_resampling_preserves_pairs(self):
        self.assertEqual(paired_interval([2, 4, 6], [1, 2, 3], seed=7), (2, 2, 2))


if __name__ == "__main__":
    unittest.main()
