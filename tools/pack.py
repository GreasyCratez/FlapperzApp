"""Cuts the renders in build/art, paints the skies and writes assets/art.bin and assets/button.png.   python tools/pack.py"""
import io, math, struct
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageOps
HERE = Path(__file__).resolve().parent; PROJ = HERE.parent; ART = PROJ / "build/art"; jobs = []
SKY = [dict(top=(28, 122, 214), mid=(112, 196, 240), low=(255, 226, 190), sun=(985, 150, 46), glow=(255, 240, 200), haze=(176, 216, 240), k=.30),
       dict(top=(62, 34, 110), mid=(226, 84, 112), low=(255, 190, 104), sun=(770, 392, 74), glow=(255, 206, 120), haze=(246, 128, 116), k=.26),
       dict(top=(6, 8, 34), mid=(20, 28, 92), low=(62, 66, 160), sun=(1010, 150, 52), glow=(190, 210, 255), haze=(34, 40, 116), k=.30)]


def load(n, w=None):                                      # to screen size, colours weighted by how solid they are
    im = Image.open(ART / (n + ".png")).convert("RGBA")
    return im.convert("RGBa").resize((w, round(im.height * w / im.width)), Image.LANCZOS).convert("RGBA") if w else im
def png(name, im): jobs.append((name, im.convert("RGBA"), "PNG"))
def jpg(name, im): jobs.append((name, im.convert("RGB"), "JPEG"))
def code(j):
    n, im, f = j; b = io.BytesIO(); im.save(b, f, **({"compress_level": 9} if f == "PNG" else {"quality": 94, "subsampling": 0})); return b"P" + n.encode().ljust(15, b"\0") + struct.pack("<4iI", *im.size, 0, 0, b.tell()) + b.getvalue()


def sky(k):
    q = SKY[k]; y, x = np.mgrid[0:800, 0:1280].astype(np.float32); t = np.clip(y / 640, 0, 1)[..., None]; c = [np.array(q[n], np.float32) for n in ("top", "mid", "low", "glow", "haze")]; s = lambda v: v * v * (3 - 2 * v)
    im = np.where(t < .55, c[0] + (c[1] - c[0]) * s(np.clip(t / .55, 0, 1)), c[1] + (c[2] - c[1]) * s(np.clip((t - .55) / .45, 0, 1))); rng = np.random.default_rng(3)
    cx, cy, r = q["sun"]; d = np.hypot(x - cx, y - cy)[..., None]
    if k == 2:                                             # stars, then a moon with a few craters
        for _ in range(240):
            a, b, z = rng.integers(4, 1276), int(rng.uniform(4, 520)), rng.uniform(.25, 1) ** 2; g = np.exp(-((x[b - 4:b + 5, a - 4:a + 5] - a) ** 2 + (y[b - 4:b + 5, a - 4:a + 5] - b) ** 2) / (.5 + 1.3 * z)) if b >= 4 else 0
            if b >= 4: im[b - 4:b + 5, a - 4:a + 5] += (g * z * 235)[..., None] * np.array((.9, .95, 1))
    im = im + (c[3] - im) * (.62 * np.exp(-np.maximum(0, d - r) / (r * 1.5)) + .20 * np.exp(-d / 420))
    disc = np.clip(r - d + .5, 0, 1); face = np.array(((255, 252, 232), (255, 236, 176), (238, 242, 255))[k], np.float32)
    if k == 2:
        for a, b, z in ((-16, -14, 12), (15, 6, 15), (-8, 20, 9), (20, -22, 7), (-28, 8, 6)): face = face - 26 * np.clip(z - np.hypot(x - cx - a, y - cy - b)[..., None] + .5, 0, 1)
    im = im + (face - im) * disc; f = np.asarray(load("far%d" % k, 1280)).astype(np.float32); a = f[..., 3:] / 255
    near = np.clip((y[..., None] - 180) / 480, 0, 1); fog = q["k"] * (1 + near); im = im + ((f[..., :3] + (c[4] - f[..., :3]) * np.minimum(fog, .7)) - im) * a
    return Image.fromarray(np.clip(im + rng.uniform(-.8, .8, im.shape), 0, 255).astype(np.uint8))      # a little noise: no bands in the sky


def edged(im, n=4):                                        # a dark line just inside the outline, so a pipe stands out from anything
    a = np.asarray(im).astype(np.float32); solid = Image.fromarray(((a[..., 3] > 128) * 255).astype(np.uint8))
    core = np.asarray(ImageOps.expand(solid, n, 0).filter(ImageFilter.MinFilter(2 * n + 1)))[n:-n, n:-n] > 0
    edge = ((a[..., 3] > 0) & ~core)[..., None]; a[..., :3] = np.where(edge, np.array((6, 34, 14), np.float32), a[..., :3])
    return Image.fromarray(a.astype(np.uint8))


def pipes(k):
    im = load("pipes%d" % k, 300); a = np.asarray(im)[..., 3]; r = []
    for x0, x1, name in ((0, 150, "pipeup"), (150, 300, "pipedown")):
        p = a[:, x0:x1]; cols = np.nonzero(p.max(0) > 40)[0]; half = max(75 - cols[0], cols[-1] - 74); rows = np.nonzero(p[:, 60:90].min(1) > 128)[0]
        box = (x0 + 75 - half, rows[0], x0 + 75 + half, min(740, rows[0] + 600)) if name == "pipeup" else (x0 + 75 - half, max(0, rows[-1] - 599), x0 + 75 + half, rows[-1] + 1); png(name + str(k), edged(im.crop(box))); r.append(box)
    return r


