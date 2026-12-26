#!/usr/bin/env python3
"""Prepare the game files for the web server.

Browsers cannot play Bink, so the movies (media.pkr) become WebM and the
voices (data.pkr) become MP3. Both get the name <offset in the archive>, which
is what the game asks for. media.pkr itself is reduced to its file list.

The second game is optional. Its folder has the BIN/CUE image of the disc, or
is the games/sm2 folder of the desktop version. The files go to sm2/ in the
output: movies with their name, voices with the number of the track. An empty
folder is the same as none. A .mov file in it is the scene with Thor, it becomes
thor.webm and the page then has a setting for it.

The PlayStation disc of the first game is optional too. It works the same way,
its files go to ps1/.

The folder of the languages can have the French, German, Italian and Spanish
PlayStation discs of the first game and the French and German ones of Enter
Electro (they go to lang/sm2/), or be the languages folder of the desktop
version. Each one gets a folder in lang/: the few files with texts and pictures,
and for the dubbed ones (French, German) their voices and movies.

usage: prepare_assets.py <game folder or folder with one .iso> <output folder>
                         [<Enter Electro folder> [<PlayStation disc folder> [<languages folder>]]]
"""
import concurrent.futures
import gzip
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "launcher"))
import assets  # noqa: E402
import enter_electro  # noqa: E402
import languages  # noqa: E402

HEADER = struct.Struct("<II")
FOOTER = struct.Struct("<iII")
DIRECTORY = struct.Struct("<32sII")
FILE = struct.Struct("<32sIiIII")
STORED = -2

# Places in SLES_036.23, the same as in platform/sm2_audio.cpp.
XA_GROUPS, XA_CHANNELS, XA_BLOCK = 51, 16, 16
XA_STARTS, XA_LENGTHS = 0x800A47F8, 0x800A48C4
EXE_LOAD, EXE_HEADER = 0x80010000, 0x800
SECTOR = enter_electro.SECTOR_SIZE
# The same tables of the dubbed discs and the size of their numbers, the same as
# in platform/language.cpp.
LANGUAGE_VOICES = {"fr": (0x80098C1C, 0x80098D58, "i"), "de": (0x80098950, 0x800989F0, "h"),
                   "sm2/fr": (0x800A554C, 0x800A5618, "i"), "sm2/de": (0x800A5378, 0x800A5444, "i")}
LANGUAGE_GROUPS = {"sm1": 79, "sm2": XA_GROUPS}
# The discs of both games by their folder in lang/.
LANGUAGE_DISCS = {**languages.DISCS, **{"sm2/" + code: disc for code, disc in languages.SM2_DISCS.items()}}


# Realtime VP8 is quick and plays everywhere.
VIDEO = ["-c:v", "libvpx", "-b:v", "3M", "-crf", "8", "-deadline", "good", "-cpu-used", "4",
         "-pix_fmt", "yuv420p", "-c:a", "libvorbis", "-q:a", "5", "-ac", "2", "-f", "webm"]
VOICE = ["-vn", "-ac", "2", "-ar", "44100", "-c:a", "libmp3lame", "-q:a", "4", "-f", "mp3"]
# the game puts these left or right by itself
SM2_VOICE = [*VOICE[:-2], "-ac", "1", "-f", "mp3"]


def text(raw):
    return raw.split(b"\0")[0].decode("latin-1")


def read_archive(path):
    """The files as (directory, name, offset, size, method), and the list part."""
    with open(path, "rb") as f:
        magic, listing = HEADER.unpack(f.read(HEADER.size))
        if magic != 0x33524B50:
            raise SystemExit(f"{path} is not a PKR3 archive")
        f.seek(listing)
        tail = f.read()
    _, directories, count = FOOTER.unpack_from(tail)
    at = FOOTER.size
    folders = []
    for _ in range(directories):
        folders.append(DIRECTORY.unpack_from(tail, at))
        at += DIRECTORY.size
    entries = [FILE.unpack_from(tail, at + i * FILE.size) for i in range(count)]
    files = []
    for name, first, number in folders:
        for entry in entries[first:first + number]:
            files.append((text(name).lower(), text(entry[0]), entry[3], entry[4], entry[2]))
    return files, tail


