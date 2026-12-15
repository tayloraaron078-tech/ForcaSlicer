"""Crown vase: a twisted, lobed vase whose layers are waves, ending in a wavy crown rim.

Every layer is a wave instead of a flat ring, so the layer lines ripple. The crests drift one way as the vase rises
while the lobes twist the other way, so the ripples cross the lobes on a diagonal. The wave grows near the top and
the print ends on it: the rim is a crown, not a flat cut, which no planar slicer can make. Printed as a few flat
floor layers with a brim, then one continuous spiral wall.
"""
import math

from forca_toolpath import Design, Param, smooth

NAME = "Crown vase"
DESCRIPTION = "A twisted, lobed vase with rippled layers and a wavy crown rim."

PARAMETERS = {
    "height": Param(80.0, "mm", 10.0, 300.0, "Wall height above the floor, at the wave's centre line"),
    "layer_height": Param(0.20, "mm", 0.08, 0.4, "Layer height"),
    "line_width": Param(0.50, "mm", 0.3, 1.0, "Wall line width"),
    "radius_bottom": Param(22.0, "mm", 5.0, 120.0, "Radius at the floor"),
    "radius_belly": Param(28.0, "mm", 5.0, 120.0, "Radius at the widest point"),
    "belly_at": Param(0.42, "", 0.05, 0.95, "Where the widest point is, as a share of the height"),
    "radius_neck": Param(20.0, "mm", 5.0, 120.0, "Radius at the neck"),
    "neck_at": Param(0.85, "", 0.05, 0.99, "Where the neck is, as a share of the height"),
    "radius_rim": Param(21.5, "mm", 5.0, 120.0, "Radius at the rim"),
    "lobes": Param(6, "", 0, 24, "Lobes around the vase"),
    "lobe_depth": Param(0.08, "", 0.0, 0.3, "Lobe depth, as a share of the radius"),
    "twist": Param(90.0, "deg", -720.0, 720.0, "How far the lobes turn over the height"),
    "waves": Param(6, "", 0, 24, "Wave crests per layer"),
    "wave": Param(0.6, "mm", 0.0, 3.0, "Wave amplitude up the body"),
    "crown": Param(0.85, "mm", 0.0, 4.0, "Wave amplitude at the rim"),
    "crown_from": Param(62.0, "mm", 0.0, 300.0, "Height where the wave starts growing towards the crown"),
    "wave_drift": Param(-120.0, "deg", -720.0, 720.0, "How far the crests move around the vase over the height"),
    "floor_layers": Param(4, "", 1, 20, "Flat floor layers"),
    "brim_loops": Param(4, "", 0, 20, "Brim loops around the first floor layer"),
    "first_layer_speed": Param(15.0, "mm/s", 2.0, 100.0, "Speed of the first floor layer"),
    "floor_speed": Param(25.0, "mm/s", 2.0, 200.0, "Speed of the other floor layers"),
    "min_loop_time": Param(15.0, "s", 0.0, 120.0, "Each wall loop takes at least this long"),
    "max_wall_speed": Param(20.0, "mm/s", 2.0, 200.0, "Fastest wall speed"),
    "floor_fan": Param(128 / 255, "", 0.0, 1.0, "Part cooling fan for the floor after its first layer, 0..1"),
    "fan": Param(1.0, "", 0.0, 1.0, "Part cooling fan for the wall, 0..1"),
}

SEG_PER_TURN = 180
WAVE_START, WAVE_MID_AT = 3.0, 15.0   # the body's wave grows between these heights above the floor
FIRST_WIDTH = 0.55


def design(p):
    d = Design(NAME)
    turns = int(round(p.height / p.layer_height))
    floor_top = p.floor_layers * p.layer_height
    profile = [(0.0, p.radius_bottom), (p.belly_at, p.radius_belly), (p.neck_at, p.radius_neck), (1.0, p.radius_rim)]

    def base_radius(t):
        for (t0, r0), (t1, r1) in zip(profile, profile[1:]):
            if t <= t1:
                return r0 + (r1 - r0) * smooth(t0, t1, t)
        return profile[-1][1]

    def radius(phi, t):
        return base_radius(t) * (1 + p.lobe_depth * math.cos(p.lobes * (phi - math.radians(p.twist) * t)))

    def wave_amp(h):
        return p.wave * smooth(WAVE_START, WAVE_MID_AT, h) + (p.crown - p.wave) * smooth(p.crown_from, p.height, h)

    # Floor: the first layer runs brim first, outside in; later layers alternate, the last ending on the wall line.
    r0 = base_radius(0.0)
    inner = int((r0 - 0.75) / p.line_width)
    for layer in range(p.floor_layers):
        z = p.layer_height * (layer + 1)
        d.layer(p.layer_height)
        ks = list(range(-p.brim_loops if layer == 0 else 0, inner + 1))
        if layer % 2:
            ks.reverse()
        speed = p.first_layer_speed if layer == 0 else p.floor_speed
        width = FIRST_WIDTH if layer == 0 else p.line_width
        if layer == 0:
            d.fan(0.0)
        if layer == 1:
            d.fan(p.floor_fan)
        for k in ks:
            s = (r0 - k * p.line_width) / r0
            segs = max(24, int(SEG_PER_TURN * s))
            ring = []
            for m in range(segs + 1):
                phi = 2 * math.pi * m / segs
                r = s * radius(phi, 0.0)
                ring.append((r * math.cos(phi), r * math.sin(phi)))
            d.travel(ring[0][0], ring[0][1], z)
            feature = "Brim" if k < 0 else "Bottom surface"
            for x, y in ring[1:]:
                d.line_to(x, y, z, width, p.layer_height, speed, feature)
    d.fan(p.fan)

    # Wall: one spiral of wavy layers.
    drift = math.radians(p.wave_drift)
    pts = []
    for i in range(turns * SEG_PER_TURN + 1):
        u = i / SEG_PER_TURN
        t = u / turns
        phi = 2 * math.pi * u
        r = radius(phi, t)
        h = p.layer_height * u
        pts.append((r * math.cos(phi), r * math.sin(phi), floor_top + h + wave_amp(h) * math.sin(p.waves * (phi - drift * t))))
    speeds = []
    for k in range(turns):
        loop = pts[k * SEG_PER_TURN:(k + 1) * SEG_PER_TURN + 1]
        length = sum(math.dist(a, b) for a, b in zip(loop, loop[1:]))
        speeds.append(min(p.max_wall_speed, round(length / p.min_loop_time * 60) / 60) if p.min_loop_time > 0
                      else p.max_wall_speed)
    for i in range(1, len(pts)):
        if i % SEG_PER_TURN == 1:
            d.layer(p.layer_height)
        below = pts[i - SEG_PER_TURN][2] if i >= SEG_PER_TURN else floor_top
        d.line_to(*pts[i], p.line_width, pts[i][2] - below, speeds[min(i // SEG_PER_TURN, turns - 1)])
    return d
