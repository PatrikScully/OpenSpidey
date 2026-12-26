"""First-run setup and launch for OpenSpidey. Game assets are supplied by the user."""

import argparse
from collections import namedtuple
from datetime import datetime
import os
from pathlib import Path
import queue
import subprocess
import sys
import threading

from config import DEFAULTS, VERSION, game_environment, load_settings, normalise_settings, save_settings, user_paths
from assets import AssetError, ImportCancelled, import_iso, validate_game_dir
from enter_electro import (SPIDER_MAN, ImageMissing, check_thor, download_thor, import_disc, validate_ps1_dir,
                           validate_sm2_dir)
from languages import (GAMES as LANGUAGE_DISCS, LANGUAGES, game_folder as language_game_folder, import_language,
                       installed_languages, read_language, save_language)
from menu import DARK_RED, INK, LINE, MENU_SIZES, NIGHT, PANEL, RED, RED_LIGHT, TEXT, VIOLET, WHITE, Menu

GAMES = {"sm1": ("Spider-Man", "The first game, 2000, PC"),
         "sm2": ("Enter Electro", "Spider-Man 2, 2001, PlayStation")}
FIRST_GAME_NEEDED = "Enter Electro uses files from the first game. Choose your Spider-Man (2000) files first."

Setting = namedtuple("Setting", "key label hint options")


def switch(key, label, hint):
    return Setting(key, label, hint, ((False, "Off"), (True, "On")))


def same(values):
    return tuple((value, "%g" % value if type(value) is float else value) for value in values)


# the same rows as on the web page
SETTINGS = {
    "display": (
        Setting("window_mode", "Display mode", "Borderless uses the resolution of your desktop",
                (("windowed", "Window"), ("borderless", "Borderless"), ("fullscreen", "Fullscreen"))),
        Setting("resolution", "Resolution", "For the window and for fullscreen",
                same(("640x480", "800x600", "1024x768", "1280x720", "1280x960", "1366x768", "1600x900", "1600x1200", "1920x1080", "1920x1200",
                      "1920x1440", "2560x1080", "2560x1440", "2560x1920", "3440x1440", "3840x2160"))),
        Setting("msaa", "Antialiasing", "Smooths jagged edges. Lower it if the game is slow", ((0, "Off"), (2, "2x"), (4, "4x"), (8, "8x"))),
        Setting("anisotropy", "Texture filtering", "Sharpens distant streets and walls", ((1, "Off"), (2, "2x"), (4, "4x"), (8, "8x"), (16, "16x"))),
        switch("mipmaps", "Smooth distant textures", "Less flicker far away"),
        switch("vsync", "VSync", "Reduces screen tearing"),
        switch("fps60", "60 FPS", "Turn it off on a slow computer"),
        switch("widescreen", "Widescreen", "See more at the sides on a wide display"),
        switch("wide_panel", "Health panel in the corners", "For a wide display")),
    "effects": (
        switch("smooth_light", "Smooth light", "On walls and characters"),
        switch("effects", "Contact shadows and glow", "Extra lighting"),
        switch("haze", "Distance haze", "And a smoother sky"),
        switch("soft_smoke", "Soft smoke and fire", "No hard edges where they touch a wall"),
        switch("shadows", "Character shadows", "Replace the round shadow"),
        switch("world_shadows", "Building shadows", "In outdoor levels"),
        switch("lights", "Explosions light up the area", "Fire and energy too"),
        switch("reflections", "Reflections on floors and water", "On shiny floors")),
    "sound": (
        Setting("master_volume", "Master volume", "Set it to 0 to mute everything, movies too", None),
        Setting("music_volume", "Music and voices", "The music and all voices", None),
        Setting("sfx_volume", "Sound effects", "Punches, webs and explosions", None)),
    "controls": (
        switch("modern_controls", "Modern controls", "WASD and mouse look. Off is the original keyboard"),
        Setting("mouse_sensitivity", "Mouse speed", "How fast you look around", same((0.5, 1.0, 2.0, 3.0, 4.0, 5.0, 7.0, 10.0, 15.0, 20.0))),
        switch("invert_mouse_y", "Invert vertical mouse look", "Move the mouse up to look down"),
        switch("skip_movies", "Skip all movies", "Go straight into the levels"))}
VERSION_ROW = Setting("sm1_version", "Version", "PlayStation has its own characters, costumes and cutscenes", (("pc", "PC"), ("ps1", "PlayStation")))
THOR_ROW = switch("thor_ending", "Thor ending", "Spider-Man meets Thor after the last fight")
MENU = (("play", "Play", "Start the game"),
        ("files", "Game files", "Show OpenSpidey where your own copy is"),
        ("language", "Language", "Choose the language of the game"),
        ("keys", "Keys", "See the keys. Gamepads work too"),
        ("display", "Graphics", "Change the picture"),
        ("effects", "Effects", "Change light, shadows and smoke"),
        ("sound", "Sound", "Change music and sound volume"),
        ("controls", "Controls", "Change the controls and the mouse"))
TITLES = {screen: label for screen, label, hint in MENU}
# the screens with their own method, the others are rows of settings
OWN_SCREENS = ("home", "pick", "files", "language", "keys", "progress")
HINTS = {"files": "Your files stay on this computer", "language": "You can also change it in the game, under Options",
         "pick": "You can change the game any time"}
LANGUAGE_TEXT = {
    "sm1": "The PC version is English only. The other languages come from the PlayStation disc of that language. French and German have voices too.",
    "sm2": "French and German are on their own PlayStation discs, with voices. Your European disc is still needed."}
