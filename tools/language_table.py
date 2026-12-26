"""Make platform/language_table.inc from the five European discs of Spider-Man.

    python3 tools/language_table.py DISCS PC_GAME

DISCS has the folders en, fr, de, it and es. Each has the files of the disc as
the setup app installs them, en is the English disc (SLES-02886) in the same
form. PC_GAME has SpideyPC.exe.

The table has no translated text. It says where on the disc the translation
of a PC text is, the game reads it from the player's own disc. Texts that no
disc has are translated in platform/language.cpp.
"""

import bisect
import collections
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "platform/launcher"))
from enter_electro import parse_hed

PROGRAMS = {"en": "SLES_028.86", "fr": "SLES_028.87", "de": "SLES_028.88", "it": "SLES_028.89", "es": "SLES_028.90"}
LANGUAGES = ("fr", "de", "it", "es")
# Start and length of the voice tracks, in blocks of 16 sectors:
# (address of 79 starts, address of 1264 lengths, type)
VOICES = {"en": (0x800989B4, 0x80098A54, "h"), "fr": (0x80098C1C, 0x80098D58, "i"), "de": (0x80098950, 0x800989F0, "h")}
# Table of all menu texts in SpideyPC.exe.
PC_TABLE, PC_TABLE_SIZE = 0x54B748, 293
MODULE_BASE = 0x80200000
MODULES = ("shell", "training")

# The menu tables of the discs have the same order, but some sentences take
# one more line. {first English index: lines}, all others take one.
MORE_LINES = {"fr": {187: 2}, "de": {180: 2}, "it": {}, "es": {166: 2, 178: 2, 180: 2, 185: 2}}

# PC sentences with other line breaks than the English disc:
# (PC lines, index of the first English line, number of English lines)
SENTENCES = (
    (("the henchmen are on the lookout for", "spidey and armed with two hand guns!"), 150, 2),
    (("select a collection mode to train in!",), 166, 1),
    (("collect as many coins as possible to", "get the highest score! Drop from the",
      "ceiling then zip-line up and be careful", "not to touch the electrical floor!"), 169, 4),
    (("train your fighting skills. eliminate as", "many opponents as possible within the",
      "selected amount of time!"), 174, 3),
    (("train your survival skills. try to", "dodge and avoid your opponents for", "as long as you can!"), 177, 2),
    (("train your web slinging abilities. try", "to arrive at the destination point as", "quickly as possible!"), 179, 2),
    (("Train your web shot! Eliminate the bad", "guys without hitting Spidey's friends!",
      "One point per foe. minus one per friend!"), 181, 3),
    (("train your item collecting abilities.", "collect the pickups as quickly as possible!"), 184, 2),
)

# PC text: English disc text with the same meaning
SAME = {
    "A controller has been removed": "Insert controller into",
    "or a VMU is being detected.": "Controller port 1",
    "press enter to continue.": "press any button to continue.",
    "Demo Play": "Demo",
    "buttons to center": "buttons to centre",
    "High Scores": "records",
    "Press Trigger R while": "Press R2 while mid-air to Swing",
    "Press \xa4\xff in mid-air to Swing": "Press \xa4\xff while mid-air to Swing",
    "Hold Trigger L For Target Mode": "Hold L1 to go into Target Swing Mode",
    "Hold L trigger to go": "Hold L1 to go into Target Swing Mode",
    "Press Trigger L + \xa4\xff to Zip line up": "Press R1 to Zip up",
}
# These are cut at the number that follows.
COUNTERS = {"Score:": "Score:     ", "Enemies killed:": "Enemies killed: xx"}


def text_at(data, offset):
    if not 0 <= offset < len(data):
        return None
    end = data.find(b"\0", offset, offset + 200)
    if end < offset or any(c < 32 and c != 10 for c in data[offset:end]):
        return None
    return data[offset:end].decode("cp1252", "replace")


