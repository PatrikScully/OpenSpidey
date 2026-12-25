"""Small synthetic BIN/CUE discs cover the Enter Electro import without game files."""

import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import time
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "platform/launcher"))
import assets
import enter_electro

BLOCK, RAW = 2048, 2352
PROGRAM = b"PS-X EXE" + b"test program" * 200
WAD = b"a" * 3000 + b"\x00" * 1096 + b"b" * 500
HED = (b"sfx.vab\x00" + struct.pack("<II", 0, 3000) + b"one.psx\x00" + struct.pack("<II", 4096, 500)
       + b"TWO.psx1\x00\x00\x00\x00" + struct.pack("<II", 4096, 500) + b"one.psx\x00" + struct.pack("<II", 0, 5) + b"\xff")
CNF = b"BOOT = cdrom:\\SLES_036.23;1\r\nTCB = 4\r\n"
FORM2 = object()
SECTORS = 48


def edc(data):
    """Plain bit by bit version, so the test does not trust the tables."""
    value = 0
    for byte in data:
        value ^= byte
        for unused in range(8):
            value = value >> 1 ^ (0xD8018001 if value & 1 else 0)
    return struct.pack("<I", value)


def raw_sector(number, data, form2=False):
    total = number + 150
    address = bytes(int("%02d" % part, 16) for part in (total // 4500, total // 75 % 60, total % 75))
    sub = (b"\x01\x00\x20\x00" if form2 else b"\x00\x00\x08\x00") * 2
    if form2:
        return b"\x00" + b"\xff" * 10 + b"\x00" + address + b"\x02" + sub + data.ljust(2324, b"v") + b"\x00" * 4
    body = sub + data.ljust(BLOCK, b"\x00")
    return b"\x00" + b"\xff" * 10 + b"\x00" + address + b"\x02" + body + edc(body) + b"\x00" * 276


def record(name, extent, size, flags=0):
    name = name if isinstance(name, bytes) else name.encode("ascii")
    result = bytearray(33 + len(name) + (len(name) % 2 == 0)) + b"\x00\x00\x00\x00\x0d\x55XA" + b"\x00" * 6
    result[0] = len(result)
    struct.pack_into("<I", result, 2, extent)
    struct.pack_into(">I", result, 6, extent)
    struct.pack_into("<I", result, 10, size)
    struct.pack_into(">I", result, 14, size)
    result[25] = flags
    result[32] = len(name)
    result[33:33 + len(name)] = name
    return bytes(result)


def make_disc(path, changes=None):
    """Write a raw image. Returns the first sector of every file."""
    files = {"SYSTEM.CNF": CNF, "SLES_036.23": PROGRAM, "CD.HED": HED, "CD.WAD": WAD, "SPIDER.WAV": b"RIFF",
             "COMPILED.XA": FORM2, "CINEMAS/E1M0.STR": FORM2, "HEADLINE/HL_E1M4.STR": FORM2}
    files.update(changes or {})
    files = {name: data for name, data in files.items() if data is not None}
    image, folders, starts = {}, {"": 20, "CINEMAS": 21, "HEADLINE": 22}, {}
    listing = {name: record(b"\x00", sector, BLOCK, 2) + record(b"\x01", 20, BLOCK, 2) for name, sector in folders.items()}
    listing[""] += record("CINEMAS", 21, BLOCK, 2) + record("HEADLINE", 22, BLOCK, 2)
    sector = 24
    for name, data in files.items():
        folder, unused, leaf = name.rpartition("/")
        starts[name] = sector
        size = 3 * BLOCK if data is FORM2 else len(data)
        listing[folder] += record(leaf + ";1", sector, size)
        for index in range((size + BLOCK - 1) // BLOCK):
            image[sector] = (b"%d" % index, index != 1) if data is FORM2 else (data[index * BLOCK:(index + 1) * BLOCK], False)
            sector += 1
    volume = bytearray(BLOCK)
    volume[0:7] = b"\x01CD001\x01"
    volume[80:88] = struct.pack("<I", SECTORS) + struct.pack(">I", SECTORS)
    volume[128:132] = b"\x00\x08\x08\x00"
    root = record(b"\x00", 20, BLOCK, 2)[:34]
    volume[156:190] = b"\x22" + root[1:]
    image[16], image[17] = (bytes(volume), False), (b"\xffCD001\x01", False)
    image.update({sector: (listing[name], False) for name, sector in folders.items()})
    assert sector <= SECTORS
    path.write_bytes(b"".join(raw_sector(number, *image.get(number, (b"", False))) for number in range(SECTORS)))
    return starts


class EnterElectroTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="openspidey-sm2-test-")
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name).resolve()
        self.folder = self.root / "my discs"
        self.folder.mkdir()
        self.bin = self.folder / "Enter Electro (Europe).bin"
        self.cue = self.folder / "Enter Electro (Europe).cue"
        self.destination = self.root / "data/games/sm2"
        self.starts = make_disc(self.bin)
        self.write_cue()
        supported = mock.patch.object(enter_electro.ELECTRO, "sha256", hashlib.sha256(PROGRAM).hexdigest())
        supported.start()
        self.addCleanup(supported.stop)

    def write_cue(self, text=None):
        self.cue.write_text(text or 'FILE "%s" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n' % self.bin.name)

    def damage(self, sector, offset):
        image = bytearray(self.bin.read_bytes())
        image[sector * RAW + offset] ^= 1
        self.bin.write_bytes(image)

    def assert_rejected(self, message, path=None):
        with self.assertRaisesRegex(assets.AssetError, message):
            enter_electro.import_disc(path or self.cue, self.destination)
        self.assertFalse(self.destination.exists())

    def test_import_installs_the_documented_layout(self):
        image = self.bin.read_bytes()
        for selected in (self.cue, self.bin):
            with self.subTest(selected=selected.suffix):
                progress = []
                result = enter_electro.import_disc(selected, self.destination, lambda *event: progress.append(event))
                self.assertEqual(result, self.destination)
                found = {path.relative_to(result).as_posix() for path in result.rglob("*") if path.is_file()}
                raw = {"COMPILED.XA", "CINEMAS/E1M0.STR", "HEADLINE/HL_E1M4.STR"}
                plain = {"SYSTEM.CNF": CNF, "SLES_036.23": PROGRAM, "CD.HED": HED, "CD.WAD": WAD}
                self.assertEqual(found, raw | set(plain) | {assets.MANIFEST_NAME})
                for name, data in plain.items():
                    self.assertEqual((result / name).read_bytes(), data)
                for name in raw:
                    start = self.starts[name] * RAW
                    self.assertEqual((result / name).read_bytes(), image[start:start + 3 * RAW])
                manifest = json.loads((result / assets.MANIFEST_NAME).read_text())
                self.assertEqual((manifest["version"], manifest["source"]["path"]), (1, str(self.bin)))
                self.assertEqual(set(manifest["sha256"]), raw | set(plain))
                self.assertEqual(progress[-1][0], progress[-1][1])

    def test_cache_repair_and_saves(self):
        enter_electro.import_disc(self.cue, self.destination)
        saves = self.destination / "save"
        saves.mkdir()
        (saves / "SLOT").write_bytes(b"progress")
        with mock.patch.object(assets, "_copy_asset", side_effect=AssertionError("Cache was copied again")):
            enter_electro.import_disc(self.bin, self.destination)
        movie = self.destination / "CINEMAS/E1M0.STR"
        original = movie.read_bytes()
        movie.write_bytes(b"x" * len(original))
        enter_electro.import_disc(self.cue, self.destination)
        self.assertEqual(movie.read_bytes(), original)
        self.assertEqual((saves / "SLOT").read_bytes(), b"progress")

    def test_cancel_space_and_lock(self):
        progress = []
        with self.assertRaises(assets.ImportCancelled):
            enter_electro.import_disc(self.cue, self.destination, lambda *event: progress.append(event),
                                      lambda: bool(progress and progress[-1][0]))
        self.assertFalse(self.destination.exists())
        self.assertEqual([entry.name for entry in self.destination.parent.iterdir()], [".sm2.import-lock"])
        usage = shutil.disk_usage(self.root)
        with mock.patch.object(assets.shutil, "disk_usage", return_value=usage._replace(free=0)):
            self.assert_rejected("free space")
        with assets._import_lock(self.destination):
            self.assert_rejected("Another asset import")

    def test_cue_names(self):
        lower = 'FILE %s BINARY\nTRACK 01 MODE2/2352\nINDEX 01 00:00:00\n'
        nested = self.folder / "sub"
        nested.mkdir()
        shutil.copyfile(self.bin, nested / "disc.bin")
        for name in (self.bin.name, '"%s"' % self.bin.name.upper(), '"sub\\disc.bin"', "sub/disc.bin"):
            with self.subTest(name=name):
                self.write_cue(lower % name)
                self.assertIn("CD.WAD", enter_electro.inspect_disc(self.cue)["files"])
        self.cue.write_bytes(b"\xef\xbb\xbf" + (lower % "sub/disc.bin").encode())
        enter_electro.inspect_disc(self.cue)
        shutil.copyfile(self.bin, self.root / "outside.bin")
        for name in ("../outside.bin", str(self.root / "outside.bin"), "C:\\outside.bin", "..\\outside.bin"):
            with self.subTest(name=name):
                self.write_cue(lower % ('"%s"' % name))
                self.assert_rejected("outside its own folder")
        if os.name != "nt":
            (self.folder / "link.bin").symlink_to(self.root / "outside.bin")
            self.write_cue(lower % "link.bin")
            self.assert_rejected("outside its own folder")
        self.write_cue(lower % "gone.bin")
        with self.assertRaisesRegex(enter_electro.ImageMissing, "gone.bin"):
            enter_electro.inspect_disc(self.cue)

    def test_cue_tracks(self):
        name = 'FILE "%s" BINARY\n' % self.bin.name
        data = "TRACK 01 MODE2/2352\nINDEX 01 00:00:00\n"
        for text, message in (("", "does not list"), (data, "TRACK line"), (name, "does not list"),
                              (name + data.replace("MODE2/2352", "MODE1/2048"), "raw BIN/CUE"),
                              (name + data.replace("MODE2/2352", "AUDIO"), "raw BIN/CUE"),
                              (name.replace("BINARY", "WAVE") + data, "raw BIN/CUE"),
                              (name + data.replace("00:00:00", "00:02:00"), "does not start"),
                              (name + data.replace("00:00:00", "00:00:75"), "INDEX line"),
                              (name + "TRACK 01 MODE2/2352\n", "does not start"),
                              ("FILE \"broken\n" + data, "FILE line"),
                              (name + data + "TRACK 02 MODE2/2352\nINDEX 01 00:00:40\n", "more than one data track"),
                              (name + data + "TRACK 02 AUDIO\nINDEX 01 00:00:30\n", "incomplete"),
                              ("REM" + " " * 70000, "too large")):
            with self.subTest(message=message, text=text[:80]):
                self.write_cue(text or "\n")
                self.assert_rejected(message)
        for line in ('FILE "a.bin"', 'FILE "" BINARY', "FILE a.bin", "FILE", "FILE a" + " " * 60000 + 'x y"\x1f'):
            with self.subTest(line=line[:20]):
                started = time.monotonic()
                self.write_cue(line + "\n" + data)
                with self.assertRaises(assets.AssetError):
                    enter_electro.inspect_disc(self.cue)
                self.assertLess(time.monotonic() - started, 2)
        self.bin.write_bytes(self.bin.read_bytes() + b"audio".ljust(RAW * 4, b"\x00"))
        self.write_cue(name + data + "TRACK 02 AUDIO\nINDEX 00 00:00:48\nINDEX 01 00:00:50\n")
        self.assertIn("CD.WAD", enter_electro.inspect_disc(self.cue)["files"])

    def test_other_images_are_explained(self):
        raw = self.bin.read_bytes()
        iso = self.folder / "disc.iso"
        iso.write_bytes(b"".join(raw[start + 24:start + 24 + BLOCK] for start in range(0, len(raw), RAW)))
        self.assert_rejected("needs a BIN/CUE", iso)
        text = self.folder / "notes.bin"
        text.write_bytes(b"hello" * 100)
        self.assert_rejected("not a BIN/CUE", text)
        self.assert_rejected("not a folder", self.folder)
        self.bin.write_bytes(raw[:-100])
        self.assert_rejected("incomplete")
        self.bin.write_bytes(raw[:-RAW * 4])
        self.assert_rejected("incomplete")

    def test_other_versions_are_explained(self):
        for changes, message in (({"SYSTEM.CNF": CNF.replace(b"SLES_036.23", b"SLUS_999.99")}, "SLUS_999.99.*European"),
                                 ({"SYSTEM.CNF": None}, "not a disc image of"), ({"SYSTEM.CNF": b"nothing"}, "not a disc image of"),
                                 ({"SLES_036.23": PROGRAM + b"patch"}, "damaged or changed"),
                                 ({"COMPILED.XA": None}, "COMPILED.XA is missing"),
                                 ({"CINEMAS/E1M0.STR": None}, "CINEMAS movies are missing"), ({"CD.WAD": None}, "CD.WAD is missing")):
            with self.subTest(message=message):
                make_disc(self.bin, changes)
                self.assert_rejected(message)

    def test_disc_of_the_first_game(self):
        disc = enter_electro.SPIDER_MAN
        target = self.root / "data/games/sm1-ps1"
        with self.assertRaisesRegex(assets.AssetError, "SLES_036.23.*SLES-02886"):
            enter_electro.import_disc(self.cue, target, disc=disc)
        self.assertFalse(target.exists())
        make_disc(self.bin, {"SYSTEM.CNF": CNF.replace(b"SLES_036.23", b"SLES_028.86"), "SLES_036.23": None, "SLES_028.86": PROGRAM,
                             "COMPILED.XA": None, "HEADLINE/HL_E1M4.STR": None})
        with self.assertRaisesRegex(assets.AssetError, "damaged or changed.*SLES-02886"):
            enter_electro.import_disc(self.cue, target, disc=disc)
        with mock.patch.object(disc, "sha256", hashlib.sha256(PROGRAM).hexdigest()):
            enter_electro.import_disc(self.cue, target, disc=disc)
            self.assertEqual(enter_electro.validate_ps1_dir(target), target)
            with self.assertRaises(assets.AssetError):
                enter_electro.validate_sm2_dir(target)
            self.assertEqual((target / "CD.WAD").read_bytes(), WAD)
            (target / "CINEMAS/E1M0.STR").unlink()
            with self.assertRaisesRegex(assets.AssetError, "E1M0.STR is missing"):
                enter_electro.validate_ps1_dir(target)
        with self.assertRaisesRegex(assets.AssetError, "PlayStation version of Spider-Man is not installed"):
            enter_electro.validate_ps1_dir("")

    def test_damaged_sectors(self):
        for name, sector, offset in (("data", self.starts["CD.WAD"] + 1, 100), ("EDC", self.starts["CD.WAD"], 2072),
                                     ("sync", self.starts["COMPILED.XA"], 5), ("address", self.starts["COMPILED.XA"] + 1, 14),
                                     ("directory", 20, 60)):
            with self.subTest(fault=name):
                make_disc(self.bin)
                self.damage(sector, offset)
                self.assert_rejected("Sector %d .*damaged" % sector)
        # Movie data has no strict check: one bad sector only shows in the movie.
        make_disc(self.bin)
        self.damage(self.starts["CINEMAS/E1M0.STR"], 500)
        enter_electro.import_disc(self.cue, self.destination)

    def test_archive_index(self):
        records = enter_electro.parse_hed(HED + b"\x00", len(WAD))
        self.assertEqual(records, [("sfx.vab", 0, 3000), ("one.psx", 4096, 500), ("TWO.psx1", 4096, 500), ("one.psx", 0, 5)])
        for name, data, size in (("bounds", HED, len(WAD) - 1), ("offset", b"a\0\0\0" + struct.pack("<II", 0xFFFFFFF0, 0x20) + b"\xff", 99),
                                 ("end", HED[:-1], len(WAD)), ("cut", HED[:12], len(WAD)), ("no name end", b"abcdefgh", 9),
                                 ("empty", b"\xff", 9), ("no data", b"", 9), ("no name", b"\0" * 12 + b"\xff", 9),
                                 ("padding", b"a\0x\0" + b"\0" * 8 + b"\xff", 9), ("characters", b"a b\0" + b"\0" * 8 + b"\xff", 9)):
            with self.subTest(fault=name), self.assertRaises(assets.AssetError):
                enter_electro.parse_hed(data, size)

    def test_installed_copy_is_checked(self):
        for missing in ("", self.destination):
            with self.assertRaisesRegex(assets.AssetError, "not installed"):
                enter_electro.validate_sm2_dir(missing)
        enter_electro.import_disc(self.cue, self.destination)
        self.assertEqual(enter_electro.validate_sm2_dir(str(self.destination)), self.destination)
        (self.destination / "HEADLINE/HL_E1M4.STR").unlink()
        with self.assertRaisesRegex(assets.AssetError, "HL_E1M4.STR is missing"):
            enter_electro.validate_sm2_dir(self.destination)
        (self.destination / assets.MANIFEST_NAME).write_text("[]")
        with self.assertRaises(assets.AssetError):
            enter_electro.validate_sm2_dir(self.destination)


class ThorTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.target = Path(self.temp.name) / "movies/thor.mov"
        self.clip = b"thor" * 50000
        for name, value in (("THOR_SIZE", len(self.clip)), ("THOR_SHA256", hashlib.sha256(self.clip).hexdigest())):
            patch = mock.patch.object(enter_electro, name, value)
            patch.start()
            self.addCleanup(patch.stop)

    def download(self, data, **arguments):
        with mock.patch.object(enter_electro.urllib.request, "urlopen", side_effect=lambda *a, **k: io.BytesIO(data)) as opened:
            try:
                return enter_electro.download_thor(self.target, **arguments)
            finally:
                self.opened = opened.call_count

    def test_download_is_checked_and_kept(self):
        steps = []
        self.assertEqual(self.download(self.clip, progress=lambda *step: steps.append(step)), self.target)
        self.assertEqual(self.target.read_bytes(), self.clip)
        self.assertEqual(steps[-1][:2], (len(self.clip), len(self.clip)))
        self.download(self.clip)
        self.assertEqual(self.opened, 0)

    def test_bad_downloads_leave_nothing(self):
        for data in (b"", self.clip[:-1], self.clip + b"x", b"x" * len(self.clip)):
            with self.assertRaises(enter_electro.AssetError):
                self.download(data)
            self.assertEqual(list(self.target.parent.iterdir()), [])
        with self.assertRaises(enter_electro.ImportCancelled):
            self.download(self.clip, cancelled=lambda: True)
        with mock.patch.object(enter_electro.urllib.request, "urlopen", side_effect=OSError("no network")):
            with self.assertRaisesRegex(enter_electro.AssetError, "no network.*browser"):
                enter_electro.download_thor(self.target)
        self.assertEqual(list(self.target.parent.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
