"""Read a sliced G-code and say whether a blend is actually alternating.

    python tools/blend_check.py "path/to/file.gcode"

The blend feature's whole claim is that a painted region prints on a
DIFFERENT TOOL on alternate layers. That is a claim about G-code, so this
reads the G-code and checks it, rather than trusting the preview or the unit
tests -- both of which can be right while the output is wrong.

What it measures, per layer: how much filament (mm) each tool extrudes.
Only extruding moves count (G1/G2/G3 with E and an X or Y): retracts and the
unretract that follows them are not printing.

Why amounts and not just "which tool came first": on a print that already
uses several colours on every layer, the first tool on a layer says nothing
about the blend. A 1:1 blend shows up in the amounts instead -- the blend's
two tools take turns, so each one's filament goes up and down on alternate
layers (or switches on and off every layer) across the painted height, while
the other colours stay steady.

Which tools to check comes from the G-code itself: Kobra Slicer writes the
blends it was given as '; mixed_filament_defs' (filament 2 = T1). Only a
blend's own tools are checked, against each other, in the blend's own layer
cycle (1:1 = every 2 layers, 1:3 = every 4). Checking every tool against
every other one gave false blends on ordinary multi-colour prints, where
painted geometry alone makes amounts zig-zag layer to layer. A file with no
blend says so and exits 2; '--blend 2,4' or '--blend 2,3:1,3' checks a pair
as if it were defined (to test the checker on a file with no blend).

A working 1:1 blend of T1 and T3 reads like

    layer  19  z  2.05   T1 3.2   T3 41.0
    layer  20  z  2.15            T3 44.9
    layer  21  z  2.25   T1 3.1   T3 41.2

and the summary names T1 alternating on layers 19-..., with T3 as its partner
(it rises on the layers T1 drops). A blend that never takes turns is named
as NOT seen; if none do, the summary says so plainly and exits 1.

It understands the common layer markers; if none are found it falls back to
counting Z moves, and says which it used, because a wrong layer count would
make the rest of the output a lie.
"""
import re
import sys
import collections


LAYER_MARKERS = [
    re.compile(rb";\s*LAYER_CHANGE"),
    re.compile(rb";\s*CHANGE_LAYER"),
    re.compile(rb";\s*LAYER:\s*(-?\d+)"),
    re.compile(rb";\s*layer\s+(-?\d+)", re.I),
]
RE_TOOL = re.compile(rb"^T(\d+)\s*(;.*)?$")
RE_Z = re.compile(rb";\s*Z:\s*([0-9.]+)")
RE_MOVE = re.compile(rb"^G([0-3])\b([^;]*)")
RE_AXIS = re.compile(rb"([XYZE])\s*(-?[0-9.]+)")
RE_G92 = re.compile(rb"^G92\b([^;]*)")
RE_DEFS = re.compile(rb"^;\s*mixed_filament_defs\s*=\s*(.*)$")
RE_IDS = re.compile(r"^\d+(,\d+)+$")

MIN_MM = 0.05          # a tool "prints" on a layer if it lays down more than this
MIN_RUN = 6            # layers in a row before an alternation counts as a blend
ZIGZAG = 0.25          # amount must move this much (fraction) each layer to zig-zag


def read(path):
    """[(z, {tool: mm}, [tools in order])], seen_marker"""
    layers = []
    cur = collections.defaultdict(float)
    order = []
    cur_z = None
    seen_marker = False
    tool = None
    started = False
    relative_e = False
    last_e = 0.0

    def close():
        layers.append((cur_z, dict(cur), list(order)))

    with open(path, "rb") as f:
        for raw in f:
            line = raw.strip()
            if not line:
                continue

            if line.startswith(b";"):
                is_layer = any(rx.match(line) for rx in LAYER_MARKERS)
                if is_layer:
                    seen_marker = True
                    if started:
                        close()
                    started = True
                    cur = collections.defaultdict(float)
                    order = []
                    cur_z = None
                    # a tool selected before the layer's first extrusion
                    # belongs to this layer
                    if tool is not None:
                        order.append(tool)
                    continue
                m = RE_Z.match(line)
                if m:
                    cur_z = float(m.group(1))
                continue

            if line.startswith(b"M83"):
                relative_e = True
                continue
            if line.startswith(b"M82"):
                relative_e = False
                continue
            m = RE_G92.match(line)
            if m:
                for ax, val in RE_AXIS.findall(m.group(1)):
                    if ax == b"E":
                        last_e = float(val)
                continue

            m = RE_TOOL.match(line)
            if m:
                tool = int(m.group(1))
                if not order or order[-1] != tool:
                    order.append(tool)
                continue

            m = RE_MOVE.match(line)
            if not m:
                continue
            axes = dict(RE_AXIS.findall(m.group(2)))
            if cur_z is None and b"Z" in axes:
                cur_z = float(axes[b"Z"])
            if b"E" not in axes:
                continue
            e = float(axes[b"E"])
            de = e if relative_e else e - last_e
            if not relative_e:
                last_e = e
            # printing = extruding while moving in X/Y; a bare E move is a
            # retract or the unretract after one
            if de > 0 and (b"X" in axes or b"Y" in axes or m.group(1) in (b"2", b"3")):
                cur[tool if tool is not None else 0] += de

    if started:
        close()
    return layers, seen_marker


