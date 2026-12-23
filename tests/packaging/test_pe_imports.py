"""Check the DLL search of the Windows package with tiny fake programs."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'packaging'))
from pe_imports import imported_dlls, missing_dlls


def write_program(path, dlls):
    """A 32 bit PE with one section that holds only an import table."""
    table = bytearray(20 * (len(dlls) + 1))
    names = b''
    for index, name in enumerate(dlls):
        struct.pack_into('<I', table, index * 20 + 12, 0x1000 + len(table) + len(names))
        names += name.encode('ascii') + b'\0'
    body = bytes(table) + names
    header = bytearray(0x200)
    struct.pack_into('<I', header, 0x3C, 0x40)
    header[0x40:0x44] = b'PE\0\0'
    struct.pack_into('<HH', header, 0x44, 0x14C, 1)
    struct.pack_into('<H', header, 0x54, 0xE0)
    struct.pack_into('<H', header, 0x58, 0x10B)
    struct.pack_into('<II', header, 0x58 + 104, 0x1000, len(table))
    struct.pack_into('<IIII', header, 0x58 + 0xE0 + 8, len(body), 0x1000, len(body), 0x200)
    path.write_bytes(bytes(header) + body)


class ImportTests(unittest.TestCase):
    def test_missing_dlls_are_followed_through_other_dlls(self):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            write_program(folder / 'spider.exe', ['KERNEL32.dll', 'libz-1.dll', 'SDL3.dll'])
            write_program(folder / 'sdl3.DLL', ['USER32.dll', 'deeper.dll'])
            self.assertEqual(imported_dlls(folder / 'spider.exe'), ['KERNEL32.dll', 'libz-1.dll', 'SDL3.dll'])
            self.assertEqual(sorted(missing_dlls(folder, ['spider.exe'])), ['deeper.dll', 'libz-1.dll'])
            write_program(folder / 'libz-1.dll', [])
            write_program(folder / 'deeper.dll', ['libz-1.dll'])
            self.assertEqual(missing_dlls(folder, ['spider.exe']), [])


if __name__ == '__main__':
    unittest.main()
