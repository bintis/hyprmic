# Hyprmic

Experimental COSMIC shell compatibility for the Hyprland compositor.

Hyprmic is not a new compositor and does not embed COSMIC inside a nested
session. Hyprland remains the Wayland compositor/window manager; COSMIC supplies
panel, applets, launcher, OSD, notifications and other shell UI.

## Motivation

cosmic-comp, COSMIC's own compositor, is not yet as smooth as Hyprland —
animations and general compositor responsiveness still lag behind. COSMIC's
shell, on the other hand, already gets something few other desktops do: one
coherent design across panel, launcher, applets, settings and OSD.

Hyprmic exists to fuse those two strengths instead of trading one for the
other. Hyprland stays the compositor, so window management keeps Hyprland's
animation smoothness; COSMIC's shell runs on top through its own native
protocols, unmodified, so it keeps its cohesive UI/UX. See
[Implementation layers](docs/ARCHITECTURE.md#implementation-layers) for
exactly which pieces make that fusion work and where each one lives.

> **Prototype warning**
>
> Version 0.2 implements real compositor-side Wayland globals, but it has not
> been validated across all current Hyprland/COSMIC package combinations. A
> plugin bug can crash Hyprland. Test from a spare TTY/session and keep a known
> good config available.

## What changed in 0.3

Adapted to **Hyprland 0.57.2** and **COSMIC 1.11.0** (`cosmic-protocols` 2026-11),
with macOS-grade visual polish and zero compromise on ColorSync-style FP16/P3 color management:

- `zcosmic_overlap_notify_v1` (change-deduplicated `layer_enter`/`leave` **and** `toplevel_enter`/`leave` for macOS-style Dock smart auto-hide)
- `zcosmic_toplevel_info_v1` (event-driven 0 ms updates for activation, fullscreen, pin, workspace move, and minimize)
- `zcosmic_toplevel_manager_v1` (including `sticky` capability and Dock `set_rectangle` minimize/restore target tracking)
- `zcosmic_workspace_manager_v2` (per-workspace tiling/floating toggle for `cosmic-applet-tiling`, rename, pin/unpin, and workspace reordering)
- `zcosmic_workspace_image_capture_source_manager_v1` (true offscreen inactive-workspace rendering via Hyprland 0.57.2 `CImageCaptureSource` + `ABGR8888`)
- `cosmic_corner_radius_manager_v1` (v2 double-buffered `set_radius`/`set_padding` wired into Hyprland `CWLSurface` so floating COSMIC Dock/Panel/Popups get exact inset Apple-squircle Acrylic vibrancy & refraction)

The integration also carries a small Hyprland compatibility patch for correct
Wayland DND completion, partial output-configuration preservation, pointer
refocus after screenshot selection/display layout changes, ABGR workspace-
preview capture, truthful XDG maximized state (including client title bars and
window controls for floating apps), COSMIC/Windows-style floating edge layouts
with an Aero-Snap-style drop preview, and COSMIC Panel's explicitly identified
privileged security-context sockets.
An accompanying hyprbars patch provides an in-process close action for immediate
compositor-drawn title-bar response.

See [the research report](docs/RESEARCH.md),
[compatibility matrix](docs/COMPATIBILITY.md), and
[implementation layers](docs/ARCHITECTURE.md#implementation-layers).

## Requirements

Build-time:

- the exact Hyprland development headers matching the running compositor;
- CMake 3.27 or newer;
- a C++26-capable compiler;
- `pkg-config` metadata for `hyprland` and `wayland-server`;
- `wayland-scanner`.

Full-session runtime:

- Hyprland;
- COSMIC session/components (`cosmic-session`, panel, applets, OSD,
  notifications, settings daemon, screenshot utility);
- `cosmic-ext-alternative-startup`;
- xdg-desktop-portal-hyprland, plus a GTK fallback portal.

The exact package names differ by distribution.

## Build

```bash
./scripts/build.sh
```

The plugin is written to:

```text
build/plugin/hyprmic.so
```

Hyprland plugins are commit/ABI sensitive. Rebuild after every Hyprland update.
The plugin refuses to initialize when the Hyprland header hash and runtime hash
do not match.

## Install for the current user

```bash
./scripts/install.sh
```

This installs:

```text
~/.local/lib/hyprland/hyprmic.so
~/.local/bin/start-hyprmic
~/.local/share/wayland-sessions/hyprmic.desktop
~/.config/hypr/hyprmic/*
~/.config/systemd/user/hyprmic-*.service
```

The installer does not overwrite an existing
`~/.config/xdg-desktop-portal/hyprland-portals.conf`.

## Recommended: full COSMIC-managed session

Log out and select **Hyprmic** in the display manager.

The session launcher runs:

```bash
cosmic-session Hyprland --config ~/.config/hypr/hyprmic/hyprmic-session.conf
```

That top-level Hyprland config sources your normal `hyprland.conf`, loads the
plugin, and starts `cosmic-ext-alternative-startup` as an `exec-once` command.

Do **not** source `hyprmic-session.conf` from your normal Hyprland config; it is
already a top-level config and would recurse.

## Experimental: overlay an existing Hyprland session

Add this line to `hyprland.conf`:

```ini
source = ~/.config/hypr/hyprmic/hyprmic-overlay.conf
```

This directly starts COSMIC components. It is less correct than full-session
mode because cosmic-session normally coordinates startup order and private
notification sockets.

Optional media/screenshot examples:

```ini
source = ~/.config/hypr/hyprmic/example-keybinds.conf
```

## Runtime inspection

Inside the Hyprland session:

```bash
./scripts/probe-runtime.sh
```

The important result after loading the plugin is:

```text
ext_workspace_manager_v1             PRESENT  (Hyprland)
ext_foreign_toplevel_list_v1          PRESENT  (Hyprland)
zcosmic_overlap_notify_v1             PRESENT  (Hyprmic)
zcosmic_toplevel_info_v1              PRESENT  (Hyprmic)
zcosmic_toplevel_manager_v1           PRESENT  (Hyprmic)
zcosmic_workspace_manager_v2          PRESENT  (Hyprmic)
zcosmic_workspace_image_capture_source_manager_v1 PRESENT (Hyprmic)
cosmic_corner_radius_manager_v1       PRESENT  (Hyprmic)
```

Also inspect:

```bash
hyprctl plugin list
journalctl --user -b --grep='cosmic\|hyprmic'
WAYLAND_DEBUG=client cosmic-panel 2>panel-wayland.log
```

## Current protocol behavior

### Overlap notify

The plugin accepts a COSMIC overlap subscription for an existing Hyprland
layer-shell surface. Every 100 ms it recomputes intersections with other mapped
layer surfaces and emits:

- `layer_enter` with identifier, namespace, exclusive zone, layer and
  surface-relative rectangle;
- repeated `layer_enter` when geometry changes, as allowed by the protocol;
- `layer_leave` when the intersection disappears.

Toplevel overlap events are not yet emitted.

### Toplevel info

For a current COSMIC client extending an `ext_foreign_toplevel_handle_v1`, the
plugin maps the handle back to Hyprland's `CWindow` and emits:

- activated/fullscreen/minimized state;
- output enter/leave;
- monitor-relative geometry;
- `ext_workspace_enter`/leave for protocol v3;
- manager `done` batches.

The deprecated standalone v1 discovery path is not implemented.

### Toplevel management

Implemented requests:

- close;
- activate;
- maximize/unmaximize;
- minimize/unminimize;
- fullscreen/unfullscreen;
- move to `ext_workspace_handle_v1`.

Sticky and legacy COSMIC workspace requests are deliberately not advertised.

## Safety and debugging

A bad compositor plugin can take down the graphical session. Before loading:

1. Keep a TTY login available.
2. Back up `~/.config/hypr`.
3. Test plugin loading manually:

   ```bash
   hyprctl plugin load "$HOME/.local/lib/hyprland/hyprmic.so"
   ```

4. Unload before replacing the binary:

   ```bash
   hyprctl plugin unload "$HOME/.local/lib/hyprland/hyprmic.so"
   ```

5. On failure, remove/comment the `plugin =` line from the Hyprmic session
   config before logging in again.

## Upstream source pins

`upstreams.lock` records the repository commits inspected when this bundle was
created. To fetch them:

```bash
./scripts/fetch-upstreams.sh
```

This is for code review and reproducibility; the plugin does not build the full
COSMIC or Hyprland source trees itself.

## License

Hyprmic code is BSD-3-Clause. Vendored COSMIC protocol XML files retain their
embedded upstream license notices. See `NOTICE`.
