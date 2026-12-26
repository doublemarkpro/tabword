"""Exercise the sample books, UI, progress and recovery logic without a device."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
work = root / ".work/desktop"
work.mkdir(parents=True, exist_ok=True)
suffix = ".exe" if os.name == "nt" else ""
zig = root / ".work/deps/ziglang" / ("zig" + suffix)
compiler = os.environ.get("CXX") or os.environ.get("ZIG") or (str(zig) if zig.is_file() else shutil.which("zig"))
compiler = compiler or shutil.which("g++") or shutil.which("clang++")
if not compiler:
    sys.exit("Install Zig, GCC or Clang, or set CXX to a C++17 compiler.")
cmd = [compiler]
if Path(compiler).stem.lower() == "zig":
    cmd.extend(["c++", "-fno-rtti", "-fno-exceptions"])
env = dict(os.environ, TMP=str(work), TEMP=str(work), TMPDIR=str(work),
           ZIG_LOCAL_CACHE_DIR=str(work / "zig-local"), ZIG_GLOBAL_CACHE_DIR=str(work / "zig-cache"))
for name in ("headphones", "speaker_health", "sample_audio", "games", "daily_limit",
             "family_data", "touch_lock", "lock_meter", "book_progress",
             "book_overview", "reset_learning", "reset_storage", "progress_ui"):
    exe = work / (name + suffix)
    subprocess.run([*cmd, "-std=c++17", "-Wall", "-Wextra", "-O2", "-DISLE_TEST",
                    f"tests/{name}.cpp", "-o", str(exe)], env=env, cwd=root, check=True)
    test = [str(exe)]
    if name == "family_data":
        test = [sys.executable, "tests/family_check.py", str(exe)]
    elif name == "sample_audio":
        for book in ("3a", "3b", "4a", "4b"):
            meta = json.loads((root / "books" / (book + ".json")).read_text("utf-8"))
            test.extend([book, meta["pcm_crc32"]])
    subprocess.run(test, env=env, cwd=root, check=True)
