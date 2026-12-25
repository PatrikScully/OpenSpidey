"""Read the user's Enter Electro PlayStation disc image (BIN/CUE) and install its files.

The install layout is described in docs/ENTER_ELECTRO.md.
"""

import hashlib
import json
import os
from pathlib import Path
import re
import struct

from assets import (AssetError, BLOCK_SIZE, CHUNK_SIZE, MANIFEST_NAME, RAW_SECTOR_START,
                    _scan_iso, _source_state, install_files)


SECTOR_SIZE = 2352
PROGRAM = "SLES_036.23"
PROGRAM_SHA256 = "66ad0f8c9d23d2ce627907f5c55d6e1aa345370a9ef5374670f35a1e0261c32d"
VOICES = "COMPILED.XA"
MOVIE_FOLDERS = ("CINEMAS", "HEADLINE")
WRONG_DISC = ("This is not a disc image of Spider-Man 2: Enter Electro for PlayStation. "
              "Choose the .cue or .bin file of the European disc (SLES-03623).")
DAMAGED = "Sector %d of the disc image is damaged. Make a new image of your disc and try again."


class ImageMissing(AssetError):
    """The CUE file is there, but the image it names is not."""


def _edc_tables():
    # CD-ROM EDC: a reflected CRC-32 with polynomial 0xD8018001. Two tables
    # with 65536 entries take four bytes per step, which is fast enough here.
    single = []
    for value in range(256):
        for unused in range(8):
            value = value >> 1 ^ (0xD8018001 if value & 1 else 0)
        single.append(value)
    low, high = [], []
    for table, shift in ((low, 0), (high, 16)):
        for value in range(65536):
            value <<= shift
            for unused in range(4):
                value = value >> 8 ^ single[value & 255]
            table.append(value)
    return low, high


_EDC_LOW, _EDC_HIGH = _edc_tables()
_EDC_WORDS = struct.Struct("<514I")


def _edc(sector):
    """EDC of a Form 1 sector: subheader and data, bytes 16 to 2071."""
    value = 0
    for word in _EDC_WORDS.unpack_from(sector, 16):
        value ^= word
        value = _EDC_LOW[value & 0xFFFF] ^ _EDC_HIGH[value >> 16]
    return value