def blends_in(path):
    """The blends the slicer was told about, from '; mixed_filament_defs'.

    Each blend is 'ids;weights;pattern;name[;lighting[;finer]]' with ids the
    1-based filament numbers. Several blends are written one after another
    with the same ';' between them (and sometimes the whole lot in quotes),
    so a new blend is recognised by its ids field: digits with commas,
    followed by a weights field with the same number of entries.

    Returns [(name, {tool: weight})] with tools 0-based (filament 2 = T1),
    or None when the G-code has no such line (not written by Kobra Slicer)."""
    line = None
    with open(path, "rb") as f:
        for raw in f:
            m = RE_DEFS.match(raw.strip())
            if m:
                line = m.group(1).decode("utf-8", "replace").strip()
    if line is None:
        return None
    line = line.strip('"')
    tok = [t.strip() for t in line.split(";")]
    out = []
    i = 0
    while i < len(tok) - 1:
        a, b = tok[i], tok[i + 1]
        if RE_IDS.match(a) and RE_IDS.match(b) and a.count(",") == b.count(","):
            ids = [int(x) for x in a.split(",")]
            wts = [int(x) for x in b.split(",")]
            name = tok[i + 3] if i + 3 < len(tok) and tok[i + 3] else "/".join(a.split(","))
            tools = {}
            for fid, w in zip(ids, wts):
                tools[fid - 1] = tools.get(fid - 1, 0) + w
            if len(tools) >= 2:          # '1,1' = one filament, finer layers only
                out.append((name, tools))
            i += 2
        else:
            i += 1
    return out


def alternating_runs(series):
    """Stretches where a tool's amount goes up/down (or on/off) every layer.
    series: per-layer mm. Returns [(first, last)] layer indices, inclusive."""
    n = len(series)
    flips = [False] * n          # flips[i]: layer i differs the 'wrong way' from i-1
    for i in range(1, n - 1):
        a, b, c = series[i - 1], series[i], series[i + 1]
        on = [x > MIN_MM for x in (a, b, c)]
        if on[0] != on[1] and on[1] != on[2]:          # off/on/off or on/off/on
            flips[i] = True
            continue
        if all(on):
            hi, lo = max(a, c), min(a, c)
            peak = b > hi * (1 + ZIGZAG) and lo > 0
            dip = b < lo * (1 - ZIGZAG)
            if (peak or dip) and (a - b) * (c - b) > 0:  # b is a local peak/dip
                flips[i] = True
    runs, start = [], None
    for i in range(n):
        if flips[i] and start is None:
            start = i
        elif not flips[i] and start is not None:
            if i - start >= MIN_RUN:
                runs.append((start - 1, i))
            start = None
    if start is not None and n - start >= MIN_RUN:
        runs.append((start - 1, n - 1))
    return runs


def differs(a, b):
    """Two layers' amounts of one tool are clearly not the same."""
    if (a > MIN_MM) != (b > MIN_MM):
        return True
    return max(a, b) > MIN_MM and abs(a - b) > ZIGZAG * max(a, b)


def periodic_runs(series, period):
    """Stretches where a tool repeats every `period` layers but not in
    between: a weighted blend (1:3 = period 4). Period 2 is the plain
    alternation test above."""
    if period <= 2:
        return alternating_runs(series)
    n = len(series)
    flags = [False] * n
    for i in range(period, n):
        same = not differs(series[i], series[i - period])
        moves = any(differs(series[i], series[k]) for k in range(i - period + 1, i))
        flags[i] = same and moves
    need = max(MIN_RUN, 3 * period)   # three whole cycles before it counts
    runs, start = [], None
    for i in range(n + 1):
        f = i < n and flags[i]
        if f and start is None:
            start = i
        elif not f and start is not None:
            if i - start >= need and not shorter_cycle(series, start, i, period):
                runs.append((start - period, i - 1))
            start = None
    return runs


def shorter_cycle(series, a, b, period):
    """A tool that repeats every 2 layers also repeats every 4, so a 1:1
    trade elsewhere would pass as a 1:3 blend. A real 1:3 only repeats at
    its own cycle: reject the run if a shorter cycle fits nearly every layer."""
    for q in range(1, period):
        same = sum(1 for i in range(a, b) if not differs(series[i], series[i - q]))
        if same >= 0.75 * (b - a):
            return True
    return False


