"""Small synthetic discs cover the import of the translated PlayStation discs."""

import hashlib
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "platform/launcher"))
import assets
import languages
from test_enter_electro import FORM2, PROGRAM, make_disc


class LanguageTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="openspidey-language-test-")
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name).resolve()
        self.root = self.folder / "data/languages"
        self.bin = self.folder / "disc.bin"
        programs = {name: hashlib.sha256(PROGRAM).hexdigest() for name in languages.PROGRAMS}
        supported = mock.patch.object(languages, "PROGRAMS", programs)
        supported.start()
        self.addCleanup(supported.stop)

    def disc(self, code, **changes):
        program = languages.LANGUAGES[code][2]
        files = {"SLES_036.23": None, "HEADLINE/HL_E1M4.STR": None, "CINEMAS/E1M0.STR": None,
                 "SYSTEM.CNF": b"BOOT = cdrom:\\%s;1\r\n" % program.encode(), program: PROGRAM,
                 "CINEMAS/L1M1.STR": FORM2}
        files.update(changes)
        make_disc(self.bin, files)
        return self.bin

    def test_every_disc_goes_to_its_own_folder(self):
        for code, language in languages.LANGUAGES.items():
            with self.subTest(code=code):
                self.assertEqual(languages.import_language(self.disc(code), self.root), code)
                folder = self.root / code
                self.assertEqual((folder / language[2]).read_bytes(), PROGRAM)
                self.assertTrue((folder / "CD.WAD").is_file())
                # the Italian and Spanish discs have the English voices
                self.assertEqual((folder / "COMPILED.XA").exists(), language[4])
                self.assertEqual((folder / "CINEMAS/L1M1.STR").exists(), language[4])
        self.assertEqual(languages.installed_languages(self.root), list(languages.LANGUAGES))

    def test_other_discs_are_refused(self):
        make_disc(self.bin)
        with self.assertRaises(assets.AssetError):
            languages.import_language(self.bin, self.root)
        self.assertEqual(languages.installed_languages(self.root), [])

    def test_a_changed_program_is_refused(self):
        with self.assertRaises(assets.AssetError):
            languages.import_language(self.disc("de", **{"SLES_028.88": PROGRAM + b"x"}), self.root)
        self.assertEqual(languages.installed_languages(self.root), [])

    def test_a_dubbed_disc_needs_its_movies(self):
        with self.assertRaisesRegex(assets.AssetError, "movies are missing"):
            languages.import_language(self.disc("fr", **{"CINEMAS/L1M1.STR": None}), self.root)

    def test_cancel_leaves_nothing(self):
        with self.assertRaises(assets.ImportCancelled):
            languages.import_language(self.disc("it"), self.root, cancelled=lambda: True)
        self.assertEqual(languages.installed_languages(self.root), [])

    def test_choice_is_kept_and_checked(self):
        self.assertEqual(languages.read_language(self.root), "en")
        languages.import_language(self.disc("es"), self.root)
        languages.save_language(self.root, "es")
        self.assertEqual(languages.read_language(self.root), "es")
        languages.save_language(self.root, "de")
        self.assertEqual(languages.read_language(self.root), "en")
        for damaged in (b"", b"\xff\xfe", b"../es\n"):
            (self.root / languages.SELECTED).write_bytes(damaged)
            self.assertEqual(languages.read_language(self.root), "en")
        self.assertEqual([path.name for path in self.root.iterdir() if path.name.startswith(".selected")], [])


if __name__ == "__main__":
    unittest.main()