def _sector_address(number):
    minutes, rest = divmod(number + 150, 75 * 60)
    return bytes((part // 10 << 4) | part % 10 for part in (minutes, rest // 75, rest % 75))


class SectorReader:
    """Seek and read in a raw image.

    Plain mode counts in 2048 byte blocks of Form 1 data and checks the EDC of
    every sector. Raw mode counts in whole 2352 byte sectors and checks only
    sync, address and mode: Form 2 sectors may leave out the EDC, and one bad
    movie sector should not block the import.
    """

    def __init__(self, stream, raw=False, wrong_disc=WRONG_DISC):
        self.stream = stream
        self.raw = raw
        self.wrong_disc = wrong_disc
        self.position = 0

    def seek(self, position):
        self.position = position

    def read(self, count):
        unit = SECTOR_SIZE if self.raw else BLOCK_SIZE
        first, skip = divmod(self.position, unit)
        # Whole sectors only in raw mode, so a read can return less than asked.
        sectors = count // unit if self.raw else (skip + count + unit - 1) // unit
        self.stream.seek(first * SECTOR_SIZE)
        data = self.stream.read(sectors * SECTOR_SIZE)
        if len(data) != sectors * SECTOR_SIZE:
            raise AssetError("The disc image is incomplete.")
        blocks = []
        for index in range(sectors):
            sector = data[index * SECTOR_SIZE:(index + 1) * SECTOR_SIZE]
            number = first + index
            if sector[:12] != RAW_SECTOR_START or sector[12:15] != _sector_address(number):
                raise AssetError(DAMAGED % number)
            if sector[15] != 2:
                raise AssetError(self.wrong_disc)
            if not self.raw:
                if sector[18] & 0x20 or _edc(sector) != struct.unpack_from("<I", sector, 2072)[0]:
                    raise AssetError(DAMAGED % number)
                blocks.append(sector[24:24 + BLOCK_SIZE])
        result = data if self.raw else b"".join(blocks)[skip:skip + count]
        self.position += len(result)
        return result


def _cue_file(folder, name):
    """Find a file named in a CUE sheet. It must stay inside the CUE's folder."""
    parts = name.replace("\\", "/").split("/")
    if any(part in ("", ".", "..") or any(ord(char) < 32 or char == ":" for char in part) for part in parts):
        raise AssetError("The CUE file names an image outside its own folder: %s" % name)
    path = folder
    for part in parts:
        candidate = path / part
        if not candidate.exists() and path.is_dir():
            # A CUE written on Windows may use other upper and lower case letters.
            candidate = next((entry for entry in path.iterdir() if entry.name.casefold() == part.casefold()), candidate)
        path = candidate
    path = path.resolve()
    if not path.is_relative_to(folder):
        raise AssetError("The CUE file names an image outside its own folder: %s" % name)
    if not path.is_file():
        raise ImageMissing("The CUE file needs %s, but that file is not next to it." % name)
    return path


def read_cue(path, wrong_disc=WRONG_DISC):
    """Return the image of the data track and its length in sectors, or None for the whole file."""
    path = Path(path).resolve()
    with path.open("rb") as stream:
        data = stream.read(65537)
    if len(data) > 65536:
        raise AssetError("This CUE file is too large to be valid.")
    try:
        text = data.decode("utf-8-sig")
    except UnicodeDecodeError:
        text = data.decode("cp1252", errors="replace")
    name, kind, tracks = None, None, []
    for line in text.splitlines():
        words = line.split()
        command = words[0].upper() if words else ""
        if command == "FILE":
            # No regular expression here: it gets very slow on a long damaged line.
            kind = words[-1].upper()
            name = line.strip()[len("FILE"):-len(words[-1])].strip()
            if name.startswith('"') and name.endswith('"'):
                name = name[1:-1]
            if not name or '"' in name + kind:
                raise AssetError("The CUE file has a damaged FILE line.")
        elif command == "TRACK":
            if name is None or len(words) != 3:
                raise AssetError("The CUE file has a damaged TRACK line.")
            tracks.append({"file": name, "kind": kind, "mode": words[2].upper(), "indexes": {}})
        elif command == "INDEX":
            match = re.fullmatch(r"(\d{1,2}) (\d{1,3}):([0-5]\d):(\d\d)", " ".join(words[1:]), re.ASCII)
            if match is None or not tracks or int(match.group(4)) >= 75:
                raise AssetError("The CUE file has a damaged INDEX line.")
            index, minutes, seconds, frames = map(int, match.groups())
            tracks[-1]["indexes"][index] = (minutes * 60 + seconds) * 75 + frames
    if not tracks:
        raise AssetError("The CUE file does not list a track.")
    data_track = tracks[0]
    if data_track["mode"] != "MODE2/2352" or data_track["kind"] != "BINARY":
        raise AssetError("The CUE file describes a %s %s image. OpenSpidey needs a raw BIN/CUE image "
                         "(MODE2/2352)." % (data_track["mode"], data_track["kind"]))
    if any(track["mode"] != "AUDIO" for track in tracks[1:]):
        raise AssetError("The CUE file has more than one data track. " + wrong_disc)
    if data_track["indexes"].get(1) != 0:
        raise AssetError("The data track in the CUE file does not start at 00:00:00.")
    # A later audio track in the same file ends the data track.
    ends = [min(track["indexes"].values()) for track in tracks[1:]
            if track["file"] == data_track["file"] and track["indexes"]]
    return _cue_file(path.parent, data_track["file"]), min(ends) if ends else None


def parse_hed(data, archive_size):
    """Check CD.HED and return its (name, offset, size) records.

    The PS1 program (0x8006FE64) compares names without case and takes the
    first match, so a repeated name is fine. The real disc has one.
    """
    records = []
    position = 0
    while True:
        if position >= len(data):
            raise AssetError("CD.HED has no end mark.")
        if data[position] == 0xFF:
            break
        end = data.find(b"\x00", position)
        start = (end + 4) & ~3
        name = data[position:end]
        if end <= position or start + 8 > len(data) or any(data[end:start]) or not re.fullmatch(rb"[!-~]{1,64}", name):
            raise AssetError("CD.HED has a damaged entry.")
        offset, size = struct.unpack_from("<II", data, start)
        if offset > archive_size or size > archive_size - offset:
            raise AssetError("CD.HED points outside CD.WAD.")
        records.append((name.decode("ascii"), offset, size))
        position = start + 8
    if not records:
        raise AssetError("CD.HED is empty.")
    return records


def _check_program(data, name=PROGRAM, sha256=PROGRAM_SHA256):
    if hashlib.sha256(data).hexdigest() != sha256:
        raise AssetError("%s is damaged or changed. Use an unpatched image of the European disc (%s)."
                         % (name, name.replace("_", "-").replace(".", "")))


def _open_kind(stream, size, wrong_disc):
    """Explain an image that is not raw 2352 byte sectors."""
    stream.seek(0)
    if stream.read(12) == RAW_SECTOR_START:
        if size % SECTOR_SIZE:
            raise AssetError("The disc image is incomplete, or its sectors are not 2352 bytes.")
        return
    stream.seek(16 * BLOCK_SIZE + 1)
    if stream.read(5) == b"CD001":
        raise AssetError("This is an ISO image with 2048 byte sectors. It leaves out parts of the voices and "
                         "movies. OpenSpidey needs a BIN/CUE image of the disc.")
    raise AssetError("This file is not a BIN/CUE disc image. " + wrong_disc)


def _movies(entries, unused):
    names = []
    for folder in MOVIE_FOLDERS:
        movies = sorted(key.upper() for key, entry in entries.items()
                        if re.fullmatch(folder.casefold() + r"/[^/]+\.str", key) and not entry["directory"])
        if not movies:
            raise AssetError("The %s movies are missing on this disc image." % folder)
        names += movies
    return names


def inspect_disc(selected):
    return inspect_image(selected, {PROGRAM: PROGRAM_SHA256}, WRONG_DISC, lambda *disc: [VOICES] + _movies(*disc))


def inspect_image(selected, programs, wrong_disc, raw_names):
    """Find the files to install. Takes a .cue file or the .bin file itself.

    programs has the name and hash of the program of every disc that fits.
    raw_names(entries, program) gives the files to copy with whole sectors.
    """
    path = Path(selected).expanduser().resolve()
    try:
        _source_state(path)
        limit = None
        if path.suffix.lower() == ".cue":
            path, limit = read_cue(path, wrong_disc)
        source = _source_state(path)
        with path.open("rb") as stream:
            _open_kind(stream, source["size"], wrong_disc)
            sectors = source["size"] // SECTOR_SIZE
            if limit is not None:
                sectors = min(sectors, limit)
            reader = SectorReader(stream, False, wrong_disc)
            entries, descriptor_hash = _scan_iso(reader, sectors * BLOCK_SIZE, wrong_disc)

            def find(name):
                entry = entries.get(name.casefold())
                if entry is None or entry["directory"]:
                    raise AssetError("%s is missing on this disc image." % name)
                if entry["unsupported"]:
                    raise AssetError("%s uses unsupported disc storage." % name)
                return entry

            def load(name, limit):
                entry = find(name)
                if entry["size"] > limit:
                    raise AssetError("%s is too large." % name)
                reader.seek(entry["offset"])
                return reader.read(entry["size"])

            if "system.cnf" not in entries:
                raise AssetError(wrong_disc)
            boot = re.search(rb"^\s*BOOT\s*=\s*cdrom:\\*([\w.\\]{1,64})", load("SYSTEM.CNF", BLOCK_SIZE),
                             re.IGNORECASE | re.MULTILINE)
            if boot is None:
                raise AssetError(wrong_disc)
            program = boot.group(1).decode("ascii").upper()
            if program not in programs:
                raise AssetError("This disc (%s) is not supported. %s" % (program, wrong_disc))
            _check_program(load(program, 16 * CHUNK_SIZE), program, programs[program])
            parse_hed(load("CD.HED", CHUNK_SIZE), find("CD.WAD")["size"])
            files = {name: dict(find(name), raw=False) for name in ("SYSTEM.CNF", program, "CD.HED", "CD.WAD")}
            for name in raw_names(entries, program):
                entry = find(name)
                files[name] = {"offset": entry["offset"] // BLOCK_SIZE * SECTOR_SIZE, "raw": True,
                               "size": (entry["size"] + BLOCK_SIZE - 1) // BLOCK_SIZE * SECTOR_SIZE}
        if _source_state(path) != source:
            raise AssetError("The disc image changed while it was being checked. Try again.")
        source["descriptors_sha256"] = descriptor_hash
        return {"source": source, "program": program, "files": files, "total_bytes": sum(entry["size"] for entry in files.values()),
                "reader": lambda stream, entry: SectorReader(stream, entry["raw"], wrong_disc)}
    except OSError as error:
        raise AssetError("Cannot read the selected disc image: %s" % error) from error


def validate_sm2_dir(folder):
    """Check an installed copy without reading the large files."""
    path = validate_disc_dir(folder, "Enter Electro", {PROGRAM: PROGRAM_SHA256}, lambda unused: (VOICES,))[0]
    if not os.access(path, os.W_OK):
        raise AssetError("The Enter Electro folder must be writable so progress can be saved.")
    return path


def validate_disc_dir(folder, title, programs, raw_names):
    """Return the folder and the name of its program. raw_names(program) must be there too."""
    path = Path(folder).expanduser().resolve()
    again = " Import your %s disc image again." % title
    try:
        manifest = path / MANIFEST_NAME
        if not folder or not manifest.is_file():
            raise AssetError("%s is not installed. Choose its BIN/CUE disc image." % title)
        sizes = json.loads(manifest.read_text(encoding="utf-8")).get("sizes")
        program = next((name for name in programs if isinstance(sizes, dict) and name in sizes), None)
        if program is None or not {"SYSTEM.CNF", "CD.HED", "CD.WAD", *raw_names(program)} <= set(sizes):
            raise AssetError("The %s install record is damaged." % title + again)
        for name, size in sizes.items():
            asset = path / name
            if not asset.is_file() or asset.stat().st_size != size:
                raise AssetError("%s is missing or damaged." % name + again)
        _check_program((path / program).read_bytes(), program, programs[program])
        parse_hed((path / "CD.HED").read_bytes(), sizes["CD.WAD"])
        return path, program
    except (OSError, AttributeError, json.JSONDecodeError, UnicodeDecodeError) as error:
        raise AssetError("Cannot read the %s files: %s" % (title, error)) from error


def import_disc(selected, destination, progress=None, cancelled=None):
    return install_files(inspect_disc(selected), destination, validate_sm2_dir, progress, cancelled)
