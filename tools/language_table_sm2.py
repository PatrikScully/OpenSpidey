"""Make platform/language_table_sm2.inc from the three European discs of Enter Electro.

    python3 tools/language_table_sm2.py DISCS

DISCS has the folders en, fr and de with the files of SLES-03623, SLES-03624 and
SLES-03625, as the setup app installs them.

Like the table of the first game it only says where on the disc a text is.
"""

import collections
from pathlib import Path
import re
import sys

from language_table import (is_text, menu_table, pair, print_table, print_voices, read_archive, read_module,
                            read_program, text_at)

PROGRAMS = {"en": "SLES_036.23", "fr": "SLES_036.24", "de": "SLES_036.25"}
LANGUAGES = ("fr", "de")
# (address of 51 starts, address of 816 lengths, type)
VOICES = {"en": (0x800A47F8, 0x800A48C4, "i"), "fr": (0x800A554C, 0x800A5618, "i"), "de": (0x800A5378, 0x800A5444, "i")}
MODULES = ("shell", "training")
# These are cut at the number that follows.
COUNTERS = {"Thugs defeated:": "Thugs defeated: xxx", "Total points:": "Total points:  xxx"}
# "view character models from the game" takes two lines in French
MORE_LINES = {"fr": {145: 2}, "de": {}}


def main():
    discs = Path(sys.argv[1])
    entries = {}     # as in language_table.py
    programs = {language: read_program(discs, language, PROGRAMS) for language in PROGRAMS}
    archives = {language: read_archive(discs / language) for language in PROGRAMS}
    tables = {language: menu_table(program) for language, program in programs.items()}

    def put(text, places):
        if text.casefold() not in entries:
            entries[text.casefold()] = (text, 0, 1, places)

    at = dict.fromkeys(LANGUAGES, 0)
    for i, offset in enumerate(tables["en"]):
        places = {}
        for language in LANGUAGES:
            lines = MORE_LINES[language].get(i, 1)
            places[language] = tables[language][at[language]:at[language] + lines]
            at[language] += lines
        text = text_at(programs["en"].data, offset)
        if is_text(text):
            put(text, places)
    assert all(at[language] == len(tables[language]) for language in LANGUAGES), at

    # Everything else is paired through the code or table that points to it.
    menu = set(tables["en"])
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
            # the first 0x80000 bytes are code that can look like text
            if (not number and offset in menu) or not (number or offset > 0x80000):
                continue
            places = {language: [number << 24 | count.most_common(1)[0][0]] for language, count in places.items()}
            if any(text_at(seconds[l].data, places[l][0] & 0xFFFFFF) != text for l in LANGUAGES):
                put(text, places)

    for text, same in COUNTERS.items():
        put(text, entries[same.casefold()][3])
    print("%d texts" % len(entries), file=sys.stderr)
    print_table("tools/language_table_sm2.py", "Sm2", ["", *(name + ".bin" for name in MODULES)], entries, LANGUAGES)
    print_voices("Sm2", discs, programs, VOICES, 51)


if __name__ == "__main__":
    main()
