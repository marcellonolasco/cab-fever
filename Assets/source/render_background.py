"""Draws the background of the plugin window from scratch: the room and the cabinet. No photos or other images are used.
Usage: python3 render_background.py <folder>   (needs numpy, scipy and pillow)"""
import sys
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter as blur

S = 2                                   # pixels per layout pixel
CW, CH = 640 * S, 526 * S               # cabinet
rng = np.random.default_rng(1969)
yy, xx = np.mgrid[:CH, :CW].astype(float)
yy += .5; xx += .5

def smooth(d, w=1.0): return np.clip(.5 - d / (2 * w), 0, 1)      # 1 inside (d < 0)
def box(x0, y0, x1, y1, r):                                        # signed distance to a rounded box
    qx = np.abs(xx - (x0 + x1) / 2) - (x1 - x0) / 2 + r
    qy = np.abs(yy - (y0 + y1) / 2) - (y1 - y0) / 2 + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r
def over(a, b, m): return a * (1 - m[..., None]) + np.asarray(b, float) * m[..., None]
def noise(s, n=None):
    v = blur(rng.normal(size=(CH, CW)), s); return v / v.std()

# --- covering: cream vinyl with a fine pebble grain, rolled over the edges
outer = box(0, 0, CW, CH + 80, 20 * S)
depth = np.clip(-outer / S, 0, 40)
roll = np.interp(depth, [0, 1.5, 5, 11, 18, 25, 30], [.26, .45, .80, 1.0, .93, .78, .60])
pebble = noise(.9) - noise(1.9) * .6
img = np.array([226, 216, 197.]) * (roll * (1 + .013 * pebble))[..., None]

# --- two grilles, one for each side, with a covered post between them
A, B = (26, 26, 309, 600), (331, 26, 614, 600)
post = np.clip(np.abs(xx / S - 320) / 11, 0, 1)
inpost = smooth(np.abs(xx - 320 * S) - 11 * S) * smooth(-(yy - 25 * S), 2 * S)
img = over(img, np.array([224, 214, 195.]) * ((1 - .42 * post ** 2) * (1 + .013 * pebble))[..., None], inpost)

# speakers, seen through the cloth; light comes from the upper left
light = np.zeros((CH, CW))
base = np.full((CH, CW), 25.)
for cx in (168.5, 471.5):
    for cy in (158, 420):
        x, y = xx / S - cx, yy / S - cy
        r = np.hypot(x, y); ang = (x * -.55 + y * -.83) / np.maximum(r, 1e-6)      # 1 towards the light
        v = np.full_like(r, 25.)
        def ring(r0, r1, val):
            global v
            m = np.clip((r - r0) * S + .5, 0, 1) * np.clip((r1 - r) * S + .5, 0, 1)
            v = v * (1 - m) + val * m
        ring(0, 126, 9)                                                         # hole in the baffle
        ring(112, 123, 50 + 24 * ang)                                            # steel frame
        t = (r - 98) / 14
        ring(98, 112, 34 + 20 * np.sin(t * np.pi * 4) * (.4 + .6 * ang))          # folded surround
        cone = 40 - 22 * ang * np.clip(r / 98, 0, 1) + 10 * (r / 98)
        cone += 3.2 * np.sin(r * 2 * np.pi / 11) * np.clip((r - 40) / 20, 0, 1)   # ribs of the paper
        ring(35, 98, cone)
        ring(33, 36, 15)
        dome = 47 + 30 * ang * (r / 34) + 38 * np.exp(-((x + 11) ** 2 + (y + 13) ** 2) / 95)
        ring(0, 34, dome)
        for k in range(8):                                                       # mounting bolts
            bx, by = 117.5 * np.cos((k + .5) * np.pi / 4), 117.5 * np.sin((k + .5) * np.pi / 4)
            b = np.hypot(x - bx, y - by)
            m = np.clip((3.4 - b) * S + .5, 0, 1); v = v * (1 - m) + (78 - 9 * b) * m
        near = r < 128
        light[near] = v[near]
light[light == 0] = 15
light = blur(light, 1.1)

