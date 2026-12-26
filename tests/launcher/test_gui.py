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

    def wait_until(self, done):
        deadline = time.monotonic() + 3
        while not done() and time.monotonic() < deadline:
            self.root.update()
            time.sleep(0.01)
        self.assertTrue(done())

    def test_language_disc_is_added_and_chosen(self):
        for game, folder, program in (("sm1", "languages", "SLES_028.88"), ("sm2", "languages/sm2", "SLES_036.25")):
            languages = self.path / folder
            choice, label = self.window.language_choices[game], self.window.language_labels[game]
            self.assertEqual(choice.cget("values"), ("English",))

            def importer(selected, root, progress, cancelled, discs):
                self.assertEqual((selected, root, discs), ("disc.cue", languages, launcher.LANGUAGE_DISCS[game]))
                progress(1, 2, "CD.WAD")
                (languages / "de").mkdir(parents=True)
                (languages / "de" / program).write_bytes(b"program")
                return "de"
            with mock.patch("launcher.import_language", side_effect=importer), mock.patch("tkinter.filedialog.askopenfilename", return_value="disc.cue"):
                self.window.add_language(game)
                self.assertEqual(str(self.window.start_button.cget("state")), "disabled")
                self.wait_until(lambda: not self.window.busy)
            self.assertEqual(choice.cget("values"), ("English", "Deutsch"))
            self.assertEqual(label.get(), "Deutsch")
            self.assertEqual(str(self.window.start_button.cget("state")), "normal")
        # each game keeps its own choice
        self.window.language_labels["sm1"].set("English")
        self.window.vars["source_path"].set(str(self.path / "disc.iso"))
        with mock.patch("launcher.import_iso", side_effect=lambda source, destination, progress, cancelled: Path(destination)):
            self.window.start()
            self.wait_until(lambda: self.window.result is not None)
        self.assertEqual((self.path / "languages/sm2/selected.txt").read_text(), "de\n")
        self.assertFalse((self.path / "languages/selected.txt").exists())

    def test_wrong_language_disc_keeps_the_window_usable(self):
        with mock.patch("launcher.import_language", side_effect=launcher.AssetError("wrong disc")), \
                mock.patch("tkinter.filedialog.askopenfilename", return_value="disc.cue"), mock.patch("tkinter.messagebox.showerror") as shown:
            self.window.add_language("sm2")
            self.wait_until(lambda: not self.window.busy)
        shown.assert_called_once()
        for game in ("sm1", "sm2"):
            self.assertEqual(self.window.language_labels[game].get(), "English")
            self.assertEqual(str(self.window.language_buttons[game].cget("state")), "normal")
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

    def test_picker_works_with_the_keyboard(self):
        first, second = (self.window.cards[game] for game in ("sm1", "sm2"))
        self.assertEqual((first["state"]["text"], second["state"]["text"]), ("Not installed", "Not installed"))
        first["radio"].focus_force()
        self.root.update()
        first["radio"].event_generate("<Right>")
        self.root.update()
        self.assertEqual(self.window.vars["game"].get(), "sm2")
        self.assertEqual(self.root.focus_get(), second["radio"])
        self.assertTrue(self.window.game_panels["sm2"].winfo_ismapped())
        self.assertFalse(self.window.game_panels["sm1"].winfo_ismapped())
        second["radio"].event_generate("<Left>")
        self.root.update()
        self.assertEqual(self.window.read_values()["game"], "sm1")
        second["detail"].event_generate("<Button-1>")
        self.root.update()
        self.assertEqual(self.window.read_values()["game"], "sm2")

    def test_enter_electro_explains_that_the_first_game_is_missing(self):
        self.window.pick_game("sm2")
        self.window.vars["sm2_source_path"].set("/discs/electro.cue")
        self.root.update()
        self.assertTrue(self.window.notice_button.winfo_ismapped())
        self.window.start()
        self.assertFalse(self.window.busy)
        self.assertIn("first game", self.window.status.get())
        self.window.notice_button.invoke()
        self.assertEqual(self.window.vars["game"].get(), "sm1")
        self.window.vars["source_path"].set("/discs/spidey.iso")
        self.window.pick_game("sm2")
        self.root.update()
        self.assertFalse(self.window.notice_button.winfo_ismapped())
        self.assertIn("sets it up first", self.window.notice_text["text"])
        self.window.vars["sm2_source_path"].set("  ")
        self.window.start()
        self.assertFalse(self.window.busy)
        self.assertIn("Enter Electro disc", self.window.status.get())

    def test_thor_ending_needs_the_original_file(self):
        self.window.vars["source_path"].set(str(self.path))
        self.window.vars["sm2_source_path"].set(str(self.path / "electro.cue"))
        self.window.pick_game("sm2")
        clip = self.path / "thor.mov"
        clip.write_bytes(b"not the clip")
        self.window.vars["thor_ending"].set(True)
        with mock.patch.object(launcher.threading, "Thread") as thread:
            self.window.start()
            self.assertIn("Choose the file of the Thor scene", self.window.status.get())
            self.window.vars["thor_path"].set(str(clip))
            self.window.start()
            self.assertIn("not the original file", self.window.status.get())
            thread.assert_not_called()
            self.window.vars["thor_ending"].set(False)
            self.window.start()
            thread.assert_called_once()

    def test_download_button_turns_the_thor_ending_on(self):
        self.window.pick_game("sm2")
        clip = self.path / "movies/thor.mov"
        with mock.patch.object(launcher, "download_thor", return_value=clip) as download:
            self.window.thor_button.invoke()
            self.assertTrue(self.window.busy)
            deadline = time.monotonic() + 5
            while self.window.busy and time.monotonic() < deadline:
                self.root.update()
                time.sleep(0.01)
        self.assertEqual(download.call_args.args, (clip,))
        self.assertEqual((self.window.vars["thor_path"].get(), self.window.vars["thor_ending"].get()), (str(clip), True))
        self.assertEqual(str(self.window.start_button["state"]), "normal")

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
        self.root.update()
        self.assertFalse(self.window.disc_panel.winfo_ismapped())
        self.window.version_label.set("PlayStation version")
        self.root.update()
        self.assertTrue(self.window.disc_panel.winfo_ismapped())
        self.window.start()
        self.assertFalse(self.window.busy)
        self.assertIn("PlayStation disc", self.window.status.get())
        self.window.vars["ps1_source_path"].set(str(self.path / "spidey.cue"))
        with mock.patch("launcher.import_iso", return_value=self.path / "game"), \
             mock.patch("launcher.validate_game_dir", return_value=self.path / "game"), \
             mock.patch("tkinter.messagebox.showerror"), \
             mock.patch("launcher.import_disc", side_effect=launcher.AssetError("bad disc")):
            self.window.start()
            self.wait()
        saved = config.load_settings(self.path / "settings.json")[0]
        self.assertEqual((saved["game_dir"], saved["sm1_version"], saved["ps1_source_path"]), (str(self.path / "game"), "pc", ""))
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
             mock.patch("launcher.import_disc", side_effect=launcher.AssetError("bad disc")), \
             mock.patch("tkinter.messagebox.showerror") as shown:
            self.window.start()
            self.wait()
            self.assertEqual(self.window.cards["sm1"]["state"]["text"], "Installed")
            self.window.start()
            self.wait()
        self.assertEqual((first.call_count, shown.call_count), (1, 2))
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
