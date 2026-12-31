#!/usr/bin/env python3
"""Generate colorful themed pages for the ChromaLarp NSIS installer."""
import math
import os
import random
import sys
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H = 1200, 620
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), 'assets')
os.makedirs(OUT, exist_ok=True)

FONT_DIR = os.environ.get('CHROMALARP_FONT_DIR', '/home/sigmo/Projects/chromalarp-win-deps/fonts')
LOGO_PATH = os.environ.get('CHROMALARP_LOGO', os.path.join(os.path.dirname(__file__), '..', 'org.chromalarp.ChromaLarp.png'))
F_TITLE = os.path.join(FONT_DIR, 'RussoOne-Regular.ttf')
F_PIXEL = os.path.join(FONT_DIR, 'PressStart2P-Regular.ttf')
F_BODY = '/usr/share/fonts/TTF/DejaVuSans-Bold.ttf'
F_COMIC = '/usr/share/fonts/TTF/Comicbd.TTF'

def font(path, size):
    return ImageFont.truetype(path, size)

def fit_font(d, s, path, size, max_width, min_size=8):
    for sz in range(size, min_size - 1, -1):
        f = font(path, sz)
        if d.textlength(s, font=f) <= max_width:
            return f
    return font(path, min_size)

def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))

def gradient_bg(c1, c2, c3=None):
    im = Image.new('RGB', (W, H), c1)
    px = im.load()
    for y in range(H):
        for x in range(W):
            t = (x / W * 0.45 + y / H * 0.55)
            if c3 is None or t < 0.5:
                col = lerp(c1, c2, min(1, t * 2))
            else:
                col = lerp(c2, c3, (t - 0.5) * 2)
            px[x, y] = col
    return im

def overlay_glow(im, draw_fn, blur=28, alpha=180):
    layer = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    draw_fn(d)
    layer = layer.filter(ImageFilter.GaussianBlur(blur))
    if alpha < 255:
        r, g, b, a = layer.split()
        a = a.point(lambda p: int(p * alpha / 255))
        layer = Image.merge('RGBA', (r, g, b, a))
    im.alpha_composite(layer) if im.mode == 'RGBA' else im.paste(layer, (0, 0), layer)

def glow_circle(im, cx, cy, r, color, blur=30, alpha=140):
    overlay_glow(im, lambda d: d.ellipse([cx-r, cy-r, cx+r, cy+r], fill=color), blur, alpha)

def gear(d, cx, cy, r, teeth, color, rot=0.0, hole=None, outline=None):
    pts = []
    inner = r * 0.76
    step = 2 * math.pi / teeth
    for i in range(teeth):
        a = rot + i * step
        for da, rr in [(-step*0.28, inner), (-step*0.19, r), (step*0.19, r), (step*0.28, inner)]:
            pts.append((cx + math.cos(a + da) * rr, cy + math.sin(a + da) * rr))
    d.polygon(pts, fill=color, outline=outline)
    d.ellipse([cx-r*0.5, cy-r*0.5, cx+r*0.5, cy+r*0.5], fill=outline or color)
    d.ellipse([cx-r*0.35, cy-r*0.35, cx+r*0.35, cy+r*0.35], fill=hole or (20, 16, 20))
    for i in range(teeth):
        a = rot + i * step
        d.ellipse([cx + math.cos(a) * inner * 0.75 - 3, cy + math.sin(a) * inner * 0.75 - 3,
                   cx + math.cos(a) * inner * 0.75 + 3, cy + math.sin(a) * inner * 0.75 + 3], fill=(255, 230, 160))

