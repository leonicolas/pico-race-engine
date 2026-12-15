#!/usr/bin/env python3
"""Render the view from a track segment to a PNG, using the same maths as
the engine (render.inc / fast.inc, via tools/engine.py).

usage: preview.py TRACK.trk SEGMENT OUT.png [--px X] [--dd N] [--mono|--bw]
                  [--scale N] [--cars] [--bank -1|0|1] [--sheet N] [--vga] [--poly] [--shapes FILE] [--ships P,L,R,RIVAL]

--cars     put the opponents a few segments ahead
--sheet N  instead of one view, a contact sheet of N views around the lap
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import engine as H  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("track")
    ap.add_argument("segment", type=int)
    ap.add_argument("out")
    ap.add_argument("--px", type=float, default=0.0)
    ap.add_argument("--dd", type=int, default=60)
    ap.add_argument("--ships", help="PLAYER,LEFT,RIGHT,RIVAL shape names (default: the shape file's SHIPS line)")
    ap.add_argument("--shapes", help="shape file (default: shapes.dat in the folder above the track's)")
    ap.add_argument("--mono", action="store_const", const=1, default=0, help="retro mono (green phosphor)")
    ap.add_argument("--bw", action="store_const", const=2, dest="mono", help="black & white")
    ap.add_argument("--vga", action="store_true", help="fixed VGA palette instead of HDMI MAP")
    ap.add_argument("--scale", type=int, default=2)
    ap.add_argument("--cars", action="store_true")
    ap.add_argument("--bank", type=int, default=0)
    ap.add_argument("--sheet", type=int, default=0)
    ap.add_argument("--poly", action="store_true", help="polygon renderer instead of the fast one")
    a = ap.parse_args()
    from PIL import Image

    pal = H.Palette()
    game = os.path.dirname(os.path.dirname(os.path.abspath(a.track)))
    shapes = H.Shapes(a.shapes or os.path.join(game, "shapes.dat"), pal)
    if a.ships:
        if len(a.ships.split(",")) != 4:
            sys.exit("--ships wants PLAYER,LEFT,RIGHT,RIVAL")
        shapes.set_ships(*a.ships.split(","))
    tr = H.Track(a.track, pal, shapes)
    atlas = H.build_atlas(tr)
    tab = None if a.poly else H.build_fast(tr, shapes, atlas)
    if tab:
        print(f"sprites: {len(tab['spr'])} at {tab['size']} px, {tab['rows_used']} of {tab['rows_free']} free atlas rows")

    def view(seg):
        cars = []
        if a.cars:
            for c in range(tr.cars):
                z = (seg + 9 + c * 4) * H.K["SEG_LEN"] % tr.length
                cars.append((z, -0.45 if c & 1 else 0.45, f"car{c + 1}"))
        v = H.View(tr, seg, px=a.px, dd=a.dd, cars=cars, bank=a.bank, skyoff=seg * 0.7)
        if tab:
            img, st = H.render_fast(tr, shapes, v, atlas, tab, mono=a.mono, fixed=a.vga)
            st["polys"] = st["tri"]
            st["verts"] = f"{st['box']} BOX, {st['blit']} BLIT, {st['rows']} AFFINE rows"
            return img, st
        return H.render(tr, shapes, v, mono=a.mono, atlas=atlas, fixed=a.vga)

    if a.sheet:
        cols = 4
        rows = (a.sheet + cols - 1) // cols
        sheet = Image.new("RGB", (320 * cols, 240 * rows))
        for k in range(a.sheet):
            seg = (a.segment + k * tr.n // a.sheet) % tr.n
            img, st = view(seg)
            sheet.paste(img, ((k % cols) * 320, (k // cols) * 240))
            print(f"seg {seg:5d}: {st['polys']} polys, {st['verts']} vertices")
        out = sheet
    else:
        out, st = view(a.segment % tr.n)
        print(f"{tr.name}: {tr.n} segments, {tr.nobj} objects; seg {a.segment}: {st['polys']} polys, {st['verts']} vertices")
    if a.scale > 1:
        out = out.resize((out.width * a.scale, out.height * a.scale), Image.NEAREST)
    out.save(a.out)


if __name__ == "__main__":
    main()
