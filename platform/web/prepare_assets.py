#!/usr/bin/env python3
"""Prepare the game files for the web server.

Browsers cannot play Bink, so the movies (media.pkr) become WebM and the
voices (data.pkr) become MP3. Both get the name <offset in the archive>, which
is what the game asks for. media.pkr itself is reduced to its file list.

The second game is optional. Its folder has the BIN/CUE image of the disc, or
is the games/sm2 folder of the desktop version. The files go to sm2/ in the
output: movies with their name, voices with the number of the track. An empty
folder is the same as none.

usage: prepare_assets.py <game folder or folder with one .iso> <output folder>
                         [<Enter Electro folder>]
"""
import concurrent.futures
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "launcher"))
import assets  # noqa: E402
import enter_electro  # noqa: E402

HEADER = struct.Struct("<II")
FOOTER = struct.Struct("<iII")
DIRECTORY = struct.Struct("<32sII")
FILE = struct.Struct("<32sIiIII")
STORED = -2
ZLIB = 2

# Places in SLES_036.23, the same as in platform/sm2_audio.cpp.
XA_GROUPS, XA_CHANNELS, XA_BLOCK = 51, 16, 16
XA_STARTS, XA_LENGTHS = 0x800A47F8, 0x800A48C4
EXE_LOAD, EXE_HEADER = 0x80010000, 0x800
SECTOR = enter_electro.SECTOR_SIZE


# Realtime VP8 is quick and plays everywhere.
VIDEO = ["-c:v", "libvpx", "-b:v", "3M", "-crf", "8", "-deadline", "good", "-cpu-used", "4",
         "-pix_fmt", "yuv420p", "-c:a", "libvorbis", "-q:a", "5", "-ac", "2", "-f", "webm"]
VOICE = ["-vn", "-ac", "2", "-ar", "44100", "-c:a", "libmp3lame", "-q:a", "4", "-f", "mp3"]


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


def find_second(source, work):
    """The installed files of Enter Electro, or None when there are none."""
    entries = [p for p in source.iterdir() if not p.name.startswith(".")]
    if (source / assets.MANIFEST_NAME).is_file():
        # the check wants a writable folder
        game = work / "sm2"
        game.mkdir()
        for path in [*entries, source / assets.MANIFEST_NAME]:
            (game / path.name).symlink_to(path.resolve())
        return enter_electro.validate_sm2_dir(game)
    if not entries:
        return None
    images = [p for p in entries if p.suffix.lower() == ".cue"] or [p for p in entries if p.suffix.lower() == ".bin"]
    if len(images) != 1:
        raise SystemExit("Put one BIN/CUE image of Enter Electro in its folder.")
    print(f"Reading {images[0].name}", flush=True)
    return enter_electro.import_disc(images[0], work / "sm2")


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


def second_jobs(game, output):
    """Copies the small files of Enter Electro, returns the files to convert."""
    media = output / "media"
    media.mkdir(parents=True, exist_ok=True)
    for name in ("SLES_036.23", "CD.HED", "CD.WAD"):
        shutil.copyfile(game / name, output / name)
    jobs = []
    # half the size of the movies of the first game
    video = [*VIDEO, "-b:v", "1500k"]
    for folder in enter_electro.MOVIE_FOLDERS:
        for path in sorted((game / folder).iterdir()):
            jobs.append((path.name, path.stat().st_size,
                         convert_str, path, media / f"{path.stem.lower()}.webm", video))
    voice = [*VOICE[:-2], "-ac", "1", "-f", "mp3"]
    for track, first, count in voice_tracks((game / "SLES_036.23").read_bytes()):
        jobs.append((f"voice {track}", count * SECTOR // XA_CHANNELS, convert_xa, game / "COMPILED.XA",
                     first, count, track % XA_CHANNELS, media / f"voice-{track}.mp3", voice))
    return jobs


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


