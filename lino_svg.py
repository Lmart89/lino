"""Rasterizador mínimo SVG -> máscara de tinta A8 (0 transparente, 255 tinta).

Trazos y rellenos sencillos (path M/L/H/V/Q/C/A/Z, circle, rect, polygon)
dibujados con Pillow a 8x y reducidos. Se usa en tiempo de compilación para
generar obj/lino_iconos.c; no forma parte del binario del Kindle.

Extraído del prototipo nativo de Bible Study Hub (Lino no depende de BSH).
"""
import math
import re
import xml.etree.ElementTree as ET

from PIL import Image, ImageDraw


SS = 8  # sobremuestreo


def tinta(color):
    """Cuánta tinta pone un color de relleno/trazo (0 blanco … 255 negro); None si no pinta."""
    if not color or color == "none":
        return None
    color = color.strip().lower()
    if color in ("#000", "#000000", "black"):
        return 255
    if color in ("#fff", "#ffffff", "white"):
        return 0
    m = re.fullmatch(r"#([0-9a-f]{6})", color)
    if m:
        v = int(m.group(1)[0:2], 16)
        return 255 - v
    m = re.fullmatch(r"#([0-9a-f]{3})", color)
    if m:
        return 255 - int(m.group(1)[0] * 2, 16)
    return 255


def numeros(s):
    return [float(x) for x in re.findall(r"-?\d*\.?\d+(?:e-?\d+)?", s)]


