"""Preferences, first-run routing and process integration checks."""

import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

LAUNCHER = Path(__file__).resolve().parents[2] / "platform/launcher"
sys.path.insert(0, str(LAUNCHER))
import config
import launcher


class LauncherConfigTests(unittest.TestCase):
    def test_preferences_recover_and_round_trip(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "nested/settings.json"
            values, warning = config.load_settings(path)
            self.assertEqual(values, config.DEFAULTS)
            self.assertFalse(warning)
            values.update(window_mode="borderless", resolution="1920x1080", source_path="/disc/my game.iso", chosen={"sm2_source_path": "/new.cue"})
            config.save_settings(path, values)
            self.assertEqual(config.load_settings(path), (values, ""))
            path.write_text("broken json")
            restored, warning = config.load_settings(path)
            self.assertEqual(restored, config.DEFAULTS)
            self.assertTrue(warning)
            with mock.patch("config.os.replace", side_effect=OSError("write denied")):
                with self.assertRaises(OSError):
                    config.save_settings(path, values)
            self.assertEqual(path.read_text(), "broken json")
            self.assertEqual(list(path.parent.iterdir()), [path])

    def test_invalid_values_cannot_reach_the_game(self):
        values = config.normalise_settings({"window_mode": "invalid", "resolution": "-1x9999999", "msaa": True,
                                           "mouse_sensitivity": float("nan"), "master_volume": -2, "music_volume": 130,
                                           "skip_movies": "false", "chosen": {"game_dir": "/x", "source_path": 3}, "anisotropy": 64})
        self.assertEqual(values["window_mode"], "windowed")
        self.assertEqual(values["resolution"], "1280x960")
        self.assertEqual(values["msaa"], 4)
        self.assertEqual(values["mouse_sensitivity"], 3)
        self.assertEqual((values["master_volume"], values["music_volume"]), (0, 100))
        self.assertIs(values["skip_movies"], False)
        self.assertEqual(values["chosen"], {})
        with self.assertRaises(ValueError):
            config.normalise_settings({"schema": 2})

    def test_thor_ending_is_only_for_enter_electro(self):
        values = dict(config.DEFAULTS, game="sm2", game_dir="/games/first", thor_ending=True, thor_path="/clips/thor.mov")
        old = {"SPIDEY_THOR_ENDING": "/old.mov"}
        path = config.game_environment(values, "/app/spider", old)["SPIDEY_THOR_ENDING"]
        self.assertEqual(Path(path), Path("/clips/thor.mov").resolve())
        for change in ({"game": "sm1"}, {"thor_ending": False}, {"thor_path": ""}):
            self.assertNotIn("SPIDEY_THOR_ENDING", config.game_environment(dict(values, **change), "/app/spider", old))
        self.assertIs(config.normalise_settings({})["thor_ending"], False)

    def test_platform_paths_and_child_environment(self):
        settings, data = config.user_paths({"HOME": "/users/test", "XDG_CONFIG_HOME": "relative"}, windows=False)
        self.assertEqual(settings, Path("/users/test/.config/openspidey/settings.json"))
        settings, data = config.user_paths({"HOME": "/users/test", "APPDATA": "/roaming", "LOCALAPPDATA": "/local"}, windows=True)
        self.assertEqual(settings, Path("/roaming/OpenSpidey/settings.json"))
        self.assertEqual(data, Path("/local/OpenSpidey"))
        values = dict(config.DEFAULTS, window_mode="fullscreen", resolution="1920x1080", master_volume=0,
                      modern_controls=False, invert_mouse_y=True, skip_movies=True, widescreen=False)
        with mock.patch.object(config.sys, "frozen", True, create=True):
            env = config.game_environment(values, "/app/game/spider", {"PATH": "/bin", "SPIDEY_EXE": "/wrong.exe",
                                          "SPIDEY_FULLSCREEN": "1", "LD_LIBRARY_PATH": "/tmp/_MEI123:/app/_internal", "LD_LIBRARY_PATH_ORIG": "/driver"})
        self.assertEqual(env["SPIDEY_WIDTH"], "1920")
        self.assertEqual(env["SPIDEY_MODERN_CONTROLS"], "0")
        self.assertEqual(env["SPIDEY_FPS"], "60")
        self.assertEqual(config.game_environment(dict(values, fps60=False), "/app/game/spider", {})["SPIDEY_FPS"], "30")
        self.assertEqual(env["SPIDEY_MASTER_VOLUME"], "0")
        self.assertEqual(env["SPIDEY_INVERT_MOUSE_Y"], "1")
        self.assertEqual((env["SPIDEY_WIDESCREEN"], env["SPIDEY_WIDE_PANEL"], env["SPIDEY_EFFECTS"]), ("0", "1", "1"))
        self.assertEqual((env["SPIDEY_HAZE"], env["SPIDEY_SOFT_SMOKE"], env["SPIDEY_SHADOWS"], env["SPIDEY_SMOOTH_LIGHT"]), ("1", "1", "1", "1"))
        self.assertEqual((env["SPIDEY_WORLD_SHADOWS"], env["SPIDEY_LIGHTS"], env["SPIDEY_REFLECTIONS"]), ("1", "1", "1"))
        if os.name != "nt":
            self.assertEqual(env["LD_LIBRARY_PATH"], "/app/game:/driver")
        self.assertNotIn("SPIDEY_EXE", env)
        self.assertNotIn("SPIDEY_FULLSCREEN", env)

    def test_old_settings_stay_valid_and_new_keys_are_checked(self):
        old = {key: value for key, value in config.DEFAULTS.items() if key not in ("game", "sm2_source_path", "sm2_dir")}
        values = config.normalise_settings(dict(old, game_dir="/my/game"))
        self.assertEqual((values["schema"], values["game"], values["sm2_dir"], values["game_dir"]), (1, "sm1", "", "/my/game"))
        values = config.normalise_settings(dict(old, game="sm3", sm2_dir=7, sm2_source_path=None))
        self.assertEqual(values, config.normalise_settings(old))

    def test_game_choice_sets_and_clears_the_environment(self):
        stale = {"PATH": "/bin", "SPIDEY_GAME": "sm2", "SPIDEY_BASE_DIR": "/old", "SPIDEY_EXE": "/old/SpideyPC.exe"}
        base = Path("/my/game").resolve()
        values = dict(config.DEFAULTS, game_dir=str(base), sm2_dir="/data/games/sm2")
        env = config.game_environment(values, "/app/spider", stale)
        for key in ("SPIDEY_GAME", "SPIDEY_BASE_DIR", "SPIDEY_EXE"):
            self.assertNotIn(key, env)
        env = config.game_environment(dict(values, game="sm2"), "/app/spider", stale)
        self.assertEqual((env["SPIDEY_GAME"], env["SPIDEY_BASE_DIR"], env["SPIDEY_EXE"]),
                         ("sm2", str(base), str(base / "SpideyPC.exe")))

    def test_playstation_version_is_only_for_the_first_game(self):
        values = dict(config.DEFAULTS, game_dir="/first", ps1_dir="/disc", sm1_version="ps1")
        stale = {"SPIDEY_PS1_DIR": "/old"}
        self.assertEqual(config.game_environment(values, "/app/spider", stale)["SPIDEY_PS1_DIR"], str(Path("/disc").resolve()))
        for other in (dict(values, sm1_version="pc"), dict(values, game="sm2"), dict(values, sm1_version="ps5")):
            self.assertNotIn("SPIDEY_PS1_DIR", config.game_environment(other, "/app/spider", stale))
        with mock.patch("launcher.validate_game_dir", return_value=Path("/first")), \
             mock.patch("launcher.validate_ps1_dir", side_effect=launcher.AssetError("no disc")) as check:
            with self.assertRaisesRegex(launcher.AssetError, "no disc"):
                launcher.game_folder(values)
            self.assertEqual(launcher.game_folder(dict(values, sm1_version="pc")), Path("/first"))
            check.assert_called_once_with("/disc")

    def test_enter_electro_runs_in_its_folder_and_needs_both_games(self):
        values = dict(config.DEFAULTS, game="sm2", game_dir="/first", sm2_dir="/second")
        with mock.patch("launcher.validate_game_dir", return_value=Path("/first")), \
             mock.patch("launcher.validate_sm2_dir", return_value=Path("/second")):
            self.assertEqual(launcher.game_folder(values), Path("/second"))
            self.assertEqual(launcher.game_folder(dict(values, game="sm1")), Path("/first"))
        with mock.patch("launcher.validate_game_dir", side_effect=launcher.AssetError("Missing data.pkr.")), \
             self.assertRaisesRegex(launcher.AssetError, "(?s)first game.*Missing data.pkr"):
            launcher.game_folder(values)

    def test_the_menu_always_opens(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "settings.json"
            values = dict(config.DEFAULTS, game="sm2", game_dir="/first", sm2_dir="/second")
            config.save_settings(path, values)
            for result, runs in ((None, 0), (values, 1)):
                with mock.patch("launcher.user_paths", return_value=(path, Path(temp))), \
                     mock.patch("launcher.find_binary", return_value=Path("/app/spider")), \
                     mock.patch("launcher.validate_game_dir", return_value=Path("/first")), \
                     mock.patch("tkinter.Tk") as root, \
                     mock.patch("launcher.SetupWindow") as window, \
                     mock.patch("launcher.run_game", return_value=0) as run:
                    window.return_value.result = result
                    self.assertEqual(launcher.main([]), 0)
                    window.assert_called_once_with(root.return_value, values, path, Path(temp), "")
                    self.assertEqual(run.call_count, runs)

    def test_the_menu_tells_when_the_game_files_are_gone(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "settings.json"
            config.save_settings(path, dict(config.DEFAULTS, game_dir="/gone"))
            with mock.patch("launcher.user_paths", return_value=(path, Path(temp))), \
                 mock.patch("launcher.find_binary", return_value=Path("/app/spider")), \
                 mock.patch("tkinter.Tk"), \
                 mock.patch("launcher.SetupWindow") as window:
                window.return_value.result = None
                self.assertEqual(launcher.main([]), 0)
                self.assertIn("need attention", window.call_args.args[4])

    @unittest.skipIf(os.name == "nt", "POSIX executable fixture")
    def test_process_uses_argument_list_and_persistent_logs(self):
        with tempfile.TemporaryDirectory(prefix="launcher path ") as temp:
            root = Path(temp)
            binary = root / "spider"
            binary.write_text("#!/usr/bin/env python3\nimport json,os,sys\nprint(json.dumps({'argv':sys.argv,'cwd':os.getcwd(),'volume':os.getenv('SPIDEY_MASTER_VOLUME'),'languages':os.getenv('SPIDEY_LANGUAGE_DIR')}))\n")
            binary.chmod(0o700)
            values = dict(config.DEFAULTS, game_dir=str(root), master_volume=37)
            with mock.patch("launcher.validate_game_dir", return_value=root):
                self.assertEqual(launcher.run_game(binary, values, root), 0)
            log = next((root / "logs").iterdir())
            result = json.loads(log.read_text())
            self.assertEqual(result["argv"], [str(binary), "."])
            self.assertEqual(result["cwd"], str(root))
            self.assertEqual(result["volume"], "37")
            self.assertEqual(result["languages"], str(root / "languages"))
            binary.write_text("#!/bin/sh\nexit 7\n")
            with mock.patch("launcher.validate_game_dir", return_value=root), self.assertRaisesRegex(RuntimeError, "code 7"):
                launcher.run_game(binary, values, root)


if __name__ == "__main__":
    unittest.main()
