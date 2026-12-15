"""Helpers for designed-toolpath templates (docs/HLSD/designed-toolpaths.md).

A template is a Python module with NAME, DESCRIPTION, PARAMETERS (name -> Param) and design(p), which returns a
Design: the nozzle's path, step by step. Forca turns a Design into G-code for the selected printer and filament
(orca.host.toolpath.export_gcode): it adds the start and end G-code, the filament's temperatures and flow ratio, the
Z offset and Z speed limit, checks the path against the printhead and writes the MD5 line when the printer wants one.

Coordinates are millimetres around the design's origin, which Forca puts at the centre of the bed. Speeds are mm/s.
Plastic is given as a volume (mm^3) per move, so a template says how thick a bead or strand is, not how much
filament to push.

Run a template from Forca's Python (Forca AI's Python tool, or a plugin):

    import sys, orca
    sys.path.insert(0, orca.host.toolpath.templates_dir())
    import forca_toolpath, crown_vase
    forca_toolpath.run(crown_vase, WORK_DIR + "/crown_vase.gcode", height=60)

Nothing here needs Forca except export() and run(): a template's path can be built and inspected in plain Python.
"""
import math
from types import SimpleNamespace

FEATURES = ("Outer wall", "Inner wall", "Overhang wall", "Bottom surface", "Top surface", "Bridge", "Brim", "Skirt",
            "Support", "Custom")


class Param:
    """One number a template exposes: its default, unit, allowed range and what it does."""

    def __init__(self, default, unit="", minimum=None, maximum=None, tooltip=""):
        self.default = default
        self.unit = unit
        self.minimum = minimum
        self.maximum = maximum
        self.tooltip = tooltip


def values_from(template, numbers):
    """values() from plain numbers, as Forca stores them: whole-number parameters become ints again. Names the
    template no longer has are left out."""
    def typed(name, v):
        default = template.PARAMETERS[name].default
        return int(round(v)) if isinstance(default, int) and not isinstance(default, bool) else float(v)
    return values(template, **{k: typed(k, v) for k, v in numbers.items() if k in template.PARAMETERS})


def values(template, **overrides):
    """The template's parameters with `overrides` applied, checked against their ranges."""
    unknown = set(overrides) - set(template.PARAMETERS)
    if unknown:
        raise ValueError(f"{template.NAME} has no parameter {', '.join(sorted(unknown))}; it has "
                         f"{', '.join(template.PARAMETERS)}")
    out = {}
    for name, param in template.PARAMETERS.items():
        v = overrides.get(name, param.default)
        if param.minimum is not None and v < param.minimum or param.maximum is not None and v > param.maximum:
            raise ValueError(f"{name} = {v} is outside {param.minimum}..{param.maximum} {param.unit}")
        out[name] = v
    return SimpleNamespace(**out)


class Design:
    """A designed toolpath: the steps Forca's export takes, built move by move."""

    def __init__(self, name):
        self.name = name
        self.steps = []
        self.pos = None
        self.max_z_speed = 0.0     # mm/s; 0: the printer's Z speed limit
        self.stitch_radius = 0.0   # joints pressed into earlier plastic on purpose, excused by the head check
        self.stitch_depth = 0.0

    # -- moves -------------------------------------------------------------------------
    def travel(self, x, y, z, speed=0.0):
        """Move without plastic. speed 0: the printer's travel speed."""
        self.steps.append(("move", x, y, z, 0.0, speed))
        self.pos = (x, y, z)

    def extrude(self, x, y, z, volume, speed, feature="Outer wall", width=0.0, height=0.0):
        """Move laying `volume` mm^3 of plastic on the way."""
        if self.pos is None:
            raise ValueError("A design starts with a travel: where the first plastic goes has to be known")
        self.steps.append(("move", x, y, z, volume, speed, feature, width, height))
        self.pos = (x, y, z)

    def line_to(self, x, y, z, width, height, speed, feature="Outer wall"):
        """A bead `width` wide and `height` thick, lying on what is below it."""
        volume = math.dist(self.pos, (x, y, z)) * width * max(height, 0.0)
        self.extrude(x, y, z, volume, speed, feature, width, height)

    def strand_to(self, x, y, z, area, speed, feature="Bridge"):
        """A strand of `area` mm^2 cross-section, drawn through the air."""
        self.extrude(x, y, z, math.dist(self.pos, (x, y, z)) * area, speed, feature)

    # -- everything else ---------------------------------------------------------------
    def dwell(self, seconds):
        self.steps.append(("dwell", seconds))

    def fan(self, fraction):
        """Part cooling fan, 0..1."""
        self.steps.append(("fan", fraction))

    def temperature(self, celsius, wait=False):
        """Nozzle to `celsius`."""
        self.steps.append(("temp", celsius, wait, False))

    def temperature_offset(self, delta, wait=False):
        """Nozzle to the filament's printing temperature plus `delta` (0: back to the filament's own)."""
        self.steps.append(("temp", delta, wait, True))

    def retract(self, mm=0.0):
        """Pull the filament back `mm` (0: the filament's retraction length)."""
        self.steps.append(("retract", mm))

    def unretract(self):
        self.steps.append(("unretract",))

    def layer(self, height):
        """Marks a new layer, `height` thick, for the preview's layer slider."""
        self.steps.append(("layer", height))

    def comment(self, text):
        self.steps.append(("comment", text))

    # -- figures -----------------------------------------------------------------------
    def moves(self):
        return [s for s in self.steps if s[0] == "move"]

    def volume(self):
        return sum(s[4] for s in self.moves())

    def time(self):
        """Seconds the moves and dwells take at their own speeds (no acceleration, no Z cap): a lower bound."""
        t, prev = 0.0, None
        for s in self.steps:
            if s[0] == "dwell":
                t += s[1]
            elif s[0] == "move":
                if prev is not None and s[5] > 0:
                    t += math.dist(prev, s[1:4]) / s[5]
                prev = s[1:4]
        return t


# -- shapes -----------------------------------------------------------------------------
def smooth(a, b, x):
    """0 below a, 1 above b, a cosine ease in between."""
    if x <= a:
        return 0.0
    if x >= b:
        return 1.0
    return 0.5 * (1 - math.cos(math.pi * (x - a) / (b - a)))


def profile(points):
    """A radius-by-height curve through (z, radius) points, cosine-blended between them."""
    def radius(z):
        for (z0, r0), (z1, r1) in zip(points, points[1:]):
            if z <= z1:
                return r0 + (r1 - r0) * smooth(z0, z1, z)
        return points[-1][1]
    return radius


def loop_speed(length, min_loop_time, max_speed):
    """Speed (mm/s) for a loop of `length` mm so it takes at least `min_loop_time` s: each layer firms up before the
    next lands on it. Capped at `max_speed`."""
    return min(max_speed, length / min_loop_time)


# -- running in Forca -----------------------------------------------------------------------
def export(design, path, allow_hits=False):
    """G-code for the selected printer and filament, written to `path`. Returns Forca's report (clear, hits, ...)."""
    import orca
    return orca.host.toolpath.export_gcode(design.steps, path, name=design.name, max_z_speed=design.max_z_speed,
                                           stitch_radius=design.stitch_radius, stitch_depth=design.stitch_depth,
                                           allow_hits=allow_hits)


def run(template, path, preview=False, allow_hits=False, **params):
    """Designs `template` with `params`, exports it to `path` and optionally opens it in the G-code preview."""
    design = template.design(values(template, **params))
    report = export(design, path, allow_hits)
    if preview:
        import orca
        orca.host.toolpath.preview(path)
    return report