# cloth: a basket weave, two threads over and two under
p = 4.0 * S / 2
u, w = xx / p, yy / p
over_warp = ((np.floor(u) + np.floor(w)) % 2) == 0
thread = np.where(over_warp, np.sin(np.pi * (u % 1)) ** .7, np.sin(np.pi * (w % 1)) ** .7)
cell = rng.random((int(CH / p) + 2, int(CW / p) + 2))[np.floor(w).astype(int), np.floor(u).astype(int)]
cloth = (18 + 17 * thread) * (.88 + .24 * cell)
mix = light * (.55 + .60 * (1 - thread)) * .92 + cloth * .62
grille = mix[..., None] * np.array([1.0, .975, .94])

for g in (A, B):
    d = box(*(q * S for q in g), 9 * S)
    img = img * (1 - .45 * np.exp(-np.clip(d, 0, None) / (2.2 * S)) * (d > 0))[..., None]   # groove
    edge = np.clip(-d / S, 0, 30)
    top = np.clip((yy / S - g[1]) / 26, 0, 1)
    img = over(img, grille * ((.35 + .65 * np.clip(edge / 13, 0, 1) ** .6) * (.6 + .4 * top))[..., None], smooth(d))
    # brass beading: a round profile
    t = d / (1.9 * S); m = smooth(np.abs(d) - 1.9 * S)
    h = np.sqrt(np.clip(1 - t ** 2, 0, 1))
    img = over(img, np.array([214, 158, 74.]) * (.42 + .62 * h + .30 * np.exp(-((t + .25) / .28) ** 2))[..., None], m)

# --- corner protectors: black pressed steel, three petals and a screw
for side in (0, 1):
    X = xx / S if side == 0 else 640 - xx / S
    Y = yy / S
    a = np.hypot(X - 20, Y - 20)
    lobe = np.minimum(np.hypot(X - 6, Y - 40) - 19, np.hypot(X - 40, Y - 6) - 19)
    body = np.maximum(np.minimum(lobe, np.hypot(X - 15, Y - 15) - 25), -np.minimum(300, np.minimum(X, Y) + 2))
    m = np.clip(.5 - body * S / 2, 0, 1)
    bevel = np.clip(-body / 3.5, 0, 1)
    sheen = np.exp(-((X + Y - 30) / 13) ** 2)
    c = (20 + 16 * bevel + 58 * sheen * bevel + 26 * (1 - bevel) * (body > -3)) * np.clip(roll * 1.15 + .12, 0, 1)
    img = img * (1 - .5 * np.exp(-np.clip(body, 0, None) / 2.5) * (body > 0))[..., None]
    img = over(img, c[..., None] * np.array([1, .975, .94]), m)
    s = np.hypot(X - 17, Y - 17)
    sm = np.clip((4.6 - s) * S + .5, 0, 1)
    slot = np.clip((.8 - np.abs((X - Y) / 1.414)) * S + .5, 0, 1) * (s < 3.9)
    sc = (150 - 17 * s + 7 * ((17 - X) + (17 - Y))) * (1 - .78 * slot)
    img = over(img, sc[..., None] * np.array([1, .9, .68]), sm)
cab, alpha = np.clip(img, 0, 255), smooth(outer)

# --- the room
W, H = 1120 * S, 800 * S
y, x = np.mgrid[:H, :W] / S
r = np.hypot((x - 560) / (1120 * .66), (y - 368) / (800 * .60))
stops = np.array([[0x55, 0x50, 0x4a], [0x35, 0x31, 0x2d], [0x1c, 0x1a, 0x18], [0x13, 0x12, 0x11]], float)
bg = np.dstack([np.interp(r, [0, .4, .75, 1], stops[:, i]) for i in range(3)])
X0, Y0 = 240 * S, 152 * S
bg[Y0:Y0 + CH, X0:X0 + CW] = over(bg[Y0:Y0 + CH, X0:X0 + CW], cab, alpha)
t = (y - 560) / 210
bg = over(bg, [19, 17, 15], np.interp(t, [0, .4, .54, 1], [0, .9, 1, 1]) * (t >= 0))
bg[770 * S:] = [0x14, 0x12, 0x10]
bg += rng.normal(0, .6, bg.shape[:2])[..., None]
out = sys.argv[1] if len(sys.argv) > 1 else '.'
Image.fromarray(np.clip(bg, 0, 255).round().astype('uint8')).save(f'{out}/background.jpg', quality=93, subsampling=0)
Image.fromarray(np.dstack([cab, alpha * 255]).round().astype('uint8'), 'RGBA').save(f'{out}/cabinet.webp', quality=92)
