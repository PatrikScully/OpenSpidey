"""Read the translated PlayStation discs of the first game.

Every language was sold on its own disc. The game takes the texts, pictures
and voices from the installed files, see docs/LANGUAGES.md.
"""

import os
from pathlib import Path
import tempfile

from assets import install_files
from enter_electro import Disc, inspect_disc, validate_disc_dir

# code: (name, name in English)
LANGUAGES = {"fr": ("Français", "French"), "de": ("Deutsch", "German"),
             "it": ("Italiano", "Italian"), "es": ("Español", "Spanish")}
WRONG_DISC = ("Choose the .cue or .bin file of the French, German, Italian or Spanish disc of "
              "Spider-Man (2000) for PlayStation.")


def _disc(code, program, sha256, dubbed):
    name = LANGUAGES[code][1]
    disc = Disc("Spider-Man (2000)", "Spider-Man in " + name, "The %s version of Spider-Man" % name, program, sha256,
                ("COMPILED.XA",) if dubbed else (), ("CINEMAS",) if dubbed else ())
    disc.wrong = WRONG_DISC
    return disc


# The Italian and Spanish discs have the English voices.
DISCS = {
    "fr": _disc("fr", "SLES_028.87", "cfa7b03e03dca4baf12c9b866f21d88c2484843b73e1d2d7642176dfb1506beb", True),
    "de": _disc("de", "SLES_028.88", "e7ac6ef2cc8f805d38d2e6d0b0ca1ca20b41b44d12f8d90e38a9af4ce490866d", True),
    "it": _disc("it", "SLES_028.89", "736bdaa77269b64c7329e37d3bf68c56a18b9dacc4704e4eee3be0c5f0405531", False),
    "es": _disc("es", "SLES_028.90", "cade4818acc82f65370b3974daf236d624d3975598379627454c182d22675e3d", False),
}
SELECTED = "selected.txt"


def import_language(selected, root, progress=None, cancelled=None):
    """Install a disc into its folder in root. Returns the code of the language."""
    first, *others = DISCS.values()
    info = inspect_disc(selected, first, others)
    code = next(code for code, disc in DISCS.items() if disc is info["disc"])
    install_files(info, Path(root) / code, lambda folder: validate_disc_dir(folder, info["disc"]), progress, cancelled)
    return code


def installed_languages(root):
    return [code for code, disc in DISCS.items() if (Path(root) / code / disc.program).is_file()]


def read_language(root):
    """The language the game starts with. The game writes the same file."""
    try:
        code = (Path(root) / SELECTED).read_text(encoding="ascii").strip()
    except (OSError, UnicodeDecodeError):
        return "en"
    return code if code in installed_languages(root) else "en"


def save_language(root, code):
    root = Path(root)
    root.mkdir(parents=True, exist_ok=True)
    handle, name = tempfile.mkstemp(prefix=".selected-", dir=root)
    try:
        with os.fdopen(handle, "w", encoding="ascii") as stream:
            stream.write(code + "\n")
        os.replace(name, root / SELECTED)
    except OSError:
        os.unlink(name)
        raise
