"""Python port of the race engine's data loaders and renderer (../*.inc).

Used by check.py (data validation) and preview.py (render a view to PNG).
It mirrors the MMBasic code closely so that a preview shows what the device
should draw; keep the two in step when the engine changes. Constants are read
from globals.inc, and tuning defaults from EngineDefaults in core.inc, so
changes there are picked up automatically (a game's own overrides are not).
"""
import math
import os
import re

ENGINE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


class DataError(Exception):
    pass


def read_consts():
    """CONST name = number lines from globals.inc, and the name = number
    assignments in EngineDefaults (core.inc); keys upper case, no suffix."""
    c = {}
    pat = re.compile(r"([A-Z_][A-Z0-9_]*)[%!]?\s*=\s*(-?[0-9.]+)", re.I)
    with open(os.path.join(ENGINE, "globals.inc")) as f:
        for line in f:
            line = line.split("'")[0]
            if line.strip().upper().startswith("CONST"):
                for m in pat.finditer(line[5:]):
                    v = m.group(2)
                    c[m.group(1).upper()] = float(v) if "." in v else int(v)
    inside = False
    with open(os.path.join(ENGINE, "core.inc")) as f:
        for line in f:
            line = line.split("'")[0].strip()
            if re.match(r"SUB\s+EngineDefaults\b", line, re.I):
                inside = True
            elif inside and re.match(r"END\s+SUB\b", line, re.I):
                break
            elif inside:
                m = pat.fullmatch(line)
                if m:
                    v = m.group(2)
                    c[m.group(1).upper()] = float(v) if "." in v else int(v)
    return c


K = read_consts()


def ease_in(a, b, p):
    return a + (b - a) * p * p


def ease_in_out(a, b, p):
    return a + (b - a) * (0.5 - math.cos(p * math.pi) / 2)


def mmround(x):
    """MMBasic float -> integer conversion (round half away from zero)."""
    return int(math.floor(x + 0.5)) if x >= 0 else -int(math.floor(-x + 0.5))


class Rng:
    def __init__(self, s):
        self.state = (s * 7919 + 13) & 0x7FFFFFFF

    def next(self):
        self.state = (self.state * 1103515245 + 12345) & 0x7FFFFFFF
        return self.state / 2147483648


class Lines:
    """Iterate data lines like SetLine/Fld$ in util.inc."""

    def __init__(self, path):
        self.path = path
        self.no = 0

    def __iter__(self):
        with open(self.path) as f:
            for raw in f:
                self.no += 1
                line = raw.split("'")[0].strip()
                if not line:
                    continue
                self.f = [x.strip() for x in line.split(",")]
                yield self.f

    def err(self, msg):
        raise DataError(f"{os.path.relpath(self.path)} line {self.no}: {msg}")

    def need(self, n):
        if len(self.f) < n:
            self.err(f"{self.f[0].upper()} needs {n - 1} values")

    def num(self, i):
        try:
            return float(self.f[i])
        except (ValueError, IndexError):
            self.err(f"field {i + 1} must be a number")

    def int(self, i):
        return int(self.num(i))


