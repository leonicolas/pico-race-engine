#!/usr/bin/env python3
"""Static checks for MMBasic programs built on the race engine, and their data.

- block balance: SUB/FUNCTION, multi-line IF, FOR/NEXT, DO/LOOP, SELECT
- every called SUB / FUNCTION exists, with the right number of arguments
- every suffixed variable is declared (DIM/LOCAL/CONST/parameter), since
  the program runs with OPTION EXPLICIT
- a FUNCTION never reads its own name (that would be a recursive call)
- FOR counters inside a SUB/FUNCTION are LOCAL (or parameters)
- a program's data loads (via the Python port): shapes.dat and every
  tracks/*.trk in the program's folder, when that folder has a shapes.dat

There is no MMBasic here, so this catches typos, not firmware behaviour.
usage: check.py [PROGRAM.bas ...]   (default: the engine's diag.bas and bench.bas)
   e.g. python3 racer/engine/tools/check.py racer/racer.bas
Exit status 1 if anything is wrong.
"""
import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import engine as H  # noqa: E402

KEYWORDS = set("""
AND OR NOT XOR MOD THEN ELSE ELSEIF ENDIF END IF FOR TO STEP NEXT DO LOOP WHILE UNTIL
SELECT CASE IS SUB FUNCTION LOCAL STATIC DIM CONST EXIT RETURN GOTO GOSUB OPTION
EXPLICIT DEFAULT NONE BASE PRINT INPUT LINE OPEN CLOSE AS OUTPUT APPEND EOF CLS BOX
TEXT POLYGON PIXEL FRAMEBUFFER CREATE LAYER WRITE COPY WARPH MERGE WAIT MAP SET RESET
MODE LOAD PNG PLAY MODFILE MODSAMPLE CHANGE STOP PAUSE RESUME VOLUME CHDIR ERROR
INC TIMER KEYDOWN DEVICE GAMEPAD USB INFO EXISTS FILE DIR LENGTH INTEGER FLOAT STRING
PI TOP ON OFF LOOPS ARRAY MATH ADD SORT RANDOMIZE RUN CMM2 MEMORY FONT LIST TRIANGLE BLIT
""".split())

BUILTIN_FUNCS = set("""
ABS INT SGN SQR SIN COS TAN ATN EXP LOG RAD DEG MAX MIN VAL LEN ASC FIX CINT RND
LEFT$ RIGHT$ MID$ STR$ CHR$ UCASE$ LCASE$ FIELD$ TRIM$ LTRIM$ RTRIM$ INSTR DIR$ SPACE$ STRING$ HEX$
KEYDOWN DEVICE TIMER EOF RGB INKEY$ CWD$ MM.INFO MM.HRES MM.VRES
""".split())

BUILTIN_BASES = {n.rstrip("%!$") for n in BUILTIN_FUNCS | KEYWORDS} | set("""
LOG ABS ACOS ASIN ATAN2 BIN BOUND CHOICE CWD DATE DAY EVAL FORMAT GPS INKEY JSON LCOMPARE LGETBYTE
LGETSTR LINSTR LLEN LOC LOF MAP MATH MM OCT PEEK PIN PIXEL PORT POS RGB SPRITE TAB TEMPR TIME
TOUCH ASC BYTE INTERRUPT KEY SETPIN TRIANGLE CIRCLE ARC LINE BOX RBOX TEXT CLS PLAY SAVE LOAD
""".split())

TOKEN = re.compile(r'"[^"]*"|[A-Za-z_][A-Za-z0-9_.]*[%!$]?|\S')


def strip(line):
    """Remove a ' comment (outside strings)."""
    out, q = [], False
    for ch in line:
        if ch == '"':
            q = not q
        if ch == "'" and not q:
            break
        out.append(ch)
    return "".join(out).strip()


