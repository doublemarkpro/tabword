#!/usr/bin/env python3
"""Read and rebuild Tabword WSI2 sample books offline. Python 3.10+."""
from __future__ import annotations

import argparse
from array import array
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
from zlib import crc32

ROOT = Path(__file__).resolve().parents[1]
SLOTS = ("3a", "3b", "4a", "4b")
FIELDS = ("word", "zh", "pos", "ipa", "example", "example_zh")
HEADER = struct.Struct("<4s7I")
ROW = struct.Struct("<12I4B")
GLYPH = struct.Struct("<II5hxx")
MAX_SIZE = 12 * 1024 * 1024


def require(ok, why):
    if not ok:
        raise ValueError(why)


def load(path):
    return json.loads(path.read_text("utf-8"))


def save(path, obj):
    path.write_bytes((json.dumps(obj, indent=2, ensure_ascii=False) + "\n").encode("utf-8"))


def pcm_crc(data, crc):
    """Decode a separate, high-nibble-first IMA stream as on Tab5."""
    steps = (
        7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,
        60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,
        337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,
        1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,
        5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,
        16818,18500,20350,22385,24623,27086,29794,32767)
    delta = (-1,-1,-1,-1,2,4,6,8)
    pos = value = 0
    samples = array("h")
    for byte in data:
        for n in (byte >> 4, byte & 15):
            step = steps[pos]
            diff = step >> 3
            if n & 4:
                diff += step
            if n & 2:
                diff += step >> 1
            if n & 1:
                diff += step >> 2
            value = max(-32768, min(32767, value - diff if n & 8 else value + diff))
            samples.append(value)
            pos = max(0, min(88, pos + delta[n & 7]))
    require(max(samples) - min(samples) > 2000, "Silent or extremely quiet voice clip")
    if sys.byteorder == "big":
        samples.byteswap()
    return crc32(samples.tobytes(), crc)


def check_jpeg(data):
    require(data.startswith(b"\xff\xd8") and data.endswith(b"\xff\xd9"), "Invalid JPEG")
    p = 2
    while p + 10 < len(data) and data[p] == 0xff:
        tag = data[p + 1]
        size = int.from_bytes(data[p + 2:p + 4], "big")
        if tag == 0xc0:
            require(struct.unpack_from(">BHHB", data, p + 4) == (8, 288, 288, 3),
                    "Need 288 x 288, 8-bit colour JPEG")
            return
        if size < 2 or tag in (0xc2, 0xda):
            break
        p += 2 + size
    raise ValueError("Need a baseline JPEG")


def alphabet(titles, cards):
    text = "".join(titles) + "".join(c[key] for c in cards for key in FIELDS)
    return sorted({ord(ch) for ch in text if ord(ch) > 126})


def raster(codes, latin, chinese):
    """Optional. Regenerate glyphs only when adding new non-ASCII characters."""
    from PIL import ImageFont
    result = []
    for size, weight in ((40, 520), (56, 700)):
        fonts = []
        for filename in (latin, chinese):
            face = ImageFont.truetype(str(filename), size)
            try:
                axes = face.get_variation_axes()
            except OSError:
                axes = []
            if axes:
                settings = [a["default"] for a in axes]
                settings[0] = weight
                face.set_variation_by_axes(settings)
            fonts.append((face, bytes(face.getmask("\U0010ffff", mode="L"))))
        for cp in codes:
            face, missing = fonts[cp >= 0x3000]
            mask, (x, y) = face.getmask2(chr(cp), mode="L", anchor="ls")
            bitmap = bytes(mask)
            require(bitmap != missing, f"Missing glyph U+{cp:04X}")
            result.append((cp, x, y, *mask.size, round(face.getlength(chr(cp))), bitmap))
    return result


def read_glyphs(blob, start, count, floor):
    fonts = []
    for i in range(count * 2):
        cp, off, x, y, w, h, advance = GLYPH.unpack_from(blob, start + i * GLYPH.size)
        require(0 <= w <= 128 and 0 <= h <= 128 and 0 <= advance <= 128, "Bad glyph dimensions")
        require(floor <= off <= len(blob) - w * h, "Bad glyph pointer")
        fonts.append((cp, x, y, w, h, advance, blob[off:off + w * h]))
    return fonts


