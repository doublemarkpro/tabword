"""PlatformIO post-configuration for the original (pre-3.0) ESP32-P4 Tab5."""
import os

Import("env")  # noqa: F821  (provided by SCons)

# Interpose only the DPI allocator, not M5GFX panel / power initialization.
env.Append(LINKFLAGS=["-Wl,--wrap=esp_lcd_new_panel_dpi"])

# GCC does not report .incbin inputs in its dependency file.
env.Depends("$BUILD_DIR/src/assets.S.o", "$PROJECT_DIR/data/book.bin")

# Arduino normally writes an OTA selector at 0xe000. That would overlap NVS.
# Tabword stores the OTA selector at 0xfd0000 instead.
env.Replace(FLASH_EXTRA_IMAGES=[
    (offset, path) for offset, path in env.get("FLASH_EXTRA_IMAGES", [])
    if os.path.basename(str(path)) != "boot_app0.bin"
])
flags = env.get("UPLOADERFLAGS", [])
for i in range(len(flags) - 1, 0, -1):
    if os.path.basename(str(flags[i])) == "boot_app0.bin":
        del flags[i - 1:i + 1]
        break

# Mirror esp32p4_es/sdkconfig's revision range in the executable header.
action = env["BUILDERS"]["ElfToBin"].action
action.cmd_list = action.cmd_list.replace(
    "elf2image ", "elf2image --min-rev-full 1 --max-rev-full 199 ", 1
)
