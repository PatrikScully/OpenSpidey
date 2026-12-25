"""Read a PlayStation disc image (BIN/CUE) of the user and install its files.

Two discs work: Enter Electro (docs/ENTER_ELECTRO.md), and the first game for
its PlayStation version (docs/PLAYSTATION_VERSION.md).
"""

import hashlib
import json
import os
from pathlib import Path
import re
import ssl
import struct
import urllib.request

from assets import (AssetError, BLOCK_SIZE, CHUNK_SIZE, ImportCancelled, MANIFEST_NAME, RAW_SECTOR_START,
                    _scan_iso, _source_state, install_files)


SECTOR_SIZE = 2352


class Disc:
    """What one game has on its disc, and its names in messages."""

    def __init__(self, title, short, installed, program, sha256, voices, movie_folders):
        self.short, self.installed = short, installed
        self.program, self.sha256 = program, sha256
        self.serial = program.replace("_", "-").replace(".", "")
        self.voices, self.movie_folders = voices, movie_folders
        self.plain_files = ("SYSTEM.CNF", program, "CD.HED", "CD.WAD")
        # Upper limits for the small files that are read into memory.
        self.small_files = {"SYSTEM.CNF": BLOCK_SIZE, program: 16 * CHUNK_SIZE, "CD.HED": CHUNK_SIZE}
        self.wrong = ("This is not a disc image of %s for PlayStation. "
                      "Choose the .cue or .bin file of the European disc (%s)." % (title, self.serial))


ELECTRO = Disc("Spider-Man 2: Enter Electro", "Enter Electro", "Enter Electro", "SLES_036.23",
               "66ad0f8c9d23d2ce627907f5c55d6e1aa345370a9ef5374670f35a1e0261c32d",
               ("COMPILED.XA",), ("CINEMAS", "HEADLINE"))
# The voices of the first game come from the PC files.
SPIDER_MAN = Disc("Spider-Man (2000)", "Spider-Man", "The PlayStation version of Spider-Man", "SLES_028.86",
                  "4925fb3110315111086548312f18fe281d22f9e6807f62c78a875cfb2eb5c582", (), ("CINEMAS",))
# The scene with Thor, a download on the website of Activision in 2001. It is
# not on the disc. platform/movie.cpp knows this file by its size.
THOR_SIZE = 4717862
THOR_SHA256 = "ccff5149533e91a43f416c70b7fc6dec4a5fa059870b431da028855b387129ff"
THOR_URL = "https://archive.org/download/thorcutscene/alternateSpider-Manending.mov"
# The packaged app looks for certificates where Ubuntu has them. These are the
# places of Fedora, openSUSE and Arch.
CERTIFICATES = ("/etc/pki/tls/certs/ca-bundle.crt", "/etc/ssl/ca-bundle.pem", "/etc/ssl/cert.pem",
                "/etc/ssl/certs/ca-certificates.crt")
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

    def __init__(self, stream, raw=False, disc=ELECTRO):
        self.stream = stream
        self.disc = disc
        self.raw = raw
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
                raise AssetError(self.disc.wrong)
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


def read_cue(path, disc=ELECTRO):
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
        raise AssetError("The CUE file describes a %s %s image. %s needs a raw BIN/CUE image "
                         "(MODE2/2352)." % (data_track["mode"], data_track["kind"], disc.short))
    if any(track["mode"] != "AUDIO" for track in tracks[1:]):
        raise AssetError("The CUE file has more than one data track. " + disc.wrong)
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


def _check_program(data, disc):
    if hashlib.sha256(data).hexdigest() != disc.sha256:
        raise AssetError("%s is damaged or changed. Use an unpatched image of the European disc (%s)." % (disc.program, disc.serial))


def _open_kind(stream, size, disc):
    """Explain an image that is not raw 2352 byte sectors."""
    stream.seek(0)
    if stream.read(12) == RAW_SECTOR_START:
        if size % SECTOR_SIZE:
            raise AssetError("The disc image is incomplete, or its sectors are not 2352 bytes.")
        return
    stream.seek(16 * BLOCK_SIZE + 1)
    if stream.read(5) == b"CD001":
        raise AssetError("This is an ISO image with 2048 byte sectors. It leaves out parts of the voices and "
                         "movies. %s needs a BIN/CUE image of the disc." % disc.short)
    raise AssetError("This file is not a BIN/CUE disc image. " + disc.wrong)