def load_sources(main):
    files = [main]
    with open(main) as f:
        for line in f:
            m = re.match(r'\s*#INCLUDE\s+"([^"]+)"', line, re.I)
            if m:
                files.append(os.path.join(os.path.dirname(main), m.group(1)))
    src = []
    for p in files:
        if not os.path.exists(p):
            src.append((p, 0, f'#MISSING {p}'))
            continue
        with open(p) as f:
            for i, line in enumerate(f, 1):
                src.append((os.path.relpath(p), i, strip(line)))
    return src


def statements(src):
    for path, no, line in src:
        if not line or line.startswith("#INCLUDE"):
            if line.startswith("#MISSING"):
                yield path, no, line
            continue
        yield path, no, line


def main():
    errs = []
    progs = sys.argv[1:] or [os.path.join(H.ENGINE, "diag.bas"), os.path.join(H.ENGINE, "bench.bas")]
    done = set()
    for prog in progs:
        check_program(prog, errs)
        d = os.path.dirname(os.path.abspath(prog))
        if d not in done and os.path.isfile(os.path.join(d, "shapes.dat")):
            done.add(d)
            check_data(d, errs)
    for e in errs:
        print("ERROR", e)
    print("OK" if not errs else f"{len(errs)} problem(s)")
    return 1 if errs else 0