def is_text(text):
    return bool(text) and sum(c.isalpha() for c in text) > 1


class Program:
    """Code and texts of a PS1 program or of a module of CD.WAD."""

    def __init__(self, data, start, base):
        self.data, self.start, self.base = data, start, base
        self.words = struct.unpack_from("<%dI" % ((len(data) - start) // 4), data, start)
        self.texts = {}
        high = {}
        for i, word in enumerate(self.words):
            op, rs, rt, low = word >> 26, word >> 21 & 31, word >> 16 & 31, word & 0xFFFF
            if op == 15:                     # lui
                high[rt] = low << 16, i
            elif op in (8, 9) and rs in high and i - high[rs][1] < 40:    # addiu
                self.add(i, high[rs][0] + (low - 65536 if low & 0x8000 else low))
            self.add(i, word)

    def offset(self, address):
        return address - self.base + self.start

    def add(self, index, address):
        offset = self.offset(address)
        if address >= self.base + 16 and is_text(text_at(self.data, offset)):
            self.texts.setdefault(index, offset)

    def shape(self, word):
        if self.base <= word < self.base + 0x100000:
            return 1
        op = word >> 26
        if op == 0:
            return word & 0xFC1FFFFF
        return op << 26 if op in (2, 3) else word & 0xFFFF0000


def pair(first, second):
    """Match the words of two builds of the same source: {index: index}."""
    size = 6
    a, b = [first.shape(w) for w in first.words], [second.shape(w) for w in second.words]
    seen = []
    for words in (a, b):
        places = collections.defaultdict(list)
        for i in range(len(words) - size):
            places[tuple(words[i:i + size])].append(i)
        seen.append(places)
    anchors = sorted((p[0], seen[1][key][0]) for key, p in seen[0].items()
                     if len(p) == 1 and len(seen[1].get(key, ())) == 1)
    # the longest part that rises in both
    tails, last, previous = [], [], [-1] * len(anchors)
    for i, (unused, y) in enumerate(anchors):
        j = bisect.bisect_left(tails, y)
        if j == len(tails):
            tails.append(y)
            last.append(i)
        else:
            tails[j], last[j] = y, i
        previous[i] = last[j - 1] if j else -1
    chain, i = [], last[-1]
    while i >= 0:
        chain.append(anchors[i])
        i = previous[i]
    chain.reverse()
    result = {}
    for (x, y), (x2, y2) in zip(chain, chain[1:] + [(len(a), len(b))]):
        for k in range(min(x2 - x, y2 - y)):
            result[x + k] = y + k
        if x2 - x != y2 - y:
            k = 1
            while x2 - k > x and y2 - k > y and a[x2 - k] == b[y2 - k]:
                result[x2 - k] = y2 - k
                k += 1
    return result


def read_program(folder, language, programs=PROGRAMS):
    data = (folder / language / programs[language]).read_bytes()
    return Program(data, 0x800, struct.unpack_from("<I", data, 0x18)[0])


def read_archive(folder):
    """The scripts and modules of CD.WAD: {name: bytes}."""
    archive = (folder / "CD.WAD").read_bytes()
    records = parse_hed((folder / "CD.HED").read_bytes(), len(archive))
    return {name.lower(): archive[offset:offset + size] for name, offset, size in reversed(records)
            if name.lower().endswith((".trg", ".bin", ".rel"))}


def voice_tracks(folder, language, program, voices=VOICES, groups=79):
    """Sound data of every track, without the sector headers."""
    first, second, kind = voices[language]
    starts = struct.unpack_from("<%d%s" % (groups, kind), program.data, program.offset(first))
    lengths = struct.unpack_from("<%d%s" % (groups * 16, kind), program.data, program.offset(second))
    with (folder / language / "COMPILED.XA").open("rb") as stream:
        for track, length in enumerate(lengths):
            if length < 0:
                yield None
                continue
            stream.seek(starts[track // 16] * 16 * 2352)
            data = stream.read(length * 16 * 2352)
            yield b"".join(data[i + 24:i + 2348] for i in range(track % 16 * 2352, len(data), 16 * 2352))


def read_module(archive, name):
    data = bytearray(archive[name + ".bin"])
    rel = struct.unpack("<%dI" % (len(archive[name + ".rel"]) // 4), archive[name + ".rel"])
    i = 0
    while i < len(rel) and rel[i] != 0xFFFFFFFF:
        place, kind = rel[i] & ~3, rel[i] & 3
        if kind == 1:                        # upper half, the target follows
            i += 1
            word = struct.unpack_from("<I", data, place)[0]
            struct.pack_into("<I", data, place, word & 0xFFFF0000 | (MODULE_BASE + rel[i] + 0x8000) >> 16)
        elif kind == 0 and place + 4 <= len(data):
            struct.pack_into("<I", data, place, struct.unpack_from("<I", data, place)[0] + MODULE_BASE)
        i += 1
    return Program(bytes(data), 0, MODULE_BASE)


def menu_table(program):
    """File offsets of the menu texts, the longest run of text pointers."""
    best, run = [], []
    for word in program.words + (0,):
        offset = program.offset(word)
        if program.base + 0x70000 <= word and text_at(program.data, offset) is not None:
            run.append(offset)
        else:
            best, run = max(best, run, key=len), []
    return best


def pc_texts(folder):
    data = (folder / "SpideyPC.exe").read_bytes()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    count, optional = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    base = struct.unpack_from("<I", data, pe + 52)[0]
    parts = [struct.unpack_from("<4I", data, pe + 24 + optional + 40 * i + 8) for i in range(count)]

    def offset(address):
        return next(address - base - start + raw for size, start, raw_size, raw in parts
                    if start <= address - base < start + raw_size)
    return [text_at(data, offset(struct.unpack_from("<I", data, offset(PC_TABLE + 4 * i))[0])) for i in range(PC_TABLE_SIZE)]


def messages(data):
    """Texts of the TextMessage commands (198) of a level script."""
    return [(m.start(1), m.group(1).decode("cp1252", "replace"))
            for m in re.finditer(rb"\xc6\0([\x20-\xff\n]{2,200}?)\0", data)]


def c_string(text):
    out = ""
    for byte in text.encode("cp1252"):
        out += chr(byte) if 32 <= byte < 127 and byte not in (34, 92) else "\\%03o" % byte
    return '"%s"' % out


def print_table(tool, prefix, files, entries, languages):
    print("// Made by %s, do not edit." % tool)
    print("// Where the translation of each English text is on the discs. A place is the")
    print("// number of the file << 24 | offset, file 0 is the program.")
    print("static const char* const g%sLanguageFiles[] =\n{" % prefix)
    for name in files:
        print("\t%s," % c_string(name))
    print("};\n\nstatic const SLanguageText g%sLanguageTexts[] =\n{" % prefix)
    for text, line, lines, places in entries.values():
        cells = ", ".join("{ %s }" % ", ".join("0x%X" % p for p in places[language]) for language in languages)
        print("\t{ %s, %d, %d, { %s } }," % (c_string(text), line, lines, cells))


def print_voices(prefix, discs, programs, voices, groups):
    size = groups * 2
    print("};\n\n// One bit for every voice track that is spoken in French and in German. The")
    print("// others are music or sounds.")
    print("static const u8 g%sLanguageVoices[2][%d] =\n{" % (prefix, size))
    english = list(voice_tracks(discs, "en", programs["en"], voices, groups))
    for language in ("fr", "de"):
        bits = bytearray(size)
        for track, data in enumerate(voice_tracks(discs, language, programs[language], voices, groups)):
            if data is not None and data != english[track]:
                bits[track >> 3] |= 1 << (track & 7)
        print("\t{")
        for i in range(0, len(bits), 16):
            print("\t\t" + " ".join("0x%02X," % b for b in bits[i:i + 16]))
        print("\t},")
    print("};")


def main():
    discs, pc_game = Path(sys.argv[1]), Path(sys.argv[2])
    files = ["", "shell.bin", "training.bin"]
    # {key: (text, line, lines, {language: [places]})}, a place is file << 24 | offset
    entries = {}

    def put(text, line, lines, places):
        if text and text.casefold() not in entries:
            entries[text.casefold()] = (text, line, lines, places)

    programs = {language: read_program(discs, language) for language in PROGRAMS}
    archives = {language: read_archive(discs / language) for language in PROGRAMS}
    tables = {language: menu_table(program) for language, program in programs.items()}
    english = [text_at(programs["en"].data, offset) for offset in tables["en"]]
    place = {}
    for language in LANGUAGES:
        place[language], at = [], 0
        for i in range(len(english)):
            lines = MORE_LINES[language].get(i, 1)
            place[language].append(list(range(at, at + lines)))
            at += lines
        assert at == len(tables[language]), (language, at, len(tables[language]))

    def table_places(first, count):
        return {language: [tables[language][k] for i in range(first, first + count) for k in place[language][i]]
                for language in LANGUAGES}

    for lines, first, count in SENTENCES:
        for i, line in enumerate(lines):
            put(line, i, len(lines), table_places(first, count))
    index = {}
    for i, text in enumerate(english):
        index.setdefault(text.casefold(), i)
        if is_text(text):
            put(text, 0, 1, table_places(i, 1))

    # Everything else is paired through the code or table that points to it.
    for number, name in enumerate(("",) + MODULES):
        first = read_module(archives["en"], name) if name else programs["en"]
        found, seconds = {}, {}
        for language in LANGUAGES:
            second = seconds[language] = read_module(archives[language], name) if name else programs[language]
            same = pair(first, second)
            for i, offset in first.texts.items():
                other = second.texts.get(same.get(i))
                if other is not None:
                    found.setdefault(offset, {}).setdefault(language, collections.Counter())[other] += 1
        for offset, places in sorted(found.items()):
            text = text_at(first.data, offset)
            if len(places) != len(LANGUAGES) or not re.fullmatch(r"[A-Za-z][\w .,'!?:&-]{2,}", text) or re.search(r"\.(rle|bmr)$|^bu00|\d{4}$", text):
                continue
            places = {language: [number << 24 | count.most_common(1)[0][0]] for language, count in places.items()}
            texts = [text_at(seconds[l].data, places[l][0] & 0xFFFFFF) for l in LANGUAGES]
            # the first 0x80000 bytes are code that can look like text
            if (number or offset > 0x80000) and any(t != text for t in texts):
                put(text, 0, 1, places)

    for name in sorted(name for name in archives["en"] if name.endswith("_t.trg")):
        first = messages(archives["en"][name])
        others = [messages(archives[language][name]) for language in LANGUAGES]
        assert all(len(other) == len(first) for other in others), name
        new = [i for i, (unused, text) in enumerate(first) if text.casefold() not in entries]
        if new and name not in files:
            files.append(name)
        for i in new:
            put(first[i][1], 0, 1, {language: [files.index(name) << 24 | other[i][0]]
                                    for language, other in zip(LANGUAGES, others)})

    for text, same in SAME.items():
        put(text, 0, 1, entries[same.casefold()][3])
    for text, same in COUNTERS.items():
        put(text, 0, 1, next(e[3] for e in entries.values() if e[0].startswith(same[:-3])))

    missing = [text for text in pc_texts(pc_game) if is_text(text) and text.casefold() not in entries]
    print("%d texts, PC texts that no disc has: %s" % (len(entries), missing), file=sys.stderr)

    print_table("tools/language_table.py", "", files, entries, LANGUAGES)
    print_voices("", discs, programs, VOICES, 79)


if __name__ == "__main__":
    main()