def arco(x1, y1, rx, ry, rot, grande, barrido, x2, y2):
    """Puntos de un arco SVG (de extremos a centro, SVG 1.1 F.6.5)."""
    if rx == 0 or ry == 0:
        return [(x2, y2)]
    phi = math.radians(rot)
    cp, sp = math.cos(phi), math.sin(phi)
    dx, dy = (x1 - x2) / 2, (y1 - y2) / 2
    x1p, y1p = cp * dx + sp * dy, -sp * dx + cp * dy
    rx, ry = abs(rx), abs(ry)
    lam = (x1p ** 2) / (rx ** 2) + (y1p ** 2) / (ry ** 2)
    if lam > 1:
        rx, ry = rx * math.sqrt(lam), ry * math.sqrt(lam)
    num = rx ** 2 * ry ** 2 - rx ** 2 * y1p ** 2 - ry ** 2 * x1p ** 2
    den = rx ** 2 * y1p ** 2 + ry ** 2 * x1p ** 2
    co = math.sqrt(max(0, num / den)) if den else 0
    if grande == barrido:
        co = -co
    cxp, cyp = co * rx * y1p / ry, -co * ry * x1p / rx
    cx = cp * cxp - sp * cyp + (x1 + x2) / 2
    cy = sp * cxp + cp * cyp + (y1 + y2) / 2

    def ang(ux, uy, vx, vy):
        a = math.atan2(ux * vy - uy * vx, ux * vx + uy * vy)
        return a

    t1 = ang(1, 0, (x1p - cxp) / rx, (y1p - cyp) / ry)
    dt = ang((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry)
    if not barrido and dt > 0:
        dt -= 2 * math.pi
    elif barrido and dt < 0:
        dt += 2 * math.pi
    pasos = max(8, int(abs(dt) * 16))
    pts = []
    for i in range(1, pasos + 1):
        t = t1 + dt * i / pasos
        x, y = rx * math.cos(t), ry * math.sin(t)
        pts.append((cp * x - sp * y + cx, sp * x + cp * y + cy))
    return pts


def subcaminos(d):
    """Lista de (puntos, cerrado) de un atributo d (absolutos y relativos)."""
    fichas = re.findall(r"[MmLlHhVvCcQqAaZz]|-?\d*\.?\d+(?:e-?\d+)?", d)
    i, cmd = 0, None
    x = y = sx = sy = 0.0
    caminos, actual = [], []

    def num():
        nonlocal i
        v = float(fichas[i])
        i += 1
        return v

    while i < len(fichas):
        f = fichas[i]
        if re.fullmatch(r"[A-Za-z]", f):
            cmd = f
            i += 1
            if cmd in "Zz":
                if actual:
                    caminos.append((actual, True))
                actual = []
                x, y = sx, sy
                continue
        rel = cmd.islower()
        c = cmd.upper()
        if c == "M":
            nx, ny = num(), num()
            if rel:
                nx, ny = x + nx, y + ny
            if actual:
                caminos.append((actual, False))
            actual = [(nx, ny)]
            x, y, sx, sy = nx, ny, nx, ny
            cmd = "l" if rel else "L"
        elif c == "L":
            nx, ny = num(), num()
            if rel:
                nx, ny = x + nx, y + ny
            actual.append((nx, ny))
            x, y = nx, ny
        elif c == "H":
            nx = num()
            x = x + nx if rel else nx
            actual.append((x, y))
        elif c == "V":
            ny = num()
            y = y + ny if rel else ny
            actual.append((x, y))
        elif c in "QC":
            n = 2 if c == "Q" else 3
            ps = []
            for _ in range(n):
                px, py = num(), num()
                if rel:
                    px, py = x + px, y + py
                ps.append((px, py))
            p0 = (x, y)
            for k in range(1, 25):
                t = k / 24
                if c == "Q":
                    a, b = ps
                    px = (1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * a[0] + t * t * b[0]
                    py = (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * a[1] + t * t * b[1]
                else:
                    a, b, e = ps
                    px = ((1 - t) ** 3 * p0[0] + 3 * (1 - t) ** 2 * t * a[0] + 3 * (1 - t) * t * t * b[0]
                          + t ** 3 * e[0])
                    py = ((1 - t) ** 3 * p0[1] + 3 * (1 - t) ** 2 * t * a[1] + 3 * (1 - t) * t * t * b[1]
                          + t ** 3 * e[1])
                actual.append((px, py))
            x, y = ps[-1]
        elif c == "A":
            rx, ry, rot = num(), num(), num()
            # Los indicadores de arco (grande, barrido) pueden venir pegados al número
            # siguiente: en github.svg «… 0 0016 8» es grande=0, barrido=0, x=16, y=8.
            if len(fichas[i]) > 1 and fichas[i][0] in "01" and fichas[i][1] in "01":
                tok = fichas[i]
                grande, barrido = int(tok[0]), int(tok[1])
                resto = tok[2:]
                if resto:
                    fichas[i] = resto
                else:
                    del fichas[i]
            else:
                grande, barrido = int(num()), int(num())
            nx, ny = num(), num()
            if rel:
                nx, ny = x + nx, y + ny
            actual.extend(arco(x, y, rx, ry, rot, int(grande), int(barrido), nx, ny))
            x, y = nx, ny
        else:
            raise ValueError("orden de path no soportada: " + cmd)
    if actual:
        caminos.append((actual, False))
    return caminos


def mascara(ruta, w, h):
    raiz = ET.parse(ruta).getroot()
    vb = numeros(raiz.get("viewBox") or f"0 0 {raiz.get('width')} {raiz.get('height')}")
    esc_x, esc_y = w * SS / vb[2], h * SS / vb[3]
    esc = min(esc_x, esc_y)
    img = Image.new("L", (w * SS, h * SS), 0)
    dib = ImageDraw.Draw(img)

    def P(px, py):
        return ((px - vb[0]) * esc_x, (py - vb[1]) * esc_y)

    for el in raiz.iter():
        tag = el.tag.split("}")[-1]
        relleno = tinta(el.get("fill", "#000" if tag != "svg" else "none"))
        trazo = tinta(el.get("stroke"))
        grosor = float(el.get("stroke-width", "1")) * esc
        if tag == "circle":
            cx, cy = P(float(el.get("cx")), float(el.get("cy")))
            r = float(el.get("r")) * esc
            if relleno is not None:
                dib.ellipse((cx - r, cy - r, cx + r, cy + r), fill=relleno)
            if trazo is not None:
                g = grosor / 2
                dib.ellipse((cx - r - g, cy - r - g, cx + r + g, cy + r + g), outline=trazo, width=round(grosor))
        elif tag == "rect":
            x0, y0 = P(float(el.get("x", 0)), float(el.get("y", 0)))
            x1, y1 = x0 + float(el.get("width")) * esc_x, y0 + float(el.get("height")) * esc_y
            rx = float(el.get("rx", el.get("ry", 0))) * esc
            if relleno is not None:
                dib.rounded_rectangle((x0, y0, x1, y1), radius=rx, fill=relleno)
            if trazo is not None:
                g = grosor / 2
                dib.rounded_rectangle((x0 - g, y0 - g, x1 + g, y1 + g), radius=rx + g, outline=trazo,
                                      width=round(grosor))
        elif tag == "path":
            caminos = subcaminos(el.get("d"))
            if relleno is not None:
                for pts, _ in caminos:
                    if len(pts) > 2:
                        dib.polygon([P(*p) for p in pts], fill=relleno)
            if trazo is not None:
                redondo = el.get("stroke-linecap") == "round" or el.get("stroke-linejoin") == "round"
                for pts, cerrado in caminos:
                    q = [P(*p) for p in pts] + ([P(*pts[0])] if cerrado else [])
                    for a, b in zip(q, q[1:]):
                        dib.line((a, b), fill=trazo, width=round(grosor))
                    if redondo or True:
                        # uniones (y puntas) redondas: tapan las muescas entre segmentos
                        r = grosor / 2
                        extremos = q if redondo else q[1:-1]
                        for px, py in extremos:
                            dib.ellipse((px - r, py - r, px + r, py + r), fill=trazo)
        elif tag == "polygon":
            ps = numeros(el.get("points"))
            pts = [(ps[i], ps[i + 1]) for i in range(0, len(ps) - 1, 2)]
            if relleno is not None and len(pts) > 2:
                dib.polygon([P(*p) for p in pts], fill=relleno)
    return img.resize((w, h), Image.BOX)