def append_fonts(blob, table, fonts):
    for j, (cp, x, y, w, h, advance, bitmap) in enumerate(fonts):
        GLYPH.pack_into(blob, table + j * GLYPH.size, cp, len(blob), x, y, w, h, advance)
        blob.extend(bitmap)


def unpack_blob(code, blob):
    require(HEADER.size <= len(blob) <= MAX_SIZE, f"Invalid {code} file size")
    magic, slot, size, crc, n, u, g, layout = HEADER.unpack_from(blob)
    require((magic, slot, size, crc) == (b"WSI2", SLOTS.index(code), len(blob), crc32(blob[16:])),
            f"Invalid {code} header or CRC")
    require(4 <= n <= 220 and 1 <= u <= (8 if slot == 0 else 6) and g <= 2200, "Bad table sizes")
    table = HEADER.size + 4 * u
    glyph_table = table + n * ROW.size
    floor = glyph_table + 2 * g * GLYPH.size
    require(floor < len(blob), "Truncated tables")

    def string(off):
        require(floor <= off < len(blob), "Bad string pointer")
        return blob[off:blob.index(0, off, off + 151)].decode("utf-8")

    titles = [string(off) for off in struct.unpack_from(f"<{u}I", blob, HEADER.size)]
    cards, media = [], []
    for i in range(n):
        row = ROW.unpack_from(blob, table + i * ROW.size)
        card = dict(zip(FIELDS, map(string, row[:6])))
        card.update(unit=row[12], group=row[13], related=row[14], visual=bool(row[15]))
        cards.append(card)
        items = []
        for j in (6, 8, 10):
            off, length = row[j:j + 2]
            require(floor <= off <= len(blob) - length, "Bad media pointer")
            items.append(blob[off:off + length])
        media.append(items)
    return titles, cards, media, read_glyphs(blob, glyph_table, g, floor)

def compile_book(code, info, cards, media, fonts):
    """Return the complete binary and the matching JSON metadata."""
    slot, titles, n = SLOTS.index(code), info["titles"], len(cards)
    require(1 <= len(titles) <= (8 if slot == 0 else 6), "Unsupported number of units")
    require(len(media) == n and 4 <= n <= 220, "Expected 4 to 220 complete cards")
    units = [sum(c["unit"] == u for c in cards) for u in range(len(titles))]
    require(min(units) > 0 and [u for u, count in enumerate(units) for _ in range(count)]
            == [c["unit"] for c in cards], "Order cards by unit starting at zero")
    words = [c["word"] for c in cards]
    require(len(set(w.lower() for w in words)) == n, "Duplicate headwords")
    count_visual = sum(bool(c["visual"]) for c in cards)
    require(not count_visual or count_visual >= 4, "Picture quizzes need at least 4 pictures")
    symbols = [f[0] for f in fonts]
    g = len(symbols) // 2
    require(g <= 2200 and symbols == sorted(set(symbols)) * 2, "Need 2 matching sorted font tables")
    missing = set(alphabet(titles, cards)) - set(symbols)
    require(not missing, f"New glyphs {''.join(map(chr, sorted(missing)))} need --fonts")
    table = HEADER.size + 4 * len(titles)
    font_table = table + n * ROW.size
    blob = bytearray(font_table + len(fonts) * GLYPH.size)

    def write(data):
        off = len(blob)
        blob.extend(data)
        return off

    def string(text, limit):
        raw = text.encode("utf-8")
        require(0 < len(raw) <= limit and min(raw) >= 32, f"Invalid or long text: {text!r}")
        return write(raw + b"\0")

    for i, title in enumerate(titles):
        struct.pack_into("<I", blob, HEADER.size + 4 * i, string(title, 60))
    pcm = 0
    totals = [0, 0, 0]
    for i, (card, parts) in enumerate(zip(cards, media)):
        w, example = card["word"], card["example"]
        require(w.isascii() and example.isascii() and any(x.isalpha() for x in w), w)
        require(w.lower() in example.lower(), f"Include {w} in its example")
        fields = [string(card[f], k) for f, k in zip(FIELDS, (30, 150, 150, 150, 62, 150))]
        require(len(parts) == 3, f"{w}: missing media")
        for j, data in enumerate(parts):
            if j == 0:
                check_jpeg(data)
            else:
                require(1000 < len(data) <= 64000, f"{w}: invalid IMA clip length")
                pcm = pcm_crc(data, pcm)
            fields.extend((write(data), len(data)))
            totals[j] += len(data)
        ROW.pack_into(blob, table + i * ROW.size, *fields, card["unit"], card["group"],
                      card["related"], int(bool(card["visual"])))
    fonts_start = len(blob)
    append_fonts(blob, font_table, fonts)
    require(len(blob) <= MAX_SIZE, "Book exceeds 12 MiB")
    layout = crc32(("\n".join(words) + str(units)).encode("utf-8"))
    struct.pack_into("<4I", blob, 16, n, len(titles), g, layout)
    crc = crc32(blob[16:])
    struct.pack_into("<4s3I", blob, 0, b"WSI2", slot, len(blob), crc)
    meta = dict(book=code, title=info["title"], cards=n, units=units, titles=titles,
                images=n, visual=count_visual, clips=n * 2, jpeg_bytes=totals[0],
                word_bytes=totals[1], sentence_bytes=totals[2], font_bytes=len(blob) - fonts_start,
                glyphs=g, bytes=len(blob), crc32=f"{crc:08x}", pcm_crc32=f"{pcm:08x}",
                sha256=sha256(blob).hexdigest(), credits=info["credits"])
    return bytes(blob), meta


