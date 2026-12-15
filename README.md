<div align="center">

<picture>
  <img alt="Forca Slicer logo" src="resources/images/OrcaSlicer.png" width="15%" height="15%">
</picture>

# Forca Slicer

**Another Forca of Orca** — by A.T. Creations · Built for Makers

**Alpha** · Windows 64-bit · Free and open source (AGPL-3.0) · Based on [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer)

[![Latest Release](https://img.shields.io/github/v/release/tayloraaron078-tech/ForcaSlicer?include_prereleases&filter=v*&label=Download%20Latest&style=for-the-badge)](https://github.com/tayloraaron078-tech/ForcaSlicer/releases/latest)

[All releases](https://github.com/tayloraaron078-tech/ForcaSlicer/releases) · [How to test and report](docs/forca/release/TESTING.md) · [Known issues](docs/forca/release/KNOWN_ISSUES.md)

</div>

> **This is an alpha.** Everything below works on the author's printers, but it has not been
> tested on yours yet — that's what this release is for. Keep your normal slicer installed, check the first layers
> of anything important, and please report what you find. Forca keeps its settings in its own folder, so it won't
> change your OrcaSlicer setup.

Forca Slicer is a fork of [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer). It keeps everything that makes
Orca a great slicer and adds:

1. **Regional support interfaces** — a clean, removable release (for example a PETG interface under a PLA part),
   exactly where you choose, instead of everywhere.
2. **A guided Calibration Wizard** — take a filament, or your printer, from untuned to calibrated, step by step,
   inside the slicer.
3. **Print Risks and the plate report** — before you print, see where the sliced plate may fail (overhangs, long
   bridges, parts in mid-air, thin tall parts, small footprints, layers too short to cool) and what to try, and the
   whole plate on one page: checks, time, weight, settings and unsaved changes.
4. **Nonplanar ironing and top surface (experimental)** — iron a gentle slope in one pass that follows the model,
   or print its top as one smooth skin, wherever the printhead stays clear of the print.
5. **Forca Academy (optional)** — a print journal that records every print you send, how it went, and pictures
   from the printer's camera, as plain files on your computer.
6. **Bambu Studio's extra settings** — Bambu Lab profiles and Bambu Studio projects keep settings that OrcaSlicer
   drops, such as Bambu's smarter infill retraction, and projects saved in Forca open in Bambu Studio.
7. **Open Bamboo Networking (optional)** — a one-click switch to an open-source replacement for Bambu Lab's network
   plug-in.
8. **Faster toolpaths** — less travel between parts of a layer, and cooling that times each layer as the Preview
   does.
9. **More for non-Bambu printers** — a status page and camera for stock Flashforge printers, the Snapmaker U1's
   camera on its stock firmware, Fluidd / Mainsail found for you on Klipper printers, and toolchanger fixes.
10. **Forca AI (experimental, optional)** — let *your own* AI assistant, such as Claude, work in the slicer with you,
    under safety rules built into Forca. **Forca has no AI built in:** no AI model, no AI account, nothing sent to an
    AI service. If you don't bring one, there is no AI.
11. **OpenSCAD files** — open a `.scad` model directly, change its Customizer parameters and render it again in
    place, edit it in OpenSCAD or a small built-in editor, and get its colours as filaments. Forca uses your own
    OpenSCAD.
12. **Filament profile import with a review** — bring filament profiles from OrcaSlicer, Bambu Studio and Forca in,
    see what each one changes first, and repair presets whose base is gone.
13. **Designed toolpaths (new)** — print a path designed as the nozzle's own moves instead of a sliced model: tilting
    layers, wavy rims, lattices printed in the air. Pick a template, set its numbers, and Forca checks it against the
    printhead and writes the G-code for your printer.

Plus a set of smaller changes, listed [at the end of this section](#smaller-changes). Projects (`.3mf`) and
printer/filament profiles are OrcaSlicer's formats, so your files open in both.

# What Forca adds

## Regional support interfaces
Give a bounded area of a model its own support-interface **filament**, top-Z **gap** (including a flush 0 mm gap)
and interface layers, while the rest of the supports follow the object's normal settings.

- **Place a box** (support-interface modifier) or **paint the surface** with a dedicated paint tool; each painted
  filament becomes its own region.
- Works with **Grid, Snug, Tree (Slim / Strong / Hybrid) and Organic** supports.
- Paint helpers: Vertical / Horizontal stroke lock and "on overhangs only".

https://github.com/user-attachments/assets/23ea01ea-bb8d-438b-8dfe-0c72c96b8af4

## Calibration Wizard
A per-filament guided flow in its own tab: **Temperature → Max Volumetric Speed → Flow → Pressure Advance →
(flow recheck) → Retraction → Shrinkage → (hole size) → (final check print)**.

- Uses OrcaSlicer's own test prints, with a choice of method where Orca has several.
- Slice & send straight to the printer, or generate only (SD card).
- Progress bar and before/after table; results go into **one new "(calibrated)" filament preset** — your starting
  preset is never changed.
- **Flow by weight:** a third Flow Rate method weighs a printed solid plate on a 0.01 g scale against what its slice
  says it should weigh, with an optional 1 m filament weighing that checks the density first.
- **Hole size (optional):** prints a bar with 3–20 mm holes; from the diameters you measure it suggests X-Y hole
  compensation in mm and in % of size, and puts both into your process preset (unsaved, so you decide).
- **Printer calibration**, once per printer and nozzle: **Input Shaping** (frequency, then damping), **Cornering**
  and **VFA**. The result page turns the height you measure on the tower into the value, and you choose whether it
  updates your printer preset (with a backup you can restore) or goes into a new "(calibrated)" printer preset.
- Translated into all of OrcaSlicer's 22 languages.

<img width="1906" height="1026" alt="Screenshot 2026-10-03 210209" src="https://github.com/user-attachments/assets/d9b69b5b-ec0a-406b-acbf-ba388dec8257" />
  
## Print Risks
**View → Print Risks** lists where the sliced plate may fail: overhangs that reach farther than the support threshold
angle allows, bridges longer than Max bridge length, parts that start in mid-air, thin tall parts, small footprints
and layers too short to cool, each with whether support (or a brim) takes care of it. Select one to see what to try
and jump to its layer; numbered markers show them on the Preview. The **Plate report** (View → Plate Report) puts the
whole plate on one page: fixed-rule checks, print time and weight, size and position, key settings and unsaved
changes. "Before you print" counts both. **[The Print Risks guide](docs/forca/guides/print-risks.md)**

## Nonplanar ironing and top surface (experimental)
On a gentle slope, **Nonplanar ironing** irons all the layer steps in one pass that follows the model, and
**Nonplanar top surface** prints the top of the slope as one skin over them (Quality > Ironing). Both need the
printhead's outline in the printer settings, so Forca knows how steep a slope the nozzle can follow without the
printhead touching the print (filled in for the Flashforge Adventurer 5M), and they warn where a slope is too steep.
One object per plate, no supports. **[The nonplanar guide](docs/forca/guides/nonplanar.md)**

## Designed toolpaths (new)
Some prints are better designed as the nozzle's path than sliced from a model: a tube whose layers tilt, a vase with
rippled layers and a wavy rim, a squeeze toy whose waist is a lattice printed in the air. Right-click the plate >
**Add designed toolpath...**, pick a template, set its numbers and check the result (size, plastic, time and whether
the printhead stays clear) before it goes on the plate. Slicing the plate writes that path as G-code for the selected
printer and filament, with the usual preview, export and upload. Three templates come with Forca; Python plugins can
design their own (`orca.host.toolpath`). It needs a correct printhead outline, and isn't saved in projects yet.

## Forca Academy (print journal, off by default)
Turn it on in **Preferences → Forca Academy** and every print Forca sends gets its own folder in
`Documents\Forca Academy` (or a "Forca Academy" folder in a place you choose): the printer, presets and filaments (on Bambu printers, the AMS
tray each one came from), the settings you changed, the estimates and a picture of the plate. While the print runs,
Forca follows it to the end — on Bambu, Klipper (Moonraker) and stock Flashforge printers — and records how it ended,
with pictures from the printer's camera along the way and at the end. **File → Print Journal** lists your prints:
mark each one Success / Partial / Failed with quick tags (stringing, warping, layer shift, ...) and a note, and add
your own photos. "Add a print" records prints Forca didn't send, such as SD-card prints. Everything is plain JSON and
Markdown on your computer, readable by you or an AI you choose; nothing is uploaded, and printer keys and access codes
are never stored.

**Insights** in the Print Journal group your prints by printer, filament or process (how many went well, partly or
failed, the most common problem, the last failure). And when you send a print, **"Before you print"** shows how
earlier prints with the same printer and filament went, the settings you changed and didn't save, and the values that
most often decide a print (layer height, infill, supports, brim, temperatures, max flow). It works without the
journal too (then without the history), and it never stops a print from being sent.

Select two prints and press **Compare** to see what differed between them (presets, every setting, estimates,
outcome), and save the pair as an **experiment** to record which change worked. When the same problem keeps coming
back with one printer and filament, Insights point it out as a **possible pattern** and help you turn it into a
**lesson**, or **plan an experiment**: pick one setting and a few values to try, and Forca builds a test plate with
one copy per value (the current value as copy A) to print and compare. After printing, Forca asks how each copy
came out, proposes the winner and can put the winning value into your preset. A print that came out well becomes a
**recipe**: its settings saved as new presets to print with again. Forca also writes a starter **playbook** for each problem (likely causes, checks, and the Forca settings
and calibration tests for it) and keeps a summary block on the folder's INDEX page. Forca proposes; you decide what
goes into your lessons.

## Bambu Studio settings
Bambu Lab's profiles and Bambu Studio projects use settings OrcaSlicer doesn't know, so Orca quietly drops them.
Forca understands them, ported from Bambu Studio's open-source code. Prints on other printers don't change unless you
use the new settings.

- **"Reduce infill retraction"** is Disabled / Auto / Enabled, with a filament **"Metal stickiness"** setting: on
  Bambu printers PLA skips retraction inside infill, while sticky filaments (PETG, PCTG, PA, TPU) retract again, as
  in Bambu Studio. (OrcaSlicer retracted on nearly every infill travel on Bambu printers, which made prints slower.)
- **First-layer infill line width**, **filament overhang and bridge speeds**, **short-travel acceleration**, **slow
  down by height**, **pre-start fan time**, **support ironing inset / direction / speed**, **cooling slowdown logic**
  and **"Avoid crossing walls - Includes support"**. (Top / bottom paint penetration layers, which Forca ported
  first, are now part of OrcaSlicer itself.)
- Four settings Bambu Studio names differently are kept when you open its projects and profiles, and opening a newer
  Bambu Studio project lists any settings Forca still doesn't know (OrcaSlicer only writes them to its log).
- **P2S and X2D** print outer walls clockwise, as Bambu Studio does on those printers.
- **Sub-top surface pattern** (Bambu Studio 2.8.3): its own pattern for the solid layer that holds up a visible top
  surface, so fast internal solid infill can keep a smooth foundation under the top (Strength page). It stays the
  internal solid pattern until you pick one.
- **Spiral ironing** (Bambu Studio 2.8.3): Ironing pattern "Archimedean Chords" irons each top surface in a spiral
  from its centre outwards, for round caps, badges and broad cosmetic tops.
- **Joined monotonic lines** (Bambu Studio's top surface joins, Strength page, on by default): with the Monotonic line
  pattern the nozzle moves to the next line without extruding, at the surface's own speed and acceleration, instead of
  a travel for every line. A top surface prints faster (about 3 minutes less on a one-hour Bambu H2S plate).
- **Scarf seams per filament**: a filament can set its own scarf joint seam (Setting Overrides page), so a silk PLA
  gets a scarf while the rest of the plate doesn't, and Bambu Studio filament profiles keep theirs when imported. Unset,
  the process setting applies as before.

## Open Bamboo Networking (optional)
**Preferences → Bambu network plug-in → "Network plug-in source"** switches between Bambu Lab's network plug-in and
[Open Bamboo Networking](https://github.com/ClusterM/open-bamboo-networking), an open-source replacement that, in
our tests, didn't have the crash Bambu's plug-in sometimes has after sending a print. It needs your printers in
**LAN-only mode with Developer Mode on**, and you lose Bambu's cloud features; Forca explains this before switching,
downloads it from its GitHub releases, checks the file, and keeps the previous version so you can roll back. A switch
takes effect after you close and reopen Forca. Once chosen, it stays chosen when Forca moves to a newer Bambu plug-in
version: Forca puts the matching Open Bamboo Networking build in place at start-up (or asks to download it). Bambu
Lab's plug-in stays the default, and if it ever crashes Forca, the Device tab offers Open Bamboo Networking once.

## Faster toolpaths
- **Shorter travel moves:** Forca orders islands, infill and support so the nozzle travels less between them (up to
  2.5% less travel on test models; print time is never longer).
- **More accurate minimum layer time:** the cooling slowdown times each layer as the Preview does, acceleration and
  braking included, so small layers get the cooling time they're set to without being slowed more than needed. A
  `G4` dwell in your custom G-code counts toward that layer time too, and so does the tool change time on a
  toolchanger.

## Non-Bambu printers
- **Stock Flashforge printers** (Adventurer 5M / 5X ...) have no web interface, so their Device tab used to show
  "refused to connect". Forca shows its own status page instead: state, file, progress, layer, times, temperatures,
  filament, Pause / Resume / Stop and the light, "Plate is clear" after a print, and the camera live. It needs the
  printer's access code (from its screen) in the printer's network settings.
- **Klipper printers:** a **Search** button in the network settings finds Fluidd or Mainsail on the printer for the
  Device tab, and a printer set up with Moonraker's port 7125 now opens Fluidd / Mainsail instead of Moonraker's API.
- **Snapmaker U1 camera on stock firmware:** the U1's camera only takes pictures while an app keeps asking, which
  until now only Snapmaker's own apps did. Forca does it while the U1's Device tab is open, so Fluidd shows the camera
  live, and Forca AI and Forca Academy get fresh pictures from it. The first time, Forca shows the one Fluidd setting
  it needs.
- **Toolchangers:** the part fan is set again after every tool change, so the new tool gets it (firmware that
  doesn't carry the fan over left it at the old tool's speed), and a tool parked at its idle temperature heats up
  again when it is picked. The tool change time counts toward the minimum layer time.
- **Filament sync from Happy Hare and Moonraker lane data** (*experimental*) includes an OrcaSlicer fix, now part of
  OrcaSlicer itself, for Happy Hare printers whose lane data is still empty; a lane's own filament id picks the preset. On some setups (KX-Bridge) filaments can still land in the wrong slots or come in as generic
  presets; a fix is in testing.

## Forca AI (experimental, off by default)
**Bring your own AI — or don't.** Forca doesn't contain an AI and doesn't need one. Forca AI is only a door that
*your* AI app can use, and it stays shut unless you open it: while it's off, the connection isn't running at all,
and Forca works exactly like a slicer with no AI. You choose which AI to use (Claude Code, Claude Desktop, or any
other app on your computer that supports MCP, with a cloud or local model), and your account and data stay with that app.

When you do turn it on, it lets an AI assistant (Claude Code, or any app that speaks MCP) see and operate Forca — load and arrange models,
choose presets, add support regions, paint filament colours, support and seam areas, slice and read the results
(including the Print Risks list and the plate report's checks), save a copy, and pick a model at random from a folder
you choose. For printers you choose, it can read status and take a camera snapshot over your local network: Bambu,
Klipper (Moonraker) and stock Flashforge printers.

Built-in rules the AI cannot switch off:
- It **never saves over your files or presets** — its saves get new "(Claude <date>)" names.
- It **never prints on its own** — it can only ask; you approve on a card in Forca, then send as usual.
- It only sees the printers you tick, runs only on your computer, and needs a key you give it.

Only you can relax the first two, by choosing the **Advanced** level in the Forca AI window: then the AI may save over
your files and presets (Forca keeps a backup copy of each in `Documents\Forca AI\Backups`), and a print request opens
the print dialog without a card. You still press Send yourself — unless you also give the AI a **print grant**: up to
a number of prints, on printers you tick (Bambu, Klipper or Flashforge), for a few hours. Within it Forca sends the AI's print itself, only to an idle
printer whose bed you marked clear, after a 10-second countdown you can cancel. A grant can name the files to print
(with copies and a note), so the AI does the whole job and prints nothing else. At Advanced the AI can also run
Python scripts inside Forca, which may write only in their own folder (**Install NumPy** in the Forca AI window adds
NumPy for them).

With the print journal on, the AI can also read it, including the Insights and a comparison of two prints, so it sees
the same patterns you do. One key works for every Forca you run on your computer, and the Forca AI window is
translated into all 22 languages. The window gives the Claude Code command and the settings for Claude Desktop,
Codex (ChatGPT) and any other MCP app (for example LM Studio with a local model), and apps that can only start a
local program use `forca-mcp.exe`, which comes with Forca;
[the Forca AI guide](docs/forca/guides/forca-ai.md) has the steps.

See [SECURITY.md](SECURITY.md) for how it's protected.

<table>
  <tr>
    <td><img src="https://github.com/user-attachments/assets/162c2f1a-9dfe-47eb-952c-39b18ed9629d" width="100%" alt="Screenshot 210254"></td>
    <td><img src="https://github.com/user-attachments/assets/31153daf-cfd9-4cf7-8050-541eeba3229c" width="100%" alt="Screenshot 210332"></td>
  </tr>
</table>

## OpenSCAD files
Open a parametric OpenSCAD model (`.scad`) with **File → Import** or by dropping it on the window: Forca has your
OpenSCAD render it and puts the model on the plate, named after the file. Right-click it → **OpenSCAD parameters...**
shows the file's Customizer (groups, captions, dropdowns, checkboxes) inside Forca; **Render model** replaces the model
in place, keeping its position, modifiers and per-part settings, as one undo step. The project remembers the file, its
text and your values, so it re-renders on another computer or after the file is renamed. **Edit source...** opens the
file in a small editor with OpenSCAD's messages under it and the lines with a problem marked, for a quick fix without
leaving Forca. **Edit in OpenSCAD** opens it in OpenSCAD itself, and Forca offers to render it again when you save
there; **File → Import → New OpenSCAD model...** starts one from a starter file. A model's `color()`s become the
closest filaments, painted on its faces, and with [Forca AI](#forca-ai-experimental-off-by-default) your own AI
assistant can design a part in OpenSCAD and render it onto the plate.

Forca doesn't include OpenSCAD: it runs the one you install (a development snapshot from 2025 or later; choose it in
**Preferences → Files → OpenSCAD**). **[OpenSCAD in Forca: the guide](docs/forca/openscad.md)** shows every step.

<img width="649" alt="OpenSCAD parameters in Forca" src="docs/forca/images/openscad/parameters.png" />

## Filament profile import
**File → Import → Import Configs** (or dropping the files on the window) now shows a review before anything is saved:
for each filament profile from OrcaSlicer, Bambu Studio or Forca, the preset it's based on (with a suggestion when Forca
doesn't have it), the printer it's for, and which settings it changes, which Forca names differently and which Forca
doesn't have (those are kept in the preset's notes). Bambu Studio preset bundles (`.bbsflmt`, `.bbscfg`) import too.
When a filament preset of yours can't load because the preset it was based on is gone, Forca says so at start-up and
lets you pick a new one.

## Smaller changes
- **Organic supports with a variable layer height:** adaptive, smoothed or painted layer heights and height ranges
  with their own layer height now slice with Organic supports (OrcaSlicer refuses them). The supports print on the
  object's layers, branches lean no more than the support angle on thin layers, and the top and bottom Z distances
  stay the same in mm.
- **Slowdown recovery layers** (filament, Cooling): after a layer slowed down for cooling, the speed comes back over
  this many layers instead of at once, so a wide part above a thin neck doesn't show a band. Off by default.
  [Cooling slowdown](docs/forca/guides/cooling.md) also explains Consistent surface, which keeps the outer wall at speed.
- **Projects saved in Forca open in Bambu Studio**, per-filament scarf seams included.
- **Favourite settings:** right-click a process setting's name and choose **Add to favorites** (or click its star in the
  search results) to put it on a **Favorites** page, first in the process settings. A preference of yours, not part of any preset.
- **Its own settings folder** (`%APPDATA%\ForcaSlicer`). On first start Forca offers to copy your OrcaSlicer
  settings; it never changes OrcaSlicer's.
- **No Orca Cloud and no OrcaSlicer update server.** Forca doesn't sign in to or sync with Orca Cloud (the OrcaSlicer
  team's service); your presets stay on your computer. It checks only its own GitHub releases for a newer Forca (not
  in Stealth mode), and bug reports and release links go to Forca, never to the OrcaSlicer team. Bambu Cloud is not
  affected.
- **Import dialog file-type list:** "Supported files", "Model files without 3MF", 3MF, STL, STEP or OBJ; Forca
  remembers your choice. "Replace with 3D file" (right-click > More) has the same list and remembers its own choice.
- **Pause in the middle of a layer, at a colour change:** in the Preview, move the bottom slider to a colour change,
  right-click its handle and choose **Add Pause at Color Change**. The print stops after the old colour, before the
  filament change, so you can clean strings first; the change and its purge run after you resume. The layer slider
  marks the layer, and either slider's right-click menu deletes the pause.
- **A pause or colour change left above the top of a print** (for example from a taller model the project used to
  hold) no longer fires on the last layer. The layer slider hides such marks, so they couldn't be seen or removed.
- **The input shaping and cornering calibrations switch off overhang slowdown**, so it can't skew those tests.
- **The Max Volumetric Speed test stays on the bed:** its first layer is a thin-walled outline, as in Bambu Studio.
- **A print the printer refused ("Printer is busy") no longer counts as sent.**
- **The installer can create a desktop icon** and start Forca when it's done ("Launch Forca Slicer").
- **When a filament uses its own overhang speeds** ("Override overhang speed"), the process Speed page says so under
  "Overhang speed", naming those filaments.
- **Web sites opened in the Home tab can't control Forca:** only Forca's own home page can send it requests.
- **Filament overrides per object:** an object can have its own retraction (length, speeds, z-hop), pressure
  advance and max volumetric speed, and when printing by object also its own nozzle temperatures and fan speeds (right-click an object > Edit Process Settings > Others > Filament overrides), so two copies on one plate
  can test two values.
- **X-Y hole compensation (% of size)** (Quality > Precision): holes grow or shrink by a percentage of their own
  diameter, on top of the fixed X-Y hole compensation, so small and large holes can both come out right.
- **Reset Forca data** (Preferences, the Forca AI window or the Print Journal): start again with a fresh print
  journal, Forca AI, AI-saved projects, Calibration Wizard history, or all of Forca as on a fresh install. Nothing is
  deleted: it all moves to `Documents\Forca reset backups`.
- **Clearer logs for Klipper (Moonraker) connection problems:** a failed server, lane data or Happy Hare query logs
  the address, which server answered and the start of its reply (never the API key).
- **Bambu Studio filament profiles with "nil" values import.** Bambu Studio writes "nil" where a nozzle variant
  keeps its base profile's value; OrcaSlicer rejected such files (many H2S, H2D and X1E profiles) and even deleted
  them from its user folder at start-up. Forca takes the base profile's value.
- **The import result says why a file wasn't imported** (unreadable, base profile missing, or a system profile has
  its name) instead of always suggesting a missing printer.


# Install (Windows)
Download one of these from [Releases](https://github.com/tayloraaron078-tech/ForcaSlicer/releases):
- **Installer** — `Forca_Slicer_<version>_win64_setup.exe`: installs to Program Files, adds a Start-menu entry
  (and a desktop icon if you tick it) and an uninstaller.
- **Portable zip** — `Forca_Slicer_<version>_win64_portable.zip`: unzip anywhere (for example `C:\Forca Slicer`)
  and run `forca-slicer.exe` in the `ForcaSlicer` folder. Nothing is installed.

Then:
- The installer and the app are code-signed; Windows should show **Aaron Taylor** as the publisher. While the
  certificate is new, Windows may still show "Windows protected your PC": click **More info → Run anyway**.
  (Compare the SHA-256 on the release page if you want to be sure the file is ours.)
- On first start, Forca can copy your OrcaSlicer settings. It copies — your OrcaSlicer folder is never changed.
- Forca checks this repository's releases for a newer Forca when it starts (not in Stealth mode); nothing else is
  sent.

macOS and Linux builds are not available yet.

# Report problems and ideas
Please use [GitHub Issues](https://github.com/tayloraaron078-tech/ForcaSlicer/issues/new/choose) (the forms ask for exactly what's
needed) and [Discussions](https://github.com/tayloraaron078-tech/ForcaSlicer/discussions) for questions. **Please don't report Forca
problems to OrcaSlicer** — if it's a Forca build, report it here even if you think the bug is Orca's; we'll
forward it upstream if it is. The [tester guide](docs/forca/release/TESTING.md) explains what's most useful.

# How Forca is developed
Forca is developed in a private repository, and each release is published here as a single commit on top of
OrcaSlicer's history. That's why you'll see one commit per release rather than the day-to-day work: experiments,
features that don't pan out, and work in progress stay private until they're tested and ready.

Every release is the complete source code of what you download (AGPL-3.0), and the [changelog](CHANGELOG.md)
describes everything that changed.

**Contributing:** bug reports, ideas and feedback are very welcome in
[Issues](https://github.com/tayloraaron078-tech/ForcaSlicer/issues) and
[Discussions](https://github.com/tayloraaron078-tech/ForcaSlicer/discussions). Pull requests are welcome too; since
the public history is release-only, accepted changes are brought into the development repository and ship in the
next release, with credit to you.

# Built on OrcaSlicer
Everything not listed above is OrcaSlicer, and Orca's documentation applies:
<https://www.orcaslicer.com/wiki>. Forca is built on OrcaSlicer's 2.5.0 development line (merged up to 25 October
2026, the code OrcaSlicer is releasing as 2.5.0-alpha) and merges newer Orca occasionally, not continuously. That includes OrcaSlicer's own experimental
**Design (CAD) tab**, which stays off until you enable it in Preferences.

Open-source slicing is built on a tradition of collaboration and attribution: [Slic3r](https://github.com/Slic3r/Slic3r)
(Alessandro Ranellucci and the RepRap community) → [PrusaSlicer](https://github.com/prusa3d/PrusaSlicer) →
[Bambu Studio](https://github.com/bambulab/BambuStudio) and [SuperSlicer](https://github.com/supermerill/SuperSlicer)
→ [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer). Forca continues that chain. Full credit and thanks to
SoftFever and the OrcaSlicer community, and to everyone upstream of them. Forca is not affiliated with or endorsed
by OrcaSlicer or Bambu Lab.

# Building from source
See [OrcaSlicer — How to build](https://www.orcaslicer.com/wiki/how_to_build); it applies unchanged. Forca's own
code builds as part of the normal build (its GUI files are a separate `forca_gui` library inside the same CMake
project), so there are no extra steps. Windows quick reference: `build_win.bat -d` once for dependencies, then
`build_win.bat -s` (together about an hour on a recent PC; add `--tests` for the unit tests, `build_win.bat -h` lists
every option). `build_forca_release.ps1 -Config Release` packages a portable zip; add `-Installer` for the installer
(needs [NSIS](https://nsis.sourceforge.io/)). Maintenance notes (upstream merges, the blue retint) are in
[`docs/forca/`](docs/forca/README.md).

# License
- Forca Slicer is licensed under the **GNU Affero General Public License v3.0**, the same as OrcaSlicer. The complete
  source for every release is in this repository (and attached to each GitHub release).
- Forca includes a pressure advance pattern test adapted from Andrew Ellis' generator (GPL-3.0), itself adapted from
  Sineos' generator for Marlin (GPL-3.0).
- The **Bambu network plugin** is proprietary software from Bambu Lab, downloaded separately and optional; it
  provides Bambu printer features (device control, camera).
- **Open Bamboo Networking** ([github.com/ClusterM/open-bamboo-networking](https://github.com/ClusterM/open-bamboo-networking),
  AGPL-3.0) is an optional open-source replacement for that plug-in. Forca downloads it only if you choose it in
  Preferences.
- **OpenSCAD** (GPL-2.0 or later) is not part of Forca: Forca runs the OpenSCAD you install as a separate program, only when
  you open a `.scad` file.
- No warranty (see the license). You are responsible for what you print — check the preview and the first layers.
