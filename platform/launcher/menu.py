"""A drawn menu for Tk that looks like the web page.

Tk widgets cannot be see-through, so every screen is painted on a canvas. A
screen is a method draw_NAME of the subclass. It paints with the helpers below
and is painted again when something changes. Only text fields are real widgets.
tools/launcher_art.py makes the pictures and the font.
"""

import os
from pathlib import Path
import struct
import sys
import zlib

INK, NIGHT, PANEL = "#06021c", "#1a1258", (43, 42, 170, 209)
TEXT, WHITE, LINE = "#cfc6ff", "#ffffff", "#b9aff2"
RED, RED_LIGHT, DARK_RED, VIOLET = "#d3152c", "#ff3347", "#571022", "#7a4dff"
FAMILY = "OpenSpidey Menu"
LINE_HEIGHT = 1.088  # of the menu font, for a size of 1
MENU_SIZES = (0.6, 0.7, 0.84, 1, 1.25, 1.5, 2)
font_loaded = False


def art_folder():
    root = Path(sys._MEIPASS) if getattr(sys, "frozen", False) else Path(__file__).resolve().parent
    return root / "art"


def load_font():
    """Let this program use the menu font without installing it."""
    global font_loaded
    path = art_folder() / "menu.ttf"
    if font_loaded or not path.is_file():
        return
    import ctypes
    try:
        if os.name == "nt":
            ctypes.windll.gdi32.AddFontResourceExW(str(path), 0x10, None)
        else:
            add = ctypes.CDLL("libfontconfig.so.1").FcConfigAppFontAddFile
            add.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
            add(None, os.fsencode(path))
    except (OSError, AttributeError):
        pass  # the menu then uses a font of the system
    font_loaded = True


def png(width, height, row):
    """A picture that has the same row of RGBA pixels everywhere."""
    def chunk(name, data):
        return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress((b"\0" + row) * height, 1)) + chunk(b"IEND", b""))


class Control:
    """Something the player can use. The box is relative to its canvas."""

    def __init__(self, name, canvas, box, press=None, step=None, hint="", zones=(), drag=None, rect=None, fills=None, ring=True):
        self.name, self.canvas, self.box = name, canvas, box
        self.press, self.step, self.hint = press, step, hint
        self.zones, self.drag, self.rect, self.fills, self.ring = zones, drag, rect, fills, ring

    def move(self, distance):
        def moved(box):
            return box[0], box[1] + distance, box[2], box[3] + distance
        self.box = moved(self.box)
        self.zones = [(moved(box), action) for box, action in self.zones]


def inside(box, x, y):
    return box[0] <= x < box[2] and box[1] <= y < box[3]


