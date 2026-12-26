"""Check a PlatformIO Tab5 build and export only matching, complete images."""
from hashlib import sha256
from pathlib import Path
import json
import re
import struct
import zlib


def check(test, reason):
    if not test:
        raise SystemExit("Image check failed: " + reason)


def check_esp_image(image, name):
    check(len(image) > 64 and image[0] == 0xE9, name + " header")
    check(struct.unpack_from("<H", image, 12)[0] == 18, name + " is not ESP32-P4")
    check(image[3] >> 4 == 4, name + " requires 16 MB flash")
    check(image[23] == 1 and image[-32:] == sha256(image[:-32]).digest(), name + " digest")


def package(root):
    build = root / ".pio" / "build" / "tab5"
    boot = (build / "bootloader.bin").read_bytes()
    table = (build / "partitions.bin").read_bytes()
    app = (build / "firmware.bin").read_bytes()
    factory = (build / "firmware.factory.bin").read_bytes()
    book = (root / "data" / "book.bin").read_bytes()
    catalog = (root / "src" / "catalog.h").read_text(encoding="utf-8")
    info = re.search(r"BookBytes\s*=\s*(\d+),\s*BookCRC\s*=\s*0x([0-9a-fA-F]+)", catalog)
    check(info and int(info[1]) == len(book) and int(info[2], 16) == zlib.crc32(book),
          "book.bin and catalog.h were not built together")
    manifest = root / "data" / "manifest.json"
    if manifest.exists():
        check(sha256(book).hexdigest() == json.loads(manifest.read_text(encoding="utf-8"))["sha256"],
              "manifest does not match book.bin")
    check_esp_image(boot, "bootloader")
    check_esp_image(app, "application")
    check(app[0xB0:0xD0] == sha256((build / "firmware.elf").read_bytes()).digest(),
          "application does not match the linked ELF")
    check(struct.unpack_from("<HH", app, 15) == (1, 199), "unexpected P4 revision range")
    check(0 < len(app) <= 0x7E0000, "application does not fit")
    check(book and book in app, "application does not contain the current book.bin")
    check(len(boot) <= 0x6000 and len(table) <= 0x1000, "bootloader/partition table overlap")
    for index, expected in enumerate([
        (0x50AA, 1, 2, 0x9000, 0x7000),
        (0x50AA, 0, 16, 0x10000, 0x7E0000),
        (0x50AA, 0, 17, 0x7F0000, 0x7E0000),
        (0x50AA, 1, 0, 0xFD0000, 0x2000),
        (0x50AA, 1, 3, 0xFF0000, 0x10000),
    ]):
        check(struct.unpack_from("<HBBII", table, 32 * index) == expected, f"partition {index}")
    check(table[160:162] == b"\xeb\xeb", "unexpected sixth partition")
    check(factory[0x2000:0x2000 + len(boot)] == boot, "bootloader offset 0x2000")
    check(factory[0x8000:0x8000 + len(table)] == table, "partition table offset 0x8000")
    check(factory[0x9000:0x10000] == b"\xff" * 0x7000, "NVS is not blank")
    check(factory[0x10000:] == app, "application offset 0x10000")
    out = root / "firmware"
    out.mkdir(exist_ok=True)
    hashes = []
    for kind, blob in [("factory", factory), ("app", app)]:
        name = f"Tab5-Word-Isle.{kind}.bin"
        (out / name).write_bytes(blob)
        hashes.append(f"{sha256(blob).hexdigest()}  {name}\n")
        print(f"{name}   {len(blob):,} bytes")
    (out / "SHA256SUMS.txt").write_text("".join(hashes), encoding="ascii")
    print(f"Verified ESP32-P4 ES, 16 MB. Free app space: {0x7E0000-len(app):,} bytes.")


if __name__ == "__main__":
    package(Path(__file__).resolve().parents[1])
