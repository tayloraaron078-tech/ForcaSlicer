"""Lattice squeeze toy: a solid cup and an open rim joined by a springy waist of strands printed in the air.

The waist is an hourglass net. Each loop of it is a row of saw teeth: a strand climbs steeply into the air to a
peak, pauses to set, then runs back down at a gentle slope to a node that lands on a peak of the loop below and
fuses to it. The next loop starts on this loop's peaks, so the net climbs loop by loop and its cells spiral round.

Why saw teeth, not zigzags: going up, the strand just printed is below the nozzle, so it may climb steeply. Coming
down, it stands above the tip, and the nozzle's hex reaches out sideways a little above the tip, so the way down
stays gentle. Each loop is as tall as its tooth allows at that radius, so the strands keep their angles where the
waist narrows. Cooling on a long nozzle is weak, so the strands are slow, pause at every peak and node (with a
small retract against ooze) and the nozzle runs cooler in the net. The last tooth of each loop runs level to the
loop's first peak instead of coming down beside it, where the hex would cut into that first rising strand. Two slow
flat loops level the net's top before the rim starts on it.
"""
import math

from forca_toolpath import Design, Param, profile

NAME = "Lattice squeeze toy"
DESCRIPTION = "A cup and a rim joined by a springy, open lattice waist printed in the air."

PARAMETERS = {
    "cup_height": Param(25.0, "mm", 5.0, 150.0, "Height of the solid cup at the bottom"),
    "waist_height": Param(60.0, "mm", 10.0, 200.0, "Height of the lattice waist"),
    "rim_height": Param(25.0, "mm", 2.0, 150.0, "Height of the open rim at the top"),
    "radius_base": Param(35.0, "mm", 10.0, 110.0, "Radius at the floor"),
    "radius_cup": Param(41.0, "mm", 10.0, 110.0, "Radius at the cup's widest point"),
    "radius_ends": Param(39.0, "mm", 10.0, 110.0, "Radius where the waist meets the cup and the rim"),
    "radius_waist": Param(25.0, "mm", 8.0, 110.0, "Radius at the waist's narrowest point"),
    "radius_rim": Param(42.0, "mm", 10.0, 110.0, "Radius at the rim's widest point"),
    "radius_top": Param(41.0, "mm", 10.0, 110.0, "Radius at the top edge"),
    "teeth": Param(24, "", 6, 120, "Saw teeth per lattice loop"),
    "loop_height": Param(2.4, "mm", 0.5, 6.0, "Tallest lattice loop"),
    "rise_angle": Param(50.0, "deg", 20.0, 80.0, "How steeply the strands climb"),
    "descent_angle": Param(20.0, "deg", 5.0, 40.0, "Steepest way down: keep it under the printhead's limit"),
    "strand_area": Param(0.25, "mm2", 0.05, 1.0, "Strand cross-section"),
    "rise_speed": Param(1.2, "mm/s", 0.3, 20.0, "Speed of the climbing strands"),
    "descent_speed": Param(2.0, "mm/s", 0.3, 20.0, "Speed of the strands coming down"),
    "peak_pause": Param(1.5, "s", 0.0, 10.0, "Pause at each peak"),
    "node_pause": Param(0.6, "s", 0.0, 10.0, "Pause at each node"),
    "pause_retract": Param(0.3, "mm", 0.0, 2.0, "Retract during each pause, against ooze (0: none)"),
    "press": Param(0.10, "mm", 0.0, 0.5, "How far a node presses into the peak below, to fuse"),
    "lattice_temperature_drop": Param(20.0, "C", 0.0, 60.0, "The nozzle runs this much cooler in the lattice"),
    "levelling_loops": Param(2, "", 0, 5, "Slow flat loops on the lattice's top before the rim"),
    "levelling_speed": Param(6.0, "mm/s", 1.0, 50.0, "Speed of the levelling loops"),
    "layer_height": Param(0.30, "mm", 0.1, 0.5, "Layer height of the cup and rim"),
    "line_width": Param(0.60, "mm", 0.3, 1.2, "Wall line width of the cup and rim"),
    "brim_loops": Param(4, "", 0, 20, "Brim loops around the floor"),
    "min_loop_time": Param(15.0, "s", 0.0, 120.0, "Each cup and rim loop takes at least this long"),
    "max_wall_speed": Param(35.0, "mm/s", 2.0, 200.0, "Fastest cup and rim wall speed"),
    "max_z_speed": Param(8.0, "mm/s", 1.0, 50.0, "Moves are slowed so Z moves no faster than this"),
}

