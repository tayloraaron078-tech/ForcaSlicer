"""S-bend tube: a single-wall tube printed as one spiral whose layers tilt over and back.

The tube rises straight, its layers tilt over to the lean angle (the tube bends over), it rises leaning, then the
layers tilt back to level (the tube bends upright). The nozzle always points down, so the lean is limited by the
printhead: Forca's head check tells when it is too steep for the printer's head.
"""
import math

from forca_toolpath import Design, Param

NAME = "S-bend tube"
DESCRIPTION = "A single-wall tube whose layers tilt over and back, so the tube bends twice."

PARAMETERS = {
    "radius": Param(15.0, "mm", 5.0, 60.0, "Tube radius"),
    "layer_height": Param(0.20, "mm", 0.08, 0.4, "Layer height along the tube's centre line"),
    "line_width": Param(0.50, "mm", 0.3, 1.0, "Wall line width"),
    "lean": Param(15.0, "deg", 0.0, 30.0, "How far the layers tilt in the leaning part"),
    "straight_in": Param(15, "layers", 1, 500, "Straight layers at the bottom"),
    "tilt_up": Param(80, "layers", 1, 500, "Layers over which the tilt eases in"),
    "leaning": Param(100, "layers", 0, 1000, "Layers at full lean"),
    "tilt_down": Param(80, "layers", 1, 500, "Layers over which the tilt eases out"),
    "straight_out": Param(15, "layers", 0, 500, "Straight layers at the top"),
    "brim_loops": Param(5, "", 0, 20, "Brim loops around the first ring"),
    "first_layer_speed": Param(15.0, "mm/s", 2.0, 100.0, "Speed of the brim and first ring"),
    "min_loop_time": Param(15.0, "s", 0.0, 120.0, "Each loop takes at least this long, so it firms up before the next"),
    "max_wall_speed": Param(20.0, "mm/s", 2.0, 200.0, "Fastest wall speed"),
    "fan": Param(1.0, "", 0.0, 1.0, "Part cooling fan for the wall, 0..1"),
}

SEG_PER_TURN = 120
FIRST_WIDTH = 0.55


def design(p):
    d = Design(NAME)
    lean = math.radians(p.lean)
    a = p.straight_in
    b = a + p.tilt_up
    c = b + p.leaning
    e = c + p.tilt_down
    turns = e + p.straight_out

    def tilt_at(u):
        if u < a:
            return 0.0
        if u < b:
            return lean * 0.5 * (1 - math.cos(math.pi * (u - a) / p.tilt_up))
        if u < c:
            return lean
        if u < e:
            return lean * 0.5 * (1 + math.cos(math.pi * (u - c) / p.tilt_down))
        return 0.0

    # The spiral: the centre climbs one layer per turn along the tilted plane's normal (the plane leans toward +X).
    du = 1.0 / SEG_PER_TURN
    cx, cz = 0.0, p.layer_height
    pts = []
    for i in range(int(turns * SEG_PER_TURN) + 1):
        u = i * du
        th = tilt_at(u)
        phi = 2 * math.pi * (u % 1.0)
        pts.append((cx + p.radius * math.cos(phi) * math.cos(th), p.radius * math.sin(phi),
                    cz - p.radius * math.cos(phi) * math.sin(th)))
        cx += p.layer_height * du * math.sin(th)
        cz += p.layer_height * du * math.cos(th)

    # Brim and first ring, outermost first.
    z = p.layer_height
    d.fan(0.0)
    d.layer(z)
    for k in range(p.brim_loops, -1, -1):
        r = p.radius + k * p.line_width
        ring = [(r * math.cos(2 * math.pi * m / SEG_PER_TURN), r * math.sin(2 * math.pi * m / SEG_PER_TURN))
                for m in range(SEG_PER_TURN + 1)]
        d.travel(ring[0][0], ring[0][1], z)
        for x, y in ring[1:]:
            d.line_to(x, y, z, FIRST_WIDTH, z, p.first_layer_speed, "Brim" if k else "Outer wall")
    d.fan(p.fan)

    # The wall: each point's bead is as thick as the rise over the point one turn below it.
    speed = min(p.max_wall_speed, round(2 * math.pi * p.radius / p.min_loop_time * 60) / 60) if p.min_loop_time > 0 \
        else p.max_wall_speed
    for i in range(1, len(pts)):
        if i % SEG_PER_TURN == 1:
            d.layer(p.layer_height)
        below = pts[i - SEG_PER_TURN][2] if i >= SEG_PER_TURN else p.layer_height
        d.line_to(*pts[i], p.line_width, pts[i][2] - below, speed)
    return d
