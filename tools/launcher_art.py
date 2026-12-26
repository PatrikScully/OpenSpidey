"""Make the pictures and the font of the setup app from the web page artwork.

Tk cannot scale pictures well or read SVG, WebP and WOFF2. This saves every
picture as PNG in fixed sizes, and the font as TTF. Needs Pillow, fontTools,
brotli and a Chromium.

usage: launcher_art.py CHROMIUM   (writes platform/launcher/art)
"""

from pathlib import Path
import subprocess
import sys
import tempfile

from PIL import Image
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[1]
SITE = ROOT / "platform/web/site"
ART = ROOT / "platform/launcher/art"
# The main menu is drawn for a height of 520, these are its sizes.
MENU = (0.6, 0.7, 0.84, 1, 1.25, 1.5, 2)
FAMILY = "OpenSpidey Menu"
OVAL = ("position:absolute;box-sizing:border-box;left:500px;top:65px;width:300px;height:390px;border-radius:50%;"
        "border:7px solid #7a4dff;box-shadow:0 0 0 5px #0d0630,inset 0 0 0 5px #0d0630;background:#2b2a9c")
ARROW = ('<svg style="position:absolute" width="18" height="20" viewBox="-1 -1 18 20"><path d="M14 1 2 9l12 8z" '
         'fill="#ff3347" stroke="#06021c" stroke-width="2"/></svg>')


def render(chromium, folder, body, width, height, scale=1):
    """Let the browser draw some HTML and return the picture."""
    page, picture = folder / "page.html", folder / "page.png"
    page.write_text('<!doctype html><base href="%s/"><body style="margin:0;overflow:hidden">%s' % (SITE.as_uri(), body))
    subprocess.run([chromium, "--headless", "--no-sandbox", "--hide-scrollbars", "--allow-file-access-from-files",
                    "--default-background-color=00000000", "--force-device-scale-factor=%s" % scale,
                    "--window-size=%d,%d" % (width, height), "--screenshot=%s" % picture, page.as_uri()],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
    with Image.open(picture) as image:
        return image.convert("RGBA")


def save(image, name, heights, colors=None):
    for height in heights:
        size = max(1, round(image.width * height / image.height)), height
        # resize with the alpha in the colors, so the edges stay clean
        small = image.convert("RGBa").resize(size, Image.LANCZOS).convert("RGBA")
        if colors:
            small = small.quantize(colors, Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
        small.save(ART / ("%s-%d.png" % (name, height)), optimize=True)


def make_font():
    font = TTFont(SITE / "archivo.woff2")
    font.flavor = None
    # Tk has no letter spacing, so it goes into the font. The page uses .03em.
    space = round(font["head"].unitsPerEm * 0.03)
    for name, (advance, bearing) in font["hmtx"].metrics.items():
        if advance:
            font["hmtx"].metrics[name] = advance + space, bearing
    # Its own name, so it never mixes with an installed Archivo.
    names = {1: FAMILY, 2: "Italic", 3: "OpenSpidey-Menu-Italic", 4: FAMILY + " Italic", 6: "OpenSpideyMenu-Italic"}
    font["name"].names = [record for record in font["name"].names if record.nameID in (0, 7, 8, 9, 11, 12, 13, 14)]
    for key, value in names.items():
        font["name"].setName(value, key, 3, 1, 0x409)
    # A plain italic for the system, or it would add its own bold.
    font["OS/2"].usWeightClass = 400
    font["OS/2"].fsSelection = font["OS/2"].fsSelection & ~0b1100000 | 1
    font["head"].macStyle = 2
    del font["STAT"]
    font.save(ART / "menu.ttf")


def main():
    chromium = sys.argv[1]
    ART.mkdir(exist_ok=True)
    make_font()
    with tempfile.TemporaryDirectory() as temporary:
        folder = Path(temporary)

        def picture(source, width, height, scale=1):
            return render(chromium, folder, '<img src="%s" style="display:block;width:%dpx;height:%dpx">' % (source, width, height),
                          width, height, scale)
        save(picture("city.svg", 1920, 1200, 2).convert("RGB"), "city", (800, 1200, 1600, 2400))
        save(picture("logo.svg", 1432, 424), "logo", (59, 80, 100, 110, 128, 154, 184, 230, 275, 367))
        menu = [round(520 * size) for size in MENU]
        save(render(chromium, folder, '<img src="frame.svg" style="position:absolute;width:1300px;height:520px"><div style="%s"></div>' % OVAL,
                    1300, 520, 2), "frame", menu)
        for name in ("leg-top", "leg-mid"):
            # The upper right part. The launcher mirrors it for the others.
            save(picture(name + ".svg", 1300, 520, 2).crop((1300, 0, 2600, 520)), name, [round(260 * size) for size in MENU])
        save(render(chromium, folder, ARROW, 18, 20, 4), "arrow", (20, 25, 30, 35, 40, 50, 60))
    for game, name in (("sm1", "spider-man"), ("sm2", "enter-electro")):
        with Image.open(SITE / (name + ".webp")) as image:
            save(image.convert("RGBA"), game, (92, 130, 180, 220, 260, 295, 344, 412, 491, 614, 737, 982), 256)
    for name in ("download", "keys", "display", "effects", "sound", "controls"):
        with Image.open(SITE / ("icon-%s.webp" % name)) as image:
            save(image.convert("RGBA"), "files" if name == "download" else name, [round(240 * size) for size in MENU], 256)


if __name__ == "__main__":
    main()