def check_program(prog, errs):

    def err(path, no, msg):
        errs.append(f"{path}:{no}: {msg}")

    src = load_sources(prog)
    subs, funcs = {}, {}
    globals_, consts = set(), set()
    arrays = set()
    # pass 1: definitions and globals
    gdecls = []
    in_proc = False
    for path, no, line in statements(src):
        if line.startswith("#MISSING"):
            err(path, no, "include file missing")
            continue
        u = line.upper()
        m = re.match(r"(SUB|FUNCTION)\s+([A-Za-z_][A-Za-z0-9_]*[%!$]?)\s*(\((.*)\))?", line, re.I)
        if m:
            name = m.group(2).upper()
            if name.rstrip("%!$") in BUILTIN_BASES:
                err(path, no, f"{m.group(1)} {m.group(2)} has the name of an MMBasic built-in")
            params = [p.strip() for p in (m.group(4) or "").split(",") if p.strip()]
            (subs if m.group(1).upper() == "SUB" else funcs)[name] = len(params)
            in_proc = True
            continue
        if re.match(r"END\s+(SUB|FUNCTION)\b", u):
            in_proc = False
            continue
        if not in_proc:
            if u.startswith("DIM ") or u.startswith("CONST "):
                for name, arr in decl_names(line):
                    gdecls.append((name, None, path, no))
                    (consts if u.startswith("CONST") else globals_).add(name)
                    if arr:
                        arrays.add(name)
                if u.startswith("CONST "):
                    check_const_types(path, no, line, err)

    # pass 2: per-procedure checks
    decls = []                      # (NAME, routine or None, path, line)
    stack = []
    local, cur, cur_name = set(), None, None
    for path, no, line in statements(src):
        if line.startswith("#MISSING"):
            continue
        u = line.upper()
        m = re.match(r"(SUB|FUNCTION)\s+([A-Za-z_][A-Za-z0-9_]*[%!$]?)\s*(\((.*)\))?", line, re.I)
        if m:
            if stack:
                err(path, no, f"{m.group(1)} inside an open block {stack[-1][0]} from line {stack[-1][2]}")
                stack = []
            stack.append((m.group(1).upper(), path, no))
            cur = m.group(1).upper()
            cur_name = m.group(2).upper()
            local = set(p.strip().split("(")[0].upper() for p in (m.group(4) or "").split(",") if p.strip())
            for pname in local:
                decls.append((pname, cur_name, path, no))
            continue
        # block structure
        first = u.split()[0] if u.split() else ""
        def close(kind, what):
            if not stack or stack[-1][0] != kind:
                top = f"{stack[-1][0]} from line {stack[-1][2]}" if stack else "nothing"
                err(path, no, f"{what} closes {top}")
            else:
                stack.pop()
        if re.match(r"END\s+SUB\b", u):
            close("SUB", "END SUB")
            cur = None
            continue
        if re.match(r"END\s+FUNCTION\b", u):
            close("FUNCTION", "END FUNCTION")
            cur = None
            continue
        if re.match(r"IF\b", u) and re.search(r"\bTHEN$", u):
            stack.append(("IF", path, no))
        elif re.match(r"(END\s*IF)\b", u):
            close("IF", "END IF")
        elif first == "FOR":
            stack.append(("FOR", path, no))
            m = re.match(r"FOR\s+([A-Za-z_][A-Za-z0-9_]*[%!$]?)", line, re.I)
            if cur and m and m.group(1).upper() not in local:
                err(path, no, f"FOR counter {m.group(1)} must be LOCAL in {cur_name}")
        elif first == "NEXT":
            close("FOR", "NEXT")
        elif first == "DO":
            stack.append(("DO", path, no))
        elif first == "LOOP":
            close("DO", "LOOP")
        elif re.match(r"SELECT\s+CASE\b", u):
            stack.append(("SELECT", path, no))
        elif re.match(r"END\s+SELECT\b", u):
            close("SELECT", "END SELECT")
        # declarations
        if first in ("LOCAL", "STATIC") or (cur and first == "DIM"):
            for name, arr in decl_names(line[len(first):]):
                decls.append((name, cur_name, path, no))
                local.add(name)
                if arr:
                    arrays.add(name)
        # identifiers
        known = local | globals_ | consts
        toks = TOKEN.findall(line)
        for k, t in enumerate(toks):
            if t.startswith('"'):
                continue
            T = t.upper()
            nxt = toks[k + 1] if k + 1 < len(toks) else ""
            prev = toks[k - 1].upper() if k else ""
            if T in KEYWORDS or T in BUILTIN_FUNCS or T.startswith("MM."):
                continue
            if not re.match(r"[A-Z_]", T):
                continue
            if prev in ("SUB", "FUNCTION"):
                continue
            if T in funcs:
                if cur == "FUNCTION" and T == cur_name and nxt != "=" and k > 0:
                    err(path, no, f"FUNCTION {T} reads its own name (recursive call)")
                continue
            if k == 0 and T in subs:
                n = count_args(toks[1:])
                if n != subs[T]:
                    err(path, no, f"{T} takes {subs[T]} argument(s), called with {n}")
                continue
            if T[-1] in "%!$":
                if T not in known:
                    err(path, no, f"undeclared variable {t}")
            elif k == 0 and nxt not in ("=",) and T not in subs and T not in KEYWORDS:
                err(path, no, f"unknown command or SUB {t}")
            elif T not in known and T not in subs and nxt in ("=", "(") and k == 0:
                err(path, no, f"undeclared name {t}")
    for s in stack:
        err(s[1], s[2], f"{s[0]} never closed")

    # MMBasic names ignore the type suffix: a variable may not share its name
    # with a SUB/FUNCTION, nor with another variable of a different type in
    # the same program (a LOCAL of the same type may hide a global)
    base = lambda n: n.rstrip("%!$")
    routines = {base(n): n for n in list(subs) + list(funcs)}
    seen = {}
    for name, scope, path, no in gdecls + decls:
        b = base(name)
        if b in routines:
            err(path, no, f"variable {name} has the same name as {routines[b]} (MMBasic ignores the suffix)")
        if scope is not None and any(o[1] is None for o in seen.get(b, [])):
            g = next(o for o in seen[b] if o[1] is None)
            err(path, no, f"{name} in {scope} hides the global {g[0]} ({g[2]}:{g[3]}); MMBasic names ignore case")
        for other, oscope, opath, ono in seen.get(b, []):
            if other != name and (oscope is None or scope is None or oscope == scope):
                err(path, no, f"{name} clashes with {other} ({opath}:{ono}): same name, different type")
            elif other == name and scope is None and oscope is None:
                err(path, no, f"{name} is already declared at {opath}:{ono} (DIM/CONST twice; MMBasic names ignore case)")
        seen.setdefault(b, []).append((name, scope, path, no))

    # function calls: arity
    for path, no, line in statements(src):
        for m in re.finditer(r"([A-Za-z_][A-Za-z0-9_]*[%!$])\(", line):
            T = m.group(1).upper()
            if T in funcs and not re.match(r"\s*(SUB|FUNCTION)\b", line, re.I):
                n = count_args(TOKEN.findall(line[m.end() - 1:]), paren=True)
                if n != funcs[T]:
                    err(path, no, f"{T} takes {funcs[T]} argument(s), called with {n}")

    print(f"{os.path.relpath(prog)}: {len(subs)} SUBs, {len(funcs)} FUNCTIONs, "
          f"{len(globals_)} globals, {len(consts)} constants")


