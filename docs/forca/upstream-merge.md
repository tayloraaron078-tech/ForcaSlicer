# Pulling in upstream OrcaSlicer changes

This is the step-by-step procedure for merging newer OrcaSlicer into Forca. Do it as one focused session that ends in a full rebuild and validation. Merges are **occasional and deliberate** — there is no need to track every Orca release.

## Ground rules

- **`upstream` (OrcaSlicer) is pull-only** — never push to it. `origin` is Forca's own repo. Every `push` needs the maintainer's explicit approval.
- Forca's base is the `2.5.0-dev` line: originally pinned at `c0c2cc5068`, merged up to `8c03985818` on 2026-09-26, `78f74a6276` on 2026-10-06, `008ee792f6` (the base of upstream's `release/v2.5.0`) on 2026-10-14, upstream `main` `a26501c0ed` on 2026-10-24, `baff031626` on 2026-10-25, `7ac46c9a61` on 2026-10-31, `c01ac8ff44` and then `d8807e03db` (the 2.6.0-dev line) on 2026-11-07, `b4a9565dee` on 2026-11-15, `0a2cdfc1a3` on 2026-11-22, `4ef8f91024` on 2026-12-14. **Merge forward only** — a newer dev commit, or the `2.5.0` stable tag once it exists. Do not merge an *older* stable release (it would be a downgrade).
- Never merge directly on `Multi_Interface`. Always use a throwaway merge branch so you can abort cleanly.
- Builds are run locally by the maintainer; the exact build/run/log commands are in [§7](#7-rebuild-full) and [§8](#8-validate).

## Remotes (expected layout)

```
origin    https://github.com/tayloraaron078-tech/ForcaSlicer.git                     (Forca)
upstream  https://github.com/SoftFever/OrcaSlicer.git                              (pull only)
```

---

## 1. Preconditions

```bash
git switch Multi_Interface
git status                     # working tree must be clean; commit or stash WIP first
git rev-parse origin/safe/known-good   # note the current safe point, in case you need to bail
```

## 2. Fetch upstream and pick a target

```bash
git fetch upstream
git log --oneline --decorate upstream/main | head -40   # choose a target commit, or a version tag
git tag -l | grep -i '^v2\.' | sort -V | tail            # list upstream version tags
```

Pick a specific target (a commit hash or a `vX.Y.Z` tag), not a moving branch, so the merge is reproducible. Call it `<TARGET>` below.

## 3. Create a merge branch

```bash
git switch -c merge/upstream-$(date +%Y%m%d) Multi_Interface
```

## 4. Merge and expect conflicts

```bash
git merge <TARGET>
```

Do **not** commit yet. Resolve conflicts by category (next section). If it goes wrong at any point:

```bash
git merge --abort                                   # undo the in-progress merge
git switch Multi_Interface
git branch -D merge/upstream-YYYYMMDD               # discard the merge branch
```

## 5. Conflict resolution by file category

Forca's divergence falls into a few buckets. Resolve each the same way every time.

| Category | Files | How to resolve |
| --- | --- | --- |
| **Branding — keep ours** | `version.inc`, `src/libslic3r/libslic3r.h`, `src/slic3r/GUI/AboutDialog.cpp`, `resources/images/OrcaSlicer*.{ico,png,svg}`, `resources/images/forca_splash.png`, `resources/web/image/logo.png` | Keep Forca's version. **Do not** change `SLIC3R_APP_KEY` — it intentionally stays `"OrcaSlicer"` so the config-file name, translations and `.3mf` identity are stable. Keep Forca's separation from stock Orca in `GUI_App.cpp` (`FORCA_DATA_DIR_NAME` in `init_app_config`, the copy-Orca-settings offer in `on_init_inner`, `FORCA_PROG_ID` in the association functions, no automatic `associate_url(L"orcaslicer")`), the `orcaslicer` row in `Preferences.cpp`'s web-link section, and the Forca `CPACK_*` values + install-prefix default in the root `CMakeLists.txt`. The exe/DLL are `forca-slicer.exe` / `ForcaSlicer.dll` (`OUTPUT_NAME`s in `src/CMakeLists.txt`, the DLL name in `src/OrcaSlicer_app_msvc.cpp`, the exe name in `Process.cpp` and `BBLNetworkPlugin.cpp`). The displayed product name comes from `forca_brand()` in `src/slic3r/GUI/I18N.cpp` (every `translate()` in `I18N.hpp` goes through it, test `tests/slic3rutils/test_forca_brand.cpp`) and `ForcaBrand()` in `resources/web/data/text.js` — so upstream's new "OrcaSlicer" strings are renamed automatically; only new *untranslated* literals (dialog titles etc.) need a manual look. Forca also replaced icons: the `OrcaSlicer*` logo/icon files listed in `tools/forca/check_identity.ps1`, and it removed Orca's orca-and-wave drawing from `info` / `question` / `exclamation` / `notification_slicing_complete.svg` (take ours on conflict). Orca Cloud is switched off (`FORCA_ORCA_CLOUD_ENABLED = false` in `src/slic3r/Utils/ForcaFeatures.hpp`): the six HTTP helpers, `start()` and the stored-secret functions in `OrcaCloudServiceAgent.cpp` return early, GUI entry points are gated on the flag (`GUI_App.cpp`, `MainFrame.cpp`, `Preferences.cpp`, `CreatePresetsDialog.cpp`, and the "Shared profiles may be available" notice on printer change in `Plater.cpp` plus its Preferences checkbox), the home page hides the Orca Cloud section, and `libslic3r/ForcaPresetMerge.{hpp,cpp}` (test `tests/libslic3r/test_forca_preset_merge.cpp`) merges account presets into `user/default` once. If upstream adds a new Orca Cloud HTTP helper or entry point, give it the same guard. Upstream tests that expect a stored secret (`tests/slic3rutils/test_orca_cloud_agent.cpp`) skip via `FORCA_SKIP_IF_ORCA_CLOUD_OFF()`; give new ones the same skip, and keep the Forca case that checks no secret is written, read or deleted. Likewise Forca never contacts Orca's update server: `GUI_App::check_new_version_sf` uses `FORCA_RELEASES_API_URL` (Orca's query/signature code is kept under `#if 0`) and `PresetUpdater::priv::sync_vendor_config` returns early on `FORCA_ORCA_PROFILE_UPDATES_ENABLED` — keep both if upstream reworks the updater. **After every merge run `tools/forca/check_identity.ps1`** ([§8](#8-validate)): it is the executable list of all these identity changes, fails on any the merge lost, and lists new untranslated "Orca" literals to review. If upstream bumped the version number, take upstream's number but keep the `"Forca Slicer"` name/full-name strings. Forca's **own** version is `FORCA_VERSION` in `version.inc` (→ `libslic3r_version.h.in`): it is shown to users (splash, About, Troubleshoot, crash text, G-code header via `header_slic3r_generated()`, installer, release zip) and compared by the update check; `SLIC3R_VERSION` / `SoftFever_VERSION` stay Orca's for file/profile compatibility. Keep the G-code header version one word (Moonraker parses `<name> <version> on`). Links for bug reports, releases and "about Forca" use `FORCA_REPO_URL` (`ForcaFeatures.hpp`): Troubleshoot "Report issue" + build-hash link, Help → "Report a Bug or Request a Feature", the newer-3MF dialog, Network Test, Moonraker identify. `check_identity.ps1` fails on any new link to OrcaSlicer's GitHub repo in `src/slic3r`; orcaslicer.com **wiki** links are fine. |
| **Feature — engine (careful, by hand)** | `src/libslic3r/GCode.cpp`, `GCode/ToolOrdering.cpp`, `Model.{cpp,hpp}`, `Print.{cpp,hpp}`, `PrintApply.cpp`, `PrintObjectSlice.cpp`, `Support/SupportMaterial.{cpp,hpp}`, `Support/SupportLayer.hpp`, `Support/TreeSupport.{cpp,hpp}`, `Support/TreeSupport3D.cpp`, `TriangleSelector.hpp`, `Format/3mf.cpp`, `Format/bbs_3mf.cpp` | The crown jewels. Merge upstream's changes **into** Forca's, preserving the regional support-interface logic. Invariants to protect: the `SUPPORT_INTERFACE_MODIFIER` `ModelVolumeType` stays **at the end of the enum**, after any types upstream appended (2026-10: upstream's `PRECISE_SEAM_*` range comes first, so upstream's values stay identical; both 3MF loaders store types **by name**, so the number is not in project files) -- and `ADD_VOLUME_MENU_ITEMS` in `GUI_Factories.cpp` is indexed by that number (Forca's entry is last; the array size and the `ObjectDataViewModel` icon range follow); the 5th `FacetsAnnotation` channel (`support_interface_region_facets`) round-trips in both 3mf loaders; the don't-care support/interface guards in `GCode.cpp`; in `ToolOrdering::assign_custom_gcodes`, custom G-codes above the top layer are skipped (the layer slider hides them; upstream fires them on the last layer), covered by the `fff_print` test "A pause above the top layer is not emitted"; in `Slicing.cpp` (and the range settings in `GUI_ObjectList.cpp`) a height range without its own `layer_height` uses the object's instead of crashing, covered by `[ForcaHeightRanges]` -- keep the guards if upstream rewrites those lines (upstream still crashes); Organic supports follow a variable layer height (`docs/HLSD/organic-variable-layer-height.md`: `TreeSupportSettings::variable_layer_z` and the `*_at()` per-layer values in `Support/TreeSupportCommon.hpp`, used by `TreeModelVolumes.cpp` and `TreeSupport3D.cpp`), so `Print::validate` no longer refuses that combination -- don't take back upstream's refusal, and route upstream's new uses of `maximum_move_distance(_slow)` / `z_distance_*_layers` through the `*_at()` accessors, covered by `[TreeSupport]`; the command line's "newer 3MF" check (`OrcaSlicer.cpp`) applies only to Orca-made files, through `bbs_3mf_too_new_for_cli` and the `is_orca_3mf` out-parameter Forca added to `Model::read_from_file`, so a Bambu Studio project is never refused (as in the GUI), covered by the `[3mf]` test "The command line refuses a 3MF from a newer OrcaSlicer but not a Bambu Studio project" -- keep it if upstream rewrites that check. See `AGENTS.md` and the per-feature notes in [`README.md`](README.md) for the seams. **This is where post-merge compile errors will concentrate** (upstream refactors signatures here). |
| **Feature — GUI (keep ours + integrate)** | `src/slic3r/GUI/Gizmos/GLGizmoSupportInterfaceRegions.{cpp,hpp}` (new), `Gizmos/GLGizmosManager.{cpp,hpp}`, `Gizmos/GLGizmoPainterBase.hpp`, `GUI_Factories.{cpp,hpp}`, `GUI_ObjectList.{cpp,hpp}`, `ObjectDataViewModel.cpp`, `3DScene.cpp`, `resources/images/menu_support_interface_modifier.svg` (new), `src/slic3r/CMakeLists.txt` | Keep Forca's additions (gizmo registration, CMake entry for the new gizmo). `SupportInterfaceRegions` sits in `EType` and in the `m_gizmos` registration order just *before* upstream's `#ifdef SLIC3R_CAD` gizmos (Primitive, Sketch): those are registered only when CAD is enabled, so they must stay last or `m_gizmos[EType]` indexing breaks and fold in upstream changes around them. `3DScene.cpp` also carries a **Debug-only** glsafe-assert downgrade — keep it. |
| **Feature — Calibration Wizard (keep ours + integrate)** | New, Forca-only: `src/slic3r/GUI/ForcaCalibrationWizard.{cpp,hpp}`, `ForcaPrinterCalibration.{cpp,hpp}` (printer track), `ForcaCalibrationTab.{cpp,hpp}`, `ForcaCalibrationStore.{cpp,hpp}`, `resources/images/forca_calibration_banner.png`, its translations in `tools/forca/forca_translations_wizard.json` (previous row). Hooks: `src/slic3r/GUI/Plater.{cpp,hpp}`, `MainFrame.{cpp,hpp}`, `src/slic3r/CMakeLists.txt` | The new files never conflict — keep them. In the hooked files keep Forca's additions (each is commented `Forca`): in **Plater** `calib_max_vol_speed`: `bottom_shell_layers` **1** (Orca: 0) and, after the height cut, `forca_hollow_to_outline()` (`src/libslic3r/ForcaCalibModel.{cpp,hpp}`, tests `tests/fff_print/test_forca_calib_model.cpp`; CMake entries in `src/libslic3r/CMakeLists.txt` and `tests/fff_print/CMakeLists.txt`) hollows the first layer to a one-line ring + `wall_generator` Arachne on the object, so the brim goes on both sides of the wall (Bambu Studio's thin-walled test; Orca's solid model gets an outer brim only) -- keep both if upstream touches that function or swaps the model; the default-`false` `skip_confirm` parameter on `calib_temp` / `calib_max_vol_speed` / `calib_flowrate` / `calib_pa` / `calib_retraction` and (printer track) `calib_input_shaping_freq` / `calib_input_shaping_damp` / `Calib_Cornering` / `calib_VFA`, `print_current_plate()`, `set_one_shot_slice_completed_callback()`, `canvas_host_panel()`, `set_forca_calibration_mode()` (+ `sidebar_layout.forca_calibration` honored in `update_sidebar`) and the Device-jump skip in `print_job_finished`; in **MainFrame** `TAB_ID_FORCA_CALIB` + its `InsertPage` after Calibration, the page-changed block (only for `e.GetEventObject() == m_tabpanel`), the `select_tab` / Slice-button / Ctrl+R stay-on-tab redirects, the Calibration-menu entries, and `restore_to_creation` removing *every* page backed by `m_plater`. If upstream changed a `calib_*` launcher's signature, `calib.hpp` or the defaults in `calib_dlg.cpp` (the printer track mirrors Orca's Input Shaping / Cornering / VFA dialog defaults and limits), re-check the wizard's calls (and the PA-Pattern rule: `CalibPressureAdvancePattern` keeps a *reference* to its params). `MainFrame.cpp` is also a hand-edited retint file (next row). |
| **Feature — Forca Academy print journal (keep ours + integrate)** | New, Forca-only: `src/slic3r/GUI/ForcaAcademy.{cpp,hpp}` (records, folder layout, outcomes, photos, calibration history), `ForcaPrintJournal.{cpp,hpp}` (the window), `tests/slic3rutils/test_forca_academy.cpp`, translations in `tools/forca/forca_translations_academy.json`. Hooks: `Plater.cpp`, `PrintHostDialogs.cpp`, `SelectMachine.hpp`, `Preferences.cpp`, `MainFrame.cpp`, `ForcaCalibrationWizard.cpp`, `ForcaPrinterCalibration.cpp`, `ForcaAIPrint.cpp`, `ForcaAIPrinters.cpp`, `src/slic3r/CMakeLists.txt` | The new files never conflict — keep them. In **Plater** `print_job_finished` keep the `forca_academy_on_print_sent` call *before* the Calibration-Wizard early return (it records a successful Bambu send; not `FROM_SDCARD_VIEW`); in **SelectMachine.hpp** the `get_print_plate_idx()` accessor; in **PrintHostDialogs** `append_job` (hold a snapshot for a `StartPrint` / `QueuePrint` upload -- this runs on the background slicing thread, so `forca_academy_hold_upload` only notes the job and snapshots via `CallAfter`), and `forca_academy_upload_done` in `on_progress` (100%), `on_error` and `on_cancel`; in **Preferences** the "Forca Academy" section (`forca_academy_enabled`, `forca_academy_dir`); in **MainFrame** the File-menu "Print Journal" item in the shared file menu (after Export -- not the macOS-only block). In **GUI_App** `forca_academy_start()` right after `ForcaAI::instance().start_if_enabled()` (settings defaults; resumes following sent Bambu prints from `<data_dir>/forca/academy_tracking.json`). The print-end follower polls `MachineObject` (`is_in_printing`, `print_status`, `subtask_name`, `curr_layer`, `print_error`, `GetHMS`) and the printer pages read `get_ota_version`, `GetFilaSystem()->GetAmsList()` -- re-check them if upstream reworks the Device code. Its camera pictures go through `forca_printer_camera_jpeg` (`ForcaAIPrinters.cpp`, not gated by AI sharing). The wizard, printer track and AI approval call `forca_academy_mark_source` just before `print_current_plate`, and the two wizard tracks call `forca_academy_log_calibration` after a result is applied. If upstream reworks the send paths (`PrintJob` success event, `PrintHostJobQueue`), re-hook them there: a record must only be written for a send that succeeded. |
| **Feature — Forca AI (keep ours + integrate)** | New, Forca-only: `src/slic3r/GUI/ForcaAI.{cpp,hpp}`, `ForcaAITools.cpp`, `ForcaAIHands.cpp`, `ForcaAIPrint.cpp`, `ForcaAIPrinters.cpp`, `ForcaAIAutonomy.cpp` (print grants), `ForcaAIAcademy.cpp` (Forca Academy tools, next row), `ForcaAIFiles.{cpp,hpp}`, `ForcaAIDialog.{cpp,hpp}`, `src/libslic3r/ForcaAISafePath.{cpp,hpp}`, `tests/libslic3r/test_forca_ai_safe_path.cpp`, `resources/images/forca_ai{,_inactive}.svg`. Hooks: `BBLTopbar.{cpp,hpp}`, `MainFrame.{cpp,hpp}`, `GUI_App.cpp`, `Plater.{cpp,hpp}`, `wxMediaCtrl3.{cpp,h}`, `StatusPanel.hpp`, `SelectMachine.{cpp,hpp}`, `src/slic3r/CMakeLists.txt`, `src/libslic3r/CMakeLists.txt`, `tests/libslic3r/CMakeLists.txt` | The new files never conflict — keep them. In the hooked files keep Forca's additions: in **BBLTopbar** the `ID_FORCA_AI` button, `OnForcaAIToolItem` / `UpdateForcaAIItem` and the listener; in **MainFrame** `show_forca_ai()` + `m_forca_ai_dialog`; in **GUI_App** `ForcaAI::instance().start_if_enabled()` at startup and `shutdown()` on exit; in **Plater** `set_forca_ai_slice_listener()` + `m_forca_ai_slice_listener`, fired in `on_process_completed` next to the calibration one-shot hook; in **wxMediaCtrl3** `ForcaCurrentFrame()`; in **SelectMachine** (`SelectMachineDialog`, print grants) `forca_clean_ready()` / `forca_auto_send()`, the `m_forca_auto_send` / `m_forca_auto_refused` members and the two `m_forca_auto_send` early returns in `on_ok_btn` (before the `ConfirmBeforeSendDialog` and before `start_timelapse_storage_check`) -- if upstream adds another confirmation to `on_ok_btn`, give it the same early return so an AI send never answers it; if it renames `m_print_status`, `m_pre_print_checker` or `m_printer_last_select`, adapt `forca_clean_ready`; in **StatusPanel** (`StatusBasePanel`) the public `forca_media_ctrl()` accessor; the three CMake entries. The printer tools read `DeviceManager` / `MachineObject` / `DevHMS`, pause/resume through `MachineObject::command_task_pause` / `command_task_resume`, and open the camera through the Bambu plugin (`bambulib_get`, `AVVideoDecoder`, the `bambu:///` URL scheme from `MediaPlayCtrl`) — re-check them if upstream reworks the Device code. The tools call Plater / PresetCollection / Tab / ObjectList / PartPlate APIs (`load_files`, `reslice`, `export_3mf`, `print_current_plate`, `save_current_preset`, `select_preset`, `take_snapshot`, …): **compile errors after a merge land here when upstream renames them** — adapt the calls, never the two safety rules (R1 file paths through `ForcaAISafePath`; printing only from the user's click on the approval card). |
| **Small Forca changes and early upstream PRs** | `src/slic3r/GUI/GUI_App.cpp` (`import_model`, `format_wildcards`), `src/slic3r/Utils/MoonrakerPrinterAgent.cpp`, `src/libslic3r/Preset.{cpp,hpp}`, `src/libslic3r/PresetBundle.cpp`, `docs/HLSD/filament_id.md` | **Import file-type dropdown** (ForcaSlicer issue #4): `GUI_App::import_model` offers "Supported files" (default), "Model files without 3MF", 3MF, STL, STEP and OBJ, and remembers the choice in app config `forca_import_filter`; `file_wildcards` formats through the static `format_wildcards` helper. `GUI_App::model_file_wildcards` builds that list, and `Plater::priv::replace_with_stl` uses it without OpenSCAD (ForcaSlicer issue #12, app config `forca_replace_filter`). Keep both if upstream reworks the dialog. **Upstream PRs taken before upstream merged them** (ForcaSlicer issue #3): OrcaSlicer [#14798](https://github.com/OrcaSlicer/OrcaSlicer/pull/14798) (Happy Hare gate data when `lane_data` is an empty skeleton) and [#14423](https://github.com/OrcaSlicer/OrcaSlicer/pull/14423) (match Moonraker `lane_data` by `filament_id` / `setting_id` / preset name). If upstream has merged a PR by the time of a merge, take upstream's version; if it is still open or was closed, keep ours and check it still applies. |
| **Open Bamboo Networking choice (keep ours + integrate)** | `src/slic3r/Utils/ForcaOBN.{hpp,cpp}`, `src/slic3r/GUI/ForcaObnChoice.{hpp,cpp}` (Forca files), hooks in `src/slic3r/GUI/Preferences.{cpp,hpp}` (`create_item_forca_obn`, `refresh_network_version_combo`), `MainFrame.cpp` (Device tab selected -> `forca_obn_offer_after_crash`), `GUI_App.cpp` (`forca_obn_note_last_crash` and `forca_obn_check_loaded` after the update check), `AboutDialog.cpp` (licence line), `docs/HLSD/obn-choice.md` | Forca adds OBN as a custom-named network plug-in build (`bambu_networking_<series>-obn.dll`) next to Bambu Lab's, plus its camera DLL swap; a switch takes effect at the next start (never `hot_reload_network_plugin`: the camera player's `StaticBambuLib` keeps the old camera DLL's addresses and crashes after an unload), and OrcaSlicer's plug-in loading and version picker do the rest. Keep the hooks if upstream reworks Preferences or the tab handler. If upstream changes how custom-named builds are found (`scan_plugin_versions`, `is_series_managed_version`, `resolve_library_path`) or starts removing them in `migrate_network_plugin_config`, make sure an `-obn` build still loads as its series and is never deleted. Tests: `tests/slic3rutils/test_forca_obn.cpp` [ForcaOBN]. |
| **Feature — non-Bambu printer status (keep ours + integrate)** | New, Forca-only: `src/slic3r/GUI/ForcaHostStatus.{cpp,hpp}` (Moonraker / Flashforge status readers, Flashforge `/control`, Fluidd / Mainsail search), `ForcaFlashforgePanel.{cpp,hpp}` (Device-tab handler), `resources/web/forca/flashforge/index.html`, `tests/slic3rutils/test_forca_host_status.cpp`, translations in `tools/forca/forca_translations_devices.json`. Hooks: `src/slic3r/Utils/PrintHost.cpp` (`get_print_host_webui`), `PrinterWebViewHandler.cpp`, `PhysicalPrinterDialog.{cpp,hpp}`, `PrintHostDialogs.cpp`, `TaskManager.cpp`, both CMake lists | The new files never conflict — keep them. In **PrintHostJobQueue::priv::progress_fn** keep the byte progress capped at 99 (100 = the printer accepted the job; the Academy records a send on 100). In **PrintHost::get_print_host_webui** keep the `htFlashforge` case (Forca's page when Device UI is empty) and the Moonraker `:7125` strip; in **create_printer_webview_handler** the `htFlashforge` case (only when Device UI is empty); in **PhysicalPrinterDialog** the Search button on the Device UI line (`m_forca_find_webui_btn`); in **PrintHostQueueDialog::append_job** the upload path passed to `forca_academy_hold_upload`; in **TaskManager** `forca_academy_hold_task` in `start_print` and `forca_academy_task_done` after the send result in `schedule`. If upstream gives Flashforge printers a web UI or a printer agent of its own, revisit the page. **Small fixes in Orca files:** `Plater.cpp` lists the unrecognized settings in the "3MF was created by BambuStudio ... newer" message (it announced them but never showed them); `dev-utils/OrcaSlicer_profile_validator.cpp` calls `boost::nowide::nowide_filesystem()` (UTF-8 paths on Windows, like the app); `PresetBundle::check_preset_references` skips OrcaFilamentLibrary `compatible_printers` that name another vendor's unloaded printer in a single-vendor (`-v`) run. Keep them unless upstream fixed the same. |
| **Feature — settings ported from BambuStudio (keep ours + integrate)** | `src/libslic3r/PrintConfig.{cpp,hpp}`, `GCode.cpp` (`needs_retraction`, `_extrude`, overhang estimator set-up), `PrintObject.cpp` (`estimate_curled_extrusions`), `Support/SupportParameters.hpp`, `Support/SupportCommon.cpp`, `GCode/CoolingBuffer.cpp`, `PrintRegion.cpp` (`flow`), `Print.cpp`, `Preset.cpp`, `src/slic3r/GUI/Tab.cpp`, `ConfigManipulation.cpp`, `GUI_Factories.cpp`, `Plater.cpp` (calibrations), `resources/profiles/BBL/process/fdm_process_common.json`, `resources/profiles/BBL.json`, `scripts/orca_profile_tool.py` (`CONFLICT_KEYS`), `tests/fff_print/test_retraction.cpp`, `tests/fff_print/test_flow.cpp`, `tests/fff_print/test_gcode.cpp`, `tests/fff_print/test_cooling.cpp`, `tests/fff_print/test_support_material.cpp`, `tests/libslic3r/test_config.cpp`, translations in `tools/forca/forca_translations_bambu.json` | Forca defines BambuStudio settings that OrcaSlicer doesn't, under BambuStudio's names, types and enum values, so Bambu 3MFs and the synced BBL profiles load as Bambu intends. **`reduce_infill_retraction_mode`** (Disabled/Auto/Enabled) replaces the bool `reduce_infill_retraction`; `PrintConfigDef::handle_legacy` maps the bool (`0` → Disabled, `1` → Auto) and the default is **Disabled** (BambuStudio: Auto), so presets that set neither keep their output. **`filament_metal_stickiness`** (None/Low/Medium/High) drives Auto in `GCode::needs_retraction`, read per filament id (it is not an extruder-variant key). The bool must not come back next to `_mode` in one profile (`orca_profile_tool.py check` fails on it): upstream PR [#16201](https://github.com/OrcaSlicer/OrcaSlicer/pull/16201) (merged 2026-10-10) swaps `"reduce_infill_retraction_mode": "Auto"` back to `"reduce_infill_retraction": "1"` in `BBL/process/fdm_process_common.json`. At the merge, take upstream's `fdm_process_common.json` (the bool, no `_mode` line): `handle_legacy` maps the bool `1` to Auto, so Bambu output is unchanged, and matching upstream's file avoids this conflict at every later BambuStudio profile sync. Keep the higher of the two BBL `version`s (never move it backwards, or installed profiles stop updating) and bump it once more. If upstream ports `reduce_infill_retraction_mode` itself, take upstream's definition and drop Forca's, but keep the Disabled default and the legacy mapping unless upstream's give the same output. **BambuStudio names for options OrcaSlicer already has** are mapped in `handle_legacy` (old → new: `role_base_wipe_speed` → `role_based_wipe_speed`, `no_slow_down_for_cooling_on_outwalls` → `dont_slow_down_outer_wall`, `prime_tower_max_speed` → `wipe_tower_max_purge_speed`, `enable_support_ironing` → `support_ironing`), listed in `CONFLICT_KEYS` and covered by the table in `tests/libslic3r/test_config.cpp` ("BambuStudio option names load into the matching option"); keep the mappings if upstream adds its own, and if a BBL profile sync brings an old name back, rename it in the profile. **`initial_layer_infill_line_width`** (default 0 = the first layer line width) is applied in `PrintRegion::flow` for the first layer's sparse, solid and top infill only; `test_flow.cpp` covers it. If upstream adds a first-layer infill width under another name, map Forca's key to it in `handle_legacy`. **`override_process_overhang_speed`** and the `filament_*` overhang and bridge speeds are filament-variant options (`filament_options_with_variant`); `GCode::_extrude` uses them in place of the process `enable_overhang_speed`, `overhang_*_speed` and `bridge_speed`, and `filament_overhang_totally_speed` takes the place of the bridge speed for overhang walls (OrcaSlicer dropped the process `overhang_totally_speed`). `any_filament_overhang_speed` (`PrintConfig.hpp`) keeps the overhang estimator and the curled-extrusion step running when only a filament enables the slowdown; `test_gcode.cpp` covers the bridge speed. If upstream reworks the overhang speed lookup in `_extrude`, keep the three local values (`enable_overhang_speed`, `bridge_speed`, `overhang_wall_bridge_speed`) and the `overhang_speed` lambda. **`travel_short_distance_acceleration`** (default 0) takes the place of OrcaSlicer's outer wall / bridge acceleration for short travels to an outer or overhang wall in `GCode::travel_to`; keep that branch first if upstream reworks the short-travel acceleration there. `test_gcode.cpp` covers it. **`enable_height_slowdown`** and the six `slowdown_*` options (region options, also per object) cap speed and acceleration through `GCode::height_slowdown_limits`, applied in `_extrude` (extrusion speed and acceleration) and in `travel_to` (travel acceleration, and the writer's `travel_speed` / `travel_speed_z`, restored before it returns); the calibrations in `Plater.cpp` that switch overhang slowdown off switch it off too. `test_gcode.cpp` covers it. **`pre_start_fan_time`** (filament; it must not appear in a **process** profile: Forca removed the stray copy from `BBL/process/fdm_process_common.json`, and if a BambuStudio profile sync brings it back, remove it again and bump the BBL `version` -- a filament key in a process preset makes the CLI reject the whole Bambu bundle; the test "The Bambu Lab system bundle loads without invalid presets" catches it) feeds OrcaSlicer's `FanMover` through `make_fan_mover` in `GCode.cpp`, used by both export pipelines: the longest pre-start time of the filaments in use, as an overhang-only delay, unless the printer's `fan_speedup_time` is longer (then the FanMover is set up exactly as before). `test_cooling.cpp` covers it. If upstream changes the FanMover set-up in the two `fan_mover` filters, keep them calling `make_fan_mover`. **`avoid_crossing_wall_includes_support`** (default off) turns OrcaSlicer's compile-time `INCLUDE_SUPPORTS_IN_BOUNDARY` blocks in `GCode/AvoidCrossingPerimeters.cpp` into a run-time choice: `get_boundary()` and `get_boundary_external()` take `include_supports`, passed from `travel_to()`; with it off they build exactly the old boundaries. If upstream reworks those functions, keep the parameter. **`top_color_penetration_layers`** / **`bottom_color_penetration_layers`** (region options, default 0) decide how deep painted top/bottom colors go: `MultiMaterialSegmentation.cpp` reads `top_paint_penetration_layers()` / `bottom_paint_penetration_layers()` (`PrintConfig.hpp`; 0 = the shell layers) where OrcaSlicer read `top_shell_layers` / `bottom_shell_layers`; `test_config.cpp` covers the helpers. If upstream reworks the painted top/bottom segmentation, keep reading the helpers. **`support_ironing_inset`**, **`support_ironing_direction`** and **`support_ironing_speed`** extend OrcaSlicer's support interface ironing: `SupportParameters` carries the inset and the angle (added to the interface angle, so 0 keeps OrcaSlicer's lines), `SupportCommon.cpp` applies them where the ironing paths are generated, and `GCode::extrude_support` passes the speed for `erIroning` paths (0 falls back to the ironing speed). `test_support_material.cpp` covers it. BambuStudio uses the direction as an absolute angle; Forca keeps it relative, as its tooltip says. **`cooling_slowdown_logic`** (`uniform_cooling` / `consistent_surface`) and **`cooling_perimeter_transition_distance`** (filament) live in `GCode/CoolingBuffer.cpp`: `extruder_range_slow_down_consistent_surface` runs the existing non-proportional slow down without the external perimeters first (`sort_lines_by_decreasing_feedrate(false)`), and with them only if that falls short; the transition distance moves the last moves of each extrusion from its speed line to a `TYPE_RESTORE_SPEED` line, which writes the parsed feedrate back if the extrusion was slowed. Uniform cooling runs the code as before. BambuStudio only subtracts the transition from the time estimate and never restores the speed; Forca restores it, so the time estimate matches the G-code. `test_cooling.cpp` covers it. If upstream changes `calculate_layer_slowdown` or the `;_EXTRUDE_END` parsing, keep both hooks. **`filament_scarf_seam_type`, `filament_scarf_height`, `filament_scarf_gap`, `filament_scarf_length`** (nullable filament-variant options, nil = the process value, unlike BambuStudio's non-null defaults) and the region option **`override_filament_scarf_seam_setting`** are read in `GCode::extrude_loop` through `filament_scarf_set`; `filament_scarf_override_keys` (`PrintConfig.cpp`) pairs each with the process setting it replaces, used by the filament's Setting Overrides page (`Tab.cpp`, built with the ironing overrides) and the process note (`filament_scarf_override_hint`); `PrintApply.cpp` counts a filament scarf in `has_scarf_joint_seam`; `ForcaPresetImport.cpp` (`adapt_bambu_scarf`) maps BambuStudio files. `test_print.cpp` and `test_forca_preset_import.cpp` cover it. If upstream reworks the scarf block in `extrude_loop`, keep the four lookups; if it ports BambuStudio's scarf options itself, keep the nil defaults. **Spiral ironing**: `ipIroningArchimedeanSpiral` (`PrintConfig.hpp`, key `ironingarchimedeanspiral`, last before `ipCount`), offered only by `ironing_pattern`; `Fill::new_from_type` builds `FillIroningSpiral` (`FillPlanePath.hpp`), and `FillPlanePath::_fill_surface_single` gives it the lead-in, `drop_spiral_slivers` and the source-order chaining. `test_fill.cpp` covers it. If upstream ports BambuStudio's spiral ironing, take upstream's and keep the key. **Sub-top surface pattern**: `sub_top_surface_pattern` (region option, default `sameasinternalsolid` = `ipSameAsInternalSolid`, last before `ipCount`, skipped by `Fill::use_bridge_flow`); `discover_sub_top_areas` fills `Layer::sub_top_mask` at the start of `PrintObject::infill`, and `group_fills` (`Fill.cpp`) switches the pattern of an internal solid island under a top (`is_sub_top_island`). `test_fill.cpp` covers it. If upstream ports BambuStudio's version (a `stSubTop` surface type and `discover_sub_top_surfaces`), take it but keep the `sameasinternalsolid` default. |
| **Retint — hand-edited** | `GLCanvas3D.cpp`, `Tab.cpp`, `GUI_App.cpp`, `BBLTopbar.cpp`, `MainFrame.cpp`, `Notebook.cpp` | Take upstream's structure, then re-apply the small hand edits — see [§6a](#6a-hand-edited-retint-files). The retint script does **not** touch these. |
| **Retint — scripted** | every other `src/slic3r/GUI/**/*.{cpp,hpp}` + `resources/web/{homepage/css/dark.css,homepage/css/home.css,include/global.css}` | Don't hand-merge colors. Take **upstream's** version of the conflicted file, then regenerate the tint in [§6b](#6b-regenerate-the-retint): `git checkout --theirs <file> && git add <file>`. |
| **GitHub automation — keep Orca's deleted** | `.github/**` (Orca's workflows, bots, funding, templates) | Forca removed Orca's `.github` folder (it ran Orca's bots/releases with Orca's secrets). Resolve modify/delete conflicts on Orca's files by keeping them deleted (`git rm -f <path>`; upstream's *new* files arrive staged, hence `-f`). **Exception — keep Forca's:** `.github/ISSUE_TEMPLATE/` holds Forca's issue forms (`bug_report.yml` must keep the `version` and `os` field ids the app pre-fills); on a conflict take ours. `check_identity.ps1` fails if Orca's workflows come back. |
| **Translations — take theirs, re-apply ours** | `localization/i18n/*/OrcaSlicer_*.po` | Take upstream's catalogs on conflict (`git checkout --theirs`), then run `powershell -ExecutionPolicy Bypass -File tools/forca/apply_forca_translations.ps1`: it re-adds Forca's own strings (`tools/forca/forca_translations*.json`, marked `# AI Translated`: Orca wording Forca changed, and the Calibration Wizard's strings, whose sources are not in `localization/i18n/list.txt`) and validates the changed catalogs with `msgfmt`. `check_identity.ps1` fails if any are missing. When Forca rewords or adds a translatable string, add it to the matching JSON with its translations. |
| **wxWidgets with Scintilla — keep ours** | `deps/wxWidgets/wxWidgets.cmake`, `src/CMakeLists.txt` (both `find_package(wxWidgets ...)` lines) | Forca's OpenSCAD editor (`ForcaOpenScadEditor`, `docs/HLSD/openscad.md`) is a `wxStyledTextCtrl`. Keep `-DwxUSE_STC=ON` (upstream: OFF), `src/stc/scintilla src/stc/lexilla` in `GIT_SUBMODULES`, and `stc` at the end of both component lists. If upstream moves the wx pin (`GIT_TAG`), keep the three and rebuild the dependencies; `deps\build\OrcaSlicer_dep\usr\local\lib\vc_x64_lib\mswu\wx\setup.h` must say `#define wxUSE_STC 1`. A tree built before the submodules were listed needs `git submodule update --init --depth 1 src/stc/scintilla src/stc/lexilla` in `deps/build/dep_wxWidgets-prefix/src/dep_wxWidgets`. |
| **Build/docs — keep ours** | `build_forca_release.{bat,ps1}`, `tools/forca/**`, `docs/forca/**`, `README.md`, `SECURITY.md`, `CHANGELOG.md` | Keep Forca's. `SECURITY.md` is Forca's policy (Orca's sends reports to Orca's maintainer); `check_identity.ps1` fails if Orca's comes back. |

> Not every file in a category conflicts on every merge — only the ones upstream also changed. Use `git status` to see the actual conflict set and match each against the table.

### Notes from the 2026-10-14 merge (`008ee792f6`)

- `resources/web/data/text.js` is gone upstream (#16363): the web pages get their strings from the `.po` catalogs through `_u8L`, so `forca_brand()` renames them and Forca's JS `ForcaBrand()` went with the file. Forca's own web wording now lives in the C++ string tables (e.g. the Stealth Mode text in `WebGuideDialog.cpp`).
- Upstream removed the CAD Primitive and Sketch gizmos: `SupportInterfaceRegions` is now simply the last `EType` and the last `m_gizmos` entry.
- `CoolingBuffer`: upstream's belt-band line types took bits 21-22, so Forca's `TYPE_RESTORE_SPEED` is `1 << 23`. Take the next free bit if upstream adds more.
- `CoolingBuffer`: Forca's slowdown recovery (`slow_down_recovery_layers`, filament) raises an extruder's `slow_down_layer_time` before the sort in `calculate_layer_slowdown` and records the layer's speed share at its end (`m_recovery_speed`, `m_recovery_step`). Keep both blocks if upstream reworks that function; `test_cooling.cpp` ("Slowdown recovery ...") covers it.
- Per-object filament overrides (docs/HLSD/per-object-filament-overrides.md): `object_*` options at the end of
  PrintObjectConfig (PrintConfig.hpp/.cpp) and in `s_Preset_print_options` (Preset.cpp; test_preset_options requires
  every PrintObjectConfig key there), a G-code-only invalidation branch in
  `PrintObject::invalidate_state_by_config_options`, `ObjectRetractionOverrides` + override-first getters in
  Extruder, the writer's z-hop (`lazy_lift`/`eager_lift`) through `object_z_hop_or`, and in GCode.cpp
  `forca_apply_object_overrides()` after each `m_config.apply(instance_to_print.print_object.config(), true)`, the
  object PA in `set_filament_pressure_advance`, `m_forca_object_pa < 0` in the adaptive-PA condition, the wipe
  retraction speed, and `forca_max_volumetric_speed()` in place of `FILAMENT_CONFIG(filament_max_volumetric_speed)`
  in `_extrude`'s speed caps (re-check after merges that upstream added no new direct reads there). Print-by-object
  hooks: `forca_apply_sequential_object_overrides()` before "Reset the cooling buffer internal state" in the
  sequential loop, the object temperatures in the second-layer temperature switch, `set_object_fan_overrides` and its
  three reads in `CoolingBuffer::process_layer` (fan min/max, overhang fan), and the by-layer warning in
  `Print::validate`. The "Filament overrides" option group on TabPrint's Others page (only for TYPE_MODEL tabs, Tab.cpp)
  and the category in GUI_Factories.cpp. If upstream renames those spots, keep each hook.
- Upstream #16153 logs instead of showing the BambuStudio-project messages on 3MF load (`Plater::priv::load_files`).
  Forca keeps one dialog there (marked `// Forca:`): a project from a BambuStudio newer than `SLIC3R_VERSION` lists
  its unrecognized settings (strings in `tools/forca/forca_translations_bambu_project.json`). Keep it after upstream's
  log line.
- The network plug-in whitelist moved to the 02.08.04 series and dropped 02.08.01 (ABI change). OBN now follows the
  series by itself (`forca_obn_follow_series`, docs/HLSD/obn-choice.md), so a series change needs no merge work.
- Upstream's RelWithDebInfo flags (`/Od /Ob0 /RTC1`) made `libslic3r_gui.lib` pass the 4 GB limit of a static library (LNK1248). Forca keeps RelWithDebInfo optimised (`FORCA_OPTIMIZED_RELWITHDEBINFO`, root `CMakeLists.txt`), and Forca's own GUI files build as a separate static library, `forca_gui` (the Forca block at the end of `src/slic3r/CMakeLists.txt`). **New Forca GUI files go in `FORCA_GUI_SOURCES`, not in upstream's `SLIC3R_GUI_SOURCES`.** Check the size of `libslic3r_gui.lib` after each merge.
- "Reset Forca data" (`ForcaReset.{cpp,hpp}`, in `FORCA_GUI_SOURCES`, docs/HLSD/forca-reset.md) hooks
  `GUI_App::init_app_config`: `forca_reset_apply_moves(data_dir)` must run before anything reads the data folder, in
  each branch that settles it (portable, default, `--datadir`), and `forca_reset_apply_settings()` after the config
  has loaded. Re-check both if upstream reworks the data-folder setup.
- Forca opens G-code from stock OrcaSlicer too (`"; generated by OrcaSlicer"` in `ConfigBase::load_from_gcode_file`), so upstream's tests that write that header run unchanged.

### Notes from the 2026-10-24 merge (`main` `a26501c0ed`)

- Upstream added `top_color_penetration_layers` / `bottom_color_penetration_layers` itself (#16818), under the
  BambuStudio names Forca had ported and with the same meaning (0 = the shell layers). Forca's port is gone: its
  definitions, `PrintRegionConfig` members, the `top/bottom_paint_penetration_layers()` helpers, the Tab lines and its
  test. If a merge shows the keys twice in `PrintConfig.hpp`, the build fails with a duplicate member.
- Upstream's travel optimiser (exact chaining for up to 8 paths, 2-opt + or-opt, object tours) supersedes Forca's
  open-path 2-opt: `ShortestPath.{cpp,hpp}` are upstream's, and `GCode.cpp` calls `chain_points` /
  `chain_and_reorder_extrusion_entities` as upstream does.
- `Print::support_material_extruders` keeps Forca's regional loop after upstream's `append_support_extruders()`.
  Upstream's shrinkage-compensation pass in `PrintApply.cpp` uses the helper on model objects and does not count the
  regional interface filaments (only matters when that filament's shrinkage differs and nothing else uses it).
- `GUI_App::select_machine`: Forca's issue-#3 address repair runs before upstream's new `select_dev()`. `Plater`: the
  calibration launchers keep Forca's nullable `enable_overhang_speed` + `enable_height_slowdown` off next to upstream's
  `accel_to_decel` lines; the print-sent handler is upstream's LAN-session check followed by Forca's calibration-tab
  return. `MoonrakerPrinterAgent`: Forca's `on_header_callback` and upstream's `on_progress(cancel_when(...))` both stay.
- New upstream Orca Cloud tests that need a stored session get `FORCA_SKIP_IF_ORCA_CLOUD_OFF()` (2026-10-24: "A token
  request made while start() refreshes ..."). `test_plugin_json_depth.cpp` needs `PythonInterpreter.hpp` for Forca's skip.
- Regional support interfaces now have G-code tests (`tests/fff_print/test_forca_regional_interface.cpp`,
  `[ForcaRegionalInterface]`); run them after every merge. Slicing the same 3MF before and after this merge gave
  identical interface toolpaths (grid and organic). The tests then found a bug both builds had (fixed after the
  merge): with grid supports the lower interface layer printed entirely in the modifier's filament.
  `ToolOrdering::handle_dontcare_extruder` keeps a "don't care" entry as the last ordinary filament when every other
  filament on a layer is a regional override (`regional_dontcare_extruder()`); keep that if upstream reworks the
  function.
- `libslic3r_gui.lib` is 3.92 GB (91 % of the 4 GB LNK1248 limit). Forca's own GUI files are already in `forca_gui`;
  if a merge passes the limit, split upstream's `SLIC3R_GUI_SOURCES` into a second static library.
- Dependencies: wxWidgets now builds from OrcaSlicer's fork, plus OpenSSL, OpenCV, GMP 6.3.0, libjpeg-turbo 3.2.0 and
  the Windows Python build (`-d` rebuilt them).

### Notes from the 2026-10-25 merge (`main` `baff031626`)

- Upstream rebuilt the right-click menus (#14787): the part menu is laid out in sections, and dynamic items are
  inserted after a marker item (`m_part_props_marker` = "Change Type", `m_part_project_marker`) with
  `FindPositionById(...) + 1`. Forca's `append_menu_item_support_interface_filament` and
  `append_menu_item_support_z_gap` take a `pos` like upstream's `append_menu_item_change_filament` and go right after
  the props marker (Change Filament isn't shown for an interface modifier, so they take its place). Keep them in
  `MenuFactory::part_menu()` if upstream reworks the menus again.
- The home page gained a Wiki shortcut next to where the OrcaCloud one was: the OrcaCloud shortcut stays removed,
  the Wiki one is kept (orcaslicer.com wiki links are fine). `home.js` styles an `orca_cloud` menu item that Forca
  doesn't have; harmless.
- Dependencies: FreeType is gone and OCCT builds with `USE_FREETYPE=OFF`; libpng 1.6.59, OpenCV built against it
  (`-d` rebuilds them). Upstream added `.github/workflows/approve_pr_checks.yml` (kept out, like Orca's others).
- Upstream moved `nlohmann/json.hpp` and `std::regex` out of widely included headers (#16843, #16844): a Forca file
  that used them through a transitive include must include them itself.

### Notes from the 2026-10-31 merge (`main` `7ac46c9a61`)

- Upstream merged #14423 (match Moonraker `lane_data` by `filament_id`) in its own form: a lane's `filament_id` goes
  to the shared AMS matcher, and `setting_id` / preset names are no longer matched. Forca took upstream's version and
  removed its `PresetCollection::filament_id_by_id_or_name`. #14798 (Happy Hare with an empty `lane_data` skeleton)
  is still open: Forca's fallback stays in `fetch_filament_info`, after upstream's new Creality CFS check.
- Upstream #16903 reports a Moonraker printer's storage from `/server/files/directory?path=gcodes` and counts a
  failed check as no storage, so the send dialog says "No SD card". KX-Bridge (Anycubic Kobra X) has no such route
  and answers `{"result": {}}`: Forca counts a check that fails as available (`refresh_storage`, `has_storage` starts
  true), and only a reported 0 bytes free blocks sending. `test_moonraker_printer_agent.cpp` covers both. Keep it.
- Moonraker requests now go through `MoonrakerPrinterAgent::get_json`; Forca's failure log
  (`moonraker_describe_failed_request`, response headers and body) moved into it.
- Linux: upstream's new `default_data_dir()` (`libslic3r/utils.cpp`) picks the settings folder before `GUI_App`
  exists and named it after `SLIC3R_APP_KEY`, which would be stock Orca's folder. Forca's says `"ForcaSlicer"`
  (checked by `check_identity.ps1`). `GUI_App::init_app_config` runs `forca_settle_default_data_dir` (reset moves,
  Orca-copy offer) in both the Linux and the Windows/macOS branch.
- `Plater::priv::load_files`: upstream moved and rewrote the 3MF version checks (`skip_project_config`); Forca's
  newer-BambuStudio dialog is in the new block, after the "unrecognized settings" log line.
- Settings pages: upstream added a reason to most `toggle_line` / `toggle_field` calls (why a setting is greyed
  out). Forca's own keys on shared lines took the shared reason; Forca-only lines have none (no new strings).
- Profiles: 30 new OrcaFilamentLibrary filaments carry BambuStudio's `filament_scarf_*` with one value for two
  variants; `orca_profile_tool.py fix-variant --vendor OrcaFilamentLibrary` resized them. Qidi `version`: ours was
  higher, bumped once more (02.04.00.22). Upstream added `.github/workflows/stale.yml` (kept out).
- Dependencies: wxWidgets pin moved (Forca's STC lines merged cleanly), OpenCV 4.6 -> 4.14 (`-d` rebuilds both).

### Notes from the 2026-11-07 merge (`main` `c01ac8ff44`)

- Target: the last `main` commit before upstream's "Bump the version to 2.6.0-dev" (`da77fc3ee1`). Past it,
  `SoftFever_VERSION` says 2.6.0, and stock OrcaSlicer 2.5.0 reports Forca's projects as made by a newer version.
  Upstream's v2.5.0 tag is on `release/v2.5.0`, which Forca's base is not on (Forca follows `main`).
- Organic tree support (#17198): overhang layers are still worked out in parallel, but roofs and tips go into a
  per-overhang `RichInterfacePlacer::Placement` and are committed in overhang order afterwards. Forca's regional
  flush roofs (Approach B, `generate_initial_areas`) go into that same `placement.roofs`, never straight into the
  placer, or the result depends on thread timing again.
- `GCode::_extrude`: upstream added `fully_unsupported_speed` (bridge infill at the bridge speed). It uses Forca's
  locals `bridge_speed` and `overhang_speed_4_4` (the filament's overrides), not `NOZZLE_CONFIG`.
- `Slicing.cpp`: upstream's `object_print_z_uncompensated_height()` with Forca's guard for a height range without its
  own `layer_height`.
- Preferences (#17156): new Files and Behaviour pages; Associate moved into Files. Forca Academy + Reset sit at the
  end of General, OpenSCAD in Files after File import, the `orcaslicer://` opt-in after the other web links.
- `Plater::load_files` gained `before_publish` (a CAD 3MF that replaces the project). Forca's `.scad` split stays
  first; an OpenSCAD-only import returns before it, which is fine because only a CAD 3MF passes `before_publish`.
- Root `CMakeLists.txt`: upstream's NSIS signing block (`ORCA_SIGN_KMS_KEY`, its CI) is left out; Forca signs with
  its own tooling and keeps its own `CPACK_WIX_UPGRADE_GUID`.
- #17289 turned vendor profile updates on by default. `sync_vendor_config` keeps Forca's
  `FORCA_ORCA_PROFILE_UPDATES_ENABLED` return; `check_new_vendors` (the setup wizard's "new printers") now has the
  same guard and answers "none" without a request.
- `deps/JPEG`: install-dir and Linux visibility arguments only; on Windows `-d` rebuilds JPEG with the same output.
- After the full `-d -s` build, `fff_print_tests` segfaulted in 540 tests within a second: its precompiled header and
  17 objects were still from before the merge, linked with new ones. Every object and `.pch` under `build-dbginfo/src`
  and `tests` older than `.git/MERGE_HEAD` was renamed `*.stale-<date>` and rebuilt; the test projects only built
  with one job (`cmake --build . --target <suite>_tests -- /m:1`), more ran out of memory for the PCH (C3859/C1076).
  Check object ages after every merge build before trusting a test run.
- The fill test "Monotonic line top surfaces print their gap fill next to their lines ..." turns Join monotonic lines
  off: with Forca's join (on by default) the lines are one path, and upstream's `88c4c1e915` puts the gap fill after it.
- Two new Orca Cloud tests (sync cursor) skip with `FORCA_SKIP_IF_ORCA_CLOUD_OFF()`.
- `libslic3r_gui.lib` is 3.19 GB after this merge (limit 4 GB).

### Notes from the second 2026-11-07 merge (`main` `d8807e03db`)

- Takes upstream's "Bump the version to 2.6.0-dev": `SoftFever_VERSION` follows upstream. The only effect is that
  OrcaSlicer 2.5.0 calls Forca's projects newer and suggests an update (`Plater.cpp`, 3MF version check, which warns
  only when the minor version differs); the projects still open.
- `Print::validate`: upstream moved the prime tower layering checks into `validate_wipe_tower_layering()` and kept
  the Organic + variable layer height refusal in `validate()`. Forca drops that refusal (Organic supports follow a
  variable layer height) and the now unused `has_custom_layering` there.
- `TreeSupport::draw_circles`: Forca's regional Top-Z gap setup, then upstream's cached `contact_surfaces`.
- `Qidi.json`: Forca was at `02.04.00.22` (its own start G-code fix), upstream bumped to `.21` with model renames;
  merged as `.23` so both reach users.
- `test_tree_support.cpp`: both sides' new tests kept.
- Expat (#17290): built from the 2.10.0 tarball in the deps; `deps_src/expat` is gone and the root CMake requires
  `EXPAT 2.10.0`. wxWidgets builds against it with `XML_STATIC`. A dev deps folder needs
  `cmake --build deps/build --config Release --target dep_EXPAT dep_wxWidgets` (the release uses `-RebuildDeps`).
- Outline options (#17319): new colour settings in Preferences > Graphics, defaults white; nothing to retint.

### Notes from the 2026-11-15 merge (`main` `b4a9565dee`)

- Layer cooling (#17540): `CoolingBuffer` times a layer with its own `GCodeProcessor`, as the Preview does
  (`docs/HLSD/layer-cooling-time.md`). Forca's own acceleration overhead (trapezoid / junction speeds,
  `time_overhead_*`, `Accelerations`) is gone: kept beside the estimate it would count acceleration twice. Forca's
  slowdown recovery now runs once per layer around `slow_down_layer()` (`start_slowdown_recovery` /
  `finish_slowdown_recovery`), since the estimate calls `calculate_layer_slowdown` several times; its raised
  targets also count in the "no estimate needed" threshold. On toolchangers the layer timer keeps
  `machine_tool_change_time` (Forca, DECISIONS 2026-11-15). Consistent surface, the transition distance, the
  object fan overrides and the G4 dwells merged without conflict. Tests: Forca's "Acceleration time reduces the
  cooling slowdown" is gone (upstream's "...reaches the minimum layer time with acceleration" covers it); the
  two-cube toolchanger tests give the printer limits far past their moves, so the estimate equals length / feedrate,
  which they measure.
- Painted modifiers (#16213): upstream's `PAINTED_MODIFIER` volume type, `painted_modifier_facets` channel,
  `PainterGizmoType::PAINTED_MODIFIER` and `EType::PaintedModifier` gizmo sit before Forca's support-interface
  entries everywhere, so Forca's stay last: `SUPPORT_INTERFACE_MODIFIER` is now 12 and `ADD_VOLUME_MENU_ITEMS` has
  13 entries. Both channels are copied, serialised, remapped and compared side by side (Model, PrintApply,
  bbs_3mf: attributes `paint_modifier` and `paint_support_interface_region`). `volume_shows_extruder()`
  (ObjectDataViewModel) also lists the support-interface modifier.
- `SupportMaterial::trim_support_layers_by_object`: upstream's `trim_source` (relaxed trimming toward the top
  contact's own overhang) also feeds Forca's region trimming set.
- `MixedFilamentDialog.cpp`, `UnsavedChangesDialog.cpp`: Forca's only change was the tint, so upstream's file and
  the retint script.
- Dependencies: OpenSSL 3.5.9, libcurl 8.23.0 (#17293), OCCT built with precompiled headers and fewer toolkits
  (#17415), optional OpenVDB (#17401); the deps are rebuilt.
- New upstream workflows under `.github/workflows` were removed with the rest.

### Notes from the 2026-11-22 merge (`main` `0a2cdfc1a3`)

- Volumetric feature speeds (#16299): `GCode::feature_speed()` turns a speed into mm/s from its `*_volumetric_flow`
  when `enable_volumetric_speeds` is on, and `volumetric_speed_limit()` caps visible features at the filament's new
  `filament_max_external_volumetric_speed`. Both read `forca_max_volumetric_speed()` (the object override first), and
  Forca's filament bridge / 100% overhang speeds (`bridge_speed`, `overhang_wall_bridge_speed` in `_extrude`) go
  through `feature_speed(..., bridge_volumetric_flow, ...)` like upstream's `FEATURE_SPEED(bridge, ...)`. Keep that if
  upstream adds more direct `filament_max_volumetric_speed` reads in `_extrude`.
- `process_layer`: upstream's `prepares_overhang_estimator(layer, overhang_fan)` counts a region's overhang speed for
  any nozzle, as the parallel precompute does. Forca passes `overhang_estimator_for_all_regions()` (overhang fan or a
  filament overhang speed) as that flag, in `process_layer` and in both pipelines.
- Calibration filament choice (#17621): every `calib_*` loads `Calib_Params::filament_id` in the filament tab and
  assigns the test object to it. Forca's `skip_confirm` comes after upstream's new `filament_id, extruder_id` in
  `calib_flowrate`; `ForcaCalibrationWizard::launch_calib` sets `filament_id` to the slot picked in its filament list
  (before the merge it passed `skip_confirm` positionally, which would now land in `filament_id`). `extruder_id`
  stays 0 there.
- `deps/wxWidgets`: upstream clones the fork in full (`GIT_SHALLOW OFF`); Forca's two STC submodules stay listed.
- Brim filament per object (#17655) adds `brim_filament_id` to the object's first layer in `ToolOrdering`, next to
  Forca's regional interface filaments.
- `WebUserLoginDialog` got a resizable style; `check_identity.ps1` guards `SLIC3R_APP_NAME /* Forca */,` there now.
- New upstream workflow `.github/workflows/unstale-on-comment.yml` and the changed ones stay deleted.
- The Device tab is a `LazyPage<MonitorPanel>` built on first open (#17580); `MainFrame.hpp` only declares it, so a
  Forca file that uses `m_monitor_page` includes `LazyPage.hpp` (`ForcaAIPrinters.cpp`).
- OCCT: upstream replaced its seam patch (`0001-BRepMesh-seam-pcurve-selection.patch`); a kept OCCT source with the
  old patch applied fails the patch step ("patch does not apply"). The old `deps/build/dep_OCCT-prefix` was renamed
  `.stale-20261122` and OCCT rebuilt from the cached archive.
- Upstream's new cloud-plugin update tests (`test_plugin_update.cpp`) download through Orca Cloud or check its token
  store, so five of them skip with `FORCA_SKIP_IF_ORCA_CLOUD_OFF()`.

### Notes from the 2026-12-14 merge (`main` `4ef8f91024`)

- `Ops::Prompts {Ask, Skip}` (`Operations/Outcome.hpp`) replaced the `bool skip_confirm` of `new_project` and every
  `calib_*`. The Calibration Wizard and printer track convert with `forca_prompts(skip_confirm)`
  (`ForcaCalibrationWizard.hpp`); `ForcaExperimentDialog` passes `Ops::Prompts::Ask`.
- Preferences is table-driven (`Operations/PreferenceOps.cpp`). Forca's rows hang off `add_rows_after` in
  `Preferences.cpp`: OpenSCAD after `import_names_cleanup_show_dialog`, the `orcaslicer://` opt-in after
  `associate_step`, OBN after `SETTING_NETWORK_PLUGIN_VERSION`; Academy and Reset Forca data close their tab. The Orca
  Cloud rows are hidden by `.shown = orca_cloud_on` in the table, and `check_identity.ps1` looks for that there.
- Toolbar layout (`ToolbarLayout.cpp`) keeps the gizmo ids in `EType` order: `support_interface_regions` is last in
  `gizmo_ids_in_etype_order()`, matching `SupportInterfaceRegions` last in the enum, and has a name in
  `ToolbarCustomizeDialog.cpp`. Without the id the tool is missing from the bar (and the assert in
  `GLGizmosManager` fires in Debug). `test_toolbar_layout.cpp` counts it.
- `MainFrame::import_configs()` is upstream's reusable import; Forca's `import_config_files()` does its bundle and
  review work around it.
- Upload queue: `PrintHostJobQueue::enqueue` posts `append_job(host, path, size, starts_print)`; Forca's Academy
  record (`forca_academy_hold_upload`) is taken there when the job starts or queues a print.
- `OptionsGroup::index_in_search` replaced Forca's `skip_settings_index`.
- `PrintObjectSlice`: `xy_hole_compensation_percent` follows upstream's `drop_xy_compensation` (now also for
  fuzzy-skin painted objects) and counts in `has_xy_compensation`.
- `PrintApply`: Forca's regional interface filaments sit inside the `has_support_material` block upstream moved next
  to `append_painted_everywhere_extruders`.
- Moonraker: upstream merged the Happy Hare fallback (#14798, `MoonrakerFilamentSources.hpp`) and reports the address
  with its port (`get_host_header_value(base_url)`), so Forca's `moonraker_device_address()` is no longer called by
  the agent (issue #3's fix is upstream's now).
- `test_cooling.cpp`: Forca's toolchanger fan test accepts a third fan command at a layer's end (the next layer's
  speed), as layer times now alternate by about 1%.
- Upstream tests that do not build with MSVC got minimal fixes: `small` (a Windows header macro) renamed in
  `test_mcp_cad.cpp`, a raw string moved out of `CHECK` in `test_mcp_recording.cpp`. `curve_editor_gui_tests` still
  fails to link on Windows (`catch_strnlen` defined twice) and was left alone.
- Upstream slic3rutils tests that fail on Windows here and do not involve Forca code: `test_mcp_web.cpp` (two `^`
  anchors match after a newline in MSVC's `std::regex`), `test_plugin_printer_asset.cpp` (different failures each
  run), and `test_python_script_runner.cpp` / one `test_plugin_lifecycle.cpp` check that pass alone but fail after
  other tests in the same process ("cannot schedule new futures after interpreter shutdown").
- New upstream workflows (`mcp_sweep.yml`, `profile_library.yml` and others) stay deleted.

## 6. Regenerate the cosmetic layers

### 6a. Hand-edited retint files

Only if the merge touched them. To see exactly what each edit is (authoritative, never stale):

```bash
git diff <previous upstream base>..Multi_Interface -- src/slic3r/GUI/GLCanvas3D.cpp   # e.g. 8c03985818
```

What each file carries:

- **`GLCanvas3D.cpp`** — 3D viewport background: `DEFAULT_BG_LIGHT_COLOR` and `DEFAULT_BG_LIGHT_COLOR_DARK` set to blue decimal-RGB constants.
- **`Tab.cpp`** — settings panel background made theme-aware (`dark_mode() ? navy : light-blue`): the constructor (the tab and `m_top_panel`) and `Tab::sys_color_changed()`, which sets the tint again after a light/dark switch on the tab, `m_top_panel` and the header's children (`CallAfter`, because `GUI_App::update_ui_from_settings` runs the generic pass afterwards and maps the tint wrongly: StateColor's table doesn't know it). `ForcaCalibrationWizard::sys_color_changed` likewise re-applies the Windows theme of its native choices and buttons (wx 3.3 themes them only at creation).
- **`GUI_App.cpp`** — splash loads `resources/images/forca_splash.png` at 600×400 (3:2) with a fallback to the stock splash, plus white centered version/status text overlay.
- **`BBLTopbar.cpp`** — titlebar/topbar brush `wxColour(26, 44, 76)` (= `#1A2C4C`), ~2 spots.
- **`MainFrame.cpp`** — topbar panel `SetBackgroundColour(wxColour(26, 44, 76))`.
- **`Notebook.cpp`** — nav-tab Normal-state color `wxColour(45, 68, 104)` (= `#2D4468`), ~2 spots.

### 6b. Regenerate the retint

After the tinted-file conflicts are resolved in upstream's favor, re-apply the blue in one step:

```bash
# Windows
powershell -ExecutionPolicy Bypass -File tools/forca/apply_retint.ps1

# macOS / Linux
tools/forca/apply_retint.sh
```

Then sanity-check:

```bash
git diff --stat                                # colors reappear across the tinted files
git diff -- src/slic3r/GUI/BitmapCache.cpp     # MUST be empty (recolor keys intact)
```

See [`retint.md`](retint.md) for how the script and its data files work.

## 7. Rebuild (full)

An upstream merge changes headers and possibly `version.inc`, so this is a **full** rebuild with reconfigure (drop `--no-configure`). **Close Forca/OrcaSlicer first** or the link fails with `LNK1104`.

```bash
./build_win.bat -s --config relwithdebinfo --tests
```

(`--tests` keeps the unit tests built; a reconfigure without it turns them off.)

**If upstream changed `deps/`** (`git diff --stat <old base> <TARGET> -- deps`), rebuild the dependencies first, in the same run: `./build_win.bat -d -s --config relwithdebinfo --tests`. Unchanged dependencies are skipped. A configure error like "could not find a package configuration file provided by X" means a new dependency (2026-09-26: `SLVS` + OCCT's ModelingAlgorithms module for the CAD tab). If a dependency whose patch recipe changed fails with "patch does not apply" / "already exists in working directory", its old source folder is already patched: delete `deps\build\dep_<Name>-prefix` and rerun (the source archive is cached in `deps\DL_CACHE`).

Fix compile errors — they cluster in the feature engine files where upstream refactored APIs. Confirm the build actually **linked** before trusting anything (a failed compile leaves the old binary in place).

## 8. Validate

First the automated checks (no app needed):

```bash
powershell -ExecutionPolicy Bypass -File tools/forca/check_identity.ps1   # must pass; look at any REVIEW lines
build-dbginfo\tests\slic3rutils\RelWithDebInfo\slic3rutils_tests.exe "[ForcaBrand]"
build-dbginfo\tests\libslic3r\RelWithDebInfo\libslic3r_tests.exe "[ForcaAISafePath],[ForcaPresetMerge]"
```

Then run the freshly built dev exe against the isolated datadir:

```
build-dbginfo\src\RelWithDebInfo\forca-slicer.exe --datadir "%USERPROFILE%\ForcaSlicer-DevData"   # an isolated dev settings folder, never your real one
```

Checklist:

- [ ] App launches; window title and **About** say **Forca Slicer**; icon and splash are the Forca art.
- [ ] Interface is blue (viewport background, panels, topbar, tabs) — spot-check light and dark mode.
- [ ] Dark-mode toolbar/gizmo icons recolor correctly (confirms `BitmapCache.cpp` keys survived).
- [ ] Datadir is still your isolated dev folder; an existing `.3mf` project opens.
- [ ] **Regional feature (box):** a support-interface modifier gives its region a dissimilar interface filament + flush 0 gap, on classic (grid/snug), legacy tree, and organic.
- [ ] **Regional feature (paint):** the support-interface paint gizmo appears, paints, and round-trips through 3MF (save → reopen → paint persists).
- [ ] Paint comfort tickboxes (Vertical / Horizontal / On-overhangs-only) are present.
- [ ] **Inert when unused:** a plain support model with no modifier/paint slices like stock Orca (eyeball colors, tool changes, no crash).
- [ ] **Calibration Wizard tab:** it opens (Start page, progress panel, banner, plate); the Prepare sidebar returns when you go back to Prepare.
- [ ] Each calibration generates its test on the plate (spot-check Temperature, Flow, PA Pattern, Retraction, Shrinkage); Slice & send slices, shows Preview and stays on the tab; applying a result updates the progress bar and the before/after table.
- [ ] Leaving the tab mid-run and coming back resumes in place; a project with **two filaments** (one calibrated) selects without errors.
- [ ] **Forca Academy:** Preferences > Forca Academy: tick "Keep a print journal", Open creates the folder (AGENTS.md, INDEX.md, lessons.md). Send a print (Bambu, and a network printer if one is available): a folder appears under `prints/<year>/` with record.json, notes.md, thumbnail.png. File > Print Journal lists it; set a result + tag + note and add a photo; reopen and it stuck. With Forca AI on: `forca_academy_status`, `forca_academy_list_prints`, `forca_academy_read` (a thumbnail) work, and `forca_academy_write_note` refuses to replace a note you edited. Run `slic3rutils_tests "[ForcaAcademy]"`.
- [ ] **Forca AI:** turn it on in the Forca AI window (top bar); connect Claude Code with the shown command; `forca_status` answers, an import + slice + `forca_slice_result` work, `forca_save_project` writes a new "(Claude <date>)" file, and `forca_request_print` shows the approval card (Decline it). With a printer ticked: `forca_printer_status` is live and `forca_camera_snapshot` returns a picture (live view open and closed); with "AI may pause" ticked on a throwaway print, `forca_pause_print` pauses + shows the card, `forca_resume_print` resumes it, and is refused on a pause you made; Forca exits cleanly afterwards. Also run `libslic3r_tests "[ForcaAISafePath]"` if tests are built.
- [ ] Read the dev slice log for errors: `<dev datadir>\log` (newest by mtime).

> Support generation is non-deterministic run-to-run, so a before/after G-code byte-diff is meaningless. "Inert when unused" is a code-structure guarantee, verified by slicing + eyeballing.

## 9. Land and push (needs approval)

Only after validation passes. **Each push requires Aaron's explicit approval.** First add a line to [`CHANGELOG.md`](../../CHANGELOG.md) ("Merged OrcaSlicer up to `<TARGET>`") and commit it on the merge branch.

```bash
git switch Multi_Interface
git merge --no-ff merge/upstream-YYYYMMDD          # bring the validated merge onto the working branch
git push origin Multi_Interface                    # APPROVAL REQUIRED
git push origin Multi_Interface:safe/known-good     # advance the safe point — APPROVAL REQUIRED, only after validation
git tag -a known-good-YYYYMMDD -m "<why>" Multi_Interface && git push origin known-good-YYYYMMDD   # dated snapshot
git branch -d merge/upstream-YYYYMMDD              # clean up
```

Never move `safe/known-good` backward. If a merge is abandoned, delete the merge branch and stay on the previous `safe/known-good`.

## Recovery

```bash
git merge --abort                          # during a conflicted merge
git switch Multi_Interface                 # then delete the merge branch
git switch --detach origin/safe/known-good # inspect the last known-good state
```
