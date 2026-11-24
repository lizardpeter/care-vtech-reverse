#!/usr/bin/env python3
"""Optional real-ROM gate: verify the image and render all initial backgrounds.

The recorded digest is a native-renderer regression baseline, NOT a retail
hardware screenshot comparison. Never commit the original cartridge.
"""
import hashlib
import pathlib
import subprocess
import sys
import tempfile

KNOWN = {
    0x600000: "9ed818d73b64da2497036ec80c95e51e1b31c1f90af37286e3420bb9da7a1bfe",
    0x800000: "e310ba8ad439da6bb07d5edfea9248b9d305bd27df2dd54ce9884c2c9c27323e",
}
MENU = "d095ed4aa5e998d0a00c847576cd1979a70ac4bd50bcddc2432287328f5cab8b"

def main():
    menu, scene, rom = map(lambda p: pathlib.Path(p).resolve(), sys.argv[1:])
    data = rom.read_bytes()
    if hashlib.sha256(data).hexdigest() != KNOWN.get(len(data)):
        raise SystemExit("Not the verified USA two-chip logical cartridge")
    for commands, target in [
        ("confirm\n", "0xf"), ("saved\nconfirm\n", "0x10"),
        ("down\nconfirm\n", "0x1a"), ("down\ndown\nconfirm\n", "0x20"),
    ]:
        result = subprocess.run([str(menu), str(rom)], input=commands, text=True,
                                capture_output=True, timeout=30, check=True)
        assert "original transition target: " + target + " resource:" in result.stdout.lower()
    with tempfile.TemporaryDirectory() as directory:
        for mode in range(39):
            out = pathlib.Path(directory) / f"{mode:02x}.ppm"
            subprocess.run([str(scene), str(rom), f"{mode:x}", str(out)], check=True, timeout=30)
            frame = out.read_bytes()
            header = b"P6\n320 256\n255\n"
            assert frame.startswith(header) and len(frame) == len(header) + 320 * 256 * 3
            if mode == 0x1D:
                assert hashlib.sha256(frame).hexdigest() == MENU
    print("4 retail menu routes and 39 original-ROM background exports passed")

if __name__ == "__main__":
    main()
