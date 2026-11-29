# Changelog

## 0.3.0 — Hyprland 0.57.2 + COSMIC 1.11.0 + macOS visual parity

- Ported compatibility patches and C++26 plugin to Hyprland 0.57.2 (`HLWorkspace`,
  `RegularWorkspace`, `MonitorState`, `addPassElement`) and COSMIC 1.11.0.
- Added `zcosmic_workspace_manager_v2` (`rename`, `set_tiling_state`, `pin`/`unpin`,
  `move_before`/`move_after`) for COSMIC Tiling Applet and Workspaces 1.11.0.
- Added `cosmic_corner_radius_manager_v1` (v2 `set_radius` + `set_padding`) and
  `CWLSurface::m_cosmicCornerRadius` in Hyprland's OpenGL renderer so floating
  COSMIC Dock, Panel, and popups clip Acrylic blur & refraction to exact inset
  Apple-squircle pills (fixing centered Dock blur offset).
- Upgraded `zcosmic_workspace_image_capture_source_manager_v1` to true offscreen
  workspace rendering (`CImageCaptureSource` `CAPTURE_MODE_EVERYTHING`) with
  `ABGR8888` support in `SHARE_WORKSPACE`.
- Added change-deduplicated `toplevel_enter`/`toplevel_leave` in `CosmicOverlap`
  for smart `OnOverlap` Dock dodging.
- Added event-driven 0 ms `CosmicToplevel` updates, `sticky` capability, and
  Dock `set_rectangle` target minimize/restore animation.
- Upgraded `hyprbars` patch with in-process `hyprmic:close`, `hyprmic:maximize`
  (including double-click zoom), and `hyprmic:minimize` actions.

## 0.2.1 (previous unreleased notes)

- Added a plugin-side adapter that watches COSMIC Settings' "Focus follows
  cursor" and "Cursor follows focus" cosmic-config files directly, since only
  cosmic-comp otherwise reads them: focus-follows-cursor now applies live to
  Hyprland's native `input:follow_mouse`, and cursor-follows-focus is
  reproduced by warping the pointer to the newly active window.
- Fixed late COSMIC toplevel events after native toplevel closure.
- Restored initial focus for applications opened from COSMIC's on-demand
  launcher/desktop layer surfaces without overriding explicit no-focus rules or
  exclusive layer grabs.
- Added an output-backed COSMIC workspace image-capture source.
- Added a Hyprland compatibility patch for DND lifecycle/action negotiation,
  output-management configuration-head lifetime/partial-state preservation,
  pointer refocus after transient screenshot selectors close and after output
  layout changes, and ABGR8888 image-copy-capture buffers required by COSMIC
  Workspaces previews.
- Made XDG maximized state truthful: floating/unmaximized applications can draw
  their normal client title bar (minimize, maximize and close), while tiled
  COSMIC applications retain their configured frosted transparency.
- Added COSMIC/Windows-style floating edge tiling: dropping at the top fills
  the usable output, sides select halves, corners select quarters, and up to
  three visible companion apps are arranged into useful 2/3/4-window layouts.
  A translucent Aero-Snap-style preview of the drop target is now drawn under
  the dragged window while hovering a snap zone, instead of the window only
  jumping into place on release.
- Added a hyprbars direct-close action so floating title-bar buttons no longer
  wait for a shell and `hyprctl` round trip or risk closing a newly focused app.
- Exposed a Lua minimize action that keeps COSMIC toplevel state synchronized,
  allowing compositor-drawn title bars to interoperate with COSMIC applets.
- Stopped emitting empty periodic COSMIC toplevel `done` batches, which
  needlessly woke large software-rendered desktop surfaces after mode changes.
- Allowed COSMIC Panel's identified security contexts to retain the privileged
  globals required by AppList, Minimize, Tiling and Workspaces.
- Documented the split between what ships in this repository and the fuller
  direct-session panel/notification socket supervision and COSMIC-to-Hyprland
  display/appearance settings synchronization that exist only in the author's
  separate, host-specific NixOS/home-manager configuration; see
  [Implementation layers](docs/ARCHITECTURE.md#implementation-layers).

## 0.2.0 — research-driven protocol prototype

- Replaced the duplicated workspace/event daemon architecture with Hyprland's
  native `ext-workspace-v1` and `ext-foreign-toplevel-list-v1` implementations.
- Added compositor-side `zcosmic_overlap_notify_v1` layer overlap reporting.
- Added a v2/v3 subset of `zcosmic_toplevel_info_v1`.
- Added a v4 subset of `zcosmic_toplevel_manager_v1`.
- Added a full COSMIC session launcher using cosmic-session and
  cosmic-ext-alternative-startup.
- Added runtime protocol probing, install/uninstall scripts, source pins, and a
  compatibility/research report.
- Removed the custom OSD D-Bus bridge from the primary path; cosmic-osd already
  observes audio/settings state directly.

## 0.1.0

- Initial event-forwarding plugin, daemon, control utility and shell component
  launch experiments.