def find_game(source, work):
    # Names differ between copies (Data.pkr, data.pkr).
    names = {p.name.lower(): p for p in source.iterdir()}
    if all(name.lower() in names for name in assets.REQUIRED_FILES):
        game = work / "game"
        game.mkdir()
        for name in assets.REQUIRED_FILES:
            (game / name).symlink_to(names[name.lower()].resolve())
        return game
    images = [p for p in source.iterdir() if p.suffix.lower() == ".iso"]
    if len(images) != 1:
        raise SystemExit("Put the four game files or one ISO image in the game folder: "
                         + ", ".join(assets.REQUIRED_FILES))
    print(f"Reading {images[0].name}", flush=True)
    assets.import_iso(images[0], work / "game")
    return work / "game"


def check(game):
    # assets.validate_game_dir wants a writable folder, here it is read only.
    for name in assets.REQUIRED_FILES:
        path = game / name
        with open(path, "rb") as f:
            digest = hashlib.sha256(f.read()).hexdigest() if name == "SpideyPC.exe" else None
            f.seek(0)
            assets._validate_payload(name, f.read(8), path.stat().st_size, digest)
            if name.endswith(".pkr"):
                assets._validate_archive(f, 0, path.stat().st_size, name)


def find_disc(source, game, disc):
    """The installed files of a PlayStation disc, or None when there are none."""
    entries = [p for p in source.iterdir() if not p.name.startswith(".")]
    if (source / assets.MANIFEST_NAME).is_file():
        # the check wants a writable folder
        game.mkdir()
        for path in [*entries, source / assets.MANIFEST_NAME]:
            (game / path.name).symlink_to(path.resolve())
        return enter_electro.validate_disc_dir(game, disc)
    if not entries:
        return None
    images = [p for p in entries if p.suffix.lower() == ".cue"] or [p for p in entries if p.suffix.lower() == ".bin"]
    if len(images) != 1:
        raise SystemExit(f"Put one BIN/CUE image of {disc.short} ({disc.serial}) in its folder.")
    print(f"Reading {images[0].name}", flush=True)
    return enter_electro.import_disc(images[0], game, disc=disc)


def ffmpeg(source, target, arguments, before=()):
    part = target.with_name("part-" + target.name)
    result = subprocess.run(
        ["ffmpeg", "-nostdin", "-hide_banner", "-loglevel", "error", "-y", "-threads", "1", *before,
         "-i", str(source), *arguments, "-threads", "1", str(part)], capture_output=True, text=True)
    if result.returncode:
        part.unlink(missing_ok=True)
        return (result.stderr.strip().splitlines() or ["ffmpeg failed"])[-1]
    part.rename(target)
    return None


def convert(archive, offset, size, target, arguments):
    with tempfile.NamedTemporaryFile(suffix=".bik") as bink:
        with open(archive, "rb") as f:
            f.seek(offset)
            bink.write(f.read(size))
        bink.flush()
        return ffmpeg(bink.name, target, arguments)


