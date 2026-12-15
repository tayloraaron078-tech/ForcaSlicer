# Designed toolpaths

A designed toolpath is a print described as the nozzle's own path rather than as a model: every point the tip goes
to, how much plastic it lays on the way and how fast, with pauses, fan and temperature changes in between. A
template, a short Python script, designs the path from a handful of numbers (a vase's height, a lattice's tooth
count), and Forca turns it into G-code for the selected printer and filament. Nothing is sliced.

Designed paths exist for prints a slicer cannot make from a model: walls whose layers are waves or lean over,
strands drawn through the air into a lattice, rims that end on a wave instead of a flat cut. They leave the layer
plane on purpose, which is why every one of them goes through the printhead check before it is written.

## The split between a design and Forca

The design owns its shape: positions, the volume of plastic per move (mm³, so a template says how thick a bead or
strand is, not how much filament to push), speeds, pauses, fan and nozzle temperature changes. A template may set
the nozzle relative to the filament's own temperature, so a "20 °C cooler in the lattice" design works with any
filament.

Forca owns everything that belongs to the printer and filament, so one design prints on any machine:

- the printer's start and end G-code and the filament's start and end G-code, filled in by the placeholder parser
  with the variables a sliced print sets, as far as they mean something without sliced objects (temperatures, the
  bed, the first layer's outline and the adaptive bed mesh over it, layer counts). Start G-code that uses a variable
  only a sliced print has fails with an error that names the G-code block;
- the first-layer temperatures, written as for a sliced print when the start G-code does not set them;
- the filament's diameter and flow ratio, the G-code flavour, relative or absolute E, the Z offset;
- a Z speed limit: a move whose Z part would be faster is slowed as a whole (the design's own limit, else the
  printer's);
- the printhead check and the MD5 line (see nonplanar.md: "Checking a finished toolpath", and the
  `gcode_md5_header` option).

A design's coordinates are around its own origin, which goes to the centre of the printable area. A path that
leaves the printable area or height is refused. The first move must be a travel, since where the plastic starts has
to be known; Forca goes up 2 mm, over the first point and down onto it, from wherever the start G-code left the
nozzle.

## The printhead check

The whole path is checked against the printhead outline before anything is written (`check_toolpath_clearance`).
When the head would reach into plastic printed earlier, the file is not written and the caller learns where, unless
it asks to export anyway. A design that fuses strands on purpose (a lattice node pressed onto the peak below) gives
a stitch radius and depth, and plastic inside that joint is excused. Without a printhead outline in the printer
settings the check has nothing to measure; the result says so (`head_known`), so a caller can warn.

## Preview

The G-code carries feature and layer tags in the form the G-code preview reads: a design marks its layers (a
spiral wall's turns, a lattice's loops) so the layer slider steps through them, and names the feature of each
extrusion (wall, bottom surface, brim, bridge for strands in the air) for the preview's colours. A designed plate's
G-code shows in the preview like any sliced plate's, and a finished file opens there like any G-code file.

## The object on the plate

Right-clicking the plate offers **Add designed toolpath...**: a dialog to pick a template, set its numbers and
check the result, which shows the design's size, plastic, a lower bound for its time and the printhead check on the
selected printer and filament. OK puts it on the plate. **Toolpath parameters...** on the object's menu opens the same
dialog to change it; the object keeps its place.

The object is an ordinary model object with two additions (`ModelObject::forca_toolpath` and
`forca_toolpath_path`): its recipe, the template and every value as JSON, and the path the template made from it.
Its one part is an outline mesh around the path (`designed_toolpath_outline`: the path's convex outline in 1 mm height
bands, joined from the bed to its top), so it shows, places, arranges and is checked against the bed like any model.
The mesh is kept in the design's own coordinates, not centred on itself, so the instance and part transformation place
the design exactly as they place the mesh. The path is not stored in undo/redo: when an undo brings back an object
without it, it is made again from the recipe before the plate is sliced.

A plate with a designed toolpath prints the path, not the mesh: `Print::designed_toolpath` places the path where its
object stands (turned and moved with it), and G-code export writes the designed G-code in place of the sliced layers,
so the preview, the time estimate, export, upload and the MD5 line of post-processing work as for any plate. The mesh
is still sliced on the way; nothing of it is printed. A printhead hit becomes a critical warning on the plate, and a
printer without a printhead outline a note that the path was not checked. The object prints alone on its plate, as one
instance, and can be moved and turned about Z but not scaled, mirrored or tilted: a scale would change the plastic the
design laid out. `Print::validate` says so.

## Templates and the Python API

`orca.host.toolpath` is the Python side: `export_gcode(steps, path, ...)` takes the path as a list of step tuples,
writes the file and returns the check's result; `preview(path)` opens a file in the G-code preview;
`templates_dir()` is the folder of the templates that come with Forca (`resources/toolpath_templates`). Writing and
reading files goes through the plugin audit, as Python's own `open()` would.

`forca_toolpath.py` in that folder is what templates are built with: a `Design` that collects steps (travel,
beads, strands, pauses, fan, temperature, retracts, layer marks), parameter declarations with units and ranges,
profile curves and the loop speed that keeps a minimum loop time. A template is a module with `NAME`,
`DESCRIPTION`, `PARAMETERS` and `design(p)`. Everything but the export runs in plain Python, so a template's path
can be built and inspected outside Forca.

The templates that ship are the S-bend tube (layers that tilt over and back), the crown vase (rippled layers, a
wavy crown rim) and the lattice squeeze toy (a springy waist of saw-tooth strands printed in the air). Their
defaults are prints that came out well on a Flashforge Adventurer 5M with a long nozzle and PETG.

Code: `src/libslic3r/GCode/DesignedToolpath.*`, `Print::designed_toolpath`, `src/slic3r/GUI/ForcaToolpathDesign.*`,
`src/slic3r/plugin/host/PluginHostToolpath.*`, `resources/toolpath_templates/`.
