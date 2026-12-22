"""docs/controls_diagram.png: mapa de controles de FTLVita (español / inglés), dibujado a mano (sin arte del juego).

Uso:  python -I tools/make_controls.py
Los botones salen de docs/controls.md y src/platform/vita/platform_vita.cpp (stick izq. = cursor libre).
"""
import os
from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'controls_diagram.png')
TITLE, VERSION = 'FTL Vita', 'v0.9.2'
SCREEN = ('FTL', 'Faster Than Light', 'CONTROLES / CONTROLS  ·  motor FTL-PSP de Monk1mmmmm')
W, H = 2000, 1800
DX = 40  # la consola se dibuja 100 px a la derecha del origen original
BG, INK, SUB, LINE = (238, 242, 247), (24, 38, 58), (60, 72, 90), (70, 130, 170)
BODY, EDGE, DARK, SCR = (32, 42, 58), (90, 104, 124), (14, 20, 30), (36, 62, 92)
F = r'C:\Windows\Fonts\segoeui.ttf'; FB = r'C:\Windows\Fonts\segoeuib.ttf'; SYM = r'C:\Windows\Fonts\seguisym.ttf'
COL = {'tri': (90, 200, 170), 'sq': (220, 150, 210), 'ci': (235, 110, 110), 'x': (130, 170, 245)}


def font(size, bold=False):
    return ImageFont.truetype(FB if bold else F, size)


def sym(size):
    return ImageFont.truetype(SYM, size)


img = Image.new('RGB', (W, H), BG)
d = ImageDraw.Draw(img)

SYMSET = set('✕□△○▸')


def _runs(s):
    out, cur, curs = [], '', None
    for ch in s:
        k = ch in SYMSET
        if curs is None or k == curs:
            cur += ch
        else:
            out.append((cur, curs)); cur = ch
        curs = k
    if cur:
        out.append((cur, curs))
    return out


def _f(font_, is_sym):
    return sym(font_.size) if is_sym else font_


def tlen(s, font_):
    return sum(d.textlength(r, font=_f(font_, k)) for r, k in _runs(s))


def dtext(xy, s, font=None, fill=None, anchor='la'):
    """d.text que dibuja ✕ □ △ ○ con la fuente de simbolos (Segoe UI no los tiene)."""
    total = tlen(s, font)
    x, y = xy
    x0 = x if anchor[0] == 'l' else (x - total / 2 if anchor[0] == 'm' else x - total)
    for r, k in _runs(s):
        f = _f(font, k)
        d.text((x0, y), r, font=f, fill=fill, anchor='l' + anchor[1])
        x0 += d.textlength(r, font=f)

dtext((70, 55), TITLE, font=font(54, True), fill=INK)
dtext((70, 122), 'PS VITA  •  CONTROLES / CONTROLS', font=font(26), fill=SUB)
dtext((W - 70, 85), VERSION, font=font(28, True), fill=INK, anchor='rm')


def X(x):
    return x + DX


# consola
d.rounded_rectangle((X(380), 275, X(580), 320), radius=22, fill=EDGE)            # L
d.rounded_rectangle((X(1220), 275, X(1420), 320), radius=22, fill=EDGE)          # R
d.rounded_rectangle((X(330), 300, X(1470), 825), radius=190, fill=BODY, outline=EDGE, width=4)
d.rounded_rectangle((X(570), 345, X(1230), 755), radius=22, fill=DARK, outline=EDGE, width=3)
d.rounded_rectangle((X(590), 365, X(1210), 715), radius=12, fill=SCR)
dtext((X(900), 470), SCREEN[0], font=font(46, True), fill='white', anchor='mm')
dtext((X(900), 530), SCREEN[1], font=font(34), fill=(150, 200, 230), anchor='mm')
dtext((X(900), 605), SCREEN[2], font=font(19), fill=(210, 220, 230), anchor='mm')
dtext((X(900), 736), 'PS VITA', font=font(20), fill=(220, 225, 235), anchor='mm')
d.rounded_rectangle((X(427), 395, X(473), 525), radius=6, fill=DARK, outline=EDGE, width=2)
d.rounded_rectangle((X(385), 437, X(515), 483), radius=6, fill=DARK, outline=EDGE, width=2)
for cx in (450, 1350):
    d.ellipse((X(cx) - 46, 598, X(cx) + 46, 690), fill=DARK, outline=EDGE, width=3)
    d.ellipse((X(cx) - 30, 614, X(cx) + 30, 674), fill=BODY, outline=EDGE, width=2)
