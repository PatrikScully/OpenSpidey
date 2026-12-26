"""Check that every screen fits at every window size, with real Tk windows."""

import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "platform/launcher"))
import config
import launcher
import menu

SCREENS = ("home", "pick", "files", "language", "keys", "progress", *launcher.SETTINGS)


@unittest.skipUnless(os.environ.get("DISPLAY") or os.name == "nt", "A display server is required")
class LauncherLayoutTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.path = Path(self.temp.name)
        self.roots = []

    def tearDown(self):
        for root in self.roots:
            for timer in root.tk.call("after", "info"):
                root.after_cancel(timer)
            root.destroy()
        self.temp.cleanup()

    def window(self, scaling=96 / 72, reported_dpi=None):
        import tkinter as tk
        root = tk.Tk()
        root.tk.call("tk", "scaling", scaling)
        self.roots.append(root)
        # everything on, so every row is there
        settings = dict(config.DEFAULTS, source_path="/discs/a long folder name/Spider-Man.iso", sm1_version="ps1", thor_ending=True)
        dpi = root.winfo_fpixels("1i") if reported_dpi is None else reported_dpi
        with mock.patch.object(root, "winfo_fpixels", return_value=dpi):
            window = launcher.SetupWindow(root, settings, self.path / "settings.json", self.path)
        root.minsize(1, 1)
        root.update()
        return root, window

    def resize(self, root, width, height):
        root.geometry("%dx%d" % (width, height))
        root.update()

    def check_screen(self, window):
        width, height = window.size
        limit = width - (window.p(10) if window.thumb else 0)
        for canvas, bottom in ((window.view, window.content), (window.bar, height - window.bar_top)):
            for item in canvas.find_all():
                if canvas.type(item) in ("text", "window") and canvas.itemcget(item, "state") != "hidden":
                    x1, y1, x2, y2 = canvas.bbox(item)
                    text = canvas.itemcget(item, "text") if canvas.type(item) == "text" else "field"
                    self.assertGreaterEqual(x1, 0, text)
                    self.assertLessEqual(x2, limit, text)
                    top = window.scroll if canvas is window.view else 0
                    self.assertGreaterEqual(y1 + top, 0, text)
                    self.assertLessEqual(y2 + top, bottom, text)
        controls = list(window.controls.values())
        for number, control in enumerate(controls):
            x1, y1, x2, y2 = control.box
            self.assertTrue(x1 < x2 and y1 < y2 and x1 >= 0 and x2 <= width, (control.name, control.box))
            self.assertGreaterEqual(y2 - y1, window.p(28), control.name)
            for other in controls[number + 1:]:
                if other.canvas is control.canvas:
                    a, b = control.box, other.box
                    self.assertFalse(a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3], (control.name, a, other.name, b))
        # No text over another one. The shadow has the color of the background.
        for canvas in (window.view, window.bar):
            boxes = [(canvas.bbox(item), canvas.itemcget(item, "text")) for item in canvas.find_all()
                     if canvas.type(item) == "text" and canvas.itemcget(item, "fill") != menu.INK and canvas.itemcget(item, "text")]
            for number, (a, text) in enumerate(boxes):
                for b, other in boxes[number + 1:]:
                    across, down = min(a[2], b[2]) - max(a[0], b[0]), min(a[3], b[3]) - max(a[1], b[1])
                    self.assertFalse(across > 2 and down > window.p(6), (text, a, other, b))

    def check_all(self, scaling, sizes):
        root, window = self.window(scaling)
        # the desktop can have its own font scaling on top
        extra = window.scale / max(1.05, scaling * 72 / 96)
        for width, height in sizes:
            width, height = round(width * extra), round(height * extra)
            self.resize(root, width, height)
            for game in ("sm1", "sm2"):
                window.vars["game"].set(game)
                for screen in SCREENS:
                    for message in ("", "The files could not be prepared because this is a long message about a disc. " * 3):
                        with self.subTest(scaling=scaling, size=(width, height), game=game, screen=screen, message=bool(message)):
                            window.busy_text = "Importing a file with a rather long name.bin"
                            window.show(screen, message)
                            root.update()
                            self.check_screen(window)

    def test_everything_fits_in_a_normal_window(self):
        self.check_all(96 / 72, ((1180, 760), (900, 700)))

    def test_everything_fits_in_a_small_window(self):
        self.check_all(96 / 72, ((640, 480), (580, 420)))

    def test_everything_fits_on_a_high_resolution_screen(self):
        self.check_all(192 / 72, ((2360, 1520), (1160, 840)))

    def test_everything_fits_without_the_menu_font(self):
        with mock.patch.object(menu, "FAMILY", "No such font"):
            root, window = self.window()
            self.assertNotEqual(window.face, "No such font")
        with mock.patch.object(menu, "FAMILY", "No such font"):
            self.check_all(96 / 72, ((1180, 760), (640, 480)))

    def test_pictures_and_font_are_there(self):
        root, window = self.window()
        self.assertEqual(window.face, menu.FAMILY)
        for name in ("city", "logo", "frame", "leg-top", "leg-mid", "arrow", "sm1", "sm2", "files", "keys", *launcher.SETTINGS):
            self.assertIsNotNone(window.picture(name, 200), name)

    def test_works_without_pictures(self):
        with mock.patch.object(menu, "art_folder", return_value=self.path / "missing"):
            root, window = self.window()
            for screen in SCREENS:
                window.show(screen)
                root.update()
                self.assertEqual(window.screen, screen)

    def test_large_windows_have_a_background(self):
        root, window = self.window()
        for size in ((1280, 800), (1900, 1000), (3000, 900), (5000, 1500)):
            window.size = size
            city = window.city()
            self.assertTrue(city.width() >= size[0] and city.height() >= size[1], size)

    def test_hidpi_uses_font_metrics_when_reported_dpi_is_wrong(self):
        root, window = self.window(scaling=192 / 72, reported_dpi=96)
        self.assertGreater(window.scale, 1.5)
        self.assertLessEqual(root.winfo_width(), root.winfo_screenwidth())
        self.assertLessEqual(root.winfo_height(), root.winfo_screenheight())

    def test_text_has_the_size_of_the_design(self):
        """Tk can use another DPI for fonts than for pixels, then all texts were twice as large."""
        for scaling in (96 / 72, 48 / 72, 192 / 72):
            root, window = self.window(scaling, reported_dpi=96)
            for size in (20, 40, 100):
                self.assertAlmostEqual(window.font(size).measure("MMMM") / size, 4 * 1.2, delta=0.2, msg=(scaling, size))

    def test_small_window_scrolls_and_keeps_the_buttons(self):
        root, window = self.window()
        self.resize(root, 640, 480)
        window.show("effects")
        root.update()
        self.assertGreater(window.content, window.bar_top)
        self.assertIs(window.controls["back"].canvas, window.bar)
        for unused in range(40):
            window.scroll_by(window.p(60))
        self.assertEqual(window.scroll, window.content - window.bar_top)
        x1, y1, x2, y2 = window.position(window.controls["reflections"])
        self.assertTrue(0 <= y1 and y2 <= window.bar_top)
        window.show("display")
        root.update()
        self.assertEqual(window.scroll, 0)

    def test_keyboard_focus_reveals_an_offscreen_setting(self):
        root, window = self.window()
        self.resize(root, 640, 480)
        window.show("files")
        root.update()
        names = list(window.controls)
        for name in (*names, *reversed(names)):
            window.move_focus(name)
            root.update()
            if window.controls[name].canvas is window.view:
                x1, y1, x2, y2 = window.position(window.controls[name])
                self.assertTrue(0 <= y1 and y2 <= window.bar_top, name)

    def test_focus_is_visible(self):
        root, window = self.window()
        window.show("sound")
        root.update()
        window.on_tab(1)
        self.assertTrue(window.view.find_withtag("ring"))
        window.on_tab(-1)
        self.assertFalse(window.view.find_withtag("ring"))
        self.assertTrue(window.bar.find_withtag("ring"))

    def test_main_menu_grows_with_the_window(self):
        root, window = self.window()
        sizes = [window.menu_size(*size) for size in ((640, 480), (900, 560), (1180, 660), (1900, 1000), (2700, 1600))]
        self.assertEqual(sizes, sorted(sizes))
        self.assertEqual((sizes[0], sizes[-1]), (0, 2))


if __name__ == "__main__":
    unittest.main()