# action, modern controls, original keyboard, gamepad, only in this game
KEYS = (("Move", "WASD or arrows", "Arrows", "Left stick", ""), ("Look around", "Mouse", "-", "Right stick", ""),
        ("Jump", "Space", "Numpad 2", "A", ""), ("Punch", "Left mouse", "Numpad 4", "X", ""), ("Kick", "F", "Numpad 6", "B", ""),
        ("Shoot webs", "Right mouse", "Numpad 8", "Y", ""), ("Swing, in the air", "Left Shift", "Numpad 9", "RT", ""),
        ("Zip line up", "E", "Numpad 3", "RB", ""), ("Aim, hold", "Q", "Numpad 7", "LT", ""),
        ("Lock on an enemy", "T or middle mouse", "T or middle mouse", "Press a stick", "sm2"),
        ("Select in menus", "Enter", "Enter", "A", ""), ("Pause, skip a movie", "Escape", "Escape", "Start", ""))
OTHER_KEYS = (("Fullscreen", "Alt + Enter"), ("Free the mouse", "F1"), ("FPS counter", "F3"), ("Screenshot", "F9"), ("Quit", "F12"))
DISC_FILES = (("BIN/CUE disc images", "*.cue *.CUE *.bin *.BIN"), ("All files", "*"))


class GameStopped(RuntimeError):
    """The game started, but ended with an error."""


def find_icon():
    root = Path(sys._MEIPASS) if getattr(sys, "frozen", False) else Path(__file__).resolve().parents[2] / "packaging/icon"
    return root / "openspidey.png"


def show_icon(root):
    icon = find_icon()
    if icon.is_file():
        import tkinter as tk
        root.iconphoto(True, tk.PhotoImage(master=root, file=str(icon)))


def find_binary(explicit=None):
    if explicit:
        binary = Path(explicit).expanduser().resolve()
        if not binary.is_file():
            raise FileNotFoundError("The game executable is missing: %s" % binary)
        return binary
    root = Path(sys.executable).parent if getattr(sys, "frozen", False) else Path(__file__).resolve().parents[1]
    for directory in (root, root.parent):
        for name in ("spider.exe", "spider"):
            candidate = directory / name
            if candidate.is_file():
                return candidate
    raise FileNotFoundError("The game executable is missing. Extract the complete OpenSpidey download into one folder.")


def game_folder(settings):
    """Check the files of the chosen game and return the folder it runs in."""
    try:
        first = validate_game_dir(settings["game_dir"])
    except AssetError as error:
        if settings["game"] == "sm2":
            raise AssetError("%s\n\n%s" % (FIRST_GAME_NEEDED, error)) from error
        raise
    if settings["game"] == "sm2":
        return validate_sm2_dir(settings["sm2_dir"])
    if settings["sm1_version"] == "ps1":
        validate_ps1_dir(settings["ps1_dir"])
    return first


def language_folder(data_path):
    return Path(data_path).resolve() / "languages"


def language_name(code):
    return LANGUAGES[code][0] if code in LANGUAGES else "English"


def run_game(binary, settings, data_path):
    directory = game_folder(settings)
    logs = Path(data_path) / "logs"
    logs.mkdir(parents=True, exist_ok=True)
    log = logs / ("game-%s.log" % datetime.now().strftime("%Y%m%d-%H%M%S-%f"))
    env = game_environment(settings, binary)
    env["SPIDEY_LANGUAGE_DIR"] = str(language_folder(data_path))
    frozen_windows = getattr(sys, "frozen", False) and os.name == "nt"
    if frozen_windows:
        import ctypes
    with log.open("w", encoding="utf-8") as output:
        flags = subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0
        if frozen_windows:
            ctypes.windll.kernel32.SetDllDirectoryW(None)
        try:
            game = subprocess.Popen([str(binary), "."], cwd=directory, env=env,
                                    stdout=output, stderr=subprocess.STDOUT, creationflags=flags)
        finally:
            if frozen_windows:
                ctypes.windll.kernel32.SetDllDirectoryW(getattr(sys, "_MEIPASS", None))
        result = game.wait()
    if result:
        raise GameStopped("The game stopped unexpectedly (code %s).\n\nPlease report it with this log file, the level "
                          "and what you did last:\n%s" % (result, log))
    return result