d.ellipse((X(430), 735, X(470), 775), outline=EDGE, width=2)
dtext((X(450), 755), 'PS', font=font(13), fill=(200, 205, 215), anchor='mm')
FACE = {'tri': (1350, 402, '△'), 'sq': (1285, 465, '□'), 'ci': (1415, 465, '○'), 'x': (1350, 528, '✕')}
for k, (x, y, s) in FACE.items():
    d.ellipse((X(x) - 29, y - 29, X(x) + 29, y + 29), fill=DARK, outline=EDGE, width=3)
    dtext((X(x), y + 1), s, font=sym(32), fill=COL[k], anchor='mm')
for x, t in ((1305, 'SELECT'), (1390, 'START')):
    d.rounded_rectangle((X(x) - 28, 735, X(x) + 28, 749), radius=7, fill=EDGE)
    dtext((X(x), 770), t, font=font(14), fill=(200, 205, 215), anchor='mm')


def label(x, y, head, sub, anchor='l', sy=None):
    """Texto de una accion. sy = clave de COL: simbolo delante del titulo."""
    fh = font(27, True)
    w = tlen(head, fh) + (40 if sy else 0)
    x0 = x if anchor == 'l' else x - w
    if sy:
        dtext((x0 + 14, y + 17), FACE[sy][2], font=sym(28), fill=COL[sy], anchor='mm')
        x0 += 40
    dtext((x0, y), head, font=fh, fill=INK)
    if sub:
        dtext((x if anchor == 'l' else x - tlen(sub, font(23)), y + 38), sub, font=font(23), fill=SUB)


def line(*pts):
    d.line(pts, fill=LINE, width=3)


# hombros
label(X(330), 213, 'L  ·  Tu nave / Your ship', None); line((X(480), 255), (X(480), 290))
label(X(1470), 213, 'R  ·  Nave enemiga y armas / Enemy ship & weapons', None, 'r'); line((X(1320), 255), (X(1320), 290))
# izquierda
label(55, 330, 'Cruceta / D-pad', 'Siguiente objetivo / Next target'); line((395, 395), (X(350), 395), (X(385), 455))
label(55, 560, 'Stick izq. / L-stick', 'Cursor libre / Free cursor'); line((60, 640), (X(350), 640), (X(404), 660))
# derecha
label(X(1500), 330, 'Energía+ / Power+', 'Sistema bajo cursor / System under cursor', sy='tri')
line((X(1379), 395), (X(1460), 360), (X(1490), 360))
label(X(1500), 450, 'Cancelar / Cancel', 'Deseleccionar / Deselect', sy='ci'); line((X(1444), 470), (X(1490), 480))
label(X(1500), 570, 'Elegir / Select', 'Mover tripulación / Move crew', sy='x')
line((X(1376), 545), (X(1460), 595), (X(1490), 595))
label(X(1120), 860, 'Energía- / Power-', None, 'r', sy='sq'); line((X(1256), 465), (X(1245), 465), (X(1245), 845), (X(1130), 845))
label(X(1745), 860, 'START  ·  Pausa / Pause', 'SELECT  ·  Menú de pausa / Pause menu', 'r'); line((X(1390), 785), (X(1390), 845), (X(1500), 845))
label(55, 860, 'Pantalla táctil / Touch screen', 'Tocar = cursor + ✕ (MODS ▸ Touch) / Tap = cursor + ✕')

