#!/usr/bin/env python3
"""Prepare the game files for the web server.

Browsers cannot play Bink, so the movies (media.pkr) become WebM and the
voices (data.pkr) become MP3. Both get the name <offset in the archive>, which
is what the game asks for. media.pkr itself is reduced to its file list.

usage: prepare_assets.py <game folder or folder with one .iso> <output folder>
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

HEADER = struct.Struct("<II")
FOOTER = struct.Struct("<iII")
DIRECTORY = struct.Struct("<32sII")
FILE = struct.Struct("<32sIiIII")
STORED = -2
ZLIB = 2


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


def convert(archive, offset, size, target, arguments, limit):
    with tempfile.NamedTemporaryFile(suffix=".bik") as bink:
        with open(archive, "rb") as f:
            f.seek(offset)
            bink.write(f.read(size))
        bink.flush()
        part = target.with_name("part-" + target.name)
        result = subprocess.run(
            ["ffmpeg", "-nostdin", "-hide_banner", "-loglevel", "error", "-y", "-threads", str(limit),
             "-i", bink.name, *arguments, "-threads", str(limit), str(part)],
            capture_output=True, text=True)
    if result.returncode:
        part.unlink(missing_ok=True)
        return result.stderr.strip().splitlines()[-1:] or ["ffmpeg failed"]
    part.rename(target)
    return None


def cut_out_hero(archive, files, target):
    """Spider-Man from the title screen, for the menu of the page.

    hero-mask.png has only his outline: gray is the figure, alpha the figure
    with a black line around it. The page also works without the picture.
    """
    found = [f for f in files if f[:2] == ("data\\", "Title.bmp") and f[4] == ZLIB]
    if not found:
        return "no Title.bmp in data.pkr"
    with open(archive, "rb") as f:
        f.seek(found[0][2])
        picture = zlib.decompress(f.read(found[0][3]))
    if struct.unpack_from("<ii", picture, 18) != (512, 240):
        return "Title.bmp has another size"
    # The picture is small and has few colors: smooth it, make it four times
    # as wide in 4:3, then smooth and sharpen the edges.
    steps = ("[0]format=gbrp,nlmeans=s=7:p=3:r=9,scale=2132:1600:flags=bicubic,crop=947:1180:568:254,"
             "bilateral=sigmaS=4:sigmaR=0.1:planes=7,unsharp=9:9:1.0:9:9:0,scale=757:944:flags=area,format=gbrp[picture];"
             "[1]split[m1][m2];[m1]format=gray,format=gbrp[figure];[m2]alphaextract[edge];"
             "color=0x0c061c:s=757x944,format=gbrp[dark];"
             "[dark][picture][figure]maskedmerge=planes=7[drawn];[drawn][edge]alphamerge")
    with tempfile.NamedTemporaryFile(suffix=".bmp") as bmp:
        bmp.write(picture)
        bmp.flush()
        result = subprocess.run(
            ["ffmpeg", "-nostdin", "-hide_banner", "-loglevel", "error", "-y", "-i", bmp.name,
             "-i", str(HERE / "hero-mask.png"), "-filter_complex", steps, "-frames:v", "1", str(target)],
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
        # 29.97 fps, 4:3. Realtime VP8 is quick and plays everywhere.
        video = ["-c:v", "libvpx", "-b:v", "3M", "-crf", "8", "-deadline", "good", "-cpu-used", "4",
                 "-pix_fmt", "yuv420p", "-c:a", "libvorbis", "-q:a", "5", "-ac", "2", "-f", "webm"]
        voice = ["-vn", "-ac", "2", "-ar", "44100", "-c:a", "libmp3lame", "-q:a", "4", "-f", "mp3"]
        for kind, archive, files, arguments, suffix in (
                ("movie", "media.pkr", movies, video, ".webm"), ("voice", "data.pkr", voices, voice, ".mp3")):
            for _, name, offset, size, method in files:
                if method == STORED:
                    jobs.append((name, game / archive, offset, size, media / f"{kind}-{offset}{suffix}", arguments))
        jobs.sort(key=lambda job: -job[3])
        workers = min(int(os.environ.get("JOBS", 0)) or os.cpu_count() or 2, 16)
        print(f"Converting {len(movies)} movies and {len(voices)} voices with {workers} jobs", flush=True)
        failed = 0
        with concurrent.futures.ThreadPoolExecutor(workers) as pool:
            running = {pool.submit(convert, *job[1:], 1): job[0] for job in jobs}
            for done, future in enumerate(concurrent.futures.as_completed(running), 1):
                problem = future.result()
                if problem:
                    failed += 1
                    print(f"  {running[future]}: {problem[0]}", flush=True)
                if done % 200 == 0:
                    print(f"  {done} of {len(jobs)}", flush=True)
        # blank.bik has no sound at all, more than a few failures are a problem
        if failed > 5:
            raise SystemExit(f"{failed} files could not be converted")

    digest = hashlib.sha256()
    with open(output / "data.pkr", "rb") as f:
        while block := f.read(1 << 20):
            digest.update(block)
    (output / "version.txt").write_text(digest.hexdigest()[:12])
    print("Game files are ready", flush=True)


if __name__ == "__main__":
    try:
        main()
    except assets.AssetError as error:
        raise SystemExit(str(error))
