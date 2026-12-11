#!/usr/bin/env python3
"""Generate a GGC_TOUCH_SCRIPT file from gesture commands given in GAME (landscape) coordinates.

Coordinates are fractions of the game screen (0..1, landscape as the player sees it), converted to the
physical window's normalized coordinates for the given rotation (GGC_ROTATE: 0, 90 or 270), or with
rotation L left as they are for the game to map itself (ldown/lmove/lup lines of the test feed: they
land right whatever the window's rotation).

usage: touchgen.py <rotation> <out-file> <cmd> [args] ...
  at MS                      set the clock (ms since the first frame)
  rot R                      rotation used for the following commands (0, 90, 270)
  resize W H                 resize the window (simulates the shell rotating it)
  wait MS                    advance the clock
  tap U V                    tap
  dtap U V                   double tap
  hold U V MS                long press
  drag U1 V1 U2 V2 MS        one-finger drag
  two U1 V1 U2 V2 DU DV MS   two-finger drag
  pinch U V D0 D1 MS         pinch (finger distance D0 -> D1, fractions of the screen width)
  holdtwo U1 V1 U2 V2 DU DV HOLDMS MS   finger 1 rests HOLDMS, then finger 2 joins and both drag
  twist U V D A0 A1 MS       two fingers D apart turn around U V from A0 to A1 degrees
  twotap U V                 two-finger tap
"""
import sys

def to_window(rot, u, v):
    if rot == 'L':  # logical: the game maps the point itself (ldown/lmove/lup)
        return u, v
    if rot == 90:   # ToLogical(90): u = 1 - wy, v = wx
        return v, 1.0 - u
    if rot == 270:  # ToLogical(270): u = wy, v = 1 - wx
        return 1.0 - v, u
    return u, v

def main():
    rot = sys.argv[1]; rot = rot if rot == 'L' else int(rot); out = sys.argv[2]; a = sys.argv[3:]
    t = 0; lines = []; i = 0
    def ev(kind, finger, u, v):
        x, y = to_window(rot, u, v)
        lines.append(f"{t} {'l' if rot == 'L' else ''}{kind} {finger} {x:.4f} {y:.4f}")
    while i < len(a):
        c = a[i]; i += 1
        f = lambda n: [float(x) for x in a[i:i + n]]
        if c == 'rot':
            rot = int(a[i]); i += 1
        elif c == 'resize':
            w, h = int(a[i]), int(a[i + 1]); i += 2
            lines.append(f"{t} resize 0 {w} {h}"); t += 100
        elif c == 'at':
            t = int(a[i]); i += 1
        elif c == 'wait':
            t += int(a[i]); i += 1
        elif c == 'tap':
            u, v = f(2); i += 2
            ev('down', 0, u, v); t += 60; ev('up', 0, u, v); t += 150
        elif c == 'dtap':
            u, v = f(2); i += 2
            for _ in range(2):
                ev('down', 0, u, v); t += 50; ev('up', 0, u, v); t += 120
        elif c == 'hold':
            u, v, ms = f(3); i += 3
            ev('down', 0, u, v); t += int(ms); ev('up', 0, u, v); t += 150
        elif c == 'drag':
            u1, v1, u2, v2, ms = f(5); i += 5
            steps = max(2, int(ms) // 16)
            ev('down', 0, u1, v1); t += 30
            for s in range(1, steps + 1):
                t += 16; ev('move', 0, u1 + (u2 - u1) * s / steps, v1 + (v2 - v1) * s / steps)
            ev('up', 0, u2, v2); t += 150
        elif c == 'two':
            u1, v1, u2, v2, du, dv, ms = f(7); i += 7
            steps = max(2, int(ms) // 16)
            ev('down', 0, u1, v1); ev('down', 1, u2, v2); t += 40
            for s in range(1, steps + 1):
                t += 16
                ev('move', 0, u1 + du * s / steps, v1 + dv * s / steps)
                ev('move', 1, u2 + du * s / steps, v2 + dv * s / steps)
            ev('up', 1, u2 + du, v2 + dv); ev('up', 0, u1 + du, v1 + dv); t += 150
        elif c == 'holdtwo':
            # finger 1 rests for HOLDMS (long press fires), then finger 2 joins and both drag
            u1, v1, u2, v2, du, dv, holdms, ms = f(8); i += 8
            steps = max(2, int(ms) // 16)
            ev('down', 0, u1, v1); t += int(holdms)
            ev('down', 1, u2, v2); t += 40
            for s in range(1, steps + 1):
                t += 16
                ev('move', 0, u1 + du * s / steps, v1 + dv * s / steps)
                ev('move', 1, u2 + du * s / steps, v2 + dv * s / steps)
            ev('up', 1, u2 + du, v2 + dv); ev('up', 0, u1 + du, v1 + dv); t += 150
        elif c == 'twist':
            # two fingers D apart (fraction of the screen width) around U V, turning from A0 to A1 degrees
            u, v, d, a0, a1, ms = f(6); i += 6
            import math
            aspect = 2340.0 / 1080.0
            steps = max(2, int(ms) // 16)
            def pt(deg, sign):
                r = math.radians(deg)
                return u + sign * d / 2 * math.cos(r), v + sign * d / 2 * math.sin(r) * aspect
            x0, y0 = pt(a0, -1); x1, y1 = pt(a0, 1)
            ev('down', 0, x0, y0); ev('down', 1, x1, y1); t += 40
            for s in range(1, steps + 1):
                t += 16; ang = a0 + (a1 - a0) * s / steps
                x0, y0 = pt(ang, -1); x1, y1 = pt(ang, 1)
                ev('move', 0, x0, y0); ev('move', 1, x1, y1)
            ev('up', 1, x1, y1); ev('up', 0, x0, y0); t += 150
        elif c == 'twotap':
            u, v = f(2); i += 2
            ev('down', 0, u - 0.03, v); ev('down', 1, u + 0.03, v); t += 70
            ev('up', 1, u + 0.03, v); ev('up', 0, u - 0.03, v); t += 150
        elif c == 'pinch':
            u, v, d0, d1, ms = f(5); i += 5
            steps = max(2, int(ms) // 16)
            ev('down', 0, u - d0 / 2, v); ev('down', 1, u + d0 / 2, v); t += 40
            for s in range(1, steps + 1):
                t += 16; d = d0 + (d1 - d0) * s / steps
                ev('move', 0, u - d / 2, v); ev('move', 1, u + d / 2, v)
            ev('up', 1, u + d1 / 2, v); ev('up', 0, u - d1 / 2, v); t += 150
        else:
            sys.exit(f"unknown command {c}")
    with open(out, 'w', newline='\n') as fh:
        fh.write(f"# generated: rotation {rot}\n" + "\n".join(lines) + "\n")
    print(f"{out}: {len(lines)} events, ends at {t} ms")

main()