def export(folder, info, cards, media, fonts):
    folder.mkdir(parents=True, exist_ok=True)
    save(folder / "book.json", info)
    save(folder / "course.json", cards)
    for i, (image, word, sentence) in enumerate(media):
        for suffix, data in ((".jpg", image), ("w.ima", word), ("s.ima", sentence)):
            (folder / f"{i:03}{suffix}").write_bytes(data)
    # The cached font data is portable. Its offsets are relative to glyphs.bin.
    cached = bytearray(4 + len(fonts) * GLYPH.size)
    struct.pack_into("<I", cached, 0, len(fonts) // 2)
    append_fonts(cached, 4, fonts)
    (folder / "glyphs.bin").write_bytes(cached)


def from_folder(folder, font_paths):
    info, cards = load(folder / "book.json"), load(folder / "course.json")
    media = [[(folder / f"{i:03}{ext}").read_bytes() for ext in (".jpg", "w.ima", "s.ima")]
             for i in range(len(cards))]
    if font_paths:
        fonts = raster(alphabet(info["titles"], cards), *font_paths)
    else:
        raw = (folder / "glyphs.bin").read_bytes()
        count = struct.unpack_from("<I", raw)[0]
        require(count <= 2200, "Too many glyphs")
        fonts = read_glyphs(raw, 4, count, 4 + 2 * count * GLYPH.size)
    return info, cards, media, fonts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["check", "unpack", "pack"])
    parser.add_argument("--books", type=Path, default=ROOT / "books", help="WSI2 directory")
    parser.add_argument("--source", type=Path, default=ROOT / "samples", help="Editable directory")
    parser.add_argument("--slot", choices=SLOTS, help="Only process one slot")
    parser.add_argument("--fonts", nargs=2, metavar=("LATIN", "CHINESE"), type=Path,
                        help="With pack: rasterize new glyphs using Pillow and two local fonts")
    parser.add_argument("--replace", action="store_true", help="Allow overwriting the output")
    args = parser.parse_args()
    for code in (args.slot,) if args.slot else SLOTS:
        path, folder = args.books / f"{code}.wib", args.source / code
        metadata = path.with_suffix(".json")
        if args.action == "pack":
            require(args.replace or not (path.exists() or metadata.exists()),
                    f"{code} already exists. Choose a new --books directory or use --replace")
            data, meta = compile_book(code, *from_folder(folder, args.fonts))
            unpack_blob(code, data)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            save(metadata, meta)
        else:
            data, meta = path.read_bytes(), load(metadata)
            require(sha256(data).hexdigest() == meta["sha256"], f"{code}: SHA-256 mismatch")
            titles, cards, media, fonts = unpack_blob(code, data)
            info = dict(title=meta["title"], titles=titles, credits=meta["credits"])
            rebuilt, computed = compile_book(code, info, cards, media, fonts)
            require(rebuilt == data and computed == meta, f"{code}: metadata or round trip mismatch")
            if args.action == "unpack":
                require(args.replace or not folder.exists(), f"{folder} exists. Use --replace to overwrite")
                export(folder, info, cards, media, fonts)
        print(f"{code}: {meta['cards']} cards, {meta['clips']} clips, {meta['bytes']} bytes, "
              f"SHA-256 {meta['sha256']}")


if __name__ == "__main__":
    main()