def pipe(d, pts, width, base, hi, flange):
    d.line(pts, fill=(15, 10, 12), width=width+8, joint='curve')
    d.line(pts, fill=base, width=width, joint='curve')
    d.line(pts, fill=hi, width=max(3, width//4), joint='curve')
    for x, y in pts:
        d.ellipse([x-width*0.65, y-width*0.65, x+width*0.65, y+width*0.65], fill=flange, outline=(30, 18, 12), width=3)
        d.ellipse([x-width*0.28, y-width*0.28, x+width*0.28, y+width*0.28], fill=(30, 20, 18))

def pixel_art(d, grid, x, y, s, pal):
    for j, row in enumerate(grid):
        for i, ch in enumerate(row):
            if ch != '.':
                d.rectangle([x+i*s, y+j*s, x+(i+1)*s-1, y+(j+1)*s-1], fill=pal[ch])

CREEPER = [
    '........',
    '.XX..XX.',
    '.XX..XX.',
    '...XX...',
    '..XXXX..',
    '..X..X..',
    '..XXXX..',
    '........',
]
HEART = [
    '.XX.XX.',
    'XXXXXXX',
    'XXXXXXX',
    '.XXXXX.',
    '..XXX..',
    '...X...',
]
DIAMOND = [
    '..XXXX..',
    '.XWWWWX.',
    'XWWCCWWX',
    'XWCCCCWX',
    '.XCCCCX.',
    '..XCCX..',
    '...XX...',
]
SWORD = [
    '......XX',
    '.....XXX',
    '....XXX.',
    '...XXX..',
    '..XXX...',
    '.GXX....',
    'GGG.....',
    'G.G.....',
]
PICKAXE = [
    '..XXXXXX',
    '.XWWWWWX',
    'XWWXXWWX',
    '..X..X..',
    '.....X..',
    '......X.',
    '.......X',
    '........',
]
def paste_logo(im, cx, cy, size, border=10, rotate=0):
    logo = Image.open(LOGO_PATH).convert('RGBA')
    logo.thumbnail((size, size), Image.LANCZOS)
    if rotate:
        logo = logo.rotate(rotate, expand=True, resample=Image.BICUBIC)
    # glow backing
    glow_circle(im, cx, cy, size*0.58, (255, 90, 200, 180), 40, 170)
    x = cx - logo.width // 2
    y = cy - logo.height // 2
    im.alpha_composite(logo, (x, y)) if im.mode == 'RGBA' else im.paste(logo, (x, y), logo)

def text(d, xy, s, f, fill, stroke=0, stroke_fill=(0, 0, 0), anchor='la', shadow=None):
    if shadow:
        d.text((xy[0]+shadow[0], xy[1]+shadow[1]), s, font=f, fill=shadow[2], stroke_width=stroke, stroke_fill=shadow[2], anchor=anchor)
    d.text(xy, s, font=f, fill=fill, stroke_width=stroke, stroke_fill=stroke_fill, anchor=anchor)

def sparkles(d, n=55, seed=1, colors=None):
    rnd = random.Random(seed)
    colors = colors or [(255, 255, 255), (255, 220, 80), (120, 240, 255), (255, 100, 220)]
    for _ in range(n):
        x, y = rnd.randrange(8, W-8), rnd.randrange(8, H-8)
        c = rnd.choice(colors)
        r = rnd.choice([2, 3, 4, 6])
        d.line([(x-r, y), (x+r, y)], fill=c, width=2)
        d.line([(x, y-r), (x, y+r)], fill=c, width=2)

def hazard_band(d, x0, y0, x1, y1, stripe=44):
    d.rectangle([x0, y0, x1, y1], fill=(24, 20, 18))
    for x in range(x0 - (y1-y0), x1 + stripe, stripe):
        d.polygon([(x, y1), (x + stripe//2, y1), (x + stripe//2 + (y1-y0), y0), (x + (y1-y0), y0)], fill=(255, 208, 0))

def cat_ears(d, cx, top, spread, h, fill, inner, outline=(25, 15, 30)):
    for s in (-1, 1):
        bx = cx + s * spread
        d.polygon([(bx - 58, top + h), (bx + s * 25, top), (bx + 58, top + h)], fill=fill, outline=outline)
        d.polygon([(bx - 26, top + h - 10), (bx + s * 16, top + 24), (bx + 30, top + h - 10)], fill=inner)

def thigh_sock(d, x, y, w, h, base, stripes):
    # stylized thigh-high / programming sock, vertical-ish
    d.rounded_rectangle([x, y, x+w, y+h], radius=w//2, fill=base, outline=(25, 15, 30), width=4)
    body_bottom = y + h - w // 2
    band_h = max(1, (body_bottom - y) // len(stripes))
    for i, c in enumerate(stripes):
        yy = y + int(i * band_h)
        if yy >= body_bottom:
            break
        d.rectangle([x+5, yy, x+w-5, min(body_bottom, yy+band_h-2)], fill=c)
    d.ellipse([x+w*0.06, y+h-w*0.55, x+w*0.94, y+h+2], fill=base, outline=(25, 15, 30), width=4)
    d.ellipse([x+w*0.16, y+h-w*0.42, x+w*0.84, y+h-2], fill=(255, 170, 220))

def speech(d, x, y, x2, y2, text_str, f, fill, bg, outline=(20, 10, 25)):
    d.rounded_rectangle([x, y, x2, y2], radius=22, fill=bg, outline=outline, width=5)
    d.polygon([(x+50, y2-2), (x+34, y2+26), (x+94, y2-2)], fill=bg, outline=outline)
    d.line([(x+52, y2), (x+88, y2)], fill=bg, width=6)
    f = fit_font(d, text_str, F_BODY, min(getattr(f, 'size', 20), 24), (x2 - x) - 40)
    text(d, ((x+x2)//2, (y+y2)//2), text_str, f, fill, anchor='mm')

def steam(d, circles, color=(225, 240, 255)):
    for cx, cy, r in circles:
        d.ellipse([cx-r, cy-r, cx+r, cy+r], fill=color + (85,) if len(color) == 3 else color)
        d.ellipse([cx-r*0.55, cy-r*0.55, cx+r*0.55, cy+r*0.55], fill=(255, 255, 255, 95))

def finish(im, name, fmt='PNG'):
    path = os.path.join(OUT, name + '.' + fmt.lower())
    im.convert('RGB').save(path, fmt)
    print('wrote', path)

# ---------------------------------------------------------------- Page 1: intro
def page1():
    im = gradient_bg((38, 20, 12), (128, 62, 18), (36, 12, 46)).convert('RGBA')
    d = ImageDraw.Draw(im)
    # steam & glow
    glow_circle(im, 900, 260, 210, (255, 170, 40, 180), 70, 150)
    glow_circle(im, 200, 480, 190, (255, 60, 190, 160), 70, 140)
    # gears
    gear(d, 1090, 510, 150, 12, (196, 128, 38), 0.3, hole=(44, 22, 12))
    gear(d, 950, 550, 95, 10, (232, 178, 68), 0.9, hole=(44, 22, 12))
    gear(d, 105, 125, 115, 11, (188, 118, 42), 0.2, hole=(36, 18, 20))
    gear(d, 235, 205, 68, 9, (240, 188, 80), 0.7, hole=(36, 18, 20))
    # pipes
    pipe(d, [(0, 468), (145, 468), (145, 350), (250, 350)], 38, (170, 98, 48), (255, 206, 120), (208, 142, 58))
    pipe(d, [(1200, 120), (1035, 120), (1035, 210), (930, 210)], 32, (155, 92, 46), (250, 200, 115), (210, 140, 58))
    # Minecraft pixel ground
    s = 34
    for i in range(W // s + 1):
        col = (86, 168, 54) if i % 3 else (68, 140, 44)
        d.rectangle([i*s, H-72, (i+1)*s, H-40], fill=col)
        d.rectangle([i*s, H-40, (i+1)*s, H], fill=(118, 74, 40) if i % 2 else (94, 56, 30))
        d.rectangle([i*s+s//2, H-58, i*s+s//2+8, H-48], fill=(28, 92, 24))
    # pink/cyan femboy stripes in sky
    for i, c in enumerate([(255, 110, 200), (255, 255, 255), (90, 220, 255), (255, 110, 200), (255, 255, 255), (90, 220, 255)]):
        d.polygon([(0, 30+i*8), (410, 0+i*5), (410, 5+i*5), (0, 36+i*8)], fill=c + (160,))
    # pixel goodies
    pixel_art(d, CREEPER, 835, 400, 19, {'X': (56, 180, 66)})
    pixel_art(d, HEART, 674, 96, 15, {'X': (255, 55, 130)})
    pixel_art(d, DIAMOND, 1060, 160, 15, {'X': (35, 210, 255), 'W': (210, 255, 255), 'C': (30, 160, 225)})
    pixel_art(d, PICKAXE, 700, 410, 18, {'X': (235, 190, 90), 'W': (255, 240, 200)})
    # cat ears behind logo
    cat_ears(d, 315, 165, 105, 100, (255, 150, 215), (255, 230, 245), (40, 22, 46))
    paste_logo(im, 315, 305, 235, rotate=0)
    # thigh-high sock mascot
    thigh_sock(d, 565, 355, 96, 205, (250, 246, 255), [(255, 110, 200), (255, 255, 255), (95, 220, 255), (255, 110, 200)])
    thigh_sock(d, 655, 385, 88, 175, (250, 246, 255), [(95, 220, 255), (255, 255, 255), (255, 110, 200)])
    # steam behind text
    steam(d, [(500, 70, 40), (555, 52, 30), (455, 42, 26), (1110, 60, 45), (1160, 40, 26)])
    # title
    text(d, (36, 40), 'ChromaLarp', font(F_TITLE, 99), (255, 238, 190), 6, (34, 14, 8), shadow=(5, 6, (18, 8, 8)))
    text(d, (40, 148), 'ПАРОВОЙ  ФЕМБОЙ-КОТЁЛ  MINECRAFT', font(F_BODY, 24), (125, 242, 255), 3, (14, 8, 26))
    text(d, (40, 186), 'WELCOME 2  CHAOS  •  STEAM  •  NYA~', font(F_PIXEL, 15), (255, 120, 214), 2, (24, 10, 30))
    speech(d, 690, 20, 1180, 112, 'Он не просто ставится — он ПЫХТИТ!', font(F_COMIC, 20), (36, 16, 30), (255, 232, 120), (40, 18, 30))
    text(d, (600, 584), '>>> ЖМИ «ДАЛЕЕ» — КОТЁЛ УЖЕ ШИПИТ >>>', fit_font(d, '>>> ЖМИ «ДАЛЕЕ» — КОТЁЛ УЖЕ ШИПИТ >>>', F_BODY, 20, W - 80), (255, 245, 170), 3, (22, 10, 10), anchor='mm')
    sparkles(d, 70, 11)
    finish(im, 'page1')

# ---------------------------------------------------------------- Page 2: warning / agree
def page2():
    im = gradient_bg((22, 10, 28), (58, 16, 66), (26, 10, 18)).convert('RGBA')
    d = ImageDraw.Draw(im)
    hazard_band(d, 0, 0, W, 58)
    hazard_band(d, 0, 248, W, 280)
    # glitch title
    random.seed(4)
    for i in range(7):
        dx = random.randint(-8, 8)
        dy = random.randint(-3, 3)
        text(d, (34+dx, 78+dy), 'ВНИМАНИЕ:  ЭТО  ХУЙНЯ', font(F_TITLE, 72),
             random.choice([(255, 40, 170), (80, 240, 255), (255, 235, 60)]), 5, (20, 8, 24))
    text(d, (38, 72), 'ВНИМАНИЕ:  ЭТО  ХУЙНЯ', font(F_TITLE, 72), (255, 245, 220), 4, (20, 8, 24))
    text(d, (44, 162), 'РОФЛЯНДНАЯ  СБОРКА  ДЛЯ  СИГМО  И  ДОБРИДЕНА', font(F_BODY, 28), (255, 230, 80), 3, (24, 8, 20))
    text(d, (44, 200), 'не воспринимай серьёзно • внутри котёл, соксы и редстоун', font(F_BODY, 19), (190, 245, 255), 2, (16, 8, 24))
    # left warning sign / creeper with cat ears
    d.polygon([(70, 330), (330, 330), (200, 490)], fill=(255, 214, 30), outline=(24, 12, 16))
    d.polygon([(84, 338), (316, 338), (200, 472)], fill=(252, 232, 80))
    cat_ears(d, 200, 300, 62, 65, (70, 190, 84), (255, 160, 210), (24, 12, 16))
    pixel_art(d, CREEPER, 146, 360, 14, {'X': (34, 126, 44)})
    text(d, (200, 356), '!', font(F_TITLE, 48), (255, 40, 40), 4, (24, 8, 8), anchor='mm')
    # right: femboy sock + gear + logo
    gear(d, 1080, 470, 115, 12, (200, 132, 46), 0.4, hole=(30, 14, 22))
    gear(d, 930, 520, 74, 9, (240, 188, 82), 0.9, hole=(30, 14, 22))
    thigh_sock(d, 860, 315, 108, 170, (250, 246, 255), [(255, 90, 190), (255, 255, 255), (80, 220, 255), (255, 90, 190)])
    paste_logo(im, 700, 410, 155)
    speech(d, 550, 306, 840, 380, 'ОНО ТОЧНО ХУЙНЯ?', font(F_COMIC, 19), (36, 14, 28), (255, 238, 130), (24, 10, 22))
    # bottom panel for checkbox
    d.rectangle([0, 500, W, H], fill=(18, 12, 26))
    d.rectangle([0, 500, W, 506], fill=(255, 80, 200))
    d.rectangle([0, H-6, W, H], fill=(80, 230, 255))
    sparkles(d, 50, 44, [(255, 80, 180), (255, 230, 70), (80, 230, 255)])
    finish(im, 'page2')

# ---------------------------------------------------------------- Page 3: install dir
def page3():
    im = gradient_bg((10, 28, 46), (18, 60, 38), (10, 16, 30)).convert('RGBA')
    d = ImageDraw.Draw(im)
    # Minecraft cave sky / block terrain
    glow_circle(im, 900, 165, 170, (90, 230, 255, 160), 70, 140)
    s = 38
    # top grass layer / dirt / stone
    for i in range(W//s + 2):
        x = i*s
        gy = 125 + int(18*math.sin(i*0.55)) + (i % 3)*7
        d.rectangle([x, gy, x+s, gy+26], fill=(86, 174, 58) if i % 2 else (70, 148, 48))
        d.rectangle([x, gy+26, x+s, gy+130+ (i%4)*18], fill=(122, 78, 44) if i % 2 else (94, 58, 32))
        if i % 2 == 0:
            d.rectangle([x+s//3, gy+34, x+s//3+9, gy+50], fill=(72, 44, 24))
        else:
            d.rectangle([x+s//2, gy+74, x+s//2+12, gy+88], fill=(158, 108, 62))
    # emerald / diamond blocks floating
    pixel_art(d, DIAMOND, 770, 38, 15, {'X': (40, 225, 255), 'W': (220, 255, 255), 'C': (26, 160, 225)})
    pixel_art(d, HEART, 1000, 64, 13, {'X': (255, 60, 140)})
    # chest / house at right
    d.rectangle([930, 260, 1120, 360], fill=(150, 96, 48), outline=(35, 20, 12), width=5)
    d.rectangle([930, 295, 1120, 308], fill=(255, 210, 90))
    d.rectangle([1012, 310, 1038, 336], fill=(240, 235, 220), outline=(35, 20, 12), width=3)
    d.polygon([(910, 260), (1025, 165), (1140, 260)], fill=(190, 56, 44), outline=(35, 20, 12))
    # steampunk pipe coiled around
    pipe(d, [(0, 330), (165, 330), (165, 245), (360, 245), (360, 385), (620, 385)], 34, (172, 102, 50), (255, 206, 126), (214, 144, 62))
    pipe(d, [(1200, 405), (1040, 405), (1040, 470), (900, 470)], 32, (160, 94, 46), (252, 202, 118), (210, 140, 58))
    # cute cat peeking
    cat_ears(d, 410, 118, 68, 76, (255, 148, 214), (255, 232, 246), (30, 14, 30))
    d.ellipse([330, 150, 490, 320], fill=(255, 166, 222), outline=(30, 14, 30), width=5)
    d.ellipse([368, 205, 410, 250], fill=(32, 20, 40)); d.ellipse([426, 205, 468, 250], fill=(32, 20, 40))
    d.ellipse([380, 220, 394, 234], fill=(255,255,255)); d.ellipse([438, 220, 452, 234], fill=(255,255,255))
    d.polygon([(410, 252), (398, 268), (422, 268)], fill=(255, 90, 160))
    d.arc([386, 250, 434, 292], 20, 160, fill=(40, 20, 40), width=4)
    for sgn in (-1, 1):
        for off in (-8, 8):
            d.line([(332 if sgn < 0 else 488, 256+off), (282 if sgn < 0 else 538, 242+off)], fill=(255, 255, 255), width=3)
    # title baked
    text(d, (50, 26), 'КУДА СТАВИТЬ СУНДУК?', font(F_TITLE, 60), (255, 246, 190), 5, (18, 20, 16), shadow=(5, 5, (4, 10, 8)))
    text(d, (54, 96), 'Выбери папку для ChromaLarp — кот проследит, чтобы не в системный32', fit_font(d, 'Выбери папку для ChromaLarp — кот проследит, чтобы не в системный32', F_BODY, 22, W - 100), (140, 242, 255), 3, (8, 18, 26))
    # bottom panel for controls
    d.rectangle([0, 430, W, H], fill=(12, 24, 22))
    d.rectangle([0, 430, W, 436], fill=(120, 240, 130))
    d.rectangle([0, H-5, W, H], fill=(80, 220, 255))
    text(d, (36, 442), 'ПАПКА УСТАНОВКИ:', font(F_BODY, 20), (255, 235, 150), 2, (10, 20, 16))
    sparkles(d, 45, 77, [(140, 255, 160), (120, 235, 255), (255, 240, 140)])
    finish(im, 'page3')

# ---------------------------------------------------------------- Page 4: options / femboy neon
def page4():
    im = gradient_bg((26, 8, 48), (90, 20, 120), (10, 24, 66)).convert('RGBA')
    d = ImageDraw.Draw(im)
    glow_circle(im, 1000, 120, 190, (255, 80, 220, 180), 60, 150)
    glow_circle(im, 880, 430, 210, (70, 230, 255, 170), 70, 150)
    # trans / femboy flag stripes diagonal
    colors = [(110, 220, 255), (255, 150, 220), (255, 255, 255), (255, 150, 220), (110, 220, 255)]
    for i, c in enumerate(colors):
        d.polygon([(0, 350+i*22), (1200, 170+i*22), (1200, 188+i*22), (0, 368+i*22)], fill=c + (120,))
    # cat ears silhouette on right
    cat_ears(d, 985, 108, 126, 122, (255, 110, 210), (110, 235, 255), (34, 12, 42))
    d.ellipse([820, 150, 1148, 418], fill=(255, 130, 220), outline=(28, 10, 36), width=6)
    d.ellipse([880, 235, 950, 325], fill=(24, 12, 34)); d.ellipse([1018, 235, 1088, 325], fill=(24, 12, 34))
    d.ellipse([902, 260, 930, 293], fill=(255, 255, 255)); d.ellipse([1040, 260, 1068, 293], fill=(255, 255, 255))
    d.ellipse([960, 327, 1000, 359], fill=(255, 80, 160))
    d.arc([900, 335, 1060, 405], 20, 160, fill=(40, 16, 48), width=6)
    for sgn in (-1, 1):
        for off in (-14, 14):
            d.line([(824 if sgn < 0 else 1140, 360+off), (745 if sgn < 0 else 1220, 335+off)], fill=(255, 255, 255), width=4)
    # socks pair
    thigh_sock(d, 600, 245, 92, 165, (250, 246, 255), [(255, 90, 190), (255, 255, 255), (90, 230, 255), (255, 90, 190)])
    thigh_sock(d, 700, 265, 86, 145, (250, 246, 255), [(90, 230, 255), (255, 255, 255), (255, 90, 190)])
    # pixel heart / creeper / gears
    pixel_art(d, HEART, 110, 296, 15, {'X': (255, 60, 150)})
    pixel_art(d, CREEPER, 360, 300, 14, {'X': (92, 220, 110)})
    gear(d, 1180, 380, 95, 11, (255, 110, 210), 0.2, hole=(40, 12, 46))
    gear(d, 1100, 425, 58, 8, (90, 230, 255), 0.8, hole=(20, 16, 40))
    # title
    text(d, (50, 26), 'СОКСЫ & ПРИКОЛЫ', font(F_TITLE, 72), (255, 240, 255), 5, (32, 8, 46), shadow=(5, 6, (12, 4, 24)))
    text(d, (54, 112), 'FEMMBOY  MODE:  ON   •   выбери, что поставить вместе с котлом', font(F_BODY, 22), (120, 242, 255), 3, (16, 8, 40))
    text(d, (54, 152), 'NYA~  :3', font(F_PIXEL, 18), (255, 120, 220), 2, (28, 8, 40))
    speech(d, 40, 185, 500, 265, 'ВЫБЕРИ СВОИ ПРИКОЛЫ, ФЕМБОЙ!', font(F_COMIC, 17), (34, 12, 40), (255, 238, 130), (32, 10, 44))
    # bottom panel controls
    d.rectangle([0, 420, W, H], fill=(14, 10, 34))
    d.rectangle([0, 420, W, 426], fill=(255, 100, 220))
    d.rectangle([0, H-5, W, H], fill=(80, 230, 255))
    sparkles(d, 55, 99, [(255, 100, 220), (90, 230, 255), (255, 255, 255)])
    finish(im, 'page4')

# ---------------------------------------------------------------- Page 5: install progress
def page5():
    im = gradient_bg((18, 12, 8), (70, 34, 14), (12, 26, 44)).convert('RGBA')
    d = ImageDraw.Draw(im)
    glow_circle(im, 930, 230, 220, (255, 150, 40, 190), 70, 150)
    glow_circle(im, 210, 470, 190, (60, 230, 255, 160), 70, 140)
    # factory gears/pipes/steam
    gear(d, 1045, 260, 170, 14, (205, 132, 42), 0.2, hole=(40, 20, 12))
    gear(d, 900, 370, 100, 10, (244, 190, 80), 0.8, hole=(40, 20, 12))
    gear(d, 120, 120, 95, 10, (198, 126, 44), 0.5, hole=(30, 16, 20))
    pipe(d, [(0, 190), (250, 190), (250, 320), (520, 320)], 44, (166, 96, 46), (255, 206, 120), (214, 144, 60))
    pipe(d, [(1200, 460), (990, 460), (990, 360), (850, 360)], 34, (154, 90, 44), (250, 202, 118), (208, 140, 58))
    # mine block conveyor
    s = 40
    for i in range(15):
        x = 590 + i*40
        d.rectangle([x, 270 + (i%2)*6, x+40, 310 + (i%2)*6], fill=(84, 170, 58) if i % 2 else (118, 76, 42), outline=(30, 20, 14))
    pixel_art(d, DIAMOND, 680, 110, 16, {'X': (40, 225, 255), 'W': (220, 255, 255), 'C': (26, 160, 225)})
    pixel_art(d, HEART, 830, 132, 14, {'X': (255, 60, 140)})
    # little femboy mascot / logo
    paste_logo(im, 170, 360, 155)
    cat_ears(d, 170, 246, 74, 72, (255, 150, 215), (255, 235, 250), (36, 16, 34))
    steam(d, [(490, 250, 42), (550, 235, 28), (430, 230, 24), (1150, 90, 44), (1185, 70, 26)])
    text(d, (36, 26), 'КОТЁЛ  ЗАПУЩЕН:  СТАВИМ  ПРИКОЛЫ', font(F_TITLE, 47), (255, 244, 190), 5, (24, 10, 8), shadow=(5, 5, (12, 6, 4)))
    text(d, (40, 108), 'PSSSHHHHH...  пар, редстоун, соксы и Qt-библиотеки летят в папку', fit_font(d, 'PSSSHHHHH...  пар, редстоун, соксы и Qt-библиотеки летят в папку', F_BODY, 22, W - 90), (140, 242, 255), 3, (10, 18, 28))
    text(d, (40, 152), 'НЕ ВЫКЛЮЧАЙ, ОН ПОЧТИ ДОКИПЕЛ!', fit_font(d, 'НЕ ВЫКЛЮЧАЙ, ОН ПОЧТИ ДОКИПЕЛ!', F_COMIC, 24, W - 100), (255, 232, 120), 3, (22, 10, 10))
    # bottom progress panel
    d.rectangle([0, 430, W, H], fill=(14, 12, 22))
    d.rectangle([0, 430, W, 436], fill=(255, 160, 40))
    d.rectangle([0, H-5, W, H], fill=(255, 90, 200))
    sparkles(d, 55, 123, [(255, 190, 80), (255, 110, 220), (90, 230, 255)])
    finish(im, 'page5')

# ---------------------------------------------------------------- Page 6: finish
def page6():
    im = gradient_bg((20, 10, 42), (76, 22, 96), (12, 38, 66)).convert('RGBA')
    d = ImageDraw.Draw(im)
    glow_circle(im, 600, 280, 260, (255, 170, 60, 190), 60, 160)
    glow_circle(im, 160, 130, 150, (255, 80, 210, 170), 60, 140)
    glow_circle(im, 1040, 150, 160, (70, 230, 255, 170), 60, 140)
    # rainbow rays
    cols = [(255, 60, 120), (255, 150, 40), (255, 235, 70), (90, 230, 120), (70, 210, 255), (130, 110, 255), (230, 100, 255)]
    for i, c in enumerate(cols):
        ang = -0.9 + i*0.26
        p1 = (600 + math.cos(ang-0.1)*100, 250 + math.sin(ang-0.1)*80)
        p2 = (600 + math.cos(ang-0.1)*1300, 250 + math.sin(ang-0.1)*1300)
        p3 = (600 + math.cos(ang+0.08)*1300, 250 + math.sin(ang+0.08)*1300)
        p4 = (600 + math.cos(ang+0.08)*100, 250 + math.sin(ang+0.08)*80)
        d.polygon([p1, p2, p3, p4], fill=c + (95,))
    paste_logo(im, 600, 245, 205)
    cat_ears(d, 600, 115, 104, 100, (255, 150, 215), (255, 236, 250), (36, 14, 44))
    gear(d, 120, 470, 118, 12, (205, 132, 42), 0.3, hole=(34, 16, 20))
    gear(d, 1085, 465, 126, 13, (240, 188, 80), 0.7, hole=(34, 16, 20))
    thigh_sock(d, 875, 300, 88, 180, (250, 246, 255), [(255, 90, 190), (255, 255, 255), (90, 230, 255), (255, 90, 190)])
    pixel_art(d, HEART, 470, 365, 14, {'X': (255, 60, 150)})
    pixel_art(d, CREEPER, 250, 150, 13, {'X': (86, 220, 110)})
    pixel_art(d, DIAMOND, 1040, 55, 12, {'X': (40, 225, 255), 'W': (220, 255, 255), 'C': (26, 160, 225)})
    text(d, (600, 30), 'ГОТОВО!  КОТЁЛ  ПОСТАВЛЕН', font(F_TITLE, 58), (255, 244, 190), 5, (30, 10, 40), anchor='ma', shadow=(5, 6, (12, 6, 22)))
    text(d, (600, 98), 'ПРИЯТНОЙ  ИГРЫ,  ФЕМБОЙ  :3', font(F_BODY, 25), (130, 242, 255), 3, (16, 8, 40), anchor='ma')
    speech(d, 50, 300, 440, 375, 'СПАСИБО, ЧТО ВЫБРАЛ CHROMALARP!', font(F_COMIC, 16), (36, 16, 30), (255, 232, 120), (34, 14, 40))
    speech(d, 760, 210, 1160, 285, 'НЕ ЗАБУДЬ ПОХВАЛИТЬСЯ ДРУГУ!', font(F_COMIC, 17), (36, 16, 30), (255, 232, 120), (34, 14, 40))
    # bottom panel checkbox
    d.rectangle([0, 500, W, H], fill=(14, 10, 32))
    d.rectangle([0, 500, W, 506], fill=(255, 100, 220))
    d.rectangle([0, H-5, W, H], fill=(80, 230, 255))
    sparkles(d, 75, 149, [(255, 100, 220), (90, 230, 255), (255, 240, 140), (255, 255, 255)])
    finish(im, 'page6')

# ---------------------------------------------------------------- Uninstall confirm
def page7():
    im = gradient_bg((24, 12, 10), (72, 24, 18), (18, 12, 30)).convert('RGBA')
    d = ImageDraw.Draw(im)
    glow_circle(im, 890, 240, 210, (255, 90, 50, 180), 70, 150)
    glow_circle(im, 190, 460, 180, (80, 220, 255, 150), 70, 130)
    gear(d, 960, 270, 155, 13, (170, 98, 42), 0.4, hole=(36, 16, 16))
    gear(d, 1090, 430, 92, 10, (230, 172, 70), 0.8, hole=(36, 16, 16))
    pipe(d, [(0, 390), (220, 390), (220, 265), (430, 265)], 38, (150, 88, 44), (246, 196, 112), (204, 134, 58))
    paste_logo(im, 890, 245, 165, rotate=-6)
    cat_ears(d, 890, 135, 76, 76, (190, 160, 200), (255, 180, 220), (30, 14, 24))
    # sad creeper
    pixel_art(d, CREEPER, 560, 276, 15, {'X': (86, 170, 90)})
    pixel_art(d, HEART, 690, 170, 14, {'X': (150, 70, 90)})
    speech(d, 60, 36, 520, 124, 'ТОЧНО ВЫКЛЮЧАЕМ ПАРОВОЙ КОТЁЛ?', font(F_COMIC, 19), (38, 16, 16), (255, 222, 130), (30, 14, 14))
    text(d, (44, 150), 'УДАЛЕНИЕ CHROMALARP', font(F_TITLE, 56), (255, 240, 200), 5, (24, 10, 10), shadow=(5, 5, (10, 4, 4)))
    text(d, (48, 222), 'Кот загрустит, соксы развяжутся, редстоун погаснет...', fit_font(d, 'Кот загрустит, соксы развяжутся, редстоун погаснет...', F_BODY, 21, W - 100), (255, 190, 160), 3, (22, 8, 8))
    speech(d, 760, 36, 1160, 116, 'НУ ТЫ И ЖЕСТОКИЙ...', font(F_COMIC, 19), (38, 16, 16), (255, 222, 130), (30, 14, 14))
    # bottom panel
    d.rectangle([0, 410, W, H], fill=(20, 12, 18))
    d.rectangle([0, 410, W, 416], fill=(255, 90, 60))
    d.rectangle([0, H-5, W, H], fill=(255, 200, 70))
    sparkles(d, 45, 211, [(255, 140, 80), (120, 230, 255), (255, 220, 130)])
    finish(im, 'uninstall')

if __name__ == '__main__':
    page1(); page2(); page3(); page4(); page5(); page6(); page7()