class Menu:
    def __init__(self, root):
        import tkinter as tk
        from tkinter import font
        self.tk, self.root = tk, root
        load_font()
        families = set(font.families(root))
        self.face = FAMILY if FAMILY in families else next(
            (name for name in ("Arial Black", "Noto Sans", "DejaVu Sans") if name in families), "TkDefaultFont")
        self.body = next((name for name in ("Segoe UI", "Noto Sans", "DejaVu Sans") if name in families), "TkDefaultFont")
        # Font metrics also catch desktop font scaling that Tk's DPI does not report.
        sample = font.Font(root, family=self.body, size=11)
        self.scale = max(1.0, root.winfo_fpixels("1i") / 96.0, sample.metrics("linespace") / 20.0)
        # On Linux Tk sizes fonts for the DPI of the desktop, but counts pixels with
        # its own scaling. Bring both together, or a font of 20 pixels is 40 pixels
        # high on a desktop with 200% scaling.
        height = font.Font(root, family=self.face, size=-200).metrics("linespace") / 200.0
        wrong = height / (LINE_HEIGHT if self.face == FAMILY else 1.3)
        if root.tk.call("tk", "windowingsystem") == "x11" and abs(wrong - 1) > (0.03 if self.face == FAMILY else 0.2):
            root.tk.call("tk", "scaling", float(root.tk.call("tk", "scaling")) * wrong)
        self.fonts, self.pictures, self.fills, self.entries = {}, {}, {}, {}
        self.controls = {}
        self.screen = self.focus = self.hover = self.held = None
        self.keyboard = False
        self.scroll = self.content = 0
        self.size = (0, 0)
        self.pending = None
        self.message = ""
        self.tags = ("page",)  # what the helpers put on their items
        self.thumb, self.painted = None, 0
        self.view, self.bar = (tk.Canvas(root, background=NIGHT, highlightthickness=0, borderwidth=0) for unused in range(2))
        self.view.configure(takefocus=1)
        for canvas in (self.view, self.bar):
            canvas.bind("<Motion>", self.on_motion)
            canvas.bind("<Leave>", lambda event: self.set_hover(None))
            canvas.bind("<Button-1>", self.on_press)
            canvas.bind("<B1-Motion>", self.on_drag)
            canvas.bind("<ButtonRelease-1>", self.on_release)
        for key, direction in (("Up", (0, -1)), ("Down", (0, 1)), ("Left", (-1, 0)), ("Right", (1, 0))):
            self.view.bind("<%s>" % key, lambda event, move=direction: self.on_arrow(*move))
        for key in ("<Return>", "<KP_Enter>", "<space>"):
            self.view.bind(key, self.on_activate)
        self.bind_tab(self.view)
        for key, pages in (("<Prior>", -0.8), ("<Next>", 0.8), ("<Home>", -1000), ("<End>", 1000)):
            self.view.bind(key, lambda event, pages=pages: self.scroll_by(pages * self.size[1]))
        for key in ("<MouseWheel>", "<Button-4>", "<Button-5>"):
            root.bind(key, self.on_wheel)
        root.bind("<Configure>", self.on_resize, add="+")
        self.view.focus_set()

    # sizes, fonts and pictures

    def p(self, value):
        return max(1, round(value * self.scale))

    def font(self, size, face="menu"):
        """A font by its height in pixels."""
        key = size, face
        if key not in self.fonts:
            from tkinter import font
            if face == "menu":
                own = self.face == FAMILY
                self.fonts[key] = font.Font(self.root, family=self.face, size=-size, slant="italic", weight="normal" if own else "bold")
            else:
                self.fonts[key] = font.Font(self.root, family=self.body, size=-size)
        return self.fonts[key]

    def measure(self, text, size, face="menu"):
        return self.font(size, face).measure(text.upper() if face == "menu" else text)

    def picture(self, name, height, flip=(1, 1)):
        """The largest version of a picture that is not higher than this."""
        heights = sorted(int(path.stem.rsplit("-", 1)[1]) for path in art_folder().glob(name + "-[0-9]*.png"))
        if not heights:
            return None
        return self.load(name, max([h for h in heights if h <= height] or heights[:1]), flip)

    def load(self, name, height, flip=(1, 1)):
        key = name, height, flip
        if key not in self.pictures:
            if flip != (1, 1):
                self.pictures[key] = self.load(name, height).subsample(*flip)
            else:
                self.pictures[key] = self.tk.PhotoImage(master=self.root, file=str(art_folder() / ("%s-%d.png" % (name, height))))
        return self.pictures[key]

    def city(self):
        """The background, large enough for the window."""
        width, height = self.size
        for size in (800, 1200, 1600, 2400):
            if width <= size * 1.6 and height <= size:
                break
        name = art_folder() / ("city-%d.png" % size)
        if not name.is_file():
            return None
        if ("city", size) not in self.pictures:
            # these are big, keep one
            self.pictures = {key: picture for key, picture in self.pictures.items() if key[0] != "city"}
            self.pictures["city", size] = self.tk.PhotoImage(master=self.root, file=str(name))
        picture = self.pictures["city", size]
        times = max(1, -(-width // picture.width()), -(-height // picture.height()))
        if times > 1:
            key = "city", size, times
            if key not in self.pictures:
                self.pictures[key] = picture.zoom(times)
            picture = self.pictures[key]
        return picture

    def fill(self, kind, width, height, row):
        """A see-through picture. row makes the pixels of one line."""
        if self.fills.get(kind, (None,))[0] != (width, height):
            self.fills[kind] = (width, height), self.tk.PhotoImage(master=self.root, data=png(width, height, row(width)))
        return self.fills[kind][1]

    # painting

    def text(self, canvas, x, y, text, size, color=WHITE, anchor="nw", width=0, wrap=False, face="menu", tags=None):
        """Write text and return its bottom. It gets smaller if it does not fit, or it wraps."""
        if face == "menu":
            text = text.upper()
        size = round(size)
        if width and not wrap:
            smallest = max(6, size // 2)
            while size > smallest and self.font(size, face).measure(text) > width:
                size -= 1
        options = {"text": text, "font": self.font(size, face), "anchor": anchor, "tags": tags or self.tags}
        if wrap:
            options.update(width=max(1, width), justify={"n": "center", "ne": "right"}.get(anchor, "left"))
        if face == "menu":
            shadow = max(1, round(size / 9))
            canvas.create_text(x + shadow, y + shadow, fill=INK, **options)
        item = canvas.create_text(x, y, fill=color, **options)
        return canvas.bbox(item)[3]

    def image(self, canvas, x, y, picture, anchor="center", tags=None):
        return picture and canvas.create_image(x, y, image=picture, anchor=anchor, tags=tags or self.tags)

    def add(self, *args, **options):
        control = Control(*args, **options)
        self.controls[control.name] = control
        return control

    def button_width(self, text, size=17):
        return self.measure(text, self.p(size)) + self.p(44)

    def button(self, canvas, name, x, y, text, press, hint="", kind="dark", size=17, height=46, width=0):
        """A button like on the page. kind is red, dark or plain."""
        fills = {"red": (RED, RED_LIGHT), "dark": (NIGHT, "#2b2a9c"), "plain": ("", "")}[kind]
        width, height = width or self.button_width(text, size), self.p(height)
        box = x, y, x + width, y + height
        border = self.p(2) if kind == "dark" else 0
        rect = canvas.create_rectangle(x + border // 2, y + border // 2, x + width - (border + 1) // 2, y + height - (border + 1) // 2,
                                       fill=fills[0], outline=LINE if border else "", width=border, tags=self.tags)
        self.text(canvas, x + width // 2, y + height // 2, text, self.p(size), WHITE if kind != "plain" else TEXT, "center", width - self.p(12))
        self.add(name, canvas, box, press, hint=hint, rect=rect, fills=fills if kind != "plain" else None)
        return x + width

    def entry(self, name, x, y, width, variable, hint=""):
        """A text field. The widget stays when the screen is painted again."""
        p = self.p
        if name not in self.entries:
            field = self.tk.Entry(self.view, textvariable=variable, font=self.font(p(15), "body"), background=NIGHT, foreground=WHITE,
                                  insertbackground=WHITE, selectbackground=RED, selectforeground=WHITE, relief="flat", borderwidth=p(8),
                                  highlightthickness=p(2), highlightbackground=LINE, highlightcolor=WHITE)
            field.bind("<FocusIn>", lambda event: self.set_focus(name))
            self.bind_tab(field)
            for key, step in (("<Up>", -1), ("<Down>", 1)):
                field.bind(key, lambda event, step=step: self.on_tab(step))
            self.entries[name] = field, self.view.create_window(0, 0, window=field, anchor="nw", tags=("page", "body", "entry"))
        field, item = self.entries[name]
        self.view.coords(item, x, y)
        self.view.itemconfigure(item, width=width, height=p(46), state="normal")
        self.shown_entries.add(name)
        self.add(name, self.view, (x, y, x + width, y + p(46)), field.focus_set, hint=hint, ring=False)

    # one screen

    def changed(self, *unused):
        """Paint again soon. Many changes in a row cost one painting."""
        if self.pending is None:
            self.pending = self.root.after_idle(self.draw)

    def show(self, screen, message=""):
        self.screen, self.message = screen, message
        self.focus = self.hover = self.held = None
        self.scroll = 0
        self.view.focus_set()
        self.changed()

    def draw(self):
        if self.pending is not None:
            self.root.after_cancel(self.pending)
            self.pending = None
        width, height = self.root.winfo_width(), self.root.winfo_height()
        if self.screen is None or width < 50 or height < 50:
            return
        self.size = width, height
        self.controls = {}
        self.shown_entries = set()
        city = self.city()
        # The bar at the bottom does not scroll, so its buttons are always there.
        self.bar.delete("all")
        self.image(self.bar, 0, 0, city, "nw", ("city",))
        bar = min(self.draw_bar(width), height // 2)
        self.bar_top = height - bar
        self.view.place(x=0, y=0, width=width, height=self.bar_top)
        self.bar.place(x=0, y=self.bar_top, width=width, height=bar)
        self.view.delete("!entry")
        if city:
            left, top = (width - city.width()) // 2, (height - city.height()) // 2
            self.bar.coords("city", left, top - self.bar_top)
            self.view.tag_lower(self.image(self.view, left, top, city, "nw", ("city",)))
        others = list(self.controls.values())
        self.content = self.draw_page(width, self.bar_top)
        for name, (field, item) in self.entries.items():
            if name not in self.shown_entries:
                self.view.itemconfigure(item, state="hidden")
        # The bar comes last for the Tab key.
        for control in others:
            self.controls[control.name] = self.controls.pop(control.name)
        for name in ("focus", "hover"):
            if getattr(self, name) not in self.controls:
                setattr(self, name, None)
        self.painted = 0
        self.scroll_to(self.scroll)
        self.show_marks()

    def center(self, first, distance):
        """Move the body of a screen, and the controls after the first ones."""
        self.view.move("body", 0, distance)
        for control in list(self.controls.values())[first:]:
            if control.canvas is self.view:
                control.move(distance)

    def show_marks(self):
        """Show what the mouse and the keyboard are on."""
        for control in self.controls.values():
            if control.fills:
                control.canvas.itemconfigure(control.rect, fill=control.fills[control.name in (self.hover, self.focus if self.keyboard else None)])
        for canvas in (self.view, self.bar):
            canvas.delete("ring")
        control = self.controls.get(self.focus)
        if control and self.keyboard and control.ring:
            wide = self.p(3)
            x1, y1, x2, y2 = control.box
            top = self.scroll if control.canvas is self.view else 0
            control.canvas.create_rectangle(x1 - wide, y1 - top - wide, x2 + wide, y2 - top + wide, outline=WHITE, width=wide,
                                            tags=("ring", "page"))
        control = self.controls.get(self.hover) or control
        self.show_hint(control.hint if control else "")

    # scrolling

    def scroll_to(self, position):
        limit = max(0, self.content - self.bar_top)
        self.scroll = max(0, min(round(position), limit))
        self.view.move("page", 0, self.painted - self.scroll)
        self.painted = self.scroll
        self.view.delete("thumb")
        self.thumb = None
        if limit:
            width, wide = self.size[0], self.p(10)
            length = max(self.p(40), self.bar_top * self.bar_top // self.content)
            top = (self.bar_top - length) * self.scroll // limit
            self.thumb = width - wide, top, width, top + length
            self.view.create_rectangle(width - wide, 0, width, self.bar_top, fill=INK, outline="", tags=("thumb",))
            self.view.create_rectangle(self.thumb, fill=VIOLET, outline="", tags=("thumb",))

    def scroll_by(self, distance):
        self.scroll_to(self.scroll + distance)
        return "break"

    def on_wheel(self, event):
        if getattr(event, "num", None) in (4, 5):
            steps = -1 if event.num == 4 else 1
        else:
            steps = -event.delta / 120
        self.scroll_by(steps * self.p(60))

    def reveal(self, control):
        if control.canvas is self.view:
            space = self.p(16)
            if control.box[1] - space < self.scroll:
                self.scroll_to(control.box[1] - space)
            elif control.box[3] + space > self.scroll + self.bar_top:
                self.scroll_to(control.box[3] + space - self.bar_top)

    # mouse and keyboard

    def position(self, control):
        """The box of a control in the window."""
        top = -self.scroll if control.canvas is self.view else self.bar_top
        return control.box[0], control.box[1] + top, control.box[2], control.box[3] + top

    def find(self, event):
        y = event.y + (self.scroll if event.widget is self.view else 0)
        return next((control for control in self.controls.values()
                     if control.canvas is event.widget and inside(control.box, event.x, y)), None), y

    def set_hover(self, name):
        if name != self.hover:
            self.hover = name
            self.mark(name)

    def set_focus(self, name):
        if name != self.focus:
            self.focus = name
            if name in self.controls:
                self.reveal(self.controls[name])
            self.mark(name)

    def mark(self, name):
        """A subclass can paint more than the usual marks."""
        self.show_marks()

    def on_resize(self, event):
        if event.widget is self.root and (event.width, event.height) != self.size:
            self.changed()

    def on_motion(self, event):
        self.keyboard = False
        control, y = self.find(event)
        self.set_hover(control.name if control else None)
        use = control and (not control.zones or any(inside(box, event.x, y) for box, action in control.zones))
        event.widget.configure(cursor="hand2" if use else "")

    def on_press(self, event):
        self.keyboard = False
        if event.widget is self.view and self.thumb and event.x >= self.thumb[0]:
            self.held = "thumb"
            self.on_drag(event)
            return
        control, y = self.find(event)
        self.view.focus_set()
        self.held = control.name if control else None
        self.set_focus(self.held)
        if control and control.drag:
            control.drag(event.x)

    def on_drag(self, event):
        if self.held == "thumb":
            length = self.thumb[3] - self.thumb[1]
            self.scroll_to((event.y - length / 2) * (self.content - self.bar_top) / max(1, self.bar_top - length))
        elif self.held in self.controls and self.controls[self.held].drag:
            self.controls[self.held].drag(event.x)

    def on_release(self, event):
        held, self.held = self.held, None
        control, y = self.find(event)
        if not control or control.name != held or control.drag:
            return
        if control.zones:
            for box, action in control.zones:
                if inside(box, event.x, y):
                    action()
                    return
        elif control.press:
            control.press()

    def bind_tab(self, widget):
        widget.bind("<Tab>", lambda event: self.on_tab(1))
        widget.bind("<Shift-Tab>", lambda event: self.on_tab(-1))
        try:
            widget.bind("<ISO_Left_Tab>", lambda event: self.on_tab(-1))
        except self.tk.TclError:
            pass  # only X11 knows this key

    def move_focus(self, name):
        self.keyboard = True
        self.hover = None
        if name in self.entries:
            self.entries[name][0].focus_set()
        else:
            self.view.focus_set()
        self.set_focus(name)
        self.show_marks()

    def on_tab(self, step):
        names = list(self.controls)
        if names:
            self.move_focus(names[(names.index(self.focus) + step) % len(names)] if self.focus in names else names[0 if step > 0 else -1])
        return "break"

    def on_arrow(self, x, y):
        control = self.controls.get(self.focus)
        if not control:
            if self.content > self.bar_top and y:
                self.scroll_by(y * self.p(60))
            else:
                self.on_tab(1)
            return "break"
        self.keyboard = True
        if x and control.step:
            control.step(x)
            return "break"
        # Go to the closest control on that side.
        x1, y1, x2, y2 = self.position(control)
        best = None
        for other in self.controls.values():
            left, top, right, bottom = self.position(other)
            along = (left + right - x1 - x2) * x + (top + bottom - y1 - y2) * y
            gap = max(left - x2, x1 - right, 0) if y else max(top - y2, y1 - bottom, 0)
            aside = abs(left + right - x1 - x2) if y else abs(top + bottom - y1 - y2)
            # left and right stay in the row
            if other is not control and along > 1 and not (x and gap):
                score = along + 4 * gap + aside / 8
                if best is None or score < best[0]:
                    best = score, other.name
        if best:
            self.move_focus(best[1])
        return "break"

    def on_activate(self, event=None):
        control = self.controls.get(self.focus)
        if control:
            self.keyboard = True
            if control.press:
                control.press()
            elif control.step:
                control.step(1)
        return "break"
