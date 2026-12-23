"""Draw the OpenSpidey icon (our own art, a plain web). Needs Pillow.

usage: make_icon.py   (writes openspidey.png and openspidey.ico next to it)
"""
import math
from pathlib import Path

from PIL import Image, ImageDraw

SIZE = 1024
here = Path(__file__).resolve().parent
image = Image.new('RGBA', (SIZE, SIZE), (0, 0, 0, 0))
draw = ImageDraw.Draw(image)
draw.rounded_rectangle((32, 32, SIZE - 32, SIZE - 32), radius=210, fill='#da3342')
center = SIZE / 2
spokes = 8


def point(index, radius):
    angle = math.radians(index * 360 / spokes + 22.5)
    return center + radius * math.cos(angle), center + radius * math.sin(angle)


for index in range(spokes):
    draw.line((center, center) + point(index, 420), fill='#152132', width=34)
for radius in (150, 275, 400):
    for index in range(spokes):
        start, end = point(index, radius), point(index + 1, radius)
        # Pull the middle of each thread in, like a real web.
        middle = point(index + 0.5, radius * 0.80)
        curve = [tuple((1 - t) ** 2 * a + 2 * (1 - t) * t * b + t ** 2 * c for a, b, c in zip(start, middle, end))
                 for t in (step / 16 for step in range(17))]
        draw.line(curve, fill='#152132', width=34, joint='curve')
        draw.ellipse((start[0] - 17, start[1] - 17, start[0] + 17, start[1] + 17), fill='#152132')
image.resize((256, 256), Image.LANCZOS).save(here / 'openspidey.png', optimize=True)
image.save(here / 'openspidey.ico', sizes=[(size, size) for size in (16, 24, 32, 48, 64, 128, 256)])
