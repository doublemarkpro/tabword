"""Check the four bundled book hashes, or refresh only their C++ index."""
import argparse
import hashlib
import json
import re
import subprocess
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CATALOG = ROOT / "src/catalog.h"
DECLARATION = re.compile(r"^constexpr uint8_t BookHashes\[4\]\[32\]=.*?;$", re.M)


def book_hashes():
    rows = []
    for code in ("3a", "3b", "4a", "4b"):
        source = ROOT / "books" / (code + ".wib")
        meta = json.loads(source.with_suffix(".json").read_text("utf-8"))
        data = source.read_bytes()
        digest = hashlib.sha256(data).digest()
        if (meta["book"], meta["bytes"], meta["sha256"]) != (code, len(data), digest.hex()):
            raise ValueError(f"Stale or invalid manifest for {code}")
        rows.append("{" + ",".join(map(str, digest)) + "}")
    return "constexpr uint8_t BookHashes[4][32]={" + ",".join(rows) + "};"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true", help="also update src/catalog.h")
    args = parser.parse_args()
    subprocess.run([sys.executable, "tools/sample_books.py", "check"], cwd=ROOT, check=True)
    old = CATALOG.read_text("utf-8")
    ui = (ROOT / "data/book.bin").read_bytes()
    info = json.loads((ROOT / "data/manifest.json").read_text("utf-8"))
    crc = "%08x" % zlib.crc32(ui)
    if (info["sha256"] != hashlib.sha256(ui).hexdigest() or info["crc32"] != crc
            or info["bytes"] != len(ui) or f"BookBytes={len(ui)}, BookCRC=0x{crc}u" not in old):
        raise SystemExit("UI resource mismatch. Rebuild tiles and run tools/pack.py.")
    new, n = DECLARATION.subn(book_hashes(), old)
    if n != 1:
        raise SystemExit("Unexpected header format")
    if old != new:
        if not args.write:
            raise SystemExit("Stale book hashes. Inspect your changes and run with --write.")
        CATALOG.write_text(new, encoding="utf-8", newline="\n")
        print("Updated", CATALOG.name)
    print("OK: 4 book hashes and UI index match.")


if __name__ == "__main__":
    main()