def world(k):
    jpg("sky%d" % k, sky(k)); png("clouds%d" % k, load("clouds%d" % k, 900)); png("hills%d" % k, load("hills%d" % k, 1280)); g = load("ground%d" % k, 1280); png("lawn%d" % k, g.crop((0, 0, 1280, 40))); jpg("earth%d" % k, g.crop((0, 40, 1280, 150))); print("pipes", k, pipes(k))


def font(name, file, size):
    f = ImageFont.truetype(str(HERE / "fonts" / file), size); out = b""
    for c in map(chr, range(32, 127)):
        x0, y0, x1, y1 = map(int, f.getbbox(c)); w, h = max(0, x1 - x0), max(0, y1 - y0); data = b""
        if w and h: im = Image.new("L", (w, h)); ImageDraw.Draw(im).text((-x0, -y0), c, 255, f); data = im.tobytes()
        out += struct.pack("<5h", w if data else 0, h if data else 0, x0, y0, round(f.getlength(c))) + data
    return b"F" + name.encode().ljust(15, b"\0") + struct.pack("<4iI", size, 0, 0, 0, len(out)) + out


def little():                                              # feathers, a glow, the pause button
    s = 8; sheet = Image.new("RGBA", (28 * 8, 28 * 3))
    for r, c in enumerate(((255, 206, 60), (255, 244, 214), (255, 176, 40))):
        f = Image.new("RGBA", (28 * s, 28 * s)); d = ImageDraw.Draw(f); d.ellipse((3 * s, 9.5 * s, 24 * s, 18.5 * s), (*c, 255)); d.line((1 * s, 14 * s, 20 * s, 14 * s), tuple(int(v * .72) for v in c) + (255,), s)
        for i in range(8): sheet.alpha_composite(f.rotate(i * 45, Image.BICUBIC).resize((28, 28), Image.LANCZOS), (i * 28, r * 28))
    png("feathers", sheet); g = np.zeros((26, 26, 4), np.uint8); y, x = np.mgrid[0:26, 0:26] - 12.5; g[..., :3] = 255; g[..., 3] = 255 * np.clip(1 - np.hypot(x, y) / 13, 0, 1) ** 1.5; png("glow", Image.fromarray(g))
    b = load("buttons", 760).crop((505, 16 + 420, 745, 16 + 420 + 108)); p = Image.new("RGBA", (88, 88)); b = b.crop(b.getbbox()); w, h = b.size; b = b.resize((round(w * 88 / h), 88), Image.LANCZOS); w = b.width; p.paste(b.crop((0, 0, 44, 88)), (0, 0)); p.paste(b.crop((w - 44, 0, w, 88)), (44, 0)); d = ImageDraw.Draw(p); [d.rounded_rectangle((x, 24, x + 11, 56), 3, (255, 246, 232, 255)) for x in (28, 49)]; png("pause", p)


def main():
    for k in range(3): world(k)
    png("bird", load("bird", 132 * 12)); png("hero", load("hero", 420 * 4)); png("logo", load("logo", 1000)); png("digits", load("digits", 800)); png("medals", load("medals", 800)); png("panel", load("panel", 960)); b = load("buttons", 760)
    for n, x, y, w, h in (("bigbuttons", 5, 0, 480, 140), ("smallbuttons", 505, 16, 240, 108)):
        s = Image.new("RGBA", (w, h * 4)); [s.paste(b.crop((x, y + i * 140, x + w, y + i * 140 + h)), (0, i * h)) for i in range(4)]; png(n, s)
    little(); m = Image.open(HERE / "brand/greasy-wtf-mask.png"); m = m.getchannel("A") if "A" in m.getbands() else m.convert("L"); m = m.resize((100, round(m.height * 100 / m.width)), Image.LANCZOS); g = Image.new("RGBA", m.size, "white"); g.putalpha(m); png("mark", g)
    with ThreadPoolExecutor(6) as pool: parts = list(pool.map(code, jobs))
    B, A = "BarlowSemiCondensed-SemiBold.ttf", "ArchivoBlack-Regular.ttf"; parts += [font(*q) for q in (("small", B, 26), ("text", B, 32), ("label", A, 34), ("head", A, 56))]
    (PROJ / "assets").mkdir(exist_ok=True); (PROJ / "assets/art.bin").write_bytes(b"FZP1" + b"".join(parts)); print("art.bin %.1f MB" % (sum(map(len, parts)) / 1e6))
    h = load("hero").crop((0, 0, Image.open(ART / "hero.png").width // 4, Image.open(ART / "hero.png").height)); h = h.crop(h.getbbox()); h.thumbnail((280, 280)); t = Image.new("RGBA", (280, 280)); t.alpha_composite(h, ((280 - h.width) // 2, (280 - h.height) // 2)); t.resize((70, 70), Image.LANCZOS).save(PROJ / "assets/button.png")      # the picture in the MPC's menu


main()
