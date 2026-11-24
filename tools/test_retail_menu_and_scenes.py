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

MENU_STATES = {
    (0x1D, 0): "3f1b5ee4ac8e8c2c2cf71f391d622ebef2de18df66a66530abc3f20e301723bb",
    (0x1D, 1): "3750e3d89165beab9906e5e41e11ae6962b0a161f36c93bd5f6271de07c1239d",
    (0x1D, 2): "468ef998a1409672c9f8316ce5a929c356ea465323aa38febe3e66063d5874f9",
    (0x0F, 0): "6b5611e3e5c63a508f422fd3962fc751cf67dab65426ef3c010b84730a304cb5",
    (0x0F, 1): "3213f0ec46fccd1a9a55c4882979ff23fba56f8ce4f8874a9d351761e7cac5d9",
    (0x10, 0): "3da0070d4fc1c44799d8b33085749082fc3576de25a45cd6ad7cc8fb1d102535",
    (0x10, 1): "fbd4f8f4e95edebe7fb5ba74d9fc05f66106fdda4847c43f0662b32d7de576f2",
    (0x1A, 0): "20831d97f2e9f97b7dd3239a8c9bb59fdabc9eac2a22e38b4029af65ddebfb40",
    (0x1A, 1): "add5da1b46e5b7f7fee9b4392fefa763604a063216bfdb0d561fb71e5fd05af8",
    (0x20, 0): "2f8b0d76e04bdba6982e05b19c96cfdd128cae1cccfa5b843173a70c315d4812",
    (0x20, 1): "a8d262a9c4acd1cfd0827625c899e4b2d410a1d7407d9f570fcfa9121a90a80b",
}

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
        for (mode, selection), digest in MENU_STATES.items():
            out = pathlib.Path(directory) / f"menu-{mode:02x}-{selection}.ppm"
            subprocess.run([str(scene), str(rom), f"{mode:x}", str(out), str(selection)], check=True, timeout=30)
            assert hashlib.sha256(out.read_bytes()).hexdigest() == digest, (mode, selection)
    print("4 retail menu routes, 39 backgrounds and 11 sprite-composited menu frames passed")

if __name__ == "__main__":
    main()
