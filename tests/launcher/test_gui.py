"""Exercise real Tk widgets and the import worker under a display server."""

import os
from pathlib import Path
import sys
import tempfile
import time
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "platform/launcher"))
import config
import launcher


@unittest.skipUnless(os.environ.get("DISPLAY") or os.name == "nt", "A display server is required")
class LauncherGuiTests(unittest.TestCase):
    def setUp(self):
        import tkinter as tk
        self.temp = tempfile.TemporaryDirectory()
        self.root = tk.Tk()
        self.path = Path(self.temp.name).resolve()
        self.window = launcher.SetupWindow(self.root, dict(config.DEFAULTS), self.path / "settings.json", self.path)
        self.root.update()

    def tearDown(self):
        try:
            self.root.destroy()
        except self.window.tk.TclError:
            pass
        self.temp.cleanup()

    def test_pages_and_controls_save_values(self):
        for name in self.window.pages:
            self.window.show_page(name)
            self.root.update()
            self.assertTrue(self.window.pages[name].winfo_ismapped())
        self.window.mode_label.set("Borderless fullscreen")
        self.window.vars["resolution"].set("1920x1080")
        self.window.antialiasing_label.set("Off")
        self.window.filtering_label.set("16x")
        self.window.vars["master_volume"].set(43)
        self.window.vars["mouse_sensitivity"].set(5)
        self.window.vars["invert_mouse_y"].set(True)
        self.window.vars["widescreen"].set(False)
        self.window.vars["effects"].set(False)
        self.window.vars["wide_panel"].set(False)
        self.window.vars["haze"].set(False)
        self.window.vars["shadows"].set(False)
        self.window.vars["soft_smoke"].set(False)
        self.window.vars["smooth_light"].set(False)
        for name in ("world_shadows", "lights", "reflections"):
            self.window.vars[name].set(False)
        self.assertTrue(self.window.read_values()["fps60"])
        self.window.vars["fps60"].set(False)
        values = self.window.read_values()
        self.assertFalse(values["fps60"])
        self.assertEqual(values["window_mode"], "borderless")
        self.assertEqual((values["msaa"], values["anisotropy"]), (0, 16))
        self.assertEqual(values["master_volume"], 43)
        self.assertEqual(values["mouse_sensitivity"], 5)
        self.assertTrue(values["invert_mouse_y"])
        self.assertEqual((values["widescreen"], values["wide_panel"], values["effects"]), (False, False, False))
        self.assertEqual((values["haze"], values["soft_smoke"], values["shadows"], values["smooth_light"]), (False, False, False, False))
        self.assertEqual((values["world_shadows"], values["lights"], values["reflections"]), (False, False, False))
        self.assertLess(self.window.start_button.winfo_rooty() + self.window.start_button.winfo_height(), self.root.winfo_rooty() + self.root.winfo_height())

    def test_missing_source_does_not_save_or_start(self):
        self.window.start()
        self.assertFalse(self.window.busy)
        self.assertIsNone(self.window.result)
        self.assertFalse((self.path / "settings.json").exists())

    def test_worker_reports_progress_and_saves_after_validation(self):
        self.window.vars["source_path"].set(str(self.path / "disc.iso"))
        def importer(source, destination, progress, cancelled):
            progress(50, 100, "data.pkr")
            return Path(destination)
        with mock.patch("launcher.import_iso", side_effect=importer):
            self.window.start()
            deadline = time.monotonic() + 3
            while self.window.result is None and time.monotonic() < deadline:
                self.root.update()
                time.sleep(0.01)
        self.assertIsNotNone(self.window.result)
        self.assertEqual(config.load_settings(self.path / "settings.json")[0]["game_dir"], str(self.path / "game"))

    def test_source_kind_follows_the_chosen_path(self):
        folder = self.path / "installed"
        folder.mkdir()
        program = folder / "SpideyPC.exe"
        program.write_bytes(b"MZ")
        disc = self.path / "disc.iso"
        disc.write_bytes(b"disc")
        for chosen, mode, path in ((" %s " % folder, "directory", folder), (disc, "iso", disc), (program, "directory", folder)):
            with mock.patch("launcher.threading.Thread") as worker:
                self.window.busy = False
                self.window.vars["source_path"].set(str(chosen))
                self.window.start()
            values = worker.call_args.kwargs["args"][0]
            self.assertEqual((values["source_mode"], values["source_path"]), (mode, str(path)))
        self.window.busy = False

    def test_cancelled_import_does_not_start_game(self):
        self.window.vars["source_path"].set(str(self.path / "disc.iso"))
        def importer(source, destination, progress, cancelled):
            while not cancelled():
                time.sleep(0.005)
            raise launcher.ImportCancelled("Import cancelled.")
        with mock.patch("launcher.import_iso", side_effect=importer):
            self.window.start()
            self.window.close()
            deadline = time.monotonic() + 3
            while self.window.busy and time.monotonic() < deadline:
                self.root.update()
                time.sleep(0.01)
        self.assertFalse(self.window.busy)
        self.assertIsNone(self.window.result)
        self.assertFalse((self.path / "settings.json").exists())

    def test_saved_cache_works_when_iso_has_moved(self):
        missing_iso = str(self.path / "moved-disc.iso")
        self.window.settings.update(source_path=missing_iso, game_dir=str(self.path / "game"))
        self.window.vars["source_path"].set(missing_iso)
        with mock.patch("launcher.import_iso") as importer, \
             mock.patch("launcher.validate_game_dir", return_value=self.path / "game"):
            self.window.start()
            deadline = time.monotonic() + 3
            while self.window.result is None and time.monotonic() < deadline:
                self.root.update()
                time.sleep(0.01)
        importer.assert_not_called()
        self.assertIsNotNone(self.window.result)


if __name__ == "__main__":
    unittest.main()
