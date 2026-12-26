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

    def use(self, name):
        """Use a control like Enter does."""
        self.root.update()
        self.window.controls[name].press()
        self.root.update()

    def step(self, name, by=1):
        self.root.update()
        self.window.controls[name].step(by)
        self.root.update()

    def test_every_setting_can_be_changed_and_is_saved(self):
        before = self.window.read_values()
        seen = set()
        for screen, rows in launcher.SETTINGS.items():
            self.window.show(screen)
            for setting in rows:
                # borderless would lock the resolution
                self.step(setting.key, 1 if setting.options and setting.key != "window_mode" else -1)
                self.assertNotEqual(self.window.read_values()[setting.key], before[setting.key], setting.key)
                seen.add(setting.key)
        # what the player can change elsewhere, and what is not a setting
        others = {"schema", "source_mode", "source_path", "game_dir", "game", "sm2_source_path", "sm2_dir", "sm1_version",
                  "ps1_source_path", "ps1_dir", "thor_ending", "thor_path", "chosen"}
        self.assertEqual(seen | others, set(config.DEFAULTS))
        self.window.show("sound")
        self.use("reset")
        self.assertEqual(self.window.read_values()["master_volume"], 100)
        self.assertNotEqual(self.window.read_values()["vsync"], before["vsync"])

    def test_choices_go_around_and_keep_unknown_values(self):
        self.window.show("display")
        for unused in range(3):
            self.step("window_mode")
        self.assertEqual(self.window.read_values()["window_mode"], "windowed")
        self.step("window_mode", -1)
        self.assertEqual(self.window.read_values()["window_mode"], "fullscreen")
        self.window.vars["resolution"].set("1111x777")
        self.step("resolution")
        self.step("resolution", -1)
        self.assertEqual(self.window.read_values()["resolution"], "3840x2160")

    def test_borderless_preserves_the_chosen_resolution(self):
        self.window.vars["resolution"].set("1920x1080")
        self.window.show("display")
        self.step("window_mode")
        self.assertIsNone(self.window.controls["resolution"].step)
        self.assertEqual(self.window.read_values()["resolution"], "1920x1080")
        self.step("window_mode")
        self.step("resolution")
        self.assertEqual(self.window.read_values()["resolution"], "1920x1200")

    def reopen(self):
        """Close the window and open the app again."""
        import tkinter as tk
        self.window.close()
        self.root = tk.Tk()
        self.window = launcher.SetupWindow(self.root, config.load_settings(self.path / "settings.json")[0], self.path / "settings.json", self.path)
        self.root.update()

    def test_everything_is_remembered_without_a_start(self):
        path = self.path / "settings.json"
        config.save_settings(path, dict(config.DEFAULTS, source_path="/first.iso", game_dir="/installed"))
        self.window.settings = config.load_settings(path)[0]
        chosen = {"vsync": False, "source_path": "/other.iso", "game": "sm2", "sm2_source_path": "/electro.cue", "sm1_version": "ps1",
                  "ps1_source_path": "/ps1.cue", "thor_path": "/thor.mov", "thor_ending": True, "master_volume": 35}
        for key, value in chosen.items():
            self.window.vars[key].set(value)
        self.reopen()
        self.assertEqual(self.window.screen, "home")
        values = self.window.read_values()
        self.assertEqual({key: values[key] for key in chosen}, chosen)
        # the installed copy still belongs to its own disc
        saved = config.load_settings(path)[0]
        self.assertEqual((saved["source_path"], saved["game_dir"]), ("/first.iso", "/installed"))
        # back to the installed disc
        self.window.vars["source_path"].set("/first.iso")
        self.reopen()
        self.assertEqual(self.window.vars["source_path"].get(), "/first.iso")
        self.assertNotIn("source_path", config.load_settings(path)[0]["chosen"])

    def test_choices_are_saved_at_once_when_the_screen_changes(self):
        path = self.path / "settings.json"
        self.window.show("sound")
        self.step("music_volume", -1)
        self.use("back")
        self.assertEqual(config.load_settings(path)[0]["music_volume"], 95)

    def test_starting_one_game_keeps_the_choices_for_the_other(self):
        for key, value in {"game": "sm2", "source_path": "/pc.iso", "sm2_source_path": "/electro.cue", "sm1_version": "ps1", "ps1_source_path": "/ps1.cue"}.items():
            self.window.vars[key].set(value)
        with mock.patch("launcher.import_iso", side_effect=lambda source, destination, progress, cancelled: Path(destination)), \
                mock.patch("launcher.import_disc", side_effect=lambda source, destination, progress, cancelled: Path(destination)):
            self.window.start()
            self.wait_until(lambda: self.window.result is not None)
        saved = config.load_settings(self.path / "settings.json")[0]
        self.assertEqual((saved["sm1_version"], saved["ps1_dir"], saved["chosen"]), ("ps1", "", {"ps1_source_path": "/ps1.cue"}))

    def test_closing_without_a_change_saves_nothing(self):
        self.window.close()
        self.assertFalse((self.path / "settings.json").exists())

    def test_missing_source_does_not_save_or_start(self):
        self.window.start()
        self.assertFalse(self.window.busy)
        self.assertIsNone(self.window.result)
        self.assertEqual(self.window.screen, "files")
        self.assertIn("PC game first", self.window.message)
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

    def wait_until(self, done):
        deadline = time.monotonic() + 3
        while not done() and time.monotonic() < deadline:
            self.root.update()
            time.sleep(0.01)
        self.assertTrue(done())

    def test_language_disc_is_added_and_chosen(self):
        for game, folder, program in (("sm1", "languages", "SLES_028.88"), ("sm2", "languages/sm2", "SLES_036.25")):
            languages = self.path / folder
            self.window.vars["game"].set(game)
            self.window.show("language")
            self.root.update()
            self.assertEqual({name for name in self.window.controls if name.startswith("language-")},
                             {"language-" + code for code in ("en", *launcher.LANGUAGE_DISCS[game])})

            def importer(selected, root, progress, cancelled, discs):
                self.assertEqual((selected, root, discs), ("disc.cue", languages, launcher.LANGUAGE_DISCS[game]))
                progress(1, 2, "CD.WAD")
                (languages / "de").mkdir(parents=True)
                (languages / "de" / program).write_bytes(b"program")
                return "de"
            with mock.patch("launcher.import_language", side_effect=importer), mock.patch("tkinter.filedialog.askopenfilename", return_value="disc.cue"):
                self.window.controls["language-de"].press()
                self.assertEqual((self.window.busy, self.window.screen), (True, "progress"))
                self.wait_until(lambda: not self.window.busy)
            self.assertEqual((self.window.screen, self.window.language[game].get()), ("language", "de"))
            self.use("language-en")
            self.assertEqual(self.window.language[game].get(), "en")
            self.use("language-de")
            self.assertEqual(self.window.language[game].get(), "de")
        # each game keeps its own choice
        self.window.language["sm1"].set("en")
        self.window.vars["game"].set("sm1")
        self.window.vars["source_path"].set(str(self.path / "disc.iso"))
        with mock.patch("launcher.import_iso", side_effect=lambda source, destination, progress, cancelled: Path(destination)):
            self.window.start()
            self.wait_until(lambda: self.window.result is not None)
        self.assertEqual((self.path / "languages/sm2/selected.txt").read_text(), "de\n")
        self.assertEqual((self.path / "languages/selected.txt").read_text(), "en\n")

    def test_wrong_language_disc_keeps_the_window_usable(self):
        self.window.show("language")
        with mock.patch("launcher.import_language", side_effect=launcher.AssetError("wrong disc")), \
                mock.patch("tkinter.filedialog.askopenfilename", return_value="disc.cue"):
            self.window.add_language("sm2")
            self.wait_until(lambda: not self.window.busy)
        self.assertEqual((self.window.screen, self.window.message), ("language", "wrong disc"))
        self.assertEqual([code.get() for code in self.window.language.values()], ["en", "en"])
        self.assertFalse((self.path / "languages").exists())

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
                self.window.show("home")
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

    def wait(self):
        deadline = time.monotonic() + 3
        while self.window.busy and time.monotonic() < deadline:
            self.root.update()
            time.sleep(0.01)
        self.assertFalse(self.window.busy)

    def test_cancel_goes_back_to_the_screen_before(self):
        self.window.vars["source_path"].set(str(self.path / "disc.iso"))
        self.window.show("files")

        def importer(source, destination, progress, cancelled):
            while not cancelled():
                time.sleep(0.005)
            raise launcher.ImportCancelled("Import cancelled.")
        with mock.patch("launcher.import_iso", side_effect=importer):
            self.use("start")
            self.assertEqual(self.window.screen, "progress")
            self.use("back")
            self.wait()
        self.assertEqual((self.window.screen, self.window.message, self.window.closing), ("files", "", False))

    def key(self, name):
        self.window.view.event_generate("<%s>" % name)
        self.root.update()

    def test_game_choice_works_with_the_keyboard(self):
        self.assertEqual(self.window.screen, "pick")
        self.window.view.focus_force()
        self.root.update()
        self.key("Tab")
        self.assertEqual(self.window.focus, "sm1")
        self.key("Right")
        self.assertEqual(self.window.focus, "sm2")
        self.key("Left")
        self.assertEqual(self.window.focus, "sm1")
        self.key("Right")
        self.key("Return")
        # nothing is installed, so the next question is where the files are
        self.assertEqual((self.window.read_values()["game"], self.window.screen), ("sm2", "files"))
        self.assertEqual({"source_path", "sm2_source_path"} - set(self.window.controls), set())

    def test_menu_works_with_the_keyboard(self):
        self.window.vars["source_path"].set("/disc.iso")
        self.window.show("home")
        self.window.view.focus_force()
        self.root.update()
        self.assertEqual(self.window.focus, "play")
        for key, name in (("Down", "files"), ("Down", "language"), ("Right", "sound"), ("Up", "effects"), ("Left", "files")):
            self.key(key)
            self.assertEqual((self.window.focus, self.window.on), (name, name))
        self.key("Right")
        self.key("Return")
        self.assertEqual(self.window.screen, "effects")
        self.key("Down")
        self.assertEqual(self.window.focus, "smooth_light")
        self.key("Right")
        self.assertFalse(self.window.read_values()["smooth_light"])
        self.key("Left")
        self.assertTrue(self.window.read_values()["smooth_light"])
        self.key("space")
        self.assertFalse(self.window.read_values()["smooth_light"])
        self.key("Escape")
        self.assertEqual((self.window.screen, self.window.on), ("home", "effects"))

    def click(self, name, part=0.5):
        """Press and release the mouse on a control, part is how far to the right."""
        self.root.update()
        control = self.window.controls[name]
        x, y = control.box[0] + (control.box[2] - control.box[0]) * part, (control.box[1] + control.box[3]) / 2
        if control.canvas is self.window.view:
            y -= self.window.scroll
        for event in ("<Motion>", "<Button-1>", "<ButtonRelease-1>"):
            if self.root.winfo_exists():
                control.canvas.event_generate(event, x=round(x), y=round(y))
        self.root.update()

    def test_mouse(self):
        self.click("sm1")
        self.assertEqual(self.window.screen, "files")
        self.click("back")
        self.assertEqual(self.window.screen, "home")
        self.click("sound")
        self.assertEqual(self.window.screen, "sound")
        self.click("master_volume", 0.75)
        self.assertTrue(0 < self.window.vars["master_volume"].get() < 100)
        self.click("back")
        self.click("display")
        self.click("window_mode", 0.98)
        self.assertEqual(self.window.vars["window_mode"].get(), "borderless")
        control = self.window.controls["window_mode"]
        left = control.zones[0][0]
        self.click("window_mode", ((left[0] + left[2]) / 2 - control.box[0]) / (control.box[2] - control.box[0]))
        self.assertEqual(self.window.vars["window_mode"].get(), "windowed")
        self.click("window_mode", 0.02)
        self.assertEqual(self.window.vars["window_mode"].get(), "windowed")
        self.click("back")
        self.click("change")
        self.assertEqual(self.window.screen, "pick")

    def test_text_field(self):
        self.window.show("files")
        self.root.update()
        field = self.window.entries["source_path"][0]
        self.window.view.focus_force()
        self.window.on_tab(1)
        self.root.update()
        self.assertEqual((self.window.focus, self.root.focus_get()), ("source_path", field))
        field.insert("end", "/my disc.iso")
        self.root.update()
        self.assertEqual(self.window.vars["source_path"].get(), "/my disc.iso")
        # the field is still the same one, and has the focus
        self.assertEqual((self.window.entries["source_path"][0], self.root.focus_get()), (field, field))
        field.event_generate("<Tab>")
        self.root.update()
        self.assertEqual((self.window.focus, self.root.focus_get()), ("source_path-browse", self.window.view))
        self.window.show("home")
        self.root.update()
        self.assertFalse(field.winfo_ismapped())

    def test_browse_buttons_fill_the_field(self):
        self.window.show("files")
        with mock.patch("tkinter.filedialog.askopenfilename", return_value="/a.iso"):
            self.use("source_path-browse")
        self.assertEqual(self.window.vars["source_path"].get(), "/a.iso")
        with mock.patch("tkinter.filedialog.askdirectory", return_value="/folder"):
            self.use("source_path-folder")
        self.assertEqual(self.window.vars["source_path"].get(), "/folder")
        with mock.patch("tkinter.filedialog.askopenfilename", return_value=""):
            self.use("source_path-browse")
        self.assertEqual(self.window.vars["source_path"].get(), "/folder")
        self.step("sm1_version")
        with mock.patch("tkinter.filedialog.askopenfilename", return_value="/ps1.cue"):
            self.use("ps1_source_path-browse")
        self.assertEqual(self.window.vars["ps1_source_path"].get(), "/ps1.cue")

    def test_enter_electro_explains_that_the_first_game_is_missing(self):
        self.window.pick_game("sm2")
        self.window.vars["sm2_source_path"].set("/discs/electro.cue")
        self.root.update()
        self.assertIn("source_path", self.window.controls)
        self.window.start()
        self.assertFalse(self.window.busy)
        self.assertIn("first game", self.window.message)
        self.window.vars["source_path"].set("/discs/spidey.iso")
        self.window.vars["sm2_source_path"].set("  ")
        self.window.start()
        self.assertFalse(self.window.busy)
        self.assertIn("Enter Electro disc", self.window.message)
        self.window.installed["sm1"] = True
        self.window.show("files")
        self.root.update()
        self.assertNotIn("source_path", self.window.controls)

    def test_thor_ending_needs_the_original_file(self):
        self.window.vars["source_path"].set(str(self.path))
        self.window.vars["sm2_source_path"].set(str(self.path / "electro.cue"))
        self.window.pick_game("sm2")
        clip = self.path / "thor.mov"
        clip.write_bytes(b"not the clip")
        self.window.vars["thor_ending"].set(True)
        with mock.patch.object(launcher.threading, "Thread") as thread:
            self.window.start()
            self.assertIn("Choose the file of the Thor scene", self.window.message)
            self.window.vars["thor_path"].set(str(clip))
            self.window.start()
            self.assertIn("not the original file", self.window.message)
            thread.assert_not_called()
            self.window.vars["thor_ending"].set(False)
            self.window.start()
            thread.assert_called_once()

    def test_download_button_turns_the_thor_ending_on(self):
        self.window.pick_game("sm2")
        self.assertNotIn("thor", self.window.controls)
        self.step("thor_ending")
        clip = self.path / "movies/thor.mov"
        with mock.patch.object(launcher, "download_thor", return_value=clip) as download:
            self.window.controls["thor"].press()
            self.assertTrue(self.window.busy)
            deadline = time.monotonic() + 5
            while self.window.busy and time.monotonic() < deadline:
                self.root.update()
                time.sleep(0.01)
        self.assertEqual(download.call_args.args, (clip,))
        self.assertEqual((self.window.vars["thor_path"].get(), self.window.vars["thor_ending"].get()), (str(clip), True))
        self.assertEqual((self.window.screen, self.window.message), ("files", ""))

    def test_both_games_are_set_up_in_one_go(self):
        self.window.pick_game("sm2")
        self.window.vars["source_path"].set(str(self.path / "spidey.iso"))
        self.window.vars["sm2_source_path"].set(str(self.path / "electro.cue"))
        with mock.patch("launcher.import_iso", return_value=self.path / "game") as first, \
             mock.patch("launcher.import_disc", return_value=self.path / "games/sm2") as second:
            self.window.start()
            self.wait()
        self.assertEqual(first.call_args.args, (str(self.path / "spidey.iso"), self.path / "game"))
        self.assertEqual(second.call_args.args, (str(self.path / "electro.cue"), self.path / "games/sm2"))
        saved = config.load_settings(self.path / "settings.json")[0]
        self.assertEqual(saved, self.window.result)
        self.assertEqual((saved["game"], saved["game_dir"], saved["sm2_dir"]),
                         ("sm2", str(self.path / "game"), str(self.path / "games/sm2")))

    def test_playstation_version_of_the_first_game(self):
        self.window.vars["source_path"].set(str(self.path / "spidey.iso"))
        self.window.show("files")
        self.root.update()
        self.assertNotIn("ps1_source_path", self.window.controls)
        self.step("sm1_version")
        self.assertIn("ps1_source_path", self.window.controls)
        self.window.start()
        self.assertFalse(self.window.busy)
        self.assertIn("PlayStation disc", self.window.message)
        self.window.vars["ps1_source_path"].set(str(self.path / "spidey.cue"))
        with mock.patch("launcher.import_iso", return_value=self.path / "game"), \
             mock.patch("launcher.validate_game_dir", return_value=self.path / "game"), \
             mock.patch("launcher.import_disc", side_effect=launcher.AssetError("bad disc")):
            self.window.start()
            self.wait()
        saved = config.load_settings(self.path / "settings.json")[0]
        self.assertEqual((saved["game_dir"], saved["sm1_version"], saved["ps1_source_path"]), (str(self.path / "game"), "ps1", ""))
        with mock.patch("launcher.validate_game_dir", return_value=self.path / "game"), \
             mock.patch("launcher.import_disc", return_value=self.path / "games/sm1-ps1") as disc:
            self.window.start()
            self.wait()
        self.assertEqual(disc.call_args.args, (str(self.path / "spidey.cue"), self.path / "games/sm1-ps1"))
        self.assertIs(disc.call_args.kwargs["disc"], launcher.SPIDER_MAN)
        saved = config.load_settings(self.path / "settings.json")[0]
        self.assertEqual((saved["game"], saved["sm1_version"], saved["ps1_dir"]), ("sm1", "ps1", str(self.path / "games/sm1-ps1")))

    def test_switch_back_to_pc_keeps_the_disc(self):
        kept = {"ps1_source_path": "/discs/spidey.cue", "ps1_dir": "/installed"}
        self.window.settings.update(kept, sm1_version="ps1")
        values = dict(self.window.settings, source_path="/first.iso", sm1_version="pc", ps1_source_path="typed")
        with mock.patch("launcher.import_iso", return_value=self.path / "game"):
            self.window.prepare_assets(values)
        saved = config.load_settings(self.path / "settings.json")[0]
        self.assertEqual({key: saved[key] for key in kept}, kept)
        self.assertEqual(saved["sm1_version"], "pc")

    def test_failed_second_import_keeps_the_first_game(self):
        self.window.pick_game("sm2")
        self.window.vars["source_path"].set(str(self.path / "spidey.iso"))
        self.window.vars["sm2_source_path"].set(str(self.path / "electro.cue"))
        with mock.patch("launcher.import_iso", return_value=self.path / "game") as first, \
             mock.patch("launcher.validate_game_dir", return_value=self.path / "game"), \
             mock.patch("launcher.import_disc", side_effect=launcher.AssetError("bad disc")):
            self.window.start()
            self.wait()
            self.assertEqual((self.window.screen, self.window.message), ("files", "bad disc"))
            self.assertEqual(self.window.state("sm1", "source_path"), "Installed")
            self.window.start()
            self.wait()
        self.assertEqual((first.call_count, self.window.message), (1, "bad disc"))
        self.assertIsNone(self.window.result)
        saved = config.load_settings(self.path / "settings.json")[0]
        self.assertEqual((saved["game_dir"], saved["sm2_dir"], saved["sm2_source_path"]), (str(self.path / "game"), "", ""))

    def test_installed_enter_electro_works_when_its_image_is_gone(self):
        cue = self.path / "electro.cue"
        cue.write_text('FILE "gone.bin" BINARY\nTRACK 01 MODE2/2352\nINDEX 01 00:00:00\n')
        for source in (str(cue), str(self.path / "gone.cue")):
            self.window.settings.update(sm2_source_path=source, sm2_dir="/installed")
            values = dict(self.window.settings, game="sm2")
            with mock.patch("launcher.validate_sm2_dir", return_value=Path("/installed")):
                self.assertEqual(self.window.prepare_second(values), Path("/installed"))
        with self.assertRaises(launcher.AssetError):
            self.window.prepare_second(dict(values, sm2_source_path=str(cue)))


if __name__ == "__main__":
    unittest.main()
