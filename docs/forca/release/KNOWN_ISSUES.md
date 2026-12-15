# Known issues — Forca Slicer alpha

Things we already know about. No need to report these (but do add a comment to the linked issue if it affects you
differently).

## General
- **Windows 64-bit only.** No macOS or Linux builds are planned; the source builds on other systems for anyone who
  wants to try.
- **Code-signed since 0.1.0-alpha.4**, but SmartScreen may still warn for a while until the certificate builds a
  reputation (More info → Run anyway). The publisher shown should be Aaron Taylor.
- **Tested mainly on Bambu Lab printers** (mostly an H2S), plus an Elegoo OrangeStorm Giga (Klipper), a Snapmaker U1
  (stock firmware) and a stock Flashforge Adventurer 5M for the non-Bambu printer features. Other brands use OrcaSlicer's own code paths and should
  behave like OrcaSlicer, but haven't been tested with Forca's features.
- **Built on OrcaSlicer's 2.6.0 development line** (its main branch, merged up to 14 December 2026, after
  OrcaSlicer 2.5.0 was released), not a stable release. OrcaSlicer 2.5.0 calls projects saved in Forca newer and
  suggests an update; they still open.
  Some OrcaSlicer bugs that are fixed in newer Orca builds may still be here. Report them here anyway; we'll check and
  forward them if they're Orca's.
- **OrcaSlicer's Design (CAD) tab is experimental in OrcaSlicer itself** and comes with Forca as it is (off until you
  enable it in Preferences). Forca hasn't changed it.
- **Forca's own screens are translated by machine** into all of OrcaSlicer's languages (corrections welcome). The rest of the app
  keeps OrcaSlicer's translations.

## Pause in the middle of a layer
- **Print-tested on a Bambu Lab H2S only**, where the pause parks the head. On other printers it runs the printer's
  pause G-code after a retraction and a small lift; whether the head moves away depends on that G-code.
- Print by object ignores pauses in the middle of a layer.

## Designed toolpaths (new)
- **Not saved in projects yet:** a designed toolpath object is lost when the project is saved and opened again. Keep
  its parameters, or export the G-code.
- Prints from the three templates were tested as standalone scripts on a Flashforge Adventurer 5M (Forge-X, long
  nozzle) before they moved into Forca; the output matches those scripts. Other printers depend on a correct
  Printhead outline.
- The designed-toolpath screens are in English only.

## Regional support interfaces
- The top-Z gap is shared by all regions on an object (one gap for all regions; the filament can differ per region).

## Calibration Wizard
- Printer calibration (Input Shaping, Cornering, VFA) is new. It runs OrcaSlicer's own tests, but it has only been
  tried on a few printers so far -- Marlin and RepRapFirmware printers not at all yet. Printer reports especially
  welcome.

## Forca Academy (print journal)
- Prints started from an SD card aren't recorded automatically -- add them with "Add a print" in File > Print Journal.
- Multi-device sends are recorded, but how the print ended is only followed on the printer selected in the Device tab.
- Klipper and Flashforge prints are followed while Forca is running and can reach the printer; a stock Flashforge
  printer needs its access code in the printer's network settings (API Key / Password).
- Journal files (AGENTS.md, playbooks, notes) are written in English.

