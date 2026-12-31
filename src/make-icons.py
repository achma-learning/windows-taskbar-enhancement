#!/usr/bin/env python3
"""make-icons.py — draw the .ico files the .exe files carry.

These are the icons Explorer, the taskbar and Alt+Tab show for the files
themselves. The icon in the notification area is drawn live by each program
(the prayer one moves with the day), so it is not here.

Every size is drawn from scratch at 8x and downsampled, rather than one big
image shrunk, so 16 px stays crisp. Needs Pillow:  python3 make-icons.py
"""
import os
from PIL import Image, ImageDraw

SIZES = [16, 20, 24, 32, 40, 48, 64, 256]
SS = 8
HERE = os.path.dirname(os.path.abspath(__file__))

INK3, LINE2, DIM = (0x1D, 0x24, 0x30), (0x33, 0x3D, 0x4D), (0x81, 0x8C, 0x9E)
SAFF, VERD, TERRA = (0xE8, 0xA3, 0x3D), (0x4F, 0xB0, 0x9A), (0xC9, 0x6A, 0x4E)


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def prayer(n):
    z = n * SS
    u = z / 16
    im = Image.new("RGBA", (z, z), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([0.5 * u, 0.5 * u, z - 0.5 * u, z - 0.5 * u], radius=3.2 * u,
                        fill=INK3 + (255,), outline=LINE2 + (255,), width=max(1, int(u)))
    top, bot, rx, rw = 2.6 * u, z - 2.6 * u, 5.2 * u, max(SS, 1.6 * u)
    d.rectangle([rx, top, rx + rw, bot], fill=LINE2 + (255,))
    now = top + 0.62 * (bot - top)
    steps = 40
    for i in range(steps):           # verdigris → saffron, what is lived of the day
        y0 = top + (now - top) * i / steps
        y1 = top + (now - top) * (i + 1) / steps
        d.rectangle([rx, y0, rx + rw, y1], fill=lerp(VERD, SAFF, i / steps) + (255,))
    for f, nxt in ((0.06, 0), (0.18, 0), (0.45, 0), (0.6, 0), (0.78, 1), (0.9, 0)):
        y = top + f * (bot - top)
        ln, th = (7 * u, 2 * u) if nxt else (4.5 * u, u)
        d.rectangle([rx + rw + u, y - th / 2, rx + rw + u + ln, y + th / 2],
                    fill=(TERRA if nxt else DIM) + (255,))
    r = 2.2 * u
    cx = rx + rw / 2
    d.ellipse([cx - r, now - r, cx + r, now + r], fill=SAFF + (255,))
    return im.resize((n, n), Image.LANCZOS)


def aihub(n):
    z = n * SS
    grad = Image.new("RGBA", (z, z))
    a, b = (0x7c, 0x5c, 0xff), (0x4f, 0x8c, 0xff)
    px = grad.load()
    for y in range(z):
        for x in range(z):
            px[x, y] = lerp(a, b, (x + y) / (2 * z)) + (255,)
    mask = Image.new("L", (z, z), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0.5 * SS, 0.5 * SS, z - 0.5 * SS, z - 0.5 * SS],
                                           radius=z * 0.28, fill=255)
    im = Image.new("RGBA", (z, z), (0, 0, 0, 0))
    im.paste(grad, (0, 0), mask)
    c, R, r = z / 2, z * 0.34, z * 0.085
    star = [(c, c - R), (c + r, c - r), (c + R, c), (c + r, c + r),
            (c, c + R), (c - r, c + r), (c - R, c), (c - r, c - r)]
    ImageDraw.Draw(im).polygon(star, fill=(255, 255, 255, 255))
    return im.resize((n, n), Image.LANCZOS)


def _tile(n, border=LINE2):
    z = n * SS
    im = Image.new("RGBA", (z, z), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([z / 32, z / 32, z - z / 32, z - z / 32], radius=z * 0.22,
                        fill=INK3 + (255,), outline=border + (255,), width=max(1, int(z / 16)))
    return z, im, d


def google(n):
    """Google_Favicon_2025.svg from Wikimedia Commons, rendered to google-source.png."""
    src = Image.open(os.path.join(HERE, "icons", "google-source.png")).convert("RGBA")
    h = n - 2 * round(n * 0.03)
    w = round(src.width * h / src.height)
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    im.paste(src.resize((w, h), Image.LANCZOS), ((n - w) // 2, (n - h) // 2))
    return im


def jail(n):
    z, im, d = _tile(n, SAFF)
    w = int(z * 0.10)
    d.arc([z * 0.29, z * 0.15, z * 0.71, z * 0.55], 180, 360, fill=SAFF + (255,), width=w)
    for x in (0.29 * z, 0.71 * z - w):
        d.rectangle([x, z * 0.35, x + w, z * 0.48], fill=SAFF + (255,))
    d.rectangle([z * 0.24, z * 0.46, z * 0.76, z * 0.80], fill=SAFF + (255,))
    return im.resize((n, n), Image.LANCZOS)


def cage(n):
    z, im, d = _tile(n, VERD)
    w, l, r, top, bot = int(z * 0.075), z * 0.22, z * 0.78, z * 0.18, z * 0.80
    d.arc([l, top, r, top + r - l], 180, 360, fill=VERD + (255,), width=w)
    for x, y in ((l, z * 0.46), (z / 2 - w / 2, top), (r - w, z * 0.46)):
        d.rectangle([x, y, x + w, bot], fill=VERD + (255,))
    d.rectangle([l, bot - w, r, bot], fill=VERD + (255,))
    return im.resize((n, n), Image.LANCZOS)


def keyboard(n):
    z, im, d = _tile(n, VERD)
    d.rounded_rectangle([z * 0.14, z * 0.29, z * 0.86, z * 0.73], radius=z * 0.07, fill=VERD + (255,))
    k = z * 0.09
    for y, xs in ((0.36, (0.23, 0.38, 0.53, 0.68)), (0.57, (0.23, 0.68))):
        for x in xs:
            d.rectangle([x * z, y * z, x * z + k, y * z + k], fill=INK3 + (255,))
    d.rectangle([z * 0.38, z * 0.57, z * 0.62, z * 0.57 + k], fill=INK3 + (255,))
    return im.resize((n, n), Image.LANCZOS)


def save(draw, name):
    imgs = [draw(n) for n in SIZES]
    path = os.path.join(HERE, "icons", name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    imgs[-1].save(path, format="ICO", sizes=[(n, n) for n in SIZES], append_images=imgs[:-1])
    print("wrote", path)


def banner(path):
    """The picture beside the installer's first and last page."""
    im = Image.new("RGB", (328, 628), INK3)
    for i, draw in enumerate((prayer, aihub, google, keyboard, jail, cage)):
        ic = draw(96)
        im.paste(ic, (48 + 136 * (i % 2), 114 + 152 * (i // 2)), ic)
    im.resize((164, 314), Image.LANCZOS).save(path)
    print("wrote", path)


if __name__ == "__main__":
    banner(os.path.join(HERE, "..", "installer", "banner.bmp"))
    save(prayer, "prayer-tray.ico")
    save(aihub, "ai-hub-tray.ico")
    save(google, "google-hub-tray.ico")
    save(jail, "jail-tray.ico")
    save(cage, "cage-tray.ico")
    save(keyboard, "keyboard-tray.ico")
