"""docs/controls.png: cartel de controles (español / inglés) sobre la ilustracion docs/controls_base.png.

Uso:  python -I tools/make_controls_art.py
La ilustracion (consola, fondo, nave) la aporto el usuario; aqui solo se rehacen los paneles de texto encima.
Los botones salen de docs/controls.md. Sin arte de los datos del juego.
"""
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
BASE = os.path.join(HERE, '..', 'docs', 'controls_base.png')
OUT = os.path.join(HERE, '..', 'docs', 'controls.png')
F = r'C:\Windows\Fonts\segoeui.ttf'; FB = r'C:\Windows\Fonts\segoeuib.ttf'; SYM = r'C:\Windows\Fonts\seguisym.ttf'
SYMSET = set('✕□△○')
WHITE, GREY = (238, 243, 250), (150, 178, 205)

img = Image.open(BASE).convert('RGBA')
ov = Image.new('RGBA', img.size, (0, 0, 0, 0))
od = ImageDraw.Draw(ov)


def font(size, bold=False):
    return ImageFont.truetype(FB if bold else F, size)


def sym(size):
    return ImageFont.truetype(SYM, size)


def runs(s):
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


def tlen(dr, s, f):
    return sum(dr.textlength(r, font=(sym(f.size) if k else f)) for r, k in runs(s))


def dtext(dr, xy, s, f, fill, anchor='l'):
    x, y = xy
    total = tlen(dr, s, f)
    x0 = x if anchor == 'l' else (x - total / 2 if anchor == 'm' else x - total)
    for r, k in runs(s):
        ff = sym(f.size) if k else f
        dr.text((x0, y), r, font=ff, fill=fill, anchor='lm')
        x0 += dr.textlength(r, font=ff)


def fit(dr, s, size, maxw, bold=False):
    while size > 11 and tlen(dr, s, font(size, bold)) > maxw:
        size -= 1
    return font(size, bold)


def panel(box, color, title, rows, keyw):
    x0, y0, x1, y1 = box
    od.rounded_rectangle(box, radius=16, fill=(5, 9, 22, 255), outline=color + (255,), width=3)
    od.rounded_rectangle((x0 - 2, y0 - 2, x1 + 2, y1 + 2), radius=18, outline=color + (90,), width=2)
    dtext(od, (x0 + 22, y0 + 28), title, fit(od, title, 30, x1 - x0 - 44, True), color)
    n = len(rows)
    top, bot = y0 + 60, y1 - 10
    step = (bot - top) / n
    for i, (keys, es, en) in enumerate(rows):
        cy = top + step * i
        dtext(od, (x0 + 22, cy + step * 0.27), keys, fit(od, keys, 23, keyw - 8, True), color)
        tx = x0 + 22 + keyw
        w = x1 - tx - 14
        dtext(od, (tx, cy + step * 0.27), es, fit(od, es, 23, w), WHITE)
        dtext(od, (tx, cy + step * 0.78), en, fit(od, en, 17, w), GREY)


CY, GR, PK, OR = (90, 205, 255), (120, 255, 175), (255, 130, 200), (255, 170, 70)
panel((45, 190, 565, 520), CY, 'BASE', [
    ('Stick izq.', 'cursor libre', 'free cursor'),
    ('Cruceta', 'salta al objetivo', 'jumps to the next target'),
    ('✕', 'elegir / mover / puerta', 'select / move / door'),
    ('○', 'cancelar', 'cancel'),
    ('△ / □', 'energía + / −', 'power + / −'),
    ('L toque', 'salas ↔ puertas', 'rooms ↔ doors'),
], 130)
panel((1355, 190, 1875, 520), CY, 'BASE', [
    ('R toque', 'abordaje enemigo', 'enemy boarding'),
    ('Start', 'pausa', 'pause'),
    ('Select', 'menú de pausa', 'pause menu'),
    ('Sel + Start', 'menú MODS', 'MODS menu'),
    ('Táctil', 'tocar = cursor + ✕', 'tap = cursor + ✕'),
    ('R+arma ×2', 'apagar arma', 'power a weapon off'),
], 150)
panel((45, 555, 635, 855), GR, 'L  ·  TU NAVE / YOUR SHIP', [
    ('L + ✕○□△', 'tripulante 1–4', 'crew 1–4'),
    ('L + cruceta', 'tripulante 5–8', 'crew 5–8'),
    ('L + Start', 'toda la tripulación', 'all crew'),
    ('L + Select', 'lockdown cristal', 'crystal lockdown'),
], 165)
panel((665, 555, 1255, 855), PK, 'R  ·  ARMAS / WEAPONS', [
    ('R + ✕○□△', 'arma 1–4 / apuntar', 'weapon 1–4 / aim'),
    ('R + ↑ → ↓', 'dron 1–3 on/off', 'drone 1–3 on/off'),
    ('R + ←', 'autofuego on/off', 'autofire on/off'),
    ('R + Start', 'pantalla de nave', 'ship screen'),
], 165)
panel((1285, 555, 1875, 855), OR, 'L+R  ·  ACCIONES DE NAVE / SHIP', [
    ('L+R+✕', 'mapa estelar / salto', 'star map / jump'),
    ('L+R+□ / ○', 'abrir / cerrar puertas', 'open / close doors'),
    ('L+R+△', 'volver a puestos', 'back to crew stations'),
    ('L+R+↑ ↓ ← →', 'cloak · teletransporte · hacking · mente', 'cloak · teleporter · hacking · mind control'),
    ('L+R+Start', 'batería', 'battery'),
], 150)
# barra inferior
bx = (40, 880, 1880, 1035)
od.rounded_rectangle(bx, radius=16, fill=(5, 9, 22, 255), outline=OR + (255,), width=3)
dtext(od, (70, 908), 'SELECT mantenido · energía de sistemas  /  SELECT held · system power', font(27, True), OR)
groups = [('△ / ✕', 'escudos +/−', 'shields +/−'), ('□ / ○', 'motores +/−', 'engines +/−'),
          ('↑ / ↓', 'oxígeno +/−', 'oxygen +/−'), ('→ / ←', 'enfermería +/−', 'medbay +/−')]
for i, (k, es, en) in enumerate(groups):
    gx = 70 + i * 450
    dtext(od, (gx, 968), k, font(27, True), OR)
    dtext(od, (gx + 110, 960), es, font(24), WHITE)
    dtext(od, (gx + 110, 992), en, font(18), GREY)
# subtitulo en ingles y version
dtext(od, (1880, 30), 'v0.9.2', font(22, True), WHITE, 'r')
out = Image.alpha_composite(img, ov).convert('RGB')
out.save(OUT, optimize=True)
print('->', os.path.normpath(OUT), out.size)