## Non-Bambu printers
- **Filament sync from Klipper filament changers picks generic filament presets** (seen with an Anycubic ACE through
  KX-Bridge): the type and colour come across, but not the bridge's exact filament profile. The sync itself works
  again since 0.1.0-alpha.7 (the printer's port is no longer lost, see
  [#3](https://github.com/tayloraaron078-tech/ForcaSlicer/issues/3)); check the filament list after
  "Synchronize filament list". The Happy Hare fix (now part of OrcaSlicer) is
  untested on Happy Hare MMU hardware.
- **Flashforge status page:** tested on an Adventurer 5M (firmware 5.1.8). It needs the printer's access code in the
  printer's network settings (API Key / Password). Other Flashforge models with the same local API should work but
  are untested.
- **Flashforge camera:** tested on an Adventurer 5M with its camera (MJPG stream on port 8080). The camera shows one
  viewer at a time, so Forca's live view and Flashforge's app (or another slicer) can't watch it together; when Forca
  AI or Forca Academy takes a picture, Forca's live view blinks off for a moment. The Adventurer 5M Pro's built-in
  camera is untested.
- **Snapmaker U1 camera (stock firmware):** to see it live in the Device tab, add a camera in Fluidd once (Adaptive
  MJPEG, snapshot URL `/server/files/camera/monitor.jpg`; Forca explains this the first time). The camera stays on for
  up to 6 minutes after Forca stops using it: the firmware turns it off on its own timer.
- **Klipper web interface search** looks in the usual places (the printer's address, ports 81 / 4408 / 4409, /fluidd,
  /mainsail); type the address in Device UI if yours is elsewhere.

## OpenSCAD models
- **Needs an OpenSCAD development snapshot (2025 or later)**; the 2021.01 release is too old. Forca doesn't include
  OpenSCAD.
- A file that renders as **several objects** (lazy union) is imported but can't use OpenSCAD parameters.
- **Colours** go to the closest filament already in the project; Forca doesn't add filaments for colours it can't
  match.
- Libraries a file `include`s (BOSL2 and the like) must be where OpenSCAD finds them.

## Nonplanar ironing and top surface (experimental)
- **Tested on one printer**, a Flashforge Adventurer 5M with a 0.4 nozzle (ramps and a dome). Other printers need
  their printhead outline measured and entered first; a wrong outline can let the printhead touch the print.
- **One object per plate**, without supports, a raft or a prime tower; otherwise Forca prints the plate as usual
  and says why.
- Each run of lines starts and ends with a straight move down and up, which can leave small marks (move them with a
  painted seam); valleys next to side walls can stay a little unfilled.

## Forca AI (experimental)
- **Off by default**; only works on the same computer; needs the key shown in the Forca AI window.
- **One camera viewer at a time:** a Bambu printer's camera accepts one viewer. If Bambu Handy, another slicer or a
  print manager is watching, the AI's snapshot times out after 25 s — open the live view in Forca's Device tab and the
  AI uses that picture instead.
- Live printer status comes from the printer selected in Forca's Device tab.
- A plate picture from the AI shows the objects only (not the bed or modifier boxes).
- AI clients (for example Claude Code) load Forca's tool list when they connect; after updating Forca, reconnect them.
- No macOS entry point for the Forca AI window yet (Windows builds only anyway).
- **Python scripts** (Advanced level) run without NumPy until you click **Install NumPy** in the Forca AI window
  (downloads it from pypi.org).
- **forca-mcp in a sandboxed AI app** (Codex, for one) may say "no Forca AI key": the sandbox hides Forca's key
  file. Pass `--key-file` with the file's path, as the Forca AI guide shows.
- **Print grants** work on Bambu Lab printers and on Klipper and stock Flashforge printers Forca can read. Other print
  hosts: the AI can still ask, and you send.
- **The camera bed check can't see the whole plate:** a Bambu H2S camera, for one, doesn't show the strip nearest the
  door. Turn on camera bed checks only if you are fine with that; your own "Bed is clear" click has no blind spot.

## Bambu network plug-in and Open Bamboo Networking
- **Open Bamboo Networking** (Preferences → Bambu network plug-in → "Network plug-in source") needs printers in
  LAN-only mode with Developer Mode on, and cloud printing, the camera away from home, Go Live, HMS photos and
  MakerWorld history don't work with it. Tested on an H2S. A switch takes effect after closing and reopening Forca.
- **Use "Network plug-in source" to switch between the two**, not the "Network plug-in version" list next to it: that
  list reloads the plug-in while Forca runs, and the camera live view can then crash Forca.

## Crashes we know about
- **Shortly after sending a print to a Bambu printer** (about 15-30 seconds), Forca can close unexpectedly with Bambu
  Lab's network plug-in. The print itself is already on the printer and carries on; restart Forca and, with the print
  journal on, it picks the print up again. The crash is inside Bambu's plug-in, which Forca can't change; Open Bamboo
  Networking didn't have it in our tests, and Forca offers it after such a crash.
- **Rarely, when a print grant opens the print dialog**, Forca has closed unexpectedly before anything was sent.
  Seen twice, not since; Forca now logs each step so the next one can be found. If it happens to you, please report
  it and attach the newest `debug_*.log.0` from Help → Show Configuration Folder → `log`.
