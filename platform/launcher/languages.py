"""Read the translated PlayStation discs of the first game.

Every language was sold on its own disc. The game takes the texts, pictures
and voices from the installed files, see docs/LANGUAGES.md.
"""

import os
from pathlib import Path
import re
import tempfile

from assets import AssetError, install_files
from enter_electro import inspect_image, validate_disc_dir


# code: (name, name in English, program, hash of the program, has its own voices)
LANGUAGES = {
    "fr": ("Français", "French", "SLES_028.87",
           "cfa7b03e03dca4baf12c9b866f21d88c2484843b73e1d2d7642176dfb1506beb", True),
    "de": ("Deutsch", "German", "SLES_028.88",
           "e7ac6ef2cc8f805d38d2e6d0b0ca1ca20b41b44d12f8d90e38a9af4ce490866d", True),
    "it": ("Italiano", "Italian", "SLES_028.89",
           "736bdaa77269b64c7329e37d3bf68c56a18b9dacc4704e4eee3be0c5f0405531", False),
    "es": ("Español", "Spanish", "SLES_028.90",
           "cade4818acc82f65370b3974daf236d624d3975598379627454c182d22675e3d", False),
}
CODES = {language[2]: code for code, language in LANGUAGES.items()}
PROGRAMS = {language[2]: language[3] for language in LANGUAGES.values()}
WRONG_DISC = ("Choose the .cue or .bin file of the French, German, Italian or Spanish disc of "
              "Spider-Man (2000) for PlayStation.")
VOICES = "COMPILED.XA"
SELECTED = "selected.txt"


def _raw_names(entries, program):
    if not LANGUAGES[CODES[program]][4]:
        return []
    movies = sorted(key.upper() for key, entry in entries.items()
                    if re.fullmatch(r"cinemas/l\dm\d\.str", key) and not entry["directory"])
    if not movies:
        raise AssetError("The movies are missing on this disc image.")
    return [VOICES] + movies


def validate_language_dir(folder):
    return validate_disc_dir(folder, "language", PROGRAMS,
                             lambda program: (VOICES,) if LANGUAGES[CODES[program]][4] else ())[0]


def import_language(selected, root, progress=None, cancelled=None):
    """Install a disc into its folder in root. Returns the code of the language."""
    info = inspect_image(selected, PROGRAMS, WRONG_DISC, _raw_names)
    code = CODES[info["program"]]
    install_files(info, Path(root) / code, validate_language_dir, progress, cancelled)
    return code


def installed_languages(root):
    return [code for code, language in LANGUAGES.items() if (Path(root) / code / language[2]).is_file()]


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