def cut_out_hero(archive, files, target):
    """Spider-Man from the title screen of the first game."""
    found = [f for f in files if f[:2] == ("data\\", "Title.bmp") and f[4] == ZLIB]
    if not found:
        return "no Title.bmp in data.pkr"
    with open(archive, "rb") as f:
        f.seek(found[0][2])
        picture = zlib.decompress(f.read(found[0][3]))
    if struct.unpack_from("<ii", picture, 18) != (512, 240):
        return "Title.bmp has another size"
    # few colors: smooth it, then smooth and sharpen the edges
    return draw_hero(picture, [], "nlmeans=s=7:p=3:r=9,scale=2132:1600:flags=bicubic,crop=947:1180:568:254,"
                     "bilateral=sigmaS=4:sigmaR=0.1:planes=7,unsharp=9:9:1.0:9:9:0", "hero-mask.png", target)


def cut_out_second_hero(game, target):
    """Spider-Man from the title screen of Enter Electro."""
    size = (game / "CD.WAD").stat().st_size
    found = [f for f in enter_electro.parse_hed((game / "CD.HED").read_bytes(), size)
             if f[0].lower() == "titlepe.bmr"]
    if not found:
        return "no titlepe.bmr in CD.WAD"
    with open(game / "CD.WAD", "rb") as f:
        f.seek(found[0][1])
        picture = f.read(512 * 240 * 2)
    if len(picture) != 512 * 240 * 2 or found[0][2] < len(picture):
        return "titlepe.bmr has another size"
    # Colors of the PS1: 5 bits each, red lowest. The web lines are thin, so
    # nothing is smoothed here.
    return draw_hero(picture, ["-f", "rawvideo", "-pixel_format", "bgr555le", "-video_size", "512x240"],
                     "scale=2132:1600:flags=lanczos,crop=1173:1462:593:25", "hero-mask-2.png", target)


def draw_hero(picture, arguments, enlarge, mask, target):
    """Cuts the figure out of a title screen, for the menu of the page.

    The mask has only the outline: gray is the figure, alpha the figure with a
    black line around it. The page also works without the picture.
    """
    # the small picture gets four times as wide in 4:3, only the figure is cut
    steps = (f"[0]format=gbrp,{enlarge},scale=757:944:flags=area,format=gbrp[picture];"
             "[1]split[m1][m2];[m1]format=gray,format=gbrp[figure];[m2]alphaextract[edge];"
             "color=0x0c061c:s=757x944,format=gbrp[dark];"
             "[dark][picture][figure]maskedmerge=planes=7[drawn];[drawn][edge]alphamerge")
    with tempfile.NamedTemporaryFile(suffix=".bmp") as file:
        file.write(picture)
        file.flush()
        result = subprocess.run(
            ["ffmpeg", "-nostdin", "-hide_banner", "-loglevel", "error", "-y", *arguments, "-i", file.name,
             "-i", str(HERE / mask), "-filter_complex", steps, "-frames:v", "1", str(target)],
            capture_output=True, text=True)
    if result.returncode:
        target.unlink(missing_ok=True)
        return result.stderr.strip() or "ffmpeg failed"
    return None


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
        problem = cut_out_hero(game / "data.pkr", data, output / "hero.png")
        if problem:
            print(f"No picture for the menu: {problem}", flush=True)

        jobs = []
        for kind, archive, files, arguments, suffix in (
                ("movie", "media.pkr", movies, VIDEO, ".webm"), ("voice", "data.pkr", voices, VOICE, ".mp3")):
            for _, name, offset, size, method in files:
                if method == STORED:
                    jobs.append((name, size, convert, game / archive, offset, size,
                                 media / f"{kind}-{offset}{suffix}", arguments))
        second = find_second(Path(sys.argv[3]), Path(work)) if len(sys.argv) > 3 else None
        if second:
            jobs += second_jobs(second, output / "sm2")
            problem = cut_out_second_hero(second, output / "sm2" / "hero.png")
            if problem:
                print(f"No picture for Enter Electro: {problem}", flush=True)
        print("With Enter Electro" if second else "Without Enter Electro", flush=True)
        failed = run(jobs)
        # blank.bik has no sound at all, more than a few failures are a problem
        if failed > 5:
            raise SystemExit(f"{failed} files could not be converted")

    write_version(output / "data.pkr")
    if second:
        # last, the page shows the second game when this file is there
        write_version(output / "sm2" / "CD.WAD")
    print("Game files are ready", flush=True)


if __name__ == "__main__":
    try:
        main()
    except assets.AssetError as error:
        raise SystemExit(str(error))
