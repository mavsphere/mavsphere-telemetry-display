# PlatformIO pre-build script for the ESP32-C3 round board.
#
# TFT_eSPI (2.5.x) sets "#define SPI_PORT SPI2_HOST" for Arduino-ESP32 2.x on
# the C3. SPI2_HOST is 1, but the core's C3 headers define
#   REG_SPI_BASE(i) = ((i) == 2) ? DR_REG_SPI2_BASE : 0
# so the SPI register pointers become 0x0 + offset, and the first write to the
# display (tft.init()) is a store to address 0x10: "Store access fault",
# boot loop, black screen. The library's own Arduino-3 branch uses 2, which is
# the right value here too. This patches the downloaded copy in .pio/libdeps;
# it does nothing if the line is not there (fixed upstream, or already patched).
import os
import re

try:
    Import("env")  # noqa: F821  (provided by PlatformIO/SCons)
    libdeps = env.subst("$PROJECT_LIBDEPS_DIR")  # noqa: F821
    pioenv = env.subst("$PIOENV")  # noqa: F821
    roots = [os.path.join(libdeps, pioenv)]
except NameError:  # run by hand: python3 patch_tft_espi.py <libdeps/env dir>
    import sys
    roots = sys.argv[1:]

PATTERN = re.compile(r"^(\s*#\s*define\s+SPI_PORT\s+)SPI2_HOST\b", re.M)


def patch(path):
    with open(path, "r", encoding="utf-8", errors="surrogateescape") as f:
        text = f.read()
    new, n = PATTERN.subn(r"\g<1>2 /* patched by tools/patch_tft_espi.py */", text)
    if n:
        with open(path, "w", encoding="utf-8", errors="surrogateescape") as f:
            f.write(new)
        print("patch_tft_espi: SPI_PORT set to 2 in %s" % path)
    return n


for root in roots:
    header = os.path.join(root, "TFT_eSPI", "Processors", "TFT_eSPI_ESP32_C3.h")
    if os.path.isfile(header):
        patch(header)