class SetupWindow(Menu):
    def __init__(self, root, settings, config_path, data_path, message=""):
        super().__init__(root)
        tk, p = self.tk, self.p
        self.config_path, self.data_path = config_path, data_path
        self.settings = dict(settings)
        self.result = None
        self.events = queue.Queue()
        self.cancelled = threading.Event()
        self.busy = self.closing = False
        self.busy_text, self.progress = "", None
        self.back, self.on = "home", "play"
        root.title("OpenSpidey")
        show_icon(root)
        screen_width, screen_height = root.winfo_screenwidth(), root.winfo_screenheight()
        width = min(p(1180), max(320, screen_width - p(32)))
        height = min(p(760), max(320, screen_height - p(56)))
        root.minsize(min(p(580), width), min(p(420), height))
        root.geometry("%dx%d+%d+%d" % (width, height, max(0, (screen_width - width) // 2), max(0, (screen_height - height) // 2)))
        root.configure(background=NIGHT)
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.vars = {}
        for key, value in settings.items():
            if key != "schema":
                self.vars[key] = {bool: tk.BooleanVar, int: tk.IntVar, float: tk.DoubleVar}.get(type(value), tk.StringVar)(root, value=value)
        self.languages = language_folder(data_path)
        # each game has its own discs and its own choice
        self.language = {game: tk.StringVar(root, self.saved_language(game)) for game in LANGUAGE_DISCS}
        self.refresh_states()
        for variable in (*self.vars.values(), *self.language.values()):
            variable.trace_add("write", self.changed)
        self.vars["thor_path"].trace_add("write", self.look_at_thor)
        self.look_at_thor()
        root.bind("<Escape>", lambda event: self.go_back())
        root.bind("<Destroy>", self.stop_timers, add="+")
        self.show("home" if message or self.vars["source_path"].get() else "pick", message)
        self.poll_timer = root.after(75, self.poll)

    def stop_timers(self, event):
        if event.widget == self.root:
            for name in ("poll_timer", "pending"):
                timer = getattr(self, name, None)
                if timer is not None:
                    self.root.after_cancel(timer)
                    setattr(self, name, None)

    # what is installed and chosen

    @property
    def game(self):
        return self.vars["game"].get()

    def saved_language(self, game):
        return read_language(language_game_folder(self.languages, game), LANGUAGE_DISCS[game])

    def has_languages(self, game):
        return installed_languages(language_game_folder(self.languages, game), LANGUAGE_DISCS[game])

    def refresh_states(self):
        """Look at the saved folders again and see which games are installed."""
        self.installed = {}
        for name, key, validate in (("sm1", "game_dir", validate_game_dir), ("sm2", "sm2_dir", validate_sm2_dir),
                                    ("ps1", "ps1_dir", validate_ps1_dir)):
            try:
                self.installed[name] = bool(self.settings[key]) and bool(validate(self.settings[key]))
            except (AssetError, OSError, ValueError):
                self.installed[name] = False
        self.changed()

    def look_at_thor(self, *unused):
        path = self.vars["thor_path"].get().strip()
        try:
            self.thor_ready = bool(path) and bool(check_thor(path))
        except (AssetError, OSError, ValueError, RuntimeError):
            self.thor_ready = False

    def state(self, name, key):
        path = self.vars[key].get().strip()
        if name == "thor":
            return "Ready" if self.thor_ready else "Not the original file" if path else "Not chosen yet"
        if self.installed[name] and path == self.settings[key]:
            return "Installed"
        return "Play sets it up" if path else "Not chosen yet"

    # the screens

    def draw_page(self, width, height):
        self.tags = ("page",)
        return getattr(self, "draw_" + (self.screen if self.screen in OWN_SCREENS else "rows"))(width, height)

    def logo(self, width, height):
        """Draw the logo and return its bottom."""
        picture = self.picture("logo", height)
        self.image(self.view, width // 2, self.p(16), picture, "n")
        return self.p(16) + (picture.height() if picture else self.p(10))

    def menu_size(self, width, height):
        """How large the frame of the main menu can be, or 0 for a small window."""
        fits = [size for size in MENU_SIZES if 1300 * size <= width and 700 * size + self.p(24) <= height]
        return fits[-1] if fits and fits[-1] >= MENU_SIZES[0] * self.scale * 0.99 else 0

    def draw_home(self, width, height):
        p = self.p
        size = self.menu_size(width, height)
        if not size:
            return self.draw_small_home(width, height)
        logo = self.picture("logo", 184 * size)
        space = (logo.width() if logo else p(400)) // 2
        name = GAMES[self.game][0]
        self.text(self.view, p(22), p(18), name, p(17), width=width // 2 - space - p(40))
        self.change_game(p(22), p(44), width // 2 - space - p(40))
        top = self.logo(width, 184 * size)
        middle, center = width // 2, top + (height - top) // 2
        self.image(self.view, middle, center, self.picture("frame", round(520 * size)))
        number = next(number for number, item in enumerate(MENU) if item[0] == self.on)
        row, side = number % 4, 1 if number > 3 else -1
        leg = self.picture("leg-top" if row in (0, 3) else "leg-mid", round(260 * size), (side, 1 if row < 2 else -1))
        self.image(self.view, middle, center, leg, ("s" if row < 2 else "n") + ("w" if side > 0 else "e"))
        for number, (screen, label, hint) in enumerate(MENU):
            side, row = 1 if number > 3 else -1, number % 4
            y = center + round((row - 1.5) * 88 * size)
            half = round(32 * size)
            end = middle + side * round((604 if row in (0, 3) else 626) * size)
            box = (end, y - half, middle - round(196 * size), y + half) if side < 0 else (middle + round(196 * size), y - half, end, y + half)
            self.text(self.view, middle + side * round((538 if row in (0, 3) else 582) * size), y, label, 26 * size,
                      WHITE if screen == self.on else TEXT, "e" if side > 0 else "w", round(330 * size))
            self.add(screen, self.view, box, self.start if screen == "play" else lambda screen=screen: self.show(screen), hint=hint, ring=False)
        self.image(self.view, middle, center, self.picture(self.on, round(240 * size)) or self.picture(self.game, 491 * size))
        return height

    def draw_small_home(self, width, height):
        p = self.p
        y = self.logo(width, p(60)) + p(4)
        left, gap = p(24), p(14)
        wide = (width - 2 * left - gap) // 2
        line = p(44)
        total = line + 4 * p(51)
        y += max(0, height - y - total) // 2
        self.text(self.view, left, y + line // 2, GAMES[self.game][0], p(17), anchor="w", width=wide)
        self.change_game(left + wide + gap, y, wide)
        y += line
        for number in (0, 4, 1, 5, 2, 6, 3, 7):
            screen, label, hint = MENU[number]
            x, top = left + (wide + gap) * (number // 4), y + number % 4 * p(51)
            chosen = screen == self.on
            self.view.create_rectangle(x, top, x + wide, top + p(45), fill=RED if chosen else DARK_RED, outline="#0a0424", width=p(3), tags=("page",))
            self.text(self.view, x + p(16), top + p(23), label, p(19), WHITE if chosen else TEXT, "w", wide - p(28))
            self.add(screen, self.view, (x, top, x + wide, top + p(45)), self.start if screen == "play" else lambda screen=screen: self.show(screen),
                     hint=hint)
        return y + 4 * p(51)

    def change_game(self, x, y, width):
        p = self.p
        arrow = self.picture("arrow", p(18))
        self.image(self.view, x, y + p(22), arrow, "w")
        left = x + (arrow.width() if arrow else 0) + p(7)
        self.text(self.view, left, y + p(22), "Change game", p(14), TEXT, "w", x + width - left)
        right = min(x + width, left + self.measure("Change game", p(14)) + p(8))
        self.add("change", self.view, (x - p(4), y + p(4), right, y + p(40)), lambda: self.show("pick"), hint="Play the other game")

    def draw_pick(self, width, height):
        p = self.p
        small = width < p(860) or height < p(560)
        y = self.logo(width, p(60) if small else p(140)) + p(8)
        self.text(self.view, width // 2, y, "Choose your game", p(22) if small else p(32), anchor="n", width=width - p(40))
        y += p(36) if small else p(56)
        gap = p(28)
        wide = (min(width - p(56), p(832)) - gap) // 2
        # the name and two lines, and the tag below them in a small window
        texts = p(12) + self.font(p(20) if small else p(28)).metrics("linespace") + 2 * self.font(p(14)).metrics("linespace") + (p(28) if small else 0)
        hero = max(p(90), min(p(420), height - y - texts - p(44)))
        tall = hero + texts + p(28)
        left = width // 2 - wide - gap // 2
        y += max(0, height - y - tall - p(16)) // 2
        for number, (game, (name, about)) in enumerate(GAMES.items()):
            x = left + number * (wide + gap)
            chosen = game in (self.hover, self.focus)
            edge = p(4)
            self.view.create_rectangle(x - edge, y - edge, x + wide + edge, y + tall + edge, fill="#0d0630", outline="", tags=("page",))
            self.view.create_rectangle(x, y, x + wide, y + tall, fill=RED_LIGHT if chosen else VIOLET, outline="", tags=("page",))
            inner = p(5)
            self.view.create_rectangle(x + inner, y + inner, x + wide - inner, y + tall - inner, fill="#6a1328" if chosen else "#26228a",
                                       outline="#0d0630", width=edge, tags=("page",))
            middle = x + wide // 2
            self.image(self.view, middle, y + p(16) + hero, self.picture(game, hero), "s")
            line = y + p(20) + hero
            room = wide - p(32)
            line = self.text(self.view, middle, line, name, p(20) if small else p(28), anchor="n", width=room) + p(3)
            line = self.text(self.view, middle, line, about, p(14), TEXT, "n", room) + p(3)
            self.text(self.view, middle, line, "Installed" if self.playable(game) else "Needs your own disc", p(14), anchor="n", width=room)
            if game == "sm2":
                size = p(12)
                label = self.measure("Experimental", size) + p(20)
                at = (x + p(12), y + p(12)) if not small else (middle - label // 2, y + tall - p(36))
                self.view.create_rectangle(at[0], at[1], at[0] + label, at[1] + p(24), fill=RED, outline="", tags=("page",))
                self.text(self.view, at[0] + label // 2, at[1] + p(12), "Experimental", size, anchor="center")
            self.add(game, self.view, (x - edge, y - edge, x + wide + edge, y + tall + edge), lambda game=game: self.pick_game(game),
                     hint="All levels are in, but expect bugs" if game == "sm2" else "The complete first game")
        return y + tall + p(12)

    def playable(self, game):
        return self.installed["sm1"] and (game == "sm1" or self.installed["sm2"])

    def panel(self, title, width, height, draw):
        """A title and a see-through panel. draw paints the inside and returns its bottom."""
        p = self.p
        top = self.logo(width, p(60) if width < p(860) or height < p(480) else p(80)) + p(12)
        first = len(self.controls)
        self.tags = ("page", "body")
        wide = min(width, p(860)) - 2 * p(20)
        left = (width - wide) // 2
        band = p(48)

        def fade(count):
            end = count * 0.62
            return b"".join(bytes((122, 77, 255, max(0, round(255 * (1 - x / end))))) for x in range(count))
        self.image(self.view, 0, top, self.fill("title", width, band, fade), "nw")
        self.text(self.view, left, top + band // 2, title, p(30), anchor="w", width=wide)
        start = top + band + p(16)
        y = start + p(8)
        if self.message:
            y += p(6)
            box = self.view.create_rectangle(0, 0, 0, 0, fill=RED, outline="", tags=self.tags)
            bottom = self.text(self.view, left + p(14), y + p(10), self.message, p(15), wrap=True, width=wide - p(28), face="body", tags=self.tags)
            self.view.coords(box, left, y, left + wide, bottom + p(10))
            y = bottom + p(20)
        bottom = draw(left, y, wide) + p(8)
        back = self.image(self.view, 0, start, self.fill("panel", width, bottom - start, lambda count: bytes(PANEL) * count), "nw")
        if back:
            self.view.tag_lower(back)
            if self.view.find_withtag("city"):
                self.view.tag_raise(back, "city")
        for y in (start, bottom):
            self.view.create_line(0, y, width, y, fill=LINE, width=p(2), tags=self.tags)
        bottom += p(12)
        if bottom < height:
            self.center(first, (height - bottom) // 2)
            return height
        return bottom

    def draw_rows(self, width, height):
        def rows(x, y, wide):
            for setting in SETTINGS[self.screen]:
                y = self.row(setting, x, y, wide)
            return y
        return self.panel(TITLES[self.screen], width, height, rows)

    def row(self, setting, x, y, wide):
        """One setting. Returns the bottom of it."""
        p = self.p
        variable, line = self.vars[setting.key], p(45)
        control = p(278 if wide >= p(660) else 200)
        top, middle = y, y + line // 2
        room = wide - control - p(20)
        if self.measure(setting.label, p(17)) * 0.75 > room:
            self.text(self.view, x, y + p(20), setting.label, p(17), TEXT, "w", wide)
            middle = y + p(34) + line // 2
        else:
            self.text(self.view, x, middle, setting.label, p(17), TEXT, "w", room)
        right, left = x + wide, x + wide - control
        box = x, top, right, middle + line // 2 + 1
        if setting.options is None:
            value = variable.get()
            start, end = left + p(8), right - p(66)
            self.view.create_rectangle(start, middle - p(4), end, middle + p(4), fill=NIGHT, outline=INK, tags=self.tags)
            at = start + (end - start) * value // 100
            self.view.create_rectangle(start, middle - p(4), at, middle + p(4), fill=RED_LIGHT, outline="", tags=self.tags)
            self.view.create_rectangle(at - p(6), middle - p(12), at + p(6), middle + p(12), fill=WHITE, outline=INK, width=p(2), tags=self.tags)
            self.text(self.view, right, middle, str(value), p(17), anchor="e")
            self.add(setting.key, self.view, box, step=lambda by: variable.set(max(0, min(100, variable.get() + 5 * by))), hint=setting.hint,
                     drag=lambda at: variable.set(max(0, min(100, round((at - start) * 100 / (end - start))))))
            return box[3]
        # The desktop decides it for a borderless window.
        locked = setting.key == "resolution" and self.vars["window_mode"].get() == "borderless"
        options = list(setting.options)
        value = variable.get()
        if value not in [option for option, label in options]:
            options.append((value, "%g" % value if type(value) is float else str(value)))
        number = [option for option, label in options].index(value)
        self.text(self.view, (left + right) // 2, middle, "Desktop" if locked else options[number][1], p(17), anchor="center", width=control - p(92))
        if locked:
            self.add(setting.key, self.view, box, hint=setting.hint, zones=[((0, 0, 0, 0), None)])
            return box[3]

        def step(by):
            variable.set(options[(number + by) % len(options)][0])
        for at, flip in ((left + p(22), 1), (right - p(22), -1)):
            self.image(self.view, at, middle, self.picture("arrow", p(20), (flip, 1)), tags=self.tags)
        self.add(setting.key, self.view, box, step=step, hint=setting.hint,
                 zones=[((left, middle - p(22), left + p(44), middle + p(22)), lambda: step(-1)),
                        ((left + p(44), middle - p(22), right, middle + p(22)), lambda: step(1))])
        return box[3]

    def draw_files(self, width, height):
        def files(x, y, wide):
            if self.game == "sm1":
                y = self.first_file(x, y, wide)
                y = self.row(VERSION_ROW, x, y, wide)
                if self.vars["sm1_version"].get() == "ps1":
                    y = self.file("ps1", "ps1_source_path", "Your PlayStation disc", "The .cue or .bin file of your European disc (SLES-02886). "
                                  "The PC files are needed too.", x, y, wide)
                return y
            if not self.installed["sm1"]:
                y = self.first_file(x, y, wide)
            y = self.file("sm2", "sm2_source_path", "Your Enter Electro disc", "The .cue or .bin file of your European disc (SLES-03623). An ISO file "
                          "does not work, because it leaves out parts of the voices and movies.", x, y, wide)
            y = self.row(THOR_ROW, x, y, wide)
            if self.vars["thor_ending"].get():
                y = self.file("thor", "thor_path", "Thor scene", "This scene is not on the disc. It was on the Activision website in 2001. "
                              "The download comes from the Internet Archive.", x, y, wide,
                              [("thor", "Download, 5 MB", self.start_thor, "red"), ("thor-browse", "Choose file…", self.browse_thor, "dark")])
            return y
        return self.panel("Game files", width, height, files)

    def first_file(self, x, y, wide):
        text = "The disc image (.iso) or the folder where the game is installed. A disc image is imported once."
        if self.game == "sm2":
            text = "Enter Electro uses files of the first game. " + text
        return self.file("sm1", "source_path", "Your Spider-Man PC game", text, x, y, wide,
                         [("source_path-browse", "Disc image…", lambda: self.browse("source_path"), "dark"),
                          ("source_path-folder", "Folder…", lambda: self.browse("source_path", folder=True), "dark")])

    def file(self, name, key, label, text, x, y, wide, buttons=None):
        """A field for a file, with its state and buttons."""
        p = self.p
        buttons = buttons or [(key + "-browse", "Disc image…", lambda: self.browse(key), "dark")]
        state = self.state(name, key)
        room = self.measure(state, p(14))
        self.text(self.view, x + wide, y + p(20), state, p(14), TEXT, "e")
        self.text(self.view, x, y + p(20), label, p(17), anchor="w", width=wide - room - p(20))
        y += p(38)
        sizes = [self.button_width(button[1], 15) for button in buttons]
        across = sum(sizes) + p(10) * len(sizes)
        below = wide - across < p(260)
        self.entry(key, x, y, wide if below else wide - across, self.vars[key], hint="Type the path or choose the file")
        left = x if below else x + wide - across + p(10)
        if below:
            y += p(56)
        for (button, caption, press, kind), size in zip(buttons, sizes):
            self.button(self.view, button, left, y, caption, press, kind=kind, size=15, width=size)
            left += size + p(10)
        return self.text(self.view, x, y + p(54), text, p(14), "#e6e1ff", wrap=True, width=wide, face="body") + p(16)

    def draw_language(self, width, height):
        p, game = self.p, self.game

        def languages(x, y, wide):
            installed = self.has_languages(game)
            y = self.text(self.view, x, y + p(6), LANGUAGE_TEXT[game], p(14), "#e6e1ff", wrap=True, width=wide, face="body") + p(8)
            chosen = self.language[game].get()
            for code in ("en", *LANGUAGE_DISCS[game]):
                line, ready = p(56), code == "en" or code in installed
                middle = y + line // 2
                right = x + wide
                if ready:
                    state = "Chosen" if code == chosen else "Installed" if code != "en" else ""
                    self.text(self.view, right, middle, state, p(14), TEXT, "e")
                    self.add("language-" + code, self.view, (x - p(6), y, right + p(6), y + line), lambda code=code: self.language[game].set(code),
                             hint="Play in " + ("English" if code == "en" else LANGUAGES[code][1]))
                else:
                    size = self.button_width("Choose disc…", 15)
                    self.button(self.view, "language-" + code, right - size, middle - p(23), "Choose disc…", lambda: self.add_language(game),
                                hint="It needs its own PlayStation disc", size=15)
                if code == chosen:
                    self.image(self.view, x + p(10), middle, self.picture("arrow", p(20), (-1, 1)), tags=self.tags)
                self.text(self.view, x + p(34), middle, language_name(code), p(19), WHITE if code == chosen else TEXT, "w", wide - p(230))
                y += line
            return y
        return self.panel("Language", width, height, languages)

    def draw_keys(self, width, height):
        p = self.p
        modern = self.vars["modern_controls"].get()
        rows = [(action, new if modern else old, pad if modern or old != "-" else "-") for action, new, old, pad, game in KEYS
                if game in ("", self.game)]

        gap, line = p(22), p(29)
        first = ("Action", "Keys and mouse", "Gamepad"), *rows
        second = ("Any time", "Key"), *OTHER_KEYS

        def columns(lines, size):
            return [max(self.measure(row[n], size) for row in lines) + gap for n in range(len(lines[0]))]

        def table(x, y, lines, size):
            wide = columns(lines, size)
            for row in lines:
                at = x
                for n, cell in enumerate(row):
                    self.text(self.view, at, y + line // 2, cell, size, TEXT if n == 0 or row is lines[0] else WHITE, "w")
                    at += wide[n]
                y += line
            return y

        def tables(x, y, wide):
            y += p(4)
            size, smallest = p(14), p(12)
            while size > smallest and sum(columns(first, size) + columns(second, size)) > wide:
                size -= 1
            if sum(columns(first, size) + columns(second, size)) <= wide:
                table(x + wide - sum(columns(second, size)) + gap, y, second, size)
                return table(x, y, first, size) + p(4)
            size = p(14)
            while size > p(8) and sum(columns(first, size)) - gap > wide:
                size -= 1
            return table(x, table(x, y, first, size) + p(14), second, size) + p(4)
        return self.panel("Keys", width, height, tables)

    def draw_progress(self, width, height):
        p = self.p

        def progress(x, y, wide):
            y += p(24)
            done = self.progress
            self.text(self.view, x, y, self.busy_text, p(17), width=wide - p(90))
            if done is not None:
                self.text(self.view, x + wide, y, "%d%%" % (done * 100), p(17), anchor="ne")
            y += p(38)
            self.view.create_rectangle(x, y, x + wide, y + p(26), fill=NIGHT, outline=INK, width=p(3), tags=self.tags)
            if done:
                self.view.create_rectangle(x + p(2), y + p(2), x + p(2) + (wide - p(4)) * done, y + p(24), fill=RED_LIGHT, outline="", tags=self.tags)
            return self.text(self.view, x, y + p(40), "Files are only copied once. Your disc image is never changed.", p(14), "#e6e1ff",
                             wrap=True, width=wide, face="body") + p(20)
        return self.panel("Getting ready", width, height, progress)

    # the bar at the bottom

    def draw_bar(self, width):
        p, bar = self.p, self.bar
        self.tags = ("page",)
        menu = self.screen in ("home", "pick")
        y = p(6)
        if menu and self.message:
            self.hint_area = None
            y = self.text(bar, width // 2, y, self.message, p(15), wrap=True, width=min(p(820), width - p(40)), face="body", anchor="n") + p(4)
        else:
            self.hint_area = width // 2, y, width - p(40)
            y += p(28)
        if not menu:
            buttons = [("back", "Cancel" if self.busy else "Back", self.go_back, "dark")]
            if self.screen in SETTINGS:
                buttons.append(("reset", "Default settings", self.reset, "plain"))
            if self.screen == "files":
                buttons.append(("start", "Play", self.start, "red"))
            total = sum(self.button_width(button[1]) for button in buttons) + p(16) * (len(buttons) - 1)
            x = (width - total) // 2
            y += p(8)
            for name, label, press, kind in buttons:
                x = self.button(bar, name, x, y, label, press, kind=kind, height=48,
                                hint="Start the game" if name == "start" else "") + p(16)
            return y + p(48) + p(16)
        # What does not fit goes to the next line.
        size, gap, square = p(13), p(26), p(20)
        always = self.vars["show_setup"].get()
        words = ["Show this menu at every start"]
        if not always:
            words.append("Later: open %s" % ("OpenSpidey Settings.exe" if os.name == "nt" else "OpenSpidey-Settings"))
        words += ["Version " + VERSION, "Unofficial fan project"]
        lines = [[]]
        for number, word in enumerate(words):
            if word.startswith("Version"):
                lines.append([])
            wide = self.measure(word, size) + (square + p(10) if number == 0 else 0)
            if lines[-1] and sum(item[1] + gap for item in lines[-1]) + wide > width - p(40):
                lines.append([])
            lines[-1].append((word, wide, number == 0))
        for line in lines:
            x = (width - sum(item[1] + gap for item in line) + gap) // 2
            for word, wide, check in line:
                middle = y + p(15)
                if check:
                    bar.create_rectangle(x, middle - square // 2, x + square, middle + square // 2, fill=RED if always else NIGHT, outline=LINE,
                                         width=p(2), tags=("page",))
                    if always:
                        bar.create_line(x + square * 0.25, middle, x + square * 0.45, middle + square * 0.22, x + square * 0.78, middle - square * 0.25,
                                        fill=WHITE, width=p(3), tags=("page",))
                    self.add("show_setup", bar, (x - p(6), y, x + wide + p(6), y + p(30)), lambda: self.vars["show_setup"].set(not self.vars["show_setup"].get()),
                             hint="When this is off, OpenSpidey starts your game right away")
                self.text(bar, x + wide, middle, word, size, TEXT, "e")
                x += wide + gap
            y += p(28)
        return y + p(8)

    def show_hint(self, text):
        self.bar.delete("hint")
        if self.hint_area:
            x, y, width = self.hint_area
            text = text or (next(item[2] for item in MENU if item[0] == self.on) if self.screen == "home" else HINTS.get(self.screen, ""))
            self.text(self.bar, x, y, text, self.p(16), anchor="n", width=width, tags=("hint",))

    def mark(self, name):
        if self.screen == "home" and name != self.on and any(item[0] == name for item in MENU):
            self.on = name
            self.draw()
        elif self.screen == "pick":
            self.draw()
        else:
            self.show_marks()

    # what the player does

    def show(self, screen, message=""):
        super().show(screen, message)
        if screen == "home":
            self.focus = self.on  # Enter and the arrow keys work at once

    def go_back(self):
        if self.busy:
            self.cancelled.set()
            self.busy_text = "Cancelling"
            self.changed()
        elif self.screen == "home":
            self.close()
        else:
            if any(item[0] == self.screen for item in MENU):
                self.on = self.screen
            self.show("home")

    def pick_game(self, game):
        if self.busy:
            return
        self.vars["game"].set(game)
        self.on = "play"
        self.show("home" if self.missing()[0] is None else "files")

    def reset(self):
        for setting in SETTINGS[self.screen]:
            self.vars[setting.key].set(DEFAULTS[setting.key])

    def add_language(self, game):
        from tkinter import filedialog
        if self.busy:
            return
        selected = filedialog.askopenfilename(parent=self.root, title="Choose your PlayStation language disc image", filetypes=DISC_FILES)
        if selected:
            self.set_busy("Checking the language disc")
            threading.Thread(target=self.prepare_language, args=(selected, game), daemon=False).start()

    def prepare_language(self, selected, game):
        try:
            code = import_language(selected, language_game_folder(self.languages, game), self.report_progress,
                                   self.cancelled.is_set, LANGUAGE_DISCS[game])
            self.events.put(("language", (game, code)))
        except Exception as error:
            self.events.put(("error", error))

    def set_busy(self, text):
        self.busy = True
        self.cancelled.clear()
        self.busy_text, self.progress = text, None
        self.back = self.screen
        self.show("progress")

    def set_idle(self, message=""):
        self.busy = False
        # an error about the files is next to the files
        self.show("files" if message and self.back in ("home", "pick") else self.back, message)

    def browse(self, key, folder=False):
        from tkinter import filedialog
        if self.busy:
            return
        if folder:
            selected = filedialog.askdirectory(parent=self.root, title="Choose the installed Spider-Man PC folder")
        elif key == "source_path":
            selected = filedialog.askopenfilename(parent=self.root, title="Choose your Spider-Man PC disc image", filetypes=(("ISO disc images", "*.iso *.ISO"), ("All files", "*")))
        else:
            title = "Choose your Enter Electro disc image" if key == "sm2_source_path" else "Choose your Spider-Man PlayStation disc image"
            selected = filedialog.askopenfilename(parent=self.root, title=title, filetypes=DISC_FILES)
        if selected:
            self.message = ""
            self.vars[key].set(selected)

    def browse_thor(self):
        from tkinter import filedialog
        if self.busy:
            return
        selected = filedialog.askopenfilename(parent=self.root, title="Choose the file of the Thor scene", filetypes=(("QuickTime movies", "*.mov *.MOV"), ("All files", "*")))
        if selected:
            self.message = ""
            self.vars["thor_path"].set(selected)

    def start_thor(self):
        if self.busy:
            return
        self.set_busy("Downloading the Thor scene")
        threading.Thread(target=self.get_thor, daemon=False).start()

    def get_thor(self):
        try:
            # not in games/sm2, a new import replaces that folder
            self.events.put(("thor", download_thor(self.data_path / "movies/thor.mov", progress=self.report_progress,
                                                    cancelled=self.cancelled.is_set)))
        except Exception as error:
            self.events.put(("error", error))

    def read_values(self):
        return normalise_settings({key: variable.get() for key, variable in self.vars.items()})

    def missing(self):
        """The settings, or what the player still has to choose: (problem, values)."""
        values = self.read_values()
        second = values["game"] == "sm2"
        if not values["source_path"]:
            return FIRST_GAME_NEEDED if second else "Choose the disc image or the folder of your PC game first.", values
        if second and not values["sm2_source_path"]:
            return "Choose the .cue or .bin file of your Enter Electro disc first.", values
        if not second and values["sm1_version"] == "ps1" and not values["ps1_source_path"]:
            return "Choose the .cue or .bin file of your PlayStation disc first, or pick the PC version.", values
        if second and values["thor_ending"]:
            try:
                if not values["thor_path"]:
                    raise AssetError("Choose the file of the Thor scene, or turn off the Thor ending.")
                check_thor(values["thor_path"])
            except AssetError as error:
                return str(error), values
        return None, values

    def start(self):
        if self.busy:
            return
        for key in ("source_path", "sm2_source_path", "ps1_source_path", "thor_path"):
            self.vars[key].set(self.vars[key].get().strip())
        # The path itself tells which kind of source it is.
        source = Path(self.vars["source_path"].get()).expanduser()
        if source.is_file() and source.name.lower() == "spideypc.exe":
            source = source.parent
            self.vars["source_path"].set(str(source))
        if self.vars["source_path"].get():
            if source.is_dir():
                self.vars["source_mode"].set("directory")
            elif source.is_file() or source.suffix.lower() == ".iso":
                self.vars["source_mode"].set("iso")
        problem, values = self.missing()
        if problem:
            self.show("files", problem)
            return
        self.set_busy("Checking game files")
        threading.Thread(target=self.prepare_assets, args=(values, {game: code.get() for game, code in self.language.items()}), daemon=False).start()

    def report_progress(self, done, total, name):
        self.events.put(("progress", (done, total, name)))

    def prepare_first(self, values):
        source = values["source_path"]
        same_source = values["source_mode"] == self.settings["source_mode"] and source == self.settings["source_path"]
        if same_source and self.settings["game_dir"] and values["game"] == "sm2":
            # Starting the second game does not need a full check of the first one.
            try:
                return validate_game_dir(self.settings["game_dir"])
            except AssetError:
                pass
        if values["source_mode"] != "iso":
            return validate_game_dir(Path(source).expanduser())
        if same_source and self.settings["game_dir"] and not Path(source).expanduser().exists():
            return validate_game_dir(self.settings["game_dir"])
        return import_iso(source, self.data_path / "game", progress=self.report_progress, cancelled=self.cancelled.is_set)

    def prepare_disc(self, values, name, folder, validate, **disc):
        source = values[name + "_source_path"]
        installed = self.settings[name + "_dir"] if source == self.settings[name + "_source_path"] else ""
        if installed and not Path(source).expanduser().exists():
            return validate(installed)
        try:
            return import_disc(source, self.data_path / folder, progress=self.report_progress, cancelled=self.cancelled.is_set, **disc)
        except ImageMissing:
            if not installed:
                raise
            return validate(installed)

    def prepare_second(self, values):
        return self.prepare_disc(values, "sm2", "games/sm2", validate_sm2_dir)

    def prepare_ps1(self, values):
        return self.prepare_disc(values, "ps1", "games/sm1-ps1", validate_ps1_dir, disc=SPIDER_MAN)

    def prepare_assets(self, values, chosen=None):
        try:
            # A saved disc path always belongs to the installed copy.
            electro = {key: self.settings[key] for key in ("sm2_source_path", "sm2_dir")}
            disc = {key: self.settings[key] for key in ("ps1_source_path", "ps1_dir")}
            second = values["game"] == "sm2"
            ps1 = not second and values["sm1_version"] == "ps1"
            directory = self.prepare_first(values)
            values["game_dir"] = str(directory.resolve())
            if second or ps1:
                if any(values[key] != self.settings[key] for key in ("source_mode", "source_path", "game_dir")):
                    # Keep the first game even if the second import fails.
                    saved = dict(values, **electro, **disc)
                    if ps1:
                        saved["sm1_version"] = self.settings["sm1_version"]
                    save_settings(self.config_path, saved)
                    self.events.put(("saved", saved))
            if second:
                values["sm2_dir"] = str(self.prepare_second(values).resolve())
            else:
                values.update(electro)
            if ps1:
                values["ps1_dir"] = str(self.prepare_ps1(values).resolve())
            else:
                values.update(disc)
                if not values["ps1_dir"]:
                    values["sm1_version"] = "pc"
            if self.cancelled.is_set():
                raise ImportCancelled("Import cancelled.")
            save_settings(self.config_path, values)
            self.save_languages(chosen or {})
            self.events.put(("ready", values))
        except Exception as error:
            self.events.put(("error", error))

    def poll(self):
        try:
            while True:
                kind, value = self.events.get_nowait()
                if kind == "progress":
                    done, total, name = value
                    if not self.cancelled.is_set():
                        self.progress = min(1, done / max(1, total))
                        self.busy_text = "Importing " + name
                    self.changed()
                    continue
                if kind == "saved":
                    self.settings = dict(value)
                    self.vars["game_dir"].set(value["game_dir"])
                    self.refresh_states()
                    continue
                if kind == "ready":
                    self.busy = False
                    if not self.closing:
                        self.result = value
                    self.root.destroy()
                    return
                if self.closing:
                    self.busy = False
                    self.root.destroy()
                    return
                if kind == "language":
                    game, code = value
                    self.set_idle()
                    self.language[game].set(code)
                elif kind == "thor":
                    self.set_idle()
                    self.vars["thor_path"].set(str(value))
                    self.vars["thor_ending"].set(True)
                else:
                    self.set_idle("" if isinstance(value, ImportCancelled) else str(value))
        except queue.Empty:
            pass
        self.poll_timer = self.root.after(75, self.poll)

    def save_preferences(self):
        """Keep the settings of the menu, also without a start. Files and games need an import."""
        if not self.settings["game_dir"] or not self.config_path.is_file():
            return
        values = self.read_values()
        keys = [setting.key for rows in SETTINGS.values() for setting in rows] + ["show_setup"]
        try:
            save_settings(self.config_path, dict(self.settings, **{key: values[key] for key in keys}))
            self.save_languages({game: code.get() for game, code in self.language.items()})
        except OSError:
            pass  # the player only wants to leave

    def save_languages(self, chosen):
        for game, code in chosen.items():
            if code != self.saved_language(game):
                save_language(language_game_folder(self.languages, game), code)

    def close(self):
        if self.busy:
            self.closing = True
            self.go_back()
        else:
            self.save_preferences()
            self.root.destroy()


def main(argv=None):
    parser = argparse.ArgumentParser(description="OpenSpidey setup and game launcher")
    settings_shortcut = "settings" in Path(sys.executable if getattr(sys, "frozen", False) else sys.argv[0]).stem.lower()
    parser.add_argument("--settings", action="store_true", default=settings_shortcut, help="Open setup even when preferences are saved")
    parser.add_argument("--game-binary", help="Path to the native game executable")
    args = parser.parse_args(argv)
    config_path, data_path = user_paths()
    settings, warning = load_settings(config_path)
    try:
        binary = find_binary(args.game_binary)
        show_setup = args.settings or settings["show_setup"] or bool(warning) or not config_path.is_file()
        if not show_setup:
            try:
                game_folder(settings)
            except (AssetError, OSError, ValueError) as error:
                warning = "Your game files need attention: %s" % error
                show_setup = True
        if show_setup:
            import tkinter as tk
            root = tk.Tk()
            window = SetupWindow(root, settings, config_path, data_path, warning)
            root.mainloop()
            if window.result is None:
                return 0
            settings = window.result
        return run_game(binary, settings, data_path)
    except Exception as error:
        if sys.stderr is not None:
            print("OpenSpidey: %s" % error, file=sys.stderr)
        try:
            import tkinter as tk
            from tkinter import messagebox
            root = tk.Tk()
            root.withdraw()
            messagebox.showerror("The game stopped" if isinstance(error, GameStopped) else "OpenSpidey could not start", str(error), parent=root)
            root.destroy()
        except Exception:
            pass
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