def inspect_disc(selected, disc=ELECTRO, others=()):
    """Find the files to install. Takes a .cue file or the .bin file itself.

    others are more discs that fit too, the result has the one that was found."""
    path = Path(selected).expanduser().resolve()
    try:
        _source_state(path)
        limit = None
        if path.suffix.lower() == ".cue":
            path, limit = read_cue(path, disc)
        source = _source_state(path)
        with path.open("rb") as stream:
            _open_kind(stream, source["size"], disc)
            sectors = source["size"] // SECTOR_SIZE
            if limit is not None:
                sectors = min(sectors, limit)
            reader = SectorReader(stream, disc=disc)
            entries, descriptor_hash = _scan_iso(reader, sectors * BLOCK_SIZE, disc.wrong)

            def find(name):
                entry = entries.get(name.casefold())
                if entry is None or entry["directory"]:
                    raise AssetError("%s is missing on this disc image." % name)
                if entry["unsupported"]:
                    raise AssetError("%s uses unsupported disc storage." % name)
                return entry

            def load(name):
                entry = find(name)
                if entry["size"] > disc.small_files[name]:
                    raise AssetError("%s is too large." % name)
                reader.seek(entry["offset"])
                return reader.read(entry["size"])

            if "system.cnf" not in entries:
                raise AssetError(disc.wrong)
            boot = re.search(rb"^\s*BOOT\s*=\s*cdrom:\\*([\w.\\]{1,64})", load("SYSTEM.CNF"), re.IGNORECASE | re.MULTILINE)
            if boot is None:
                raise AssetError(disc.wrong)
            boot = boot.group(1).decode("ascii").upper()
            found = next((other for other in (disc, *others) if other.program == boot), None)
            if others and found is None:
                raise AssetError("This disc (%s) is not supported. %s" % (boot, disc.wrong))
            if found is None:
                raise AssetError("This disc (%s) is not supported. Only the European version of %s, "
                                 "%s, works for now." % (boot, disc.short, disc.serial))
            disc = found
            _check_program(load(disc.program), disc)
            parse_hed(load("CD.HED"), find("CD.WAD")["size"])
            files = {name: dict(find(name), raw=False) for name in disc.plain_files}
            raw_names = list(disc.voices)
            for folder in disc.movie_folders:
                movies = sorted(key.upper() for key, entry in entries.items()
                                if re.fullmatch(folder.casefold() + r"/[^/]+\.str", key) and not entry["directory"])
                if not movies:
                    raise AssetError("The %s movies are missing on this disc image." % folder)
                raw_names += movies
            for name in raw_names:
                entry = find(name)
                files[name] = {"offset": entry["offset"] // BLOCK_SIZE * SECTOR_SIZE, "raw": True,
                               "size": (entry["size"] + BLOCK_SIZE - 1) // BLOCK_SIZE * SECTOR_SIZE}
        if _source_state(path) != source:
            raise AssetError("The disc image changed while it was being checked. Try again.")
        source["descriptors_sha256"] = descriptor_hash
        return {"source": source, "disc": disc, "files": files, "total_bytes": sum(entry["size"] for entry in files.values()),
                "reader": lambda stream, entry: SectorReader(stream, entry["raw"], disc)}
    except OSError as error:
        raise AssetError("Cannot read the selected disc image: %s" % error) from error


def validate_disc_dir(folder, disc):
    """Check an installed copy without reading the large files."""
    path = Path(folder).expanduser().resolve()
    again = " Import your %s disc image again." % disc.short
    try:
        manifest = path / MANIFEST_NAME
        if not folder or not manifest.is_file():
            raise AssetError("%s is not installed. Choose its BIN/CUE disc image." % disc.installed)
        sizes = json.loads(manifest.read_text(encoding="utf-8")).get("sizes")
        if not isinstance(sizes, dict) or not set(disc.plain_files + disc.voices) <= set(sizes):
            raise AssetError("The %s install record is damaged." % disc.short + again)
        for name, size in sizes.items():
            asset = path / name
            if not asset.is_file() or asset.stat().st_size != size:
                raise AssetError("%s is missing or damaged." % name + again)
        _check_program((path / disc.program).read_bytes(), disc)
        parse_hed((path / "CD.HED").read_bytes(), sizes["CD.WAD"])
        if not os.access(path, os.W_OK):
            raise AssetError("The %s folder must be writable." % disc.short)
        return path
    except (OSError, AttributeError, json.JSONDecodeError, UnicodeDecodeError) as error:
        raise AssetError("Cannot read the %s files: %s" % (disc.short, error)) from error


def validate_sm2_dir(folder):
    return validate_disc_dir(folder, ELECTRO)


def validate_ps1_dir(folder):
    return validate_disc_dir(folder, SPIDER_MAN)


def check_thor(selected):
    """Check the file of the Thor scene and return its path."""
    path = Path(selected).expanduser().resolve()
    try:
        if path.stat().st_size == THOR_SIZE and hashlib.sha256(path.read_bytes()).hexdigest() == THOR_SHA256:
            return path
    except OSError as error:
        raise AssetError("Cannot read the file with the Thor scene: %s" % error) from error
    raise AssetError("This is not the original file of the Thor scene. It is a .mov file with 4,717,862 bytes. "
                     "Converted or upscaled copies do not work.")


def download_thor(destination, progress=None, cancelled=None):
    """Get the Thor scene from the Internet Archive and return its path."""
    path = Path(destination).expanduser().absolute()
    try:
        return check_thor(path)
    except AssetError:
        pass
    part = path.with_name(path.name + ".part")
    try:
        path.parent.mkdir(parents=True, exist_ok=True)
        context = ssl.create_default_context()
        for name in CERTIFICATES:
            if os.name != "nt" and os.path.isfile(name):
                context.load_verify_locations(name)
                break
        with urllib.request.urlopen(THOR_URL, timeout=30, context=context) as source, part.open("wb") as output:
            done = 0
            # one byte more than the file has shows that it is another one
            while done <= THOR_SIZE:
                if cancelled and cancelled():
                    raise ImportCancelled("Download cancelled.")
                block = source.read(min(65536, THOR_SIZE + 1 - done))
                if not block:
                    break
                output.write(block)
                done += len(block)
                if progress:
                    progress(min(done, THOR_SIZE), THOR_SIZE, "the Thor scene")
        check_thor(part)
        os.replace(part, path)
        return path
    except OSError as error:
        raise AssetError("The Thor scene could not be downloaded: %s. You can also get it in your browser from "
                         "archive.org/details/thorcutscene and choose the .mov file here." % error) from error
    finally:
        part.unlink(missing_ok=True)


def import_disc(selected, destination, progress=None, cancelled=None, disc=ELECTRO):
    return install_files(inspect_disc(selected, disc), destination, lambda folder: validate_disc_dir(folder, disc),
                         progress, cancelled)