# ---- capas ----
PW, PX0, PY0 = 450, 55, 1000
PANELS = [
    ('L  ·  Tripulación / Crew', [
        ('L + ✕ ○ □ △', 'Tripulante 1–4 / Crew 1–4'),
        ('L + ↑ → ↓ ←', 'Tripulante 5–8 / Crew 5–8'),
        ('L + START', 'Todos / All crew'),
        ('L (toque / tap)', 'Salas ↔ puertas / Rooms ↔ doors'),
        ('L + SELECT', 'Bloqueo cristal / Crystal lockdown'),
    ]),
    ('R  ·  Armas / Weapons', [
        ('R + ✕ ○ □ △', 'Arma 1–4 / Weapon 1–4'),
        ('(2 veces / twice)', 'Apagar arma / Power off'),
        ('R + ↑ → ↓', 'Dron 1–3 / Drone 1–3'),
        ('R + ←', 'Autofuego / Autofire'),
        ('R + START', 'Pantalla de nave / Ship screen'),
    ]),
    ('L + R  ·  Nave / Ship', [
        ('L + R + ✕', 'Mapa y salto / Star map & jump'),
        ('□  /  ○', 'Abrir / cerrar puertas / Open / close doors'),
        ('△', 'Puestos / Stations (mantener = guardar)'),
        ('↑  /  ↓', 'Cloak  /  Teletransporte / Teleporter'),
        ('←  /  →', 'Hacking  /  Control mental / Mind control'),
        ('START', 'Batería / Battery'),
    ]),
    ('SELECT  ·  Energía / Power', [
        ('SELECT + △ / ✕', 'Escudos + / − · Shields'),
        ('SELECT + □ / ○', 'Motores + / − · Engines'),
        ('SELECT + ↑ / ↓', 'Oxígeno + / − · Oxygen'),
        ('SELECT + → / ←', 'Enfermería + / − · Medbay'),
    ]),
]


def fit(text, size, maxw, bold=False):
    while size > 12 and tlen(text, font(size, bold)) > maxw:
        size -= 1
    return font(size, bold)


for i, (title, rows) in enumerate(PANELS):
    x0 = PX0 + i * (PW + 24)
    d.rounded_rectangle((x0, PY0, x0 + PW, PY0 + 525), radius=20, fill=(224, 233, 243), outline=(190, 205, 222), width=2)
    dtext((x0 + 22, PY0 + 16), title, font=fit(title, 28, PW - 44, True), fill=INK)
    y = PY0 + 74
    for keys, what in rows:
        kf = ImageFont.truetype(SYM, 21)
        kw = tlen(keys, kf)
        d.rounded_rectangle((x0 + 18, y, x0 + 30 + kw + 12, y + 34), radius=9, fill=(32, 42, 58))
        dtext((x0 + 24, y + 17), keys, font=kf, fill=(225, 232, 242), anchor='lm')
        dtext((x0 + 22, y + 40), what, font=fit(what, 20, PW - 44), fill=SUB)
        y += 72

d.rounded_rectangle((55, 1555, W - 55, 1775), radius=22, fill=(214, 228, 240))
dtext((W // 2, 1590), 'SELECT + START  ·  Menú MODS (fuente, táctil, vista) / MODS menu (font, touch, display)',
       font=font(26, True), fill=INK, anchor='mm')
dtext((W // 2, 1638), 'Mapa estelar: ✕ saltar · △ siguiente sector · □ tienda / socorro · ○ cerrar     Star map: ✕ jump · △ next sector · □ store / distress · ○ close',
       font=fit('Mapa estelar: ✕ saltar · △ siguiente sector · □ tienda / socorro · ○ cerrar     Star map: ✕ jump · △ next sector · □ store / distress · ○ close', 21, W - 160),
       fill=SUB, anchor='mm')
dtext((W // 2, 1683), 'Eventos y tienda: ↑ ↓ elegir, ✕ confirmar, ○ salir     Events and store: ↑ ↓ choose, ✕ confirm, ○ leave',
       font=font(21), fill=SUB, anchor='mm')
dtext((W // 2, 1735), 'Lista completa / Full list: docs/controls.md', font=font(20), fill=SUB, anchor='mm')
img.save(OUT, optimize=True)
print('->', os.path.normpath(OUT))
