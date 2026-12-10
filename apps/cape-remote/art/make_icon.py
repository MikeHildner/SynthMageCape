"""Draws the Cape Remote icon and writes it where each app wants it.

The icon is a cape seen from the front on a near-black square: a high collar,
the two lapels as rows of turquoise lights either side of the opening, and an
amber light on each shoulder.

Run it from anywhere, with Python 3 and the Pillow library:

    python apps/cape-remote/art/make_icon.py

It writes two files, and both are kept in git, so the apps build without it:

    iosApp/iosApp/Assets.xcassets/AppIcon.appiconset/AppIcon.png
        1024 x 1024, no transparency. iOS rounds the corners itself.
    androidApp/src/main/res/drawable/ic_launcher_foreground.xml
        The same shapes as a vector drawing. Android puts it on the background
        colour (res/values/colors.xml) and cuts the outline each phone maker
        has chosen: circle, rounded square and so on.

To change the icon, change the shapes below and run it again.
"""
from pathlib import Path

from PIL import Image, ImageDraw

APP = Path(__file__).resolve().parent.parent

# Everything is drawn on a square of 160 units, y downwards.
SIZE = 160
BACKGROUND = "#0E0E12"

CAPE = [(58, 23), (80, 47), (102, 23), (128, 49), (144, 137), (16, 137), (32, 49)]
CAPE_FILL = "#1C1830"
CAPE_EDGE = "#7A5CFF"
CAPE_EDGE_WIDTH = 2

# The opening down the front, in the background colour: (left, top, right, bottom).
OPENING = (77, 49, 83, 137)

# The lights: (x, y, radius, colour).
LAPEL_ROWS = [(63, "#23C7B0"), (79, "#23C7B0"), (95, "#7DE8D8"), (111, "#23C7B0"), (127, "#167A6C")]
LIGHTS = [(x, y, 3.5, colour) for y, colour in LAPEL_ROWS for x in (70, 90)]
LIGHTS += [(42, 57, 4, "#FFB648"), (118, 57, 4, "#FFB648")]


def write_ios_png():
    """Drawn four times too large and shrunk, which smooths the edges."""
    final = 1024
    scale = final * 4 / SIZE
    image = Image.new("RGB", (final * 4, final * 4), BACKGROUND)
    draw = ImageDraw.Draw(image)

    def at(point):
        return (point[0] * scale, point[1] * scale)

    def disc(x, y, radius, colour):
        draw.ellipse([at((x - radius, y - radius)), at((x + radius, y + radius))], fill=colour)

    draw.polygon([at(p) for p in CAPE], fill=CAPE_FILL)
    # The edge: a line along each side, and a disc at each corner to round it.
    for start, end in zip(CAPE, CAPE[1:] + CAPE[:1]):
        draw.line([at(start), at(end)], fill=CAPE_EDGE, width=round(CAPE_EDGE_WIDTH * scale))
        disc(start[0], start[1], CAPE_EDGE_WIDTH / 2, CAPE_EDGE)
    draw.rectangle([at(OPENING[:2]), at(OPENING[2:])], fill=BACKGROUND)
    for x, y, radius, colour in LIGHTS:
        disc(x, y, radius, colour)

    target = APP / "iosApp/iosApp/Assets.xcassets/AppIcon.appiconset/AppIcon.png"
    image.resize((final, final), Image.LANCZOS).save(target, optimize=True)
    return target


def write_android_vector():
    """Android's icon is 108 units square, and only the middle 66 are sure to
    be seen on every phone. The drawing is shrunk to fit and centred there."""
    shrink = 0.40
    xs = [p[0] for p in CAPE]
    ys = [p[1] for p in CAPE]
    move_x = 54 - shrink * (min(xs) + max(xs)) / 2
    move_y = 54 - shrink * (min(ys) + max(ys)) / 2

    def circle_path(x, y, radius):
        return "M%g,%g a%g,%g 0 1,0 %g,0 a%g,%g 0 1,0 %g,0 Z" % (
            x - radius, y, radius, radius, 2 * radius, radius, radius, -2 * radius)

    cape = "M" + " L".join("%g,%g" % p for p in CAPE) + " Z"
    left, top, right, bottom = OPENING
    opening = "M%g,%g L%g,%g L%g,%g L%g,%g Z" % (left, top, right, top, right, bottom, left, bottom)

    lines = [
        '<?xml version="1.0" encoding="utf-8"?>',
        "<!-- Written by apps/cape-remote/art/make_icon.py. Change the shapes there, not here. -->",
        '<vector xmlns:android="http://schemas.android.com/apk/res/android"',
        '    android:width="108dp"',
        '    android:height="108dp"',
        '    android:viewportWidth="108"',
        '    android:viewportHeight="108">',
        "    <group",
        '        android:scaleX="%g"' % shrink,
        '        android:scaleY="%g"' % shrink,
        '        android:translateX="%g"' % move_x,
        '        android:translateY="%g">' % move_y,
        "        <path",
        '            android:fillColor="%s"' % CAPE_FILL,
        '            android:strokeColor="%s"' % CAPE_EDGE,
        '            android:strokeWidth="%g"' % CAPE_EDGE_WIDTH,
        '            android:strokeLineJoin="round"',
        '            android:pathData="%s" />' % cape,
        '        <path android:fillColor="%s" android:pathData="%s" />' % (BACKGROUND, opening),
    ]
    for x, y, radius, colour in LIGHTS:
        lines.append('        <path android:fillColor="%s" android:pathData="%s" />' % (colour, circle_path(x, y, radius)))
    lines += ["    </group>", "</vector>", ""]

    target = APP / "androidApp/src/main/res/drawable/ic_launcher_foreground.xml"
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    return target


if __name__ == "__main__":
    for written in (write_ios_png(), write_android_vector()):
        print("wrote", written.relative_to(APP))