def str_speed(path):
    """Seconds per frame. ffmpeg always takes 15 fps, see sm2_movie_str.cpp."""
    data = path.read_bytes()
    frames = []
    for sector in range(len(data) // SECTOR):
        at = sector * SECTOR
        magic, chunk = struct.unpack_from("<IH", data, at + 24)
        if not data[at + 18] & 4 and magic == 0x80010160 and chunk == 0:
            frames.append((struct.unpack_from("<I", data, at + 32)[0], sector))
    (first, start), (last, end) = frames[0], frames[-1]
    # a double speed drive reads 150 sectors per second
    return (end - start) / (last - first) / 150


def convert_str(source, target, arguments):
    speed = f"setpts=N*{str_speed(source):.9f}/TB"
    return ffmpeg(source, target, ["-vf", speed, "-fps_mode", "passthrough", *arguments], ["-f", "psxstr"])


def convert_xa(source, first, count, channel, target, arguments):
    """One voice. The sectors of 16 of them take turns."""
    with tempfile.NamedTemporaryFile(suffix=".xa") as track:
        with open(source, "rb") as f:
            f.seek(first * SECTOR)
            data = f.read(count * SECTOR)
        for at in range(0, len(data), SECTOR):
            if data[at + 17] == channel:
                track.write(data[at:at + SECTOR])
        track.flush()
        return ffmpeg(track.name, target, arguments, ["-f", "psxstr"])


def voice_tracks(program):
    def table(address, count):
        return struct.unpack_from(f"<{count}i", program, address - EXE_LOAD + EXE_HEADER)
    starts = table(XA_STARTS, XA_GROUPS)
    for track, length in enumerate(table(XA_LENGTHS, XA_GROUPS * XA_CHANNELS)):
        if length > 0:
            yield track, starts[track // XA_CHANNELS] * XA_BLOCK, length * XA_BLOCK


def movie_jobs(game, media, disc):
    # half the size of the movies of the first game on PC
    video = [*VIDEO, "-b:v", "1500k"]
    return [(path.name, path.stat().st_size, convert_str, path, media / f"{path.stem.lower()}.webm", video)
            for folder in disc.movie_folders for path in sorted((game / folder).iterdir())]


def ps1_jobs(game, output):
    """The same for the PlayStation disc of the first game. Its voices are not used."""
    media = output / "media"
    media.mkdir(parents=True, exist_ok=True)
    for name in ("CD.HED", "CD.WAD"):
        shutil.copyfile(game / name, output / name)
    return movie_jobs(game, media, enter_electro.SPIDER_MAN)


def second_jobs(game, output, thor):
    """Copies the small files of Enter Electro, returns the files to convert."""
    media = output / "media"
    media.mkdir(parents=True, exist_ok=True)
    for name in ("SLES_036.23", "CD.HED", "CD.WAD"):
        shutil.copyfile(game / name, output / name)
    jobs = movie_jobs(game, media, enter_electro.ELECTRO)
    if thor:
        jobs.append((thor.name, thor.stat().st_size, ffmpeg, thor, media / "thor.webm", [*VIDEO, "-b:v", "1500k"]))
    for track, first, count in voice_tracks((game / "SLES_036.23").read_bytes()):
        jobs.append((f"voice {track}", count * SECTOR // XA_CHANNELS, convert_xa, game / "COMPILED.XA",
                     first, count, track % XA_CHANNELS, media / f"voice-{track}.mp3", SM2_VOICE))
    return jobs


def find_languages(source, work):
    """Installs the discs of the folder. Returns the folders by code."""
    found = {}
    work.mkdir()
    (work / "sm2").mkdir()
    for manifest in sorted(source.rglob(assets.MANIFEST_NAME)):
        code = next((code for code, disc in LANGUAGE_DISCS.items() if (manifest.parent / disc.program).is_file()), None)
        if code:
            found[code] = find_disc(manifest.parent, work / code, LANGUAGE_DISCS[code])
    images = sorted(p for p in source.rglob("*") if p.suffix.lower() == ".cue")
    images += sorted(p for p in source.rglob("*") if p.suffix.lower() == ".bin"
                     and not any(cue.parent == p.parent for cue in images))
    for image in images:
        print(f"Reading {image.name}", flush=True)
        code = languages.import_language(image, work, discs=LANGUAGE_DISCS)
        found[code] = work / code
    return found


def language_archive(game, output, code):
    """The files that platform/language.cpp reads, 11 MB of the 63."""
    suffix = {"fr": "pf", "de": "pg", "it": "pi", "es": "ps"}[code[-2:]]
    wanted = (suffix + ".rle", suffix + ".bmr", "_t.trg")
    names = ("charbio.dat", "shell.bin", "training.bin")
    if code.startswith("sm2/"):
        # the scripts have all languages, but some sound banks have voices
        wanted = wanted[:2]
        names += ("credits.txt", *("e%dm%d%s.vab" % (act, part, suffix[1]) for act in range(1, 7) for part in range(7)))
    listing, data, seen = bytearray(), bytearray(), set()
    archive = (game / "CD.WAD").read_bytes()
    for name, offset, size in enter_electro.parse_hed((game / "CD.HED").read_bytes(), len(archive)):
        key = name.lower()
        if key in seen or not (key.endswith(wanted) or key in names):
            continue
        seen.add(key)
        raw = name.encode("latin-1") + b"\0"
        listing += raw.ljust((len(raw) + 3) & ~3, b"\0") + struct.pack("<II", len(data), size)
        data += archive[offset:offset + size].ljust((size + 3) & ~3, b"\0")
    (output / "CD.HED").write_bytes(listing + b"\xff")
    (output / "CD.WAD").write_bytes(data)
    # the server sends this one, it is less than half
    (output / "CD.WAD.gz").write_bytes(gzip.compress(bytes(data), 9, mtime=0))


def dub(movie, sound, target, start):
    """The movie of the PC version with the sound of a disc."""
    return ffmpeg(movie, target, ["-f", "psxstr", "-i", str(sound), "-map", "0:v", "-map", "1:a", "-c:v", "copy",
                                  "-af", f"atrim=start={start},asetpts=PTS-STARTPTS,apad", "-shortest",
                                  "-c:a", "libvorbis", "-q:a", "5", "-ac", "2", "-f", "webm"])


def language_jobs(game, output, code, movies, ps1):
    """Copies the small files. Returns the files to convert, and those that need the converted PC movies."""
    disc = LANGUAGE_DISCS[code]
    second = code.startswith("sm2/")
    media = output / "lang" / code / "media"
    media.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(game / disc.program, media.parent / disc.program)
    language_archive(game, media.parent, code)
    if not disc.voices:
        return [], []
    jobs, later = [], []
    program = (game / disc.program).read_bytes()
    starts, lengths, kind = LANGUAGE_VOICES[code]

    def table(address, count):
        return struct.unpack_from(f"<{count}{kind}", program, address - EXE_LOAD + EXE_HEADER)
    groups = LANGUAGE_GROUPS["sm2" if second else "sm1"]
    starts = table(starts, groups)
    voices = game / disc.voices[0]
    for track, length in enumerate(table(lengths, groups * XA_CHANNELS)):
        if length > 0:
            first, channel = starts[track // XA_CHANNELS] * XA_BLOCK, track % XA_CHANNELS
            jobs.append((f"{code} voice {track}", length * XA_BLOCK * SECTOR // XA_CHANNELS, convert_xa, voices, first,
                         length * XA_BLOCK, channel, media / f"voice-{first}-{channel}.mp3", SM2_VOICE if second else VOICE))
    if second:
        return jobs + movie_jobs(game, media, disc), []
    for path in sorted((game / "CINEMAS").iterdir()):
        name = path.stem.lower()
        if ps1:
            jobs.append((path.name, path.stat().st_size, convert_str, path, media / f"ps1-{name}.webm", [*VIDEO, "-b:v", "1500k"]))
        if name in movies:
            # the same places as Lang_MovieSound in platform/language.cpp
            later.append((f"{code} {path.name}", path.stat().st_size, dub, movies[name], path, media / f"{name}.webm",
                          1.1 if name == "l1m1" else 0.033))
    return jobs, later


def run(jobs):
    # the big ones first
    jobs.sort(key=lambda job: -job[1])
    workers = min(int(os.environ.get("JOBS", 0)) or os.cpu_count() or 2, 16)
    print(f"Converting {len(jobs)} movies and voices with {workers} jobs", flush=True)
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(workers) as pool:
        running = {pool.submit(*job[2:]): job[0] for job in jobs}
        for done, future in enumerate(concurrent.futures.as_completed(running), 1):
            problem = future.result()
            if problem:
                failed += 1
                print(f"  {running[future]}: {problem}", flush=True)
            if done % 200 == 0:
                print(f"  {done} of {len(jobs)}", flush=True)
    return failed


def write_version(path):
    """The page downloads a big file again when this changes."""
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        while block := f.read(1 << 20):
            digest.update(block)
    path.with_name("version.txt").write_text(digest.hexdigest()[:12])


def main():
    source, output = Path(sys.argv[1]), Path(sys.argv[2])
    output.mkdir(parents=True, exist_ok=True)
    media = output / "media"
    media.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as work:
        game = find_game(source, Path(work))
        check(game)
        for name in ("SpideyPC.exe", "data.pkr", "texture.dat"):
            shutil.copyfile(game / name, output / name)

        movies, listing = read_archive(game / "media.pkr")
        # The game reads the offsets from the list and never the data.
        (output / "media.pkr").write_bytes(HEADER.pack(0x33524B50, HEADER.size) + listing)
        data = read_archive(game / "data.pkr")[0]
        voices = [f for f in data if f[1].lower().endswith(".bik")]

        jobs = []
        for kind, archive, files, arguments, suffix in (
                ("movie", "media.pkr", movies, VIDEO, ".webm"), ("voice", "data.pkr", voices, VOICE, ".mp3")):
            for _, name, offset, size, method in files:
                if method == STORED:
                    jobs.append((name, size, convert, game / archive, offset, size,
                                 media / f"{kind}-{offset}{suffix}", arguments))
        second = find_disc(Path(sys.argv[3]), Path(work) / "sm2", enter_electro.ELECTRO) if len(sys.argv) > 3 else None
        ps1 = find_disc(Path(sys.argv[4]), Path(work) / "ps1", enter_electro.SPIDER_MAN) if len(sys.argv) > 4 else None
        found = find_languages(Path(sys.argv[5]), Path(work) / "lang") if len(sys.argv) > 5 else {}
        if second:
            clips = [p for p in Path(sys.argv[3]).iterdir() if p.suffix.lower() == ".mov"]
            if len(clips) > 1:
                raise SystemExit("Put only one .mov file in the Enter Electro folder, the scene with Thor.")
            jobs += second_jobs(second, output / "sm2", enter_electro.check_thor(clips[0]) if clips else None)
        if ps1:
            jobs += ps1_jobs(ps1, output / "ps1")
        later = []
        converted = {name.lower().rpartition(".")[0]: media / f"movie-{offset}.webm"
                     for _, name, offset, _, method in movies if method == STORED}
        for code, folder in found.items():
            now, then = language_jobs(folder, output, code, converted, bool(ps1))
            jobs += now
            later += then
        print("Languages: English" + "".join(", " + LANGUAGE_DISCS[code].short for code in found), flush=True)
        print("With the PlayStation version" if ps1 else "Without the PlayStation version", flush=True)
        print("With Enter Electro" if second else "Without Enter Electro", flush=True)
        failed = run(jobs)
        if later:
            failed += run(later)
        # blank.bik has no sound at all, more than a few failures are a problem
        if failed > 5:
            raise SystemExit(f"{failed} files could not be converted")

    write_version(output / "data.pkr")
    if second:
        # last, the page shows the second game when this file is there
        write_version(output / "sm2" / "CD.WAD")
    if ps1:
        # the same for the question about the version
        write_version(output / "ps1" / "CD.WAD")
    for code in found:
        # the page offers the languages that have this file
        write_version(output / "lang" / code / "CD.WAD")
    print("Game files are ready", flush=True)


if __name__ == "__main__":
    try:
        main()
    except assets.AssetError as error:
        raise SystemExit(str(error))