SEG_PER_TURN = 180
FLOOR = [(0.25, 0.55), (0.30, 0.70)]   # floor layers: (height, line width)
STRAND_STEP = 0.5                      # mm between points along a strand
H_RAMP = [0.6, 1.2, 1.8]               # lattice loops ease in and out at these heights
FIRST_SPEED, FLOOR_SPEED, SHIFT_SPEED = 15.0, 30.0, 5.0


def design(p):
    d = Design(NAME)
    d.max_z_speed = p.max_z_speed
    # Nodes press into the peak below on purpose: excuse that joint in the head check.
    d.stitch_radius = 0.6
    d.stitch_depth = p.press + 0.02
    z_cup = p.cup_height
    z_lat_top = z_cup + p.waist_height
    z_top = z_lat_top + p.rim_height
    radius = profile([(0.0, p.radius_base), (0.6 * z_cup, p.radius_cup), (z_cup, p.radius_ends),
                      (z_cup + p.waist_height / 2, p.radius_waist), (z_lat_top, p.radius_ends),
                      (z_lat_top + 0.6 * p.rim_height, p.radius_rim), (z_top, p.radius_top)])

    def xy(th, r):
        return r * math.cos(th), r * math.sin(th)

    # ---- floor: brim and solid disk, the second layer ending on the wall line --------------------------------
    r0 = radius(0.0)
    z = 0.0
    d.fan(0.0)
    for n, (h, w) in enumerate(FLOOR):
        z += h
        d.layer(h)
        rings = []
        k = -p.brim_loops if n == 0 else 0
        while r0 - k * w > 1.0:
            rings.append(r0 - k * w)
            k += 1
        if n % 2:
            rings.reverse()
        if n == 1:
            d.fan(1.0)
        for r in rings:
            segs = max(24, int(SEG_PER_TURN * r / r0 * 1.5))
            d.travel(*xy(0.0, r), z)
            for m in range(1, segs + 1):
                d.line_to(*xy(2 * math.pi * m / segs, r), z, w, h, FIRST_SPEED if n == 0 else FLOOR_SPEED,
                          "Brim" if r > r0 + 1e-9 else "Bottom surface")

    # ---- spiral walls -------------------------------------------------------------------------------------
    def spiral(z0, z1, theta0, ramp_start):
        turns = max(1, round((z1 - z0) / p.layer_height))
        lay = (z1 - z0) / turns
        n = turns * SEG_PER_TURN
        speeds = []
        for k in range(turns + 1):
            length = 2 * math.pi * radius(min(z1, z0 + lay * (k + 0.5)))
            speeds.append(min(p.max_wall_speed, round(length / p.min_loop_time * 60) / 60) if p.min_loop_time > 0
                          else p.max_wall_speed)
        for i in range(1, n + SEG_PER_TURN + 1):
            if i % SEG_PER_TURN == 1:
                d.layer(lay)
            u = i / SEG_PER_TURN
            flat = i > n
            zi = z1 if flat else z0 + lay * u
            if flat:
                h = lay * (1 - (u - turns))          # the last loop tapers to a flat top
            elif u < 1 and ramp_start:
                h = lay * u
            else:
                h = lay
            d.line_to(*xy(theta0 + 2 * math.pi * u, radius(zi)), zi, p.line_width, h, speeds[min(int(u), turns)])
        return theta0 + 2 * math.pi * (turns + 1)

    # ---- lattice ------------------------------------------------------------------------------------------
    rise_cot = 1 / math.tan(math.radians(p.rise_angle))
    descent_cot = 1 / math.tan(math.radians(p.descent_angle))

    def tooth(zz):
        return 2 * math.pi * radius(zz) / p.teeth

    def target_height(zz):
        return min(p.loop_height, tooth(zz) / (rise_cot + descent_cot))

    def lattice_heights():
        zz = z_cup
        start = []
        for h in H_RAMP:
            h = min(h, target_height(zz + h / 2))
            start.append(h)
            zz += h
        end = [min(h, target_height(z_lat_top - h / 2)) for h in H_RAMP][::-1]
        z_end = z_lat_top - sum(end)
        middle = []
        while zz < z_end:
            h = target_height(zz + target_height(zz) / 2)
            middle.append(h)
            zz += h
        over = sum(middle) / (z_end - sum(start) - z_cup)
        return start + [h / over for h in middle] + end

    def strand(th1, z1, speed, kind):
        x0, y0, z0 = d.pos
        th0 = math.atan2(y0, x0)
        while th1 - th0 > math.pi:
            th0 += 2 * math.pi
        while th0 - th1 > math.pi:
            th0 -= 2 * math.pi
        length = math.hypot((th1 - th0) * radius((z0 + z1) / 2), z1 - z0)
        n = max(1, math.ceil(length / STRAND_STEP))
        for s in range(1, n + 1):
            t = s / n
            zz = z0 + (z1 - z0) * t
            x, y = xy(th0 + (th1 - th0) * t, radius(zz))
            if kind == "move":
                d.travel(x, y, zz, speed)
            else:
                d.strand_to(x, y, zz, p.strand_area, speed)

    def pause(seconds):
        if p.pause_retract > 0:
            d.retract(p.pause_retract)
        d.dwell(seconds)
        if p.pause_retract > 0:
            d.unretract()

    def lattice(theta0):
        hs = lattice_heights()
        step = 2 * math.pi / p.teeth
        zz = z_cup
        th = theta0
        d.temperature_offset(-p.lattice_temperature_drop)
        for k, h in enumerate(hs):
            d.layer(h)
            press = 0.0 if k == 0 else p.press
            rise = min(0.45 * step, h * rise_cot / radius(zz + h / 2))
            for j in range(p.teeth):
                strand(th + rise, zz + h, p.rise_speed, "rise")
                pause(p.peak_pause)
                th_next = th + step
                if j + 1 < p.teeth:
                    strand(th_next, zz - press, p.descent_speed, "descend")
                else:
                    # The seam: coming down here puts the hex into this loop's first rising strand. Run level to
                    # that strand's peak instead; the next loop starts there.
                    strand(th_next + rise, zz + h, p.descent_speed, "descend")
                pause(p.node_pause)
                th = th_next
            th = th + rise
            zz += h
        d.travel(d.pos[0], d.pos[1], zz, SHIFT_SPEED)
        return zz, th

    def levelling(zz, theta0):
        d.temperature_offset(0.0)
        th = theta0
        for k in range(p.levelling_loops):
            zk = zz + p.layer_height * k
            d.layer(p.layer_height)
            for m in range(1, SEG_PER_TURN + 1):
                d.line_to(*xy(th + 2 * math.pi * m / SEG_PER_TURN, radius(zk)), zk, p.line_width, p.layer_height,
                          p.levelling_speed)
            th += 2 * math.pi
        return zz + p.layer_height * max(0, p.levelling_loops - 1), th

    th = spiral(z, z_cup, 0.0, ramp_start=True)
    zz, th = lattice(th)
    zz, th = levelling(zz, th)
    spiral(zz, z_top, th, ramp_start=False)
    return d