def partner(series_by_tool, t, run, period=2):
    """The tool that rises on the layers t drops, over the run. In a blend
    with a cycle of `period` layers each tool changes on 2 layers per cycle,
    so that is the share of layers that has to show it."""
    a0, a1 = run
    best, best_score = None, 0
    st = series_by_tool[t]
    for u, su in series_by_tool.items():
        if u == t:
            continue
        score = 0
        for i in range(a0 + 1, a1 + 1):
            dt, du = st[i] - st[i - 1], su[i] - su[i - 1]
            if dt * du < 0 and differs(su[i], su[i - 1]):
                score += 1
        if score > best_score:
            best, best_score = u, score
    if best is None or best_score < (a1 - a0) * 0.6 * 2.0 / period:
        return None
    return best


def main():
    if len(sys.argv) < 2:
        raise SystemExit("usage: blend_check.py <file.gcode>")
    path = sys.argv[1]
    layers, seen_marker = read(path)
    blends = blends_in(path)
    # --blend 2,4 checks a pair as if it were painted (for testing the
    # checker itself on a file with no blend)
    # (weights after a colon: --blend 3,4:1,3)
    if "--blend" in sys.argv:
        arg = sys.argv[sys.argv.index("--blend") + 1]
        ids, _, wts = arg.partition(":")
        ids = [int(x) for x in ids.split(",")]
        wts = [int(x) for x in wts.split(",")] if wts else [1] * len(ids)
        blends = [("forced " + arg, {f - 1: w for f, w in zip(ids, wts)})]

    if not seen_marker:
        print("NO LAYER MARKER FOUND. Layers were inferred from Z moves, so "
              "treat the numbering below as approximate.")
    print("%d layers\n" % len(layers))

    tools = sorted({t for _, mm, _ in layers for t, v in mm.items() if v > MIN_MM})
    series = {t: [mm.get(t, 0.0) for _, mm, _ in layers] for t in tools}

    def row(i):
        z, mm, _ = layers[i]
        zs = "     " if z is None else "%5.2f" % z
        cells = "  ".join(("T%d %6.1f" % (t, mm[t])) if mm.get(t, 0) > MIN_MM
                          else " " * 9 for t in tools)
        return "  layer %3d  z %s   %s" % (i + 1, zs, cells)

    show = min(len(layers), 24)
    for i in range(show):
        print(row(i))
    if len(layers) > show:
        print("  ... %d more" % (len(layers) - show))

    # ---- the question this script exists to answer ----------------------
    print("\nfilament per tool (mm), layers it prints on:")
    for t in tools:
        s = series[t]
        print("  T%d  %9.1f mm  on %d layers"
              % (t, sum(s), sum(1 for v in s if v > MIN_MM)))

    # A blend is two tools taking turns: a run with no partner tool is just
    # the part's own layer-to-layer variation (alternating infill, a wall
    # that comes and goes) on one tool, never a blend.
    if blends is None:
        print("\nno '; mixed_filament_defs' line: not a Kobra Slicer G-code, "
              "so no blend to check against.")
        return 2
    if not blends:
        print("\nNO BLEND of two colours in this G-code (mixed_filament_defs "
              "is empty or finer layers only). Any colour changes above are "
              "ordinary painting.")
        return 2
    print("\nblends defined:")
    for name, ts in blends:
        print("  %s = %s  (%s, repeats every %d layers)"
              % (name, " + ".join("T%d" % t for t in sorted(ts)),
                 ":".join(str(ts[t]) for t in sorted(ts)), sum(ts.values())))

    # Only a blend's own tools are checked, and only against each other:
    # ordinary multi-colour geometry makes amounts zig-zag between layers on
    # any tool, and that is not a blend.
    found = []
    missing = []
    for name, ts in blends:
        period = sum(ts.values())
        sub = {t: series[t] for t in ts if t in series}
        before = len(found)
        for t in sorted(sub):
            for run in periodic_runs(sub[t], period):
                u = partner(sub, t, run, period)
                if u is not None:
                    found.append((t, run, u))
        if len(found) == before:
            missing.append(name)

    if not found:
        print("\nNO TOOL ALTERNATES layer to layer. If a blend was painted, "
              "it is NOT alternating -- the paint, the segmentation or the "
              "fold onto real tools did not take.")
        return 1

    print("\nalternating (a blend's tools take turns, in its layer cycle):")
    for t, (a, b), u in found:
        za, zb = layers[a][0], layers[b][0]
        span = ("z %.2f-%.2f" % (za, zb)) if za is not None and zb is not None else ""
        print("  T%d  layers %d-%d (%d layers) %s  partner T%d"
              % (t, a + 1, b + 1, b - a + 1, span, u))
    for name in missing:
        print("  %s: NOT seen taking turns (not painted, or not working)" % name)
    return 0


if __name__ == "__main__":
    sys.exit(main())
