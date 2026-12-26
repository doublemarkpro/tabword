"""Run the host executable built from family_data.cpp and verify its JSON."""
import json
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
THEMES = ("动物朋友", "美味餐桌", "城市出行", "校园生活")


def expected_rows(slot, book):
    """Read the public sample text directly from the packaged WSI2 rows."""
    base = ROOT / "books" / book
    meta = json.loads(base.with_suffix(".json").read_text(encoding="utf-8"))
    assert meta["title"] == THEMES[slot] and meta["units"] == [6, 6]
    raw = base.with_suffix(".wib").read_bytes()
    count, lessons = struct.unpack_from("<II", raw, 16)
    assert count == meta["cards"] == 12 and lessons == 2

    def text(start):
        return raw[start:raw.index(b"\0", start)].decode("utf-8")

    rows = []
    for i in range(count):
        pos = 32 + lessons * 4 + i * 52
        word, zh = struct.unpack_from("<II", raw, pos)
        unit = raw[pos + 48]
        assert unit == i // 6
        title = f"Unit {unit + 1} · {meta['titles'][unit]}"
        errors = 1 + (i * 7 % count) // 2
        rows.append([i, text(word), text(zh), title, errors, errors // 2,
                     errors - errors // 2, 'a"\\\nb', i % 3])
    return sorted(rows, key=lambda row: (-row[4], row[0]))


def check(binary):
    output = subprocess.check_output([str(binary.resolve())], cwd=ROOT)
    lines = iter(output.decode("utf-8").splitlines())

    def read(tag):
        op, data = next(lines).split(" ", 1)
        assert op == tag
        return json.loads(data)

    rows = pages = 0
    for slot, book in enumerate(("3a", "3b", "4a", "4b")):
        expected = expected_rows(slot, book)
        count = len(expected)
        for offset in range(0, count, 5):
            page = read("PAGE")
            assert page == [count, offset, expected[offset:offset + 5]], (book, offset, page)
            rows += len(page[2])
            pages += 1
        report = read("WEEK")
        assert len(report) == 30 and report[1] == slot and report[8] == count
        assert report[3] == count and report[18:21] == [420000, 0, 20]
        assert report[22:] == [count, 0, 5, 0, 595, 10, 1, 9700]
        week = [[9700-i, i, 2*i, 3*i, i, 14, 60*i, i+1] for i in range(7)]
        week[1] = [9699] + [0] * 7  # A stale entry from the previous 35-day cycle.
        assert report[21] == week, (book, report[21])
    assert next(lines, None) is None and rows == 48 and pages == 12
    print(f"PASS parent API: 4 sample books, {rows} ranked entries, {pages} pages, "
          "JSON escaping, week rollover, 12-word goal cap and rollback")


if __name__ == "__main__":
    if len(sys.argv) != 2 or not __debug__:
        sys.exit("Usage: python tests/family_check.py <family_data executable> (without -O)")
    check(Path(sys.argv[1]))