# ---------------------------------------------------------------- palette
class Palette:
    """Logical (named) colours and their reduction to 16 physical colours,
    like palette.inc. Logical index = position in self.names."""
    DEFAULTS = [
        ("grass1", 20, 60, 30), ("grass2", 16, 50, 24), ("rumble1", 220, 220, 220),
        ("rumble2", 200, 30, 30), ("road1", 90, 90, 100), ("road2", 84, 84, 94),
        ("lane", 230, 230, 230), ("start1", 240, 240, 240), ("start2", 20, 20, 20),
        ("floor1", 60, 60, 70), ("floor2", 54, 54, 64), ("wall1", 70, 70, 90),
        ("wall2", 60, 60, 80), ("ceil1", 40, 40, 50), ("ceil2", 34, 34, 44),
        ("portal", 120, 120, 130), ("far", 18, 54, 28), ("skytop", 20, 40, 120),
        ("skybot", 120, 160, 220), ("hud", 235, 235, 235), ("hudhi", 250, 220, 40),
        ("huddim", 120, 120, 140), ("menubg", 12, 12, 30), ("menuhi", 250, 220, 40),
        ("player", 230, 230, 240), ("car1", 200, 40, 40), ("car2", 40, 120, 220),
        ("car3", 60, 190, 70), ("car4", 230, 140, 30), ("car5", 170, 60, 200),
        ("car6", 40, 200, 200), ("car7", 230, 230, 230),
    ]
    PAIRS = [("road1", "road2"), ("grass1", "grass2"), ("rumble1", "rumble2"), ("floor1", "floor2"),
             ("wall1", "wall2"), ("ceil1", "ceil2"), ("start1", "start2")]

    def __init__(self):
        self.names, self.rgb, self.frm = [], [], []
        self.origin = 0
        self.set("black", 0, 0, 0)
        for n, r, g, b in self.DEFAULTS:
            self.set(n, r, g, b)

    def find(self, n):
        n = n.lower()
        return self.names.index(n) if n in self.names else -1

    def slot(self, n, lines=None):
        k = self.find(n)
        if k < 0:
            msg = f"unknown colour '{n}' (define it with COLOR first)"
            if lines:
                lines.err(msg)
            raise DataError(msg)
        return k

    def set(self, n, r, g, b, lines=None):
        k = self.find(n)
        if k < 0:
            if len(n) > 12:
                msg = f"colour name '{n}' is longer than 12 characters"
                if lines:
                    lines.err(msg)
                raise DataError(msg)
            if len(self.names) > K["NLOG"]:
                msg = f"too many colour names (max {K['NLOG'] + 1})"
                if lines:
                    lines.err(msg)
                raise DataError(msg)
            self.names.append(n.lower())
            self.rgb.append(0)
            self.frm.append(self.origin)
            k = len(self.names) - 1
        clip = lambda v: max(0, min(255, int(v)))
        self.rgb[k] = (clip(r) << 16) | (clip(g) << 8) | clip(b)
        return k

    def copy(self):
        p = Palette.__new__(Palette)
        p.names, p.rgb, p.frm, p.origin = list(self.names), list(self.rgb), list(self.frm), self.origin
        return p

    fixed = False

    def dist(self, a, b):
        dr = ((a >> 16) & 255) - ((b >> 16) & 255)
        dg = ((a >> 8) & 255) - ((b >> 8) & 255)
        db = (a & 255) - (b & 255)
        if self.fixed:
            t = dr * 30 + dg * 59 + db * 11
            dy = t // 100 if t >= 0 else -((-t) // 100)
            return 3 * dy * dy + 4 * ((dr - dy) ** 2 + (db - dy) ** 2)
        return 2 * dr * dr + 4 * dg * dg + 3 * db * db

    def style(self, l, mono, fixed):
        c = self.rgb[l]
        # mono: 0 colour, 1 retro mono (green phosphor), 2 black & white
        if mono and self.names[l] not in ("hudhi", "menuhi"):
            r, g, b = (c >> 16) & 255, (c >> 8) & 255, c & 255
            y = int(math.sqrt((r * 30 + g * 59 + b * 11) / 25500) * 255)
            if mono == 2:
                return (y << 16) | (y << 8) | y
            return y << 8 if fixed else ((y * 3 // 10) << 16) | (y << 8) | (y * 4 // 10)
        return c

    def weight(self, l, use):
        n = self.names[l]
        if not use[l]:
            return 0
        if n[:3] in ("gra", "roa", "flo", "wal", "cei", "sky", "far"):
            return 8
        if n[:3] in ("hud", "rum") or n[:4] == "menu" or n == "player":
            return 4
        return 1

    def nearest(self, c, cen, skip):
        if c == 0 and skip != 0:
            return 0
        best, bk = None, 1
        for k in range(0 if self.fixed else 1, len(cen)):
            if k != skip:
                d = self.dist(c, cen[k])
                if best is None or d < best:
                    best, bk = d, k
        return bk

    def build(self, use, mono=False, fixed=False):
        """-> (asg: logical -> physical index, cen: physical RGB list)."""
        NP = K["NPHYS"]
        self.fixed = fixed
        n = len(self.names)
        col = [self.style(l, mono, fixed) for l in range(n)]
        w = [self.weight(l, use) for l in range(n)]
        cen = [0] * NP
        if fixed:
            for k in range(1, NP):
                cen[k] = ((((k >> 3) & 1) * 255) << 16) | ((((k >> 1) & 3) * 85) << 8) | ((k & 1) * 255)
        else:
            m = 0
            for k in range(1, NP):
                bd, bk = 0, -1
                for l in range(1, n):
                    if w[l] > 0:
                        d = 1 if m == 0 else min(2000000, *[self.dist(col[l], cen[c]) for c in range(1, m + 1)])
                        d *= w[l]
                        if d > bd:
                            bd, bk = d, l
                if bk < 0:
                    break
                m += 1
                cen[m] = col[bk]
            for k in range(m + 1, NP):
                cen[k] = cen[max(1, m)]
            for _ in range(5):
                sr, sg, sb, sw = [0.0] * NP, [0.0] * NP, [0.0] * NP, [0.0] * NP
                for l in range(1, n):
                    if w[l] > 0:
                        k = self.nearest(col[l], cen, -1)
                        sr[k] += ((col[l] >> 16) & 255) * w[l]
                        sg[k] += ((col[l] >> 8) & 255) * w[l]
                        sb[k] += (col[l] & 255) * w[l]
                        sw[k] += w[l]
                for k in range(1, NP):
                    if sw[k] > 0:
                        cen[k] = (int(sr[k] / sw[k]) << 16) | (int(sg[k] / sw[k]) << 8) | int(sb[k] / sw[k])
        asg = [self.nearest(col[l], cen, -1) for l in range(n)]
        for a, b in self.PAIRS:
            la, lb = self.find(a), self.find(b)
            if asg[la] == asg[lb]:
                asg[lb] = self.nearest(col[lb], cen, asg[la])
        return asg, cen


# ---------------------------------------------------------------- shapes
class Shapes:
    KINDS = {"DECO": 0, "SOLID": 1, "BOOST": 2}

    def __init__(self, path, pal):
        self.names, self.kind, self.w, self.polys, self.ext = [], [], [], [], []
        pal.origin = 1
        L = Lines(path)
        cur = -1
        ships = None
        for f in L:
            cmd = f[0].upper()
            if cmd == "SHIPS":
                L.need(5)
                ships = f[1:5]
            elif cmd in ("COLOR", "COLOUR"):
                L.need(5)
                pal.set(f[1], L.int(2), L.int(3), L.int(4), L)
            elif cmd == "SHAPE":
                L.need(4)
                if f[2].upper() not in self.KINDS:
                    L.err("shape kind must be DECO, SOLID or BOOST")
                if len(self.names) > K["MAX_SHAPE"]:
                    L.err("too many shapes")
                if len(f[1]) > 16:
                    L.err("shape name longer than 16 characters")
                self.names.append(f[1].lower())
                self.kind.append(self.KINDS[f[2].upper()])
                self.w.append(L.num(3))
                self.polys.append([])
                self.ext.append(0.0)
                cur = len(self.names) - 1
            elif cmd == "POLY":
                if cur < 0:
                    L.err("POLY outside SHAPE")
                n = (len(f) - 2) // 2
                if n < 3 or len(f) % 2:
                    L.err("POLY needs a colour and 3+ x,y pairs")
                c = -1 if f[1].upper() == "BODY" else pal.slot(f[1], L)
                pts = [(L.num(2 + i * 2), L.num(3 + i * 2)) for i in range(n)]
                self._add(cur, c, pts)
            elif cmd == "COPY":
                if cur < 0:
                    L.err("COPY outside SHAPE")
                L.need(4)
                src = self.id(f[1], L)
                a = math.radians(L.num(2))
                py = L.num(3)
                ca, sa = math.cos(a), math.sin(a)
                for c, pts in list(self.polys[src]):
                    self._add(cur, c, [(x * ca - (y - py) * sa, py + x * sa + (y - py) * ca) for x, y in pts])
            elif cmd == "END":
                if cur >= 0 and not self.polys[cur]:
                    L.err(f"shape {self.names[cur]} has no polygons")
                cur = -1
            else:
                L.err(f"unknown directive {cmd}")
        npoly = sum(len(p) for p in self.polys)
        nvert = sum(len(pts) for p in self.polys for _, pts in p)
        if npoly > K["MAX_SPOLY"] + 1 or nvert > K["MAX_SVERT"] + 1:
            raise DataError(f"shape table full ({npoly} polys, {nvert} vertices)")
        self.npoly, self.nvert = npoly, nvert
        if not ships:
            raise DataError(f"{os.path.relpath(path)}: no SHIPS line (player, left, right, rival shapes)")
        self.set_ships(*ships)

    def set_ships(self, player, left, right, rival):
        """Like SetShips in shapes.inc: ids of the player's ship (straight,
        banked left, banked right) and the opponents' ship."""
        self.ship = dict(c=self.id(player), l=self.id(left), r=self.id(right), rival=self.id(rival))

    def _add(self, s, c, pts):
        self.polys[s].append((c, pts))
        for x, y in pts:
            self.ext[s] = max(self.ext[s], abs(x), abs(y))

    def id(self, n, L=None):
        n = n.lower()
        if n in self.names:
            return self.names.index(n)
        msg = f"unknown shape '{n}'"
        if L:
            L.err(msg)
        raise DataError(msg)


# ---------------------------------------------------------------- track
class Track:
    def __init__(self, path, base_pal, shapes, game_dir=None):
        # file names in a track (BG PNG) are relative to the game's folder,
        # by default the parent of the track's folder (game/tracks/x.trk)
        game_dir = game_dir or os.path.dirname(os.path.dirname(os.path.abspath(path)))
        self.pal = base_pal.copy()
        pal = self.pal
        pal.origin = 2
        self.name, self.laps, self.cars, self.lanes = os.path.basename(path), 3, 5, 3
        self.curve, self.y, self.flag, self.objs = [], [], [], []
        self.bg = []
        sky = ("skytop", "skybot")
        tun = portal = False
        deco = {}
        pending = []
        cur_y = 0.0
        L = Lines(path)

        def add_seg(cv, y):
            nonlocal portal
            if len(self.curve) >= K["MAX_SEG"]:
                L.err(f"track too long (max {K['MAX_SEG']} segments)")
            n = len(self.curve)
            f = 0
            if tun:
                f |= K["F_TUNNEL"]
                if portal:
                    f |= K["F_PORTAL"]
                    portal = False
            objs = pending[:]
            pending.clear()
            for k in sorted(deco):
                s, x, every, start = deco[k]
                if (n - start) % every == 0:
                    objs.append((s, x))
            self.curve.append(cv)
            self.y.append(y)
            self.flag.append(f)
            self.objs.append(objs)

        for f in L:
            cmd = f[0].upper()
            if cmd == "NAME":
                L.need(2)
                self.name = f[1][:40]
            elif cmd == "LAPS":
                L.need(2)
                self.laps = max(1, min(9, L.int(1)))
            elif cmd == "CARS":
                L.need(2)
                self.cars = max(0, min(K["MAX_CAR"], L.int(1)))
            elif cmd == "LANES":
                L.need(2)
                self.lanes = max(1, min(6, L.int(1)))
            elif cmd in ("COLOR", "COLOUR"):
                L.need(5)
                pal.set(f[1], L.int(2), L.int(3), L.int(4), L)
            elif cmd == "SKY":
                L.need(3)
                pal.slot(f[1], L)
                pal.slot(f[2], L)
                sky = (f[1], f[2])
            elif cmd == "BG":
                L.need(6)
                if len(self.bg) > K["MAX_BG"]:
                    L.err(f"too many BG layers (max {K['MAX_BG'] + 1})")
                kind = f[1].upper()
                top, h, par = L.int(2), L.int(3), L.num(4)
                if h < 1 or top < 0 or top + h > K["SH"]:
                    L.err("BG layer must fit on the screen")
                if h + sum(b["h"] for b in self.bg) > K["SH"]:
                    L.err(f"BG layers are taller than {K['SH']} rows in total")
                b = dict(kind=kind, top=top, h=h, par=par)
                if kind in ("MOUNTAINS", "HILLS", "CITY"):
                    L.need(8)
                    b.update(seed=L.int(5), a=pal.slot(f[6], L), b=pal.slot(f[7], L))
                elif kind == "PNG":
                    b["file"] = f[5]
                    if not os.path.isfile(os.path.join(game_dir, f[5])):
                        L.err(f"file not found: {f[5]}")
                else:
                    L.err("BG kind must be MOUNTAINS, HILLS, CITY or PNG")
                self.bg.append(b)
            elif cmd == "SEG":
                L.need(6)
                e, h, lv, cv = L.int(1), L.int(2), L.int(3), L.num(4)
                n = e + h + lv
                if e < 0 or h < 0 or lv < 0 or n < 1:
                    L.err("SEG lengths must be >= 0 and add up to 1 or more")
                y0, y1 = cur_y, cur_y + L.num(5) * K["SEG_LEN"]
                for i in range(n):
                    yy = ease_in_out(y0, y1, i / n)
                    if i < e:
                        add_seg(ease_in(0, cv, i / e), yy)
                    elif i < e + h:
                        add_seg(cv, yy)
                    else:
                        add_seg(ease_in_out(cv, 0, (i - e - h) / lv), yy)
                cur_y = y1
            elif cmd == "STRAIGHT":
                L.need(2)
                n = L.int(1)
                if n < 1:
                    L.err("STRAIGHT needs 1 or more segments")
                for _ in range(n):
                    add_seg(0, cur_y)
            elif cmd == "TUNNEL":
                L.need(2)
                v = f[1].upper()
                if v == "ON":
                    if not tun:
                        portal = True
                    tun = True
                elif v == "OFF":
                    tun = portal = False
                else:
                    L.err("TUNNEL needs ON or OFF")
            elif cmd == "DECO":
                L.need(3)
                k = L.int(1)
                if k < 0 or k > K["MAX_DECO"]:
                    L.err(f"DECO slot must be 0 to {K['MAX_DECO']}")
                if f[2].upper() == "OFF":
                    deco.pop(k, None)
                else:
                    L.need(5)
                    deco[k] = (shapes.id(f[2], L), L.num(3), max(1, L.int(4)), len(self.curve))
            elif cmd == "OBJ":
                L.need(3)
                pending.append((shapes.id(f[1], L), L.num(2)))
            else:
                L.err(f"unknown directive {cmd}")
        n = len(self.curve)
        if n < K["MAX_DD"] + 2:
            L.err(f"track too short: {n} segments, needs {K['MAX_DD'] + 2}")
        if pending:
            L.err("OBJ after the last segment")
        nobj = sum(len(o) for o in self.objs)
        if nobj > K["MAX_OBJ"] + 1:
            L.err(f"too many objects ({nobj}, max {K['MAX_OBJ'] + 1})")
        drift = cur_y - self.y[0]
        self.y = [y - drift * i / n for i, y in enumerate(self.y)] + [self.y[0]]
        self.flag[0] |= K["F_START"]
        self.flag[1] |= K["F_START"]
        self.n = n
        self.length = n * K["SEG_LEN"]
        self.nobj = nobj
        # sky gradient
        unpack = lambda c: ((c >> 16) & 255, (c >> 8) & 255, c & 255)
        ra, ga, ba = unpack(pal.rgb[pal.slot(sky[0])])
        rb, gb, bb = unpack(pal.rgb[pal.slot(sky[1])])
        self.sky = []
        nsky, hh = K["NSKY"], K["HH"]
        for k in range(nsky):
            t = k / (nsky - 1)
            s = pal.set(f"sky{k}", mmround(ra + (rb - ra) * t), mmround(ga + (gb - ga) * t), mmround(ba + (bb - ba) * t))
            y0 = (k * hh) // nsky
            self.sky.append((s, y0, ((k + 1) * hh) // nsky - y0))

    def phys_palette(self, shapes, mono=False, fixed=False):
        """Logical colours used by this track -> 16 physical (PalMarkUsed + PalBuild)."""
        pal = self.pal
        use = [f != 1 for f in pal.frm]
        for c in range(K["MAX_CAR"]):
            k = pal.find(f"car{c + 1}")
            if k >= 0:
                use[k] = c < self.cars
        used_shapes = set(shapes.ship.values()) if shapes.ship else set()
        used_shapes |= {sh for objs in self.objs for sh, _ in objs}
        for sh in used_shapes:
            for c, _ in shapes.polys[sh]:
                if c >= 0:
                    use[c] = True
        return pal.build(use, mono, fixed)


# ---------------------------------------------------------------- render
class View:
    """Camera + opponent state, like the globals the renderer reads."""

    def __init__(self, track, seg, px=0.0, camx=None, dd=60, cars=(), bank=0, skyoff=0.0):
        self.camZ = seg * K["SEG_LEN"]
        pz = (self.camZ + K["PLAYERZ"]) % track.length
        s = int(pz // K["SEG_LEN"]) % track.n
        f = (pz - int(pz // K["SEG_LEN"]) * K["SEG_LEN"]) / K["SEG_LEN"]
        self.camY = track.y[s] + (track.y[s + 1] - track.y[s]) * f + K["CAMHT"]
        self.pX, self.camX = px, px * 0.75 if camx is None else camx
        self.dd, self.cars, self.bank, self.skyOff = dd, list(cars), bank, skyoff


def build_atlas(track):
    """Background atlas rows -> list of 320-wide rows of palette slots (0 = clear)."""
    from PIL import Image, ImageDraw
    img = Image.new("P", (320, 240), 0)
    d = ImageDraw.Draw(img)
    src = 0
    for b in track.bg:
        b["src"] = src
        top, hh = src, b["h"]
        if b["kind"] in ("MOUNTAINS", "HILLS"):
            rng = Rng(b["seed"])
            ctl = [0.35 + 0.65 * rng.next() for _ in range(8)]
            ctl.append(ctl[0])
            ph1 = rng.next() * 2 * math.pi
            ph2 = rng.next() * 2 * math.pi
            xs, ys = [], []
            for i in range(41):
                if b["kind"] == "MOUNTAINS":
                    k = min(7, i // 5)
                    t = (i - k * 5) / 5
                    h = ctl[k] + (ctl[k + 1] - ctl[k]) * t
                    if i < 40:
                        h += (rng.next() - 0.5) * 0.18
                else:
                    h = 0.6 + 0.22 * math.sin(i * 2 * math.pi / 20 + ph1) + 0.14 * math.sin(i * 5 * math.pi / 20 + ph2)
                h = max(0.05, min(1, h))
                xs.append(i * 8)
                ys.append(mmround(top + hh - 1 - h * (hh - 1)))
            ys[40] = ys[0]
            pts = list(zip(xs, ys)) + [(319, top + hh - 1), (0, top + hh - 1)]
            d.polygon(pts, fill=b["b"], outline=b["b"])
            pts2 = [(x, min(top + hh - 1, y + 2)) for x, y in zip(xs, ys)] + [(319, top + hh - 1), (0, top + hh - 1)]
            d.polygon(pts2, fill=b["a"], outline=b["a"])
        elif b["kind"] == "CITY":
            rng = Rng(b["seed"])
            bot = top + hh
            x = 0
            while x < 320:
                w = 8 + int(rng.next() * 22)
                h = mmround((0.25 + 0.75 * rng.next()) * hh)
                w = min(w, 320 - x)
                d.rectangle([x, bot - h, x + w - 1, bot - 1], fill=b["a"])
                for wy in range(bot - h + 3, bot - 4 + 1, 4):
                    for wx in range(x + 2, x + w - 3 + 1, 3):
                        if rng.next() < 0.3:
                            d.point((wx, wy), fill=b["b"])
                x += w + int(rng.next() * 3)
        src += hh
    return img


def render(track, shapes, view, mono=False, atlas=None, fixed=False):
    """Render one frame; returns a PIL RGB image (320x240) and stats."""
    from PIL import Image, ImageDraw
    SW, SH, HW, HH = K["SW"], K["SH"], K["HW"], K["HH"]
    SEG, CLAMP = K["SEG_LEN"], K["PIX_CLAMP"]
    pal = track.pal
    img = Image.new("P", (SW, SH), 0)
    d = ImageDraw.Draw(img)
    # background
    for s, y0, h in track.sky:
        d.rectangle([0, y0, SW - 1, y0 + h - 1], fill=s)
    far = pal.slot("far")
    d.rectangle([0, HH, SW - 1, SH - 1], fill=far)
    if atlas is None:
        atlas = build_atlas(track)
    apx = atlas.load()
    ipx = img.load()
    for b in track.bg:
        x = int(-view.skyOff * b["par"]) % SW
        for r in range(b["h"]):
            ty = b["top"] + r
            sy = b["src"] + r
            for cx in range(SW):
                v = apx[cx, sy]
                if v:
                    ipx[(cx + x) % SW, ty] = v
    # projection (ProjectTrack)
    dd, n = view.dd, track.n
    base = int(view.camZ // SEG)
    camOff = view.camZ - base * SEG
    camXw = view.camX * K["ROAD_W"]
    x, dx = 0.0, -track.curve[base % n] * camOff / SEG
    maxy = SH
    qS, qX, qY, qW, qSeg, qVis = [0.0] * (dd + 1), [0] * (dd + 1), [0] * (dd + 1), [0] * (dd + 1), [0] * (dd + 1), [0] * (dd + 1)
    clamp = lambda v: max(-CLAMP, min(CLAMP, mmround(v)))
    for i in range(dd + 1):
        s = (base + i) % n
        qSeg[i] = s
        cz = i * SEG - camOff
        if cz > K["NEAR_Z"]:
            sc = K["CAMDEPTH"] * HW / cz
            qS[i] = sc
            qX[i] = clamp(HW + sc * (x - camXw))
            qY[i] = clamp(HH - sc * (track.y[s] - view.camY))
            qW[i] = min(CLAMP, mmround(sc * K["ROAD_W"]))
        if i > 0 and qS[i - 1] > 0:
            if track.flag[qSeg[i - 1]] & K["F_TUNNEL"]:
                qVis[i - 1] = 1
            elif qY[i] < qY[i - 1] and qY[i] < maxy:
                qVis[i - 1] = 1
            if qVis[i - 1] and qY[i] < maxy:
                maxy = qY[i]
        x += dx
        dx += track.curve[s]
    # runs of segments drawn as one slice (MergeRuns)
    qRun = [0] * (dd + 1)
    TS = K["F_TUNNEL"] | K["F_START"]
    i = 0
    while i < dd:
        if not qVis[i] or qS[i] <= 0:
            i += 1
            continue
        mx = 1 if i < K["MERGE2"] else 2 if i < K["MERGE3"] else K["RUMBLE_LEN"]
        f = track.flag[qSeg[i]] & TS
        if f & K["F_START"]:
            mx = 1
        a = (qSeg[i] // K["RUMBLE_LEN"]) & 1
        j = i + 1
        while j < dd and j - i < mx and qVis[j] and (track.flag[qSeg[j]] & TS) == f \
                and ((qSeg[j] // K["RUMBLE_LEN"]) & 1) == a:
            j += 1
        qRun[j - 1] = j - i
        i = j
    # cars (PlaceCars)
    qCar = {}
    for c, (cz_abs, cx, col) in enumerate(view.cars):
        cz = (cz_abs - view.camZ) % track.length
        i = int((cz + camOff) // SEG)
        if cz > K["NEAR_Z"] and i < dd:
            qCar.setdefault(i, []).insert(0, ((cz + camOff) / SEG - i, cx, col))
    pf = (K["PLAYERZ"] + camOff) / SEG
    ip = int(pf)
    pf -= ip
    polys = []

    def quad(c, *p):
        polys.append((c, [(clamp(p[k]), clamp(p[k + 1])) for k in range(0, 8, 2)]))

    def emit(s, ox, oy, sc, body):
        if sc * shapes.ext[s] < 1.5 or sc > 6000:
            return
        pl = shapes.polys[s] if sc >= K["LOD_SC"] else shapes.polys[s][:1]
        for c, pts in pl:
            polys.append((body if c == -1 else c, [(mmround(ox + px * sc), mmround(oy - py * sc)) for px, py in pts]))

    S = pal.slot
    TW, RW, LW = K["TUN_W"], K["RUMBLE_W"], K["LANE_W"]
    for i in range(dd - 1, -1, -1):
        if qS[i] <= 0:
            continue
        s = qSeg[i]
        f = track.flag[s]
        ya, yb, xa, xb, wa, wb = qY[i], qY[i + 1], qX[i], qX[i + 1], qW[i], qW[i + 1]
        if qRun[i]:
            n0 = i - qRun[i] + 1
            ya, xa, wa = qY[n0], qX[n0], qW[n0]
            alt = (s // K["RUMBLE_LEN"]) & 1
            road, rum, gnd = (S("road1"), S("rumble1"), S("grass1")) if alt else (S("road2"), S("rumble2"), S("grass2"))
            if f & K["F_TUNNEL"]:
                gnd = S("floor1") if alt else S("floor2")
                yca = ya - qS[n0] * K["TUN_H"]
                ycb = yb - qS[i + 1] * K["TUN_H"]
                quad(gnd, 0, yb, SW, yb, SW, ya, 0, ya)
                c = S("wall1") if alt else S("wall2")
                quad(c, xa - TW * wa, ya, xb - TW * wb, yb, xb - TW * wb, ycb, xa - TW * wa, yca)
                quad(c, xa + TW * wa, ya, xb + TW * wb, yb, xb + TW * wb, ycb, xa + TW * wa, yca)
                c = S("ceil1") if alt else S("ceil2")
                quad(c, xa - TW * wa, yca, xa + TW * wa, yca, xb + TW * wb, ycb, xb - TW * wb, ycb)
            else:
                polys.append((gnd, [(0, yb), (SW, yb), (SW, ya), (0, ya)]))
            ra, rb = wa * (1 + RW), wb * (1 + RW)
            r = lambda v: mmround(v)
            polys.append((rum, [(r(xa - ra), ya), (r(xa - wa), ya), (r(xb - wb), yb), (r(xb - rb), yb)]))
            polys.append((rum, [(r(xa + wa), ya), (r(xa + ra), ya), (r(xb + rb), yb), (r(xb + wb), yb)]))
            polys.append((road, [(r(xa - wa), ya), (r(xa + wa), ya), (r(xb + wb), yb), (r(xb - wb), yb)]))
            if f & K["F_START"]:
                for k in range(8):
                    c = S("start1") if (k + s) & 1 else S("start2")
                    la = -1 + k / 4
                    lb = la + 0.25
                    quad(c, xa + la * wa, ya, xa + lb * wa, ya, xb + lb * wb, yb, xb + la * wb, yb)
            elif alt == 0 and track.lanes > 1 and wa > 6:
                for k in range(1, track.lanes):
                    u = -1 + 2 * k / track.lanes
                    quad(S("lane"), xa + (u - LW) * wa, ya, xa + (u + LW) * wa, ya, xb + (u + LW) * wb, yb, xb + (u - LW) * wb, yb)
            ya, xa, wa = qY[i], qX[i], qW[i]
        for sh, ox in track.objs[s]:
            if not (f & K["F_TUNNEL"]) or abs(ox) < TW:
                emit(sh, xa + ox * wa, ya, wa, 0)
        for fr, cx, col in qCar.get(i, []):
            u = wa + (wb - wa) * fr
            emit(shapes.ship["rival"], xa + (xb - xa) * fr + cx * u, ya + (yb - ya) * fr, u, S(col))
        if i == ip:
            u = wa + (wb - wa) * pf
            sh = shapes.ship[{-1: "l", 0: "c", 1: "r"}[view.bank]]
            emit(sh, xa + (xb - xa) * pf + view.pX * u, ya + (yb - ya) * pf, u, S("player"))
        if f & K["F_PORTAL"]:
            yca = ya - qS[i] * K["TUN_H"]
            ycb = ya - qS[i] * K["PORTAL_H"]
            ex, u = K["PORTAL_W"] * wa, TW * wa
            c = S("portal")
            quad(c, xa - ex, ycb, xa - u, ycb, xa - u, ya, xa - ex, ya)
            quad(c, xa + u, ycb, xa + ex, ycb, xa + ex, ya, xa + u, ya)
            quad(c, xa - u, ycb, xa + u, ycb, xa + u, yca, xa - u, yca)
    nv = 0
    for c, pts in polys:
        d.polygon(pts, fill=c, outline=c)
        nv += len(pts)
    asg, cen = track.phys_palette(shapes, mono, fixed)
    flat = []
    for k in range(256):
        c = cen[asg[k]] if k < len(asg) else 0xFF00FF
        flat.extend(((c >> 16) & 255, (c >> 8) & 255, c & 255))
    img.putpalette(flat)
    return img.convert("RGB"), dict(polys=len(polys), verts=nv)


# ---------------------------------------------------------------------------
# Fast renderer (fast.inc): road texture rows + sprites in the atlas, the road
# drawn by an AFFINE emulation, objects by a BLIT RESIZE emulation.

def _shape_box(shapes, s):
    pts = [p for c, ps in shapes.polys[s] for p in ps]
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    return min(xs), max(xs), min(ys), max(ys)


def build_fast(track, shapes, atlas):
    """Draw road texture + sprites into atlas (in place); returns sprite tables
    like BuildSprites, or None when they do not fit (polygons only)."""
    from PIL import ImageDraw
    SW, HW = K["SW"], K["HW"]
    TEX_Y = K["SH"] - K["TEX_ROWS"]
    E = 1 + K["RUMBLE_W"]
    S = track.pal.slot
    px = atlas.load()
    for c in range(SW):
        l = (c + 0.5 - HW) / HW * E
        lane = any(abs(l - (-1 + 2 * k / track.lanes)) < K["LANE_W"] for k in range(1, track.lanes))
        q = int((l + 1) * 4) if l >= -1 else -1
        for r in range(K["TEX_ROWS"]):
            if abs(l) > 1:
                col = S("rumble2") if r == 1 else S("rumble1")
            elif r >= 2:
                col = S("start1") if (q + r) & 1 else S("start2")
            elif r == 1:
                col = S("lane") if lane else S("road2")
            else:
                col = S("road1")
            px[c, TEX_Y + r] = col
    top = max([b["src"] + b["h"] for b in track.bg] + [0])
    used = sorted({s for objs in track.objs for s, x in objs})
    psc = K["CAMDEPTH"] * HW / K["PLAYERZ"] * K["ROAD_W"]
    ships = [shapes.ship["l"], shapes.ship["c"], shapes.ship["r"]]
    for size in range(40, 15, -8):
        spr = []

        def add(s, body, sc):
            x0, x1, y0, y1 = _shape_box(shapes, s)
            if sc < 0:
                sc = -sc / max(0.01, x1 - x0, y1 - y0)
            # all polygons axis-aligned rectangles: they magnify without jaggies
            rect = all(len(p) == 4 and ((p[0][0] == p[1][0] and p[2][0] == p[3][0] and p[1][1] == p[2][1] and p[3][1] == p[0][1])
                                        or (p[0][1] == p[1][1] and p[2][1] == p[3][1] and p[1][0] == p[2][0] and p[3][0] == p[0][0]))
                       for c, p in shapes.polys[s])
            spr.append(dict(shape=s, body=body, s=sc, up=1000 if rect else K["SPR_UP"], w=int((x1 - x0) * sc) + 3, h=int((y1 - y0) * sc) + 3,
                            ox=int(-x0 * sc + 1.5), oy=int(y1 * sc + 1.5)))
        for s in ships:
            add(s, S("player"), psc)
        for c in range(track.cars):
            add(shapes.ship["rival"], S(f"car{c + 1}"), K["SPR_CAR"] * size / 40)
        for s in used:
            add(s, 0, -size)
        x, y, sh, ok = 0, top, 0, True
        for sp in sorted(spr, key=lambda e: -e["h"]):
            if sp["w"] > SW:
                ok = False
                break
            if x + sp["w"] > SW:
                y, x, sh = y + sh, 0, 0
            if y + sp["h"] > TEX_Y:
                ok = False
                break
            sp["x"], sp["y"] = x, y
            x += sp["w"]
            sh = max(sh, sp["h"])
        if ok:
            break
    if not ok:
        return None
    d = ImageDraw.Draw(atlas)
    d.rectangle([0, top, SW - 1, TEX_Y - 1], fill=0)
    for sp in spr:
        ox, oy = sp["x"] + sp["ox"], sp["y"] + sp["oy"]
        for c, pts in shapes.polys[sp["shape"]]:
            col = sp["body"] if c == -1 else c
            d.polygon([(int(ox + a * sp["s"]), int(oy - b * sp["s"])) for a, b in pts], fill=col, outline=col)
    tab = dict(pl=[0, 1, 2], car=list(range(3, 3 + track.cars)), shape={}, spr=spr, size=size, rows_used=y + sh - top,
               rows_free=TEX_Y - top)
    for k in range(3 + track.cars, len(spr)):
        tab["shape"][spr[k]["shape"]] = k
    return tab


def render_fast(track, shapes, view, atlas, tab, mono=False, fixed=False):
    """RenderFast: returns (RGB image, stats with the firmware command counts)."""
    from PIL import Image, ImageDraw
    SW, SH, HW, HH = K["SW"], K["SH"], K["HW"], K["HH"]
    SEG, CLAMP, TEX_Y = K["SEG_LEN"], K["PIX_CLAMP"], K["SH"] - K["TEX_ROWS"]
    pal, S = track.pal, track.pal.slot
    img = Image.new("P", (SW, SH), 0)
    d = ImageDraw.Draw(img)
    for s, y0, h in track.sky:
        d.rectangle([0, y0, SW - 1, y0 + h - 1], fill=s)
    d.rectangle([0, HH, SW - 1, SH - 1], fill=S("far"))
    apx, ipx = atlas.load(), img.load()
    for b in track.bg:
        x = int(-view.skyOff * b["par"]) % SW
        for r in range(b["h"]):
            for cx in range(SW):
                v = apx[cx, b["src"] + r]
                if v:
                    ipx[(cx + x) % SW, b["top"] + r] = v
    cmds = dict(box=len(track.sky) + 1, tri=0, blit=0, rows=0)
    # projection, runs, crest clip (ProjectTrack + MergeRuns)
    dd, n = view.dd, track.n
    base = int(view.camZ // SEG)
    camOff = view.camZ - base * SEG
    camXw = view.camX * K["ROAD_W"]
    x, dx = 0.0, -track.curve[base % n] * camOff / SEG
    maxy = SH
    N1 = dd + 1
    qS, qX, qY, qW, qSeg, qVis, qClip = [0.0] * N1, [0] * N1, [0] * N1, [0] * N1, [0] * N1, [0] * N1, [SH] * N1
    clamp = lambda v: max(-CLAMP, min(CLAMP, mmround(v)))
    for i in range(N1):
        s = (base + i) % n
        qSeg[i] = s
        cz = i * SEG - camOff
        if cz > K["NEAR_Z"]:
            sc = K["CAMDEPTH"] * HW / cz
            qS[i] = sc
            qX[i] = clamp(HW + sc * (x - camXw))
            qY[i] = clamp(HH - sc * (track.y[s] - view.camY))
            qW[i] = min(CLAMP, mmround(sc * K["ROAD_W"]))
        if i > 0:
            qClip[i - 1] = maxy
        if i > 0 and qS[i - 1] > 0:
            if track.flag[qSeg[i - 1]] & K["F_TUNNEL"]:
                qVis[i - 1] = 1
            elif qY[i] < qY[i - 1] and qY[i] < maxy:
                qVis[i - 1] = 1
            if qVis[i - 1] and qY[i] < maxy:
                maxy = qY[i]
        x += dx
        dx += track.curve[s]
    qRun = [0] * N1
    TS = K["F_TUNNEL"] | K["F_START"]
    i = 0
    while i < dd:
        if not qVis[i] or qS[i] <= 0:
            i += 1
            continue
        mx = 1 if i < K["MERGE2"] else 2 if i < K["MERGE3"] else K["RUMBLE_LEN"]
        f = track.flag[qSeg[i]] & TS
        if f & K["F_START"]:
            mx = 1
        a = (qSeg[i] // K["RUMBLE_LEN"]) & 1
        j = i + 1
        while j < dd and j - i < mx and qVis[j] and (track.flag[qSeg[j]] & TS) == f \
                and ((qSeg[j] // K["RUMBLE_LEN"]) & 1) == a:
            j += 1
        qRun[j - 1] = j - i
        i = j
    qCar = {}
    for c, (cz_abs, cx, col) in enumerate(view.cars):
        cz = (cz_abs - view.camZ) % track.length
        i = int((cz + camOff) // SEG)
        if cz > K["NEAR_Z"] and i < dd:
            qCar.setdefault(i, []).insert(0, (c, (cz + camOff) / SEG - i, cx))
    pf = (K["PLAYERZ"] + camOff) / SEG
    ip = int(pf)
    pf -= ip
    # pass 1: ground boxes + road rows, then one AFFINE
    aU, aV, aDU = [-262144] * SH, [0] * SH, [0] * SH
    tk = 65536 * HW / (1 + K["RUMBLE_W"])
    for i in range(dd - 1, -1, -1):
        if not qRun[i]:
            continue
        n0 = i - qRun[i] + 1
        s, f = qSeg[i], track.flag[qSeg[i]]
        ya, yb = qY[n0], qY[i + 1]
        y0, y1 = max(0, yb), min(SH, ya)
        if y1 <= y0:
            continue
        alt = (s // K["RUMBLE_LEN"]) & 1
        if f & K["F_TUNNEL"]:
            c = S("floor1") if alt else S("floor2")
        else:
            c = S("grass1") if alt else S("grass2")
        d.rectangle([0, y0, SW - 1, y1 - 1], fill=c)
        cmds["box"] += 1
        v = (TEX_Y + 2 + (s & 1)) if f & K["F_START"] else (TEX_Y + 1 - alt)
        h = ya - yb
        dX, dW = (qX[n0] - qX[i + 1]) / h, (qW[n0] - qW[i + 1]) / h
        xc, w = qX[i + 1] + dX * (y0 - yb), qW[i + 1] + dW * (y0 - yb)
        for r in range(y0, y1):
            if w >= 0.5:
                du = int(tk / w)
                aDU[r], aU[r] = du, int(HW * 65536 - xc * du)
            else:
                aU[r], aDU[r] = -262144, 0
            aV[r] = v
            xc += dX
            w += dW
    for r in range(SH):
        if aDU[r] == 0 and aU[r] < 0:
            continue
        cmds["rows"] += 1
        for c in range(SW):
            sx = (aU[r] + c * aDU[r]) >> 16
            if 0 <= sx < SW:
                ipx[c, r] = apx[sx, aV[r]]
    # pass 2: tunnels, objects, ships, portals - immediate
    clipY = [SH]

    def tri_poly(col, pts):
        cmds["tri"] += len(pts) - 2
        d.polygon([(mmround(a), mmround(b)) for a, b in pts], fill=col, outline=col)

    def quad(col, *p):
        tri_poly(col, [(p[k], p[k + 1]) for k in range(0, 8, 2)])

    def box(col, x0, y0, x1, y1):
        # BOX between two corners (either order), clipped to the screen
        x0, x1 = sorted((mmround(x0), mmround(x1)))
        y0, y1 = sorted((mmround(y0), mmround(y1)))
        x0, y0, x1, y1 = max(0, x0), max(0, y0), min(SW, x1), min(SH, y1)
        if x1 > x0 and y1 > y0:
            cmds["box"] += 1
            d.rectangle([x0, y0, x1 - 1, y1 - 1], fill=col)

    def emit(s, ox, oy, sc, body):
        if sc * shapes.ext[s] < 1.5 or sc > 6000:
            return
        pl = shapes.polys[s] if sc >= K["LOD_SC"] else shapes.polys[s][:1]
        for c, pts in pl:
            tri_poly(body if c == -1 else c, [(ox + a * sc, min(clipY[0], oy - b * sc)) for a, b in pts])

    def sprite(sp, x, y, sc):
        e = tab["spr"][sp]
        k = sc / e["s"]
        dw, dh = int(e["w"] * k), int(e["h"] * k)
        if dw < 1 or dh < 1:
            return
        dx, dy = int(x - e["ox"] * k), int(y - e["oy"] * k)
        sh = e["h"]
        if dy + dh > clipY[0]:
            if dy >= clipY[0]:
                return
            sh = max(1, (e["h"] * (clipY[0] - dy)) // dh)
            dh = clipY[0] - dy
        if dx >= SW or dx + dw <= 0 or dy >= SH or dy + dh <= 0:
            return
        cmds["blit"] += 1
        for yy in range(max(0, dy), min(SH, dy + dh)):
            sy = e["y"] + (yy - dy) * sh // dh
            for xx in range(max(0, dx), min(SW, dx + dw)):
                v = apx[e["x"] + (xx - dx) * e["w"] // dw, sy]
                if v:
                    ipx[xx, yy] = v

    def thing(sp, s, x, y, sc, body):
        if sc * shapes.ext[s] < 1.5:
            return
        if sp is not None and sc <= tab["spr"][sp]["s"] * tab["spr"][sp]["up"]:
            sprite(sp, x, y, sc)
        else:
            emit(s, x, y, sc, body)

    TW = K["TUN_W"]
    ships = [shapes.ship["l"], shapes.ship["c"], shapes.ship["r"]]
    for i in range(dd - 1, -1, -1):
        if qS[i] <= 0:
            continue
        s, f = qSeg[i], track.flag[qSeg[i]]
        clipY[0] = qClip[i]
        yb, xb, wb = qY[i + 1], qX[i + 1], qW[i + 1]
        if qRun[i] and f & K["F_TUNNEL"]:
            n0 = i - qRun[i] + 1
            ya, xa, wa = qY[n0], qX[n0], qW[n0]
            alt = (s // K["RUMBLE_LEN"]) & 1
            yca, ycb = ya - qS[n0] * K["TUN_H"], yb - qS[i + 1] * K["TUN_H"]
            # TunnelBoxes: ceiling strip, then the two wall strips over its ends
            la, lb, ra, rb = xa - TW * wa, xb - TW * wb, xa + TW * wa, xb + TW * wb
            box(S("ceil1") if alt else S("ceil2"), la, yca, ra, ycb)
            c = S("wall1") if alt else S("wall2")
            box(c, la, yca, lb, ya)
            box(c, rb, yca, ra, ya)
        ya, xa, wa = qY[i], qX[i], qW[i]
        for sh_, ox in track.objs[s]:
            if not (f & K["F_TUNNEL"]) or abs(ox) < TW:
                thing(tab["shape"].get(sh_), sh_, xa + ox * wa, ya, wa, 0)
        for c, fr, cx in qCar.get(i, []):
            u = wa + (wb - wa) * fr
            thing(tab["car"][c] if c < len(tab["car"]) else None, shapes.ship["rival"], xa + (xb - xa) * fr + cx * u,
                  ya + (yb - ya) * fr, u, S(view.cars[c][2]))
        if i == ip:
            u = wa + (wb - wa) * pf
            k = view.bank + 1
            thing(tab["pl"][k], ships[k], xa + (xb - xa) * pf + view.pX * u, ya + (yb - ya) * pf, u, S("player"))
        if f & K["F_PORTAL"]:
            yca, ycb = ya - qS[i] * K["TUN_H"], ya - qS[i] * K["PORTAL_H"]
            ex, u = K["PORTAL_W"] * wa, TW * wa
            c = S("portal")
            quad(c, xa - ex, ycb, xa - u, ycb, xa - u, ya, xa - ex, ya)
            quad(c, xa + u, ycb, xa + ex, ycb, xa + ex, ya, xa + u, ya)
            quad(c, xa - u, ycb, xa + u, ycb, xa + u, yca, xa - u, yca)
    asg, cen = track.phys_palette(shapes, mono, fixed)
    flat = []
    for k in range(256):
        c = cen[asg[k]] if k < len(asg) else 0xFF00FF
        flat.extend(((c >> 16) & 255, (c >> 8) & 255, c & 255))
    img.putpalette(flat)
    return img.convert("RGB"), cmds