def check_data(game, errs):
    try:
        pal = H.Palette()
        shapes = H.Shapes(os.path.join(game, "shapes.dat"), pal)
        print(f"shapes.dat: {len(shapes.names)} shapes, {shapes.npoly} polys, {shapes.nvert} vertices")
        for t in sorted(glob.glob(os.path.join(game, "tracks", "*.trk"))):
            try:
                tr = H.Track(t, pal, shapes, game)
                print(f"{os.path.basename(t)}: '{tr.name}' {tr.n} segments, {tr.nobj} objects, "
                      f"{len(tr.bg)} BG layers, {len(tr.pal.names)} colour names -> "
                      f"{len(set(tr.phys_palette(shapes)[0]))} of 16 colours")
            except H.DataError as e:
                errs.append(str(e))
    except H.DataError as e:
        errs.append(str(e))


def check_const_types(path, no, line, err):
    """CONST takes its type from the value, not the name: CONST A! = 200 is
    an integer constant and the firmware stops with "Conflicting variable
    type". A float constant needs a float value (200.0), and an integer
    constant must not have one (a '/' always gives a float)."""
    body = re.sub(r"^\s*CONST\s+", "", line, flags=re.I)
    for part in re.split(r",(?![^()]*\))", body):
        name, _, expr = part.partition("=")
        name, expr = name.strip(), expr.strip()
        is_float = bool(re.search(r"\d\.\d*|\.\d|\d[eE][-+]?\d|/|[A-Za-z_]\w*!|\bPI\b", expr, re.I))
        if name.endswith("!") and not is_float:
            err(path, no, f"CONST {name} = {expr} is an integer value: write it as a float (e.g. {expr}.0)")
        elif name.endswith("%") and is_float:
            err(path, no, f"CONST {name} = {expr} is a float value for an integer constant")


def decl_names(s):
    """Names declared by a DIM/LOCAL/CONST list (skipping initialisers)."""
    s = re.sub(r"\bLENGTH\s+\d+", "", s, flags=re.I)
    s = re.sub(r"^\s*(DIM|CONST|LOCAL|STATIC)\b", "", s, flags=re.I)
    out, depth, cur = [], 0, ""
    for ch in s + ",":
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        if ch == "," and depth == 0:
            m = re.match(r"\s*([A-Za-z_][A-Za-z0-9_]*[%!$]?)\s*(\()?", cur)
            if m:
                out.append((m.group(1).upper(), bool(m.group(2))))
            cur = ""
        else:
            cur += ch
    return out


def count_args(toks, paren=False):
    """Count top-level comma-separated arguments (empty arguments count)."""
    if paren:
        toks = toks[1:]
    if not toks or (paren and toks[0] == ")"):
        return 0
    depth, n = 0, 1
    for t in toks:
        if t == "(":
            depth += 1
        elif t == ")":
            if depth == 0 and paren:
                break
            depth -= 1
        elif t == "," and depth == 0:
            n += 1
    return n


if __name__ == "__main__":
    sys.exit(main())
