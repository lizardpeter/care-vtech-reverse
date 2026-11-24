#!/usr/bin/env python3
"""End-to-end frame export with generated tile data, not retail graphics."""
import array
import pathlib
import subprocess
import sys
import tempfile


def main():
    exe = pathlib.Path(sys.argv[1]).resolve()
    rom = bytearray(0x600000)
    ram = array.array('H', [0]) * 0x8000
    segment = 0x1000
    tile_base = segment * 0x80
    for tile, byte in [(1, 0x11), (2, 0x02), (3, 0x33)]:
        p = tile_base + tile * 32
        rom[p:p + 32] = bytes([byte]) * 32
    ram[0x2812] = 1
    ram[0x2813] = 0xE
    ram[0x2814] = 0x1000
    ram[0x1000] = 1
    ram[0x2818] = 0x1001
    ram[0x2819] = 0xE
    ram[0x281A] = 0x1001
    ram[0x1001] = 2
    ram[0x2820] = ram[0x2821] = ram[0x2822] = segment
    ram[0x2842] = 3
    ram[0x2C00:0x2C04] = array.array('H', [3, 16, 24, 0x2001])
    ram[0x2B00:0x2B04] = array.array('H', [0x8000, 0x7C00, 0x03E0, 0x001F])
    header = b'P6\n320 256\n255\n'
    with tempfile.TemporaryDirectory() as tmp:
        root = pathlib.Path(tmp)
        rom_file = root / 'fixture.bin'
        snapshot = root / 'snapshot.bin'
        output = root / 'frame.ppm'
        rom_file.write_bytes(rom)

        def run():
            words = ram[:]
            if sys.byteorder != 'little':
                words.byteswap()
            snapshot.write_bytes(words.tobytes())
            output.unlink(missing_ok=True)
            return subprocess.run([str(exe), str(rom_file), str(snapshot), str(output)],
                                  capture_output=True, text=True, timeout=30)

        result = run()
        assert result.returncode == 0, result.stderr
        expected = bytearray()
        for y in range(256):
            for x in range(320):
                if 16 <= x < 24 and 24 <= y < 32:
                    expected += b'\x00\x00\xff'
                elif x % 2:
                    expected += b'\x00\xff\x00'
                else:
                    expected += b'\xff\x00\x00'
        assert output.read_bytes() == header + expected
        # A tile at a logical RAM address must use the snapshot, not ROM.
        ram[0x2819] = ram[0x2842] = 0
        ram[0x2820] = 0x100
        ram[0x4010:0x4020] = array.array('H', [0x3333]) * 16
        assert run().returncode == 0
        assert output.read_bytes() == header + b'\x00\x00\xff' * (320 * 256)
        for control, tile in [(0, 1), (0x1E, 1), (0xF, 1), (0xE, 1)]:
            ram[0x2813] = control
            ram[0x2814] = 0xFFFF if control == 0xE else 0x1000
            ram[0x1000] = tile
            result = run()
            assert result.returncode == 3 and not output.exists(), result.stdout
        ram[0x2813] = 0xE
        ram[0x2814] = 0x1000
        ram[0x2820] = 0xFFFF
        assert run().returncode == 3 and not output.exists()
    print('Both 81920-pixel frames matched exactly; 5 invalid/unsupported snapshots rejected')


if __name__ == '__main__':
    main()
