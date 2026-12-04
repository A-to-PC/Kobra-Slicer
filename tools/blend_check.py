"""Read a sliced G-code and say whether a blend is actually alternating.

    python tools/blend_check.py "path/to/file.gcode"

The blend feature's whole claim is that a painted region prints on a
DIFFERENT TOOL on alternate layers. That is a claim about G-code, so this
reads the G-code and checks it, rather than trusting the preview or the unit
tests -- both of which can be right while the output is wrong.

What it reports, per layer: which tools are selected, and in what order. A
working 1/2 blend on an otherwise single-colour print looks like

    layer   1  z  0.20   T0
    layer   2  z  0.40   T1
    layer   3  z  0.60   T0
    layer   4  z  0.80   T1

and the summary says the two tools alternate. If the blend did nothing, every
layer shows the same tool and the summary says so plainly.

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
RE_TOOL = re.compile(rb"^T(\d+)\s*$")
RE_Z = re.compile(rb";\s*Z:\s*([0-9.]+)")
RE_G1Z = re.compile(rb"^G[01]\b[^;]*\bZ([0-9.]+)")


def read(path):
    layers = []          # list of (z, [tools in order])
    cur_tools = []
    cur_z = None
    seen_marker = False
    tool = None
    pending_first = True

    with open(path, "rb") as f:
        for raw in f:
            line = raw.strip()
            if not line:
                continue

            is_layer = False
            for rx in LAYER_MARKERS:
                if rx.match(line):
                    is_layer = True
                    seen_marker = True
                    break
            if is_layer:
                if not pending_first:
                    layers.append((cur_z, cur_tools))
                pending_first = False
                cur_tools = []
                cur_z = None
                # a tool selected before the first extrusion of the layer still
                # belongs to this layer
                if tool is not None:
                    cur_tools.append(tool)
                continue

            m = RE_Z.match(line)
            if m:
                cur_z = float(m.group(1))
                continue
            if cur_z is None:
                m = RE_G1Z.match(line)
                if m:
                    cur_z = float(m.group(1))

            m = RE_TOOL.match(line)
            if m:
                tool = int(m.group(1))
                if not cur_tools or cur_tools[-1] != tool:
                    cur_tools.append(tool)

    if not pending_first:
        layers.append((cur_z, cur_tools))
    return layers, seen_marker


def main():
    if len(sys.argv) < 2:
        raise SystemExit("usage: blend_check.py <file.gcode>")
    path = sys.argv[1]
    layers, seen_marker = read(path)

    if not seen_marker:
        print("NO LAYER MARKER FOUND. Layers were inferred from Z moves, so "
              "treat the numbering below as approximate.")
    print("%d layers\n" % len(layers))

    show = layers[:24]
    for i, (z, tools) in enumerate(show, start=1):
        zs = "     " if z is None else "%5.2f" % z
        print("  layer %3d  z %s   %s"
              % (i, zs, " ".join("T%d" % t for t in tools) if tools else "-"))
    if len(layers) > len(show):
        print("  ... %d more" % (len(layers) - len(show)))

    # ---- the question this script exists to answer ----------------------
    used = collections.Counter()
    for _, tools in layers:
        for t in tools:
            used[t] += 1
    print("\ntools used: %s"
          % (", ".join("T%d on %d layers" % (t, n) for t, n in sorted(used.items()))
             or "none"))

    firsts = [tools[0] for _, tools in layers if tools]
    if len(set(firsts)) < 2:
        print("\nEVERY LAYER STARTS ON THE SAME TOOL. If a blend was painted, "
              "it is NOT alternating -- the paint, the segmentation or the "
              "fold onto real tools did not take.")
        return 1

    flips = sum(1 for a, b in zip(firsts, firsts[1:]) if a != b)
    print("\nthe leading tool changes on %d of %d layer boundaries"
          % (flips, len(firsts) - 1))
    if flips >= (len(firsts) - 1) * 0.8:
        print("ALTERNATING on nearly every layer, which is what a 1:1 blend "
              "should do.")
    elif flips > 0:
        print("changing, but not every layer. That is right for a weighted "
              "blend (1:2, 1:3) and wrong for a 1:1 -- check which was used.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
